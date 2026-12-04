#include "fat32.h"
#include "lexer.h"
#include <string.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s FAT32_IMAGE\n", argv[0]);
        return 1;
    }
    Fat32 fs;
    if (!mount_image(&fs, argv[1])) {
        return 1;
    }
    bool running = true;
    while (running) {
        printf("%s%s>", fs.image_name, fs.cwd_path);
        fflush(stdout);
        char *input = get_input();
        if (!input) {
            if (!feof(stdin)) {
                fprintf(stderr, "Error: unable to read input\n");
            }
            break;
        }
        tokenlist *tokens = get_tokens(input);
        free(input);
        if (!tokens) {
            fprintf(stderr, "Error: invalid input (check that STRING has both quotation marks)\n");
            continue;
        }
        if (tokens->size > 0) {
            const char *command = tokens->items[0];
            if (strcmp(command, "info") == 0 || strcmp(command, "exit") == 0) {
                if (tokens->size != 1) {
                    fprintf(stderr, "Error: %s takes no arguments\n", command);
                } else if (strcmp(command, "info") == 0) {
                    cmd_info(&fs);
                } else {
                    running = false;
                }
            } else if (strcmp(command, "ls") == 0) {
                if (tokens->size != 1) {
                    fprintf(stderr, "Error: ls takes no arguments\n");
                } else {
                    cmd_ls(&fs);
                }
            } else if (strcmp(command, "cd") == 0) {
                if (tokens->size != 2) {
                    fprintf(stderr, "Error: usage: cd DIRNAME\n");
                } else {
                    cmd_cd(&fs, tokens->items[1]);
                }
            } else if (strcmp(command, "mkdir") == 0 || strcmp(command, "creat") == 0) {
                if (tokens->size != 2) {
                    fprintf(stderr, "Error: usage: %s NAME\n", command);
                } else if (strcmp(command, "mkdir") == 0) {
                    cmd_mkdir(&fs, tokens->items[1]);
                } else {
                    cmd_creat(&fs, tokens->items[1]);
                }
            } else if (strcmp(command, "rm") == 0 || strcmp(command, "rmdir") == 0) {
                if (tokens->size != 2) {
                    fprintf(stderr, "Error: usage: %s NAME\n", command);
                } else if (strcmp(command, "rm") == 0) {
                    cmd_rm(&fs, tokens->items[1]);
                } else {
                    cmd_rmdir(&fs, tokens->items[1]);
                }
            } else if (strcmp(command, "open") == 0) {
                if (tokens->size != 3) {
                    fprintf(stderr, "Error: usage: open FILENAME FLAGS\n");
                } else {
                    cmd_open(&fs, tokens->items[1], tokens->items[2]);
                }
            } else if (strcmp(command, "close") == 0) {
                if (tokens->size != 2) {
                    fprintf(stderr, "Error: usage: close FILENAME\n");
                } else {
                    cmd_close(&fs, tokens->items[1]);
                }
            } else if (strcmp(command, "lsof") == 0) {
                if (tokens->size != 1) {
                    fprintf(stderr, "Error: lsof takes no arguments\n");
                } else {
                    cmd_lsof(&fs);
                }
            } else if (strcmp(command, "lseek") == 0) {
                if (tokens->size != 3) {
                    fprintf(stderr, "Error: usage: lseek FILENAME OFFSET\n");
                } else {
                    cmd_lseek(&fs, tokens->items[1], tokens->items[2]);
                }
            } else if (strcmp(command, "read") == 0) {
                if (tokens->size != 3) {
                    fprintf(stderr, "Error: usage: read FILENAME SIZE\n");
                } else {
                    cmd_read(&fs, tokens->items[1], tokens->items[2]);
                }
            } else if (strcmp(command, "write") == 0) {
                if (tokens->size != 3) {
                    fprintf(stderr, "Error: usage: write FILENAME \"STRING\"\n");
                } else {
                    cmd_write(&fs, tokens->items[1], tokens->items[2]);
                }
            } else if (strcmp(command, "mv") == 0) {
                if (tokens->size != 3) {
                    fprintf(stderr, "Error: usage: mv SOURCE DESTINATION\n");
                } else {
                    cmd_mv(&fs, tokens->items[1], tokens->items[2]);
                }
            } else {
                fprintf(stderr, "Error: unknown command %s\n", command);
            }
        }
        free_tokens(tokens);
    }
    if (!unmount_image(&fs)) {
        fprintf(stderr, "Error: failed to close image\n");
        return 1;
    }
    return 0;
}
