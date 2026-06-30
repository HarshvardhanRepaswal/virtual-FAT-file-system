#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "diskutils.c"

unsigned int CBN;
char CWD[256] = "/";

void prompt() {
    printf("[foosh] VD:%s> ", CWD);
}

void update_path(char *path) {
    if (path[0] == '/') {
        strcpy(CWD, "/");
        char temp[256];
        strcpy(temp, path);

        char *token = strtok(temp, "/");
        while (token) {
            if (strcmp(token, ".") && strcmp(token, "..")) {
                if (strcmp(CWD, "/")) strcat(CWD, "/");
                strcat(CWD, token);
            }
            token = strtok(NULL, "/");
        }
        return;
    }

    char temp[256];
    strcpy(temp, path);

    char *token = strtok(temp, "/");

    while (token) {
        if (!strcmp(token, "..")) {
            if (strcmp(CWD, "/")) {
                char *last = strrchr(CWD, '/');
                if (last == CWD) strcpy(CWD, "/");
                else *last = '\0';
            }
        }
        else if (strcmp(token, ".")) {
            if (strcmp(CWD, "/")) strcat(CWD, "/");
            strcat(CWD, token);
        }
        token = strtok(NULL, "/");
    }
}

int main() {
    joindisk();

    printf("+++ Number of blocks = %u\n", NB);
    printf("+++ Number of free blocks = %u\n", NFREEBLOCKS);
    printf("+++ First block = %u\n", RBN);

    CBN = RBN;

    char line[256];

    while (1) {
        prompt();
        fgets(line, 256, stdin);

        char *cmd = strtok(line, " \n");
        if (!cmd) continue;

        if (!strcmp(cmd, "exit")) break;

        else if (!strcmp(cmd, "dir")) dir(CBN);

        else if (!strcmp(cmd, "ls")) {
            char *p = strtok(NULL, " \n");
            unsigned int b;

            if (!p) b = CBN;
            else if (!resolve(p, CBN, &b)) {
                printf("*** Error: invalid path\n"); continue;
            }
            ls(b);
        }

        else if (!strcmp(cmd, "md")) {
            char *path = strtok(NULL, " \n");
            if (!path) continue;

            char temp[256];
            strcpy(temp, path);

            char *last = strrchr(temp, '/');

            unsigned int parent;
            char name[64];

            if (last) {
                *last = '\0';
                strcpy(name, last + 1);

                if (!resolve(temp, CBN, &parent)) {
                    printf("*** Error: invalid path\n");
                    continue;
                }
            } else {
                parent = CBN;
                strcpy(name, temp);
            }

            mkdir_vd(parent, name);
        }

        else if (!strcmp(cmd, "cd")) {
            char *p = strtok(NULL, " \n");

            if (!p) {
                CBN = RBN;
                strcpy(CWD, "/");
            }
            else {
                unsigned int b;

                if (resolve(p, CBN, &b)) {
                    struct metadata dot;
                    if (find(b, ".", &dot) && dot.type == 'd') {
                        CBN = b;
                        update_path(p);
                    } else {
                        printf("*** Error: not a directory %s\n", p);
                    }
                }
                else {
                    printf("*** Error: unable to change to directory %s\n", p);
                }
            }
        }

        else if (!strcmp(cmd, "cp")) {
            char *src = strtok(NULL, " \n");
            char *dst = strtok(NULL, " \n");

            if (!src || !dst) {
                printf("*** Error: invalid arguments\n");
                continue;
            }

            unsigned int dest_block;
            char newname[64];

            /* ---------------- destination parser ---------------- */

            char temp[256];
            strcpy(temp, dst);

            int len = strlen(temp);

            if (len > 1 && temp[len-1] == '/') {

                temp[len-1] = '\0';

                if (!resolve(temp, CBN, &dest_block)) {
                    printf("*** Error: invalid destination\n");
                    continue;
                }

                if (src[0] == '`') {
                    char *p = strrchr(src,'/');
                    strcpy(newname, p ? p+1 : src+1);
                }
                else {
                    char *p = strrchr(src,'/');
                    strcpy(newname, p ? p+1 : src);
                }
            }

            else {

                char *last = strrchr(temp,'/');

                if (last) {

                    *last = '\0';
                    strcpy(newname,last+1);

                    if (last == temp) {

                        resolve("/",CBN,&dest_block);

                    }
                    else {

                        if (!resolve(temp,CBN,&dest_block)) {
                            printf("*** Error: invalid destination\n");
                            continue;
                        }

                    }

                }

                else {

                    unsigned int maybe;

                    if (resolve(dst,CBN,&maybe)) {

                        struct metadata dot;

                        if (find(maybe,".",&dot) && dot.type=='d') {

                            dest_block = maybe;

                            if (src[0]=='`') {

                                char *p=strrchr(src,'/');
                                strcpy(newname,p?p+1:src+1);

                            }
                            else {

                                char *p=strrchr(src,'/');
                                strcpy(newname,p?p+1:src);

                            }

                        }

                        else {

                            dest_block = CBN;
                            strcpy(newname,dst);

                        }

                    }

                    else {

                        dest_block = CBN;
                        strcpy(newname,dst);

                    }

                }

            }

            /* ---------------- HD -> VD ---------------- */

            if (src[0]=='`') {

                copy_hd_to_vd(src+1,dest_block,newname);

            }

            /* ---------------- VD -> HD ---------------- */

            else if (dst[0]=='`') {

                struct metadata m;

                if (!find(CBN,src,&m)) {

                    printf("*** Error: file not found\n");
                    continue;

                }

                copy_vd_to_hd(&m,dst+1);

            }

            /* ---------------- VD -> VD ---------------- */

            else {

                struct metadata m;

                if (!find(CBN,src,&m)) {

                    printf("*** Error: file not found\n");
                    continue;

                }

                copy_vd_to_vd(&m,dest_block,newname);

            }

        }

        else if (!strcmp(cmd, "rm")) {
            char *path = strtok(NULL, " \n");

            if (!path) {
                printf("*** Error: missing filename\n");
                continue;
            }

            char temp[256];
            strcpy(temp, path);

            char *last = strrchr(temp, '/');

            unsigned int parent;
            char name[64];

            if (last) {
                *last = '\0';
                strcpy(name, last + 1);

                if (last == temp) {
                    // "/abc.txt"
                    if (!resolve("/", CBN, &parent)) {
                        printf("*** Error: invalid path\n");
                        continue;
                    }
                }
                else {
                    if (!resolve(temp, CBN, &parent)) {
                        printf("*** Error: invalid path\n");
                        continue;
                    }
                }
            }
            else {
                parent = CBN;
                strcpy(name, temp);
            }

            rm_file(parent, name);
        }

        else if (!strcmp(cmd, "rmdir")) {
            char *path = strtok(NULL, " \n");

            if (!path) {
                printf("*** Error: missing directory name\n");
                continue;
            }

            char temp[256];
            strcpy(temp, path);

            char *last = strrchr(temp, '/');

            unsigned int parent;
            char name[64];

            if (last) {

                *last = '\0';
                strcpy(name, last + 1);

                if (last == temp) {
                    resolve("/", CBN, &parent);
                }
                else if (!resolve(temp, CBN, &parent)) {
                    printf("*** Error: invalid path\n");
                    continue;
                }

            } else {

                parent = CBN;
                strcpy(name, temp);

            }

            rmdir_vd(parent, name);
        }

        else if (!strcmp(cmd, "mv")) {
            char *src = strtok(NULL, " \n");
            char *dst = strtok(NULL, " \n");

            if (!src || !dst) {
                printf("*** Error: invalid arguments\n");
                continue;
            }

            char stemp[256], dtemp[256];
            strcpy(stemp, src);
            strcpy(dtemp, dst);

            unsigned int src_parent, dst_parent;
            char src_name[64], dst_name[64];

            /* ---------- source ---------- */

            char *last = strrchr(stemp, '/');

            if (last) {
                *last = '\0';
                strcpy(src_name, last + 1);

                if (last == stemp)
                    resolve("/", CBN, &src_parent);
                else if (!resolve(stemp, CBN, &src_parent)) {
                    printf("*** Error: invalid source\n");
                    continue;
                }
            } else {
                src_parent = CBN;
                strcpy(src_name, stemp);
            }

            /* ---------- destination ---------- */

            last = strrchr(dtemp, '/');

            if (last) {

                *last = '\0';
                strcpy(dst_name, last + 1);

                unsigned int maybeDir;

                if ((last == dtemp ? resolve("/", CBN, &maybeDir)
                                : resolve(dtemp, CBN, &maybeDir))) {

                    struct metadata dot;

                    if (find(maybeDir, ".", &dot) && dot.type == 'd') {

                        dst_parent = maybeDir;

                        if (strlen(dst_name) == 0)
                            strcpy(dst_name, src_name);

                    } else {

                        dst_parent = CBN;

                    }

                } else {

                    printf("*** Error: invalid destination\n");
                    continue;
                }

            } else {

                unsigned int maybeDir;

                if (resolve(dst, CBN, &maybeDir)) {

                    struct metadata dot;

                    if (find(maybeDir, ".", &dot) && dot.type == 'd') {

                        dst_parent = maybeDir;
                        strcpy(dst_name, src_name);

                    } else {

                        dst_parent = CBN;
                        strcpy(dst_name, dst);

                    }

                } else {

                    dst_parent = CBN;
                    strcpy(dst_name, dst);

                }

            }

            move_entry(src_parent, src_name, dst_parent, dst_name);
        }

        else if (!strcmp(cmd, "prn")) {
            char *f = strtok(NULL, " \n");
            struct metadata m;

            if (find(CBN, f, &m))
                print_file(m.firstblock);
            printf("\n");
        }

        else if (!strcmp(cmd, "pwd")) {
            printf("%s\n", CWD);
        }

        else printf("*** Error: Unknown command\n");
    }

    leavedisk();
}