#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>

#define BLOCK_SIZE 1024
#define NBLOCKS 65536

unsigned char *D;
unsigned int NB, NFREEBLOCKS, RBN;

struct metadata {
    char type;
    char name[23];
    unsigned int size;
    unsigned int firstblock;
};

// BASIC

void joindisk() {
    key_t key = ftok(".", 65);
    int shmid = shmget(key, NBLOCKS * BLOCK_SIZE, 0666);
    D = shmat(shmid, NULL, 0);

    memcpy(&NB, D, 4);
    memcpy(&NFREEBLOCKS, D + 4, 4);
    memcpy(&RBN, D + 8, 4);
}

void leavedisk() { shmdt(D); }

// BITMAP

int isfree(int b) {
    return (D[BLOCK_SIZE + b / 8] >> (b % 8)) & 1;
}

void mark(int b, int f) {
    if (f) D[BLOCK_SIZE + b / 8] |= (1 << (b % 8));
    else D[BLOCK_SIZE + b / 8] &= ~(1 << (b % 8));
}

int getfreeblock() {
    while (1) {
        int b = rand() % NBLOCKS;
        if (b < 266) continue;

        if (isfree(b)) {
            mark(b, 0);
            memcpy(&NFREEBLOCKS, D + 4, 4);
            NFREEBLOCKS--;
            memcpy(D + 4, &NFREEBLOCKS, 4);
            return b;
        }
    }
}

void freeblock(int b) {
    mark(b, 1);
    memcpy(&NFREEBLOCKS, D + 4, 4);
    NFREEBLOCKS++;
    memcpy(D + 4, &NFREEBLOCKS, 4);
}

// FAT

int fat(int b) {
    int x;
    memcpy(&x, D + BLOCK_SIZE * 9 + b * 4, 4);
    return x;
}

void setfat(int b, int n) {
    memcpy(D + BLOCK_SIZE * 9 + b * 4, &n, 4);
}

// DIR UTILS

int read_entry(int b, int i, struct metadata *m) {
    memcpy(m, D + b * BLOCK_SIZE + i * 32, 32);
    return (m->name[0] != 0);
}

void write_entry(int b, int i, struct metadata *m) {
    memcpy(D + b * BLOCK_SIZE + i * 32, m, 32);
}

int find_entry(unsigned int dir, char *name, unsigned int *blk, int *idx, struct metadata *m){
    unsigned int cur = dir;
    while(cur){
        for(int i = 0; i < 32; i++){
            struct metadata t;
            read_entry(cur, i, &t);

            if(t.name[0] && !strcmp(t.name, name)){
                if (m) *m = t;
                if (blk) *blk = cur;
                if (idx) *idx = i;
                return 1;
            }
        }
        cur = fat(cur);
    }
    return 0;
}

int find(unsigned int dir, char *name, struct metadata *m){
    return find_entry(dir, name, NULL, NULL, m);
}

void update_dir_size(unsigned int b) {
    struct metadata m;
    int count = 0;

    unsigned int cur = b;

    while (cur) {
        for (int i = 0; i < 32; i++) {
            if (read_entry(cur, i, &m)) {
                if (m.name[0] != '\0')
                    count++;
            }
        }
        cur = fat(cur);
    }

    // update '.' entry (first entry of first block)
    read_entry(b, 0, &m);
    m.size = count;
    write_entry(b, 0, &m);
}

void add_entry(unsigned int b, struct metadata *m) {
    unsigned int cur = b;

    while (1) {
        for (int i = 0; i < 32; i++) {
            struct metadata t;
            read_entry(cur, i, &t);

            if (t.name[0] == 0) {
                write_entry(cur, i, m);
                update_dir_size(b);
                return;
            }
        }

        int next = fat(cur);
        if (!next) {
            int nb = getfreeblock();
            setfat(cur, nb);
            setfat(nb, 0);
            cur = nb;
        } else cur = next;
    }
}

void remove_entry(unsigned int dirblock, int index){
    struct metadata empty;
    memset(&empty, 0, sizeof(empty));

    write_entry(dirblock, index, &empty);
    update_dir_size(dirblock);
}

