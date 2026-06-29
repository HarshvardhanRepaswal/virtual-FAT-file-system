#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <string.h>

#define BLOCK_SIZE 1024
#define NBLOCKS 65536

unsigned char *D;

struct metadata {
    char type;
    char name[23];
    unsigned int size;
    unsigned int firstblock;
};

void init_disk() {
    unsigned int nb = NBLOCKS, freeb = NBLOCKS - 266, root = 265;

    memcpy(D, &nb, 4);
    memcpy(D + 4, &freeb, 4);
    memcpy(D + 8, &root, 4);

    memset(D + BLOCK_SIZE, 0xFF, BLOCK_SIZE * 8);

    for (int i = 0; i <= 265; i++) {
        int byte = i / 8, bit = i % 8;
        D[BLOCK_SIZE + byte] &= ~(1 << bit);
    }

    memset(D + BLOCK_SIZE * 9, 0, BLOCK_SIZE * 256);

    memset(D + BLOCK_SIZE * 265, 0, BLOCK_SIZE);

    struct metadata dot = {'d', ".", 2, 265};
    struct metadata dotdot = {'d', "..", 2, 265};

    memcpy(D + 265 * BLOCK_SIZE, &dot, 32);
    memcpy(D + 265 * BLOCK_SIZE + 32, &dotdot, 32);
}

int main(int argc, char *argv[]) {
    key_t key = ftok(".", 65);

    if (argc < 2) return 1;

    if (!strcmp(argv[1], "create")) {
        int shmid = shmget(key, NBLOCKS * BLOCK_SIZE, 0666 | IPC_CREAT);
        D = shmat(shmid, NULL, 0);
        init_disk();
        printf("Disk created\n");
    }
    else if (!strcmp(argv[1], "remove")) {
        int shmid = shmget(key, NBLOCKS * BLOCK_SIZE, 0666);
        shmctl(shmid, IPC_RMID, NULL);
        printf("Disk removed\n");
    }
}