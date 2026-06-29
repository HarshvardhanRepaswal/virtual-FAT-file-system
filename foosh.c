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

            if (src[0] == '`') {
                unsigned int dest_block;
                char *name = strrchr(src, '/');
                name = (name) ? name + 1 : src + 1;

                if (!resolve(dst, CBN, &dest_block))
                    dest_block = CBN;

                copy_hd_to_vd(src + 1, dest_block, name);
            }

            else if (dst[0] == '`') {
                struct metadata m;
                if (!find(CBN, src, &m)) {
                    printf("*** Error: file not found\n");
                    continue;
                }
                copy_vd_to_hd(&m, dst + 1);
            }

            else {
                struct metadata m;
                if (!find(CBN, src, &m)) {
                    printf("*** Error: file not found\n");
                    continue;
                }

                unsigned int dest_block;

                if (resolve(dst, CBN, &dest_block)) {
                    struct metadata temp;
                    if (find(dest_block, ".", &temp) && temp.type == 'd') {
                        copy_vd_to_vd(&m, dest_block, src);
                    } else {
                        copy_vd_to_vd(&m, CBN, dst);
                    }
                } else {
                    copy_vd_to_vd(&m, CBN, dst);
                }
            }
        }

        else if (!strcmp(cmd, "prn")) {
            char *f = strtok(NULL, " \n");
            struct metadata m;

            if (find(CBN, f, &m))
                print_file(m.firstblock);
            printf("\n");
        }

        else printf("*** Error: Unknown command\n");
    }

    leavedisk();
}