// PATH

int resolve(char *path, unsigned int start, unsigned int *res) {
    char tmp[256];
    strcpy(tmp, path);

    unsigned int cur = (path[0] == '/') ? RBN : start;
    char *t = strtok(tmp, "/");

    while (t) {
        if (!strcmp(t, ".")) {}
        else if (!strcmp(t, "..")) {
            struct metadata m;
            find(cur, "..", &m);
            cur = m.firstblock;
        }
        else {
            struct metadata m;
            if (!find(cur, t, &m)) return 0;
            cur = m.firstblock;
        }
        t = strtok(NULL, "/");
    }

    *res = cur;
    return 1;
}

// MKDIR

void mkdir_vd(unsigned int parent, char *name) {
    struct metadata temp;

    if (find(parent, name, &temp)) {
        printf("*** Error: directory already exists\n");
        return;
    }

    int b = getfreeblock();
    memset(D + b * BLOCK_SIZE, 0, BLOCK_SIZE);

    struct metadata dot = {'d', ".", 2, b};
    struct metadata dotdot = {'d', "..", 0, parent};

    write_entry(b, 0, &dot);
    write_entry(b, 1, &dotdot);

    setfat(b, 0);

    struct metadata newd = {'d', "", 2, b};
    strcpy(newd.name, name);

    add_entry(parent, &newd);
}

void free_chain(int b){
    while(b){
        int next = fat(b);

        setfat(b, 0);                  // clear FAT entry
        memset(D + b * BLOCK_SIZE, 0, BLOCK_SIZE); // optional cleanup
        freeblock(b);

        b = next;
    }
}

// DELETE

int rm_file(unsigned int dir, char *name){
    if (!strcmp(name, ".") || !strcmp(name, "..")) {
        printf("*** Error: cannot remove %s\n", name);
        return 0;
    }

    struct metadata m;
    unsigned int blk;
    int idx;

    if (!find_entry(dir, name, &blk, &idx, &m)) {
        printf("*** Error: file not found\n");
        return 0;
    }

    if (m.type != 'f') {
        printf("*** Error: %s is not a file\n", name);
        return 0;
    }

    free_chain(m.firstblock);
    remove_entry(blk, idx);

    return 1;
}

int rmdir_vd(unsigned int parent, char *name)
{
    if (!strcmp(name, ".") || !strcmp(name, "..")) {
        printf("*** Error: cannot remove %s\n", name);
        return 0;
    }

    struct metadata dir;
    unsigned int blk;
    int idx;

    if (!find_entry(parent, name, &blk, &idx, &dir)) {
        printf("*** Error: directory not found\n");
        return 0;
    }

    if (dir.firstblock == RBN) {
        printf("*** Error: cannot remove root directory\n");
        return 0;
    }

    if (dir.type != 'd') {
        printf("*** Error: %s is not a directory\n", name);
        return 0;
    }

    unsigned int cur = dir.firstblock;

    while (cur) {
        for (int i = 0; i < 32; i++) {

            struct metadata m;

            if (!read_entry(cur, i, &m))
                continue;

            if (!strcmp(m.name, ".") || !strcmp(m.name, ".."))
                continue;

            if (m.type == 'f')
                rm_file(dir.firstblock, m.name);

            else if (m.type == 'd')
                rmdir_vd(dir.firstblock, m.name);
        }

        cur = fat(cur);
    }

    free_chain(dir.firstblock);
    remove_entry(blk, idx);

    return 1;
}

// COPY

void copy_hd_to_vd(char *src, unsigned int dest, char *name) {
    FILE *fp = fopen(src, "rb");
    if (!fp) {
        printf("*** Error: Unable to read input file %s\n", src);
        return;
    }

    struct metadata old;
    unsigned int blk;
    int idx;

    if (find_entry(dest, name, &blk, &idx, &old)) {
        free_chain(old.firstblock);
        remove_entry(blk, idx);
    }

    int first = -1, prev = -1, size = 0;
    char buf[BLOCK_SIZE];

    while (1) {
        int b = getfreeblock();
        int r = fread(buf, 1, BLOCK_SIZE, fp);

        memcpy(D + b * BLOCK_SIZE, buf, r);

        if (prev != -1) setfat(prev, b);
        prev = b;

        if (first == -1) first = b;

        size += r;
        if (r < BLOCK_SIZE) break;
    }

    setfat(prev, 0);

    struct metadata m = {'f', "", size, first};
    strcpy(m.name, name);

    add_entry(dest, &m);
    fclose(fp);
}

