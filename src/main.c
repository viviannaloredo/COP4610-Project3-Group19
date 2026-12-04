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
            fprintf(stderr, "Error: invalid command or insufficient memory\n");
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