void copy_vd_to_vd(struct metadata *src, unsigned int dest, char *name) {
    int b = src->firstblock;
    int first = -1, prev = -1;

    struct metadata old;
    unsigned int blk;
    int idx;

    if (find_entry(dest, name, &blk, &idx, &old)) {
        free_chain(old.firstblock);
        remove_entry(blk, idx);
    }

    while (b) {
        int nb = getfreeblock();
        memcpy(D + nb * BLOCK_SIZE, D + b * BLOCK_SIZE, BLOCK_SIZE);

        if (prev != -1) setfat(prev, nb);
        prev = nb;

        if (first == -1) first = nb;
        b = fat(b);
    }

    setfat(prev, 0);

    struct metadata m = {'f', "", src->size, first};
    strcpy(m.name, name);

    add_entry(dest, &m);
}

void copy_vd_to_hd(struct metadata *src, char *dest) {
    FILE *fp = fopen(dest, "wb");
    if (!fp) {
        printf("*** Error: cannot write to file\n");
        return;
    }

    int b = src->firstblock;
    char buf[BLOCK_SIZE];

    unsigned int remaining = src->size;

    while (b && remaining > 0) {
        memcpy(buf, D + b * BLOCK_SIZE, BLOCK_SIZE);

        int to_write = (remaining > BLOCK_SIZE) ? BLOCK_SIZE : remaining;

        fwrite(buf, 1, to_write, fp);

        remaining -= to_write;
        b = fat(b);
    }

    fclose(fp);
}

// MOVE

int move_entry(unsigned int src_parent, char *src_name, unsigned int dst_parent, char *dst_name)
{
    if (!strcmp(src_name,".") || !strcmp(src_name,"..")) {
        printf("*** Error: cannot move %s\n",src_name);
        return 0;
    }

    struct metadata m;
    unsigned int blk;
    int idx;

    if (!find_entry(src_parent, src_name, &blk, &idx, &m)) {
        printf("*** Error: source not found\n");
        return 0;
    }

    // overwrite destination if it exists
    struct metadata old;
    unsigned int oblk;
    int oidx;

    if (find_entry(dst_parent, dst_name, &oblk, &oidx, &old)) {

        if (old.type == 'f')
            free_chain(old.firstblock);
        else
            rmdir_vd(dst_parent, dst_name);

        remove_entry(oblk, oidx);
    }

    remove_entry(blk, idx);

    strcpy(m.name, dst_name);

    if (m.type == 'd') {
        struct metadata dotdot;

        read_entry(m.firstblock, 1, &dotdot);

        dotdot.firstblock = dst_parent;

        write_entry(m.firstblock, 1, &dotdot);

    }

    add_entry(dst_parent, &m);

    return 1;
}

// LIST

void dir(unsigned int b) {
    struct metadata m;
    while (b) {
        for (int i = 0; i < 32; i++) {
            if (read_entry(b, i, &m))
                printf("%s ", m.name);
        }
        b = fat(b);
    }
    printf("\n");
}

void ls(unsigned int b) {
    struct metadata m;
    printf("TYPE\tNAME\tSIZE\tFIRSTBLOCK\n");

    while (b) {
        for (int i = 0; i < 32; i++) {
            if (read_entry(b, i, &m))
                printf("%c\t%s\t%u\t%u\n",
                       m.type, m.name, m.size, m.firstblock);
        }
        b = fat(b);
    }
}

// PRINT

void print_file(unsigned int b) {
    char buf[BLOCK_SIZE + 1];

    while (b) {
        memcpy(buf, D + b * BLOCK_SIZE, BLOCK_SIZE);
        buf[BLOCK_SIZE] = 0;
        printf("%s", buf);
        b = fat(b);
    }
}