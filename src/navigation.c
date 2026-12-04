#include "fat32.h"
#include <string.h>

void cmd_ls(Fat32 *fs) {
    DirIterator iter;
    DirEntry entry;
    dir_iter_init(&iter, fs->cwd_cluster);
    int status;
    while ((status = dir_iter_next(fs, &iter, &entry)) == 1) {
        char name[13];
        dir_name(&entry, name);
        puts(name);
    }
    if (status < 0) {
        fprintf(stderr, "Error: unable to read current directory\n");
    }
}

void cmd_cd(Fat32 *fs, const char *name) {
    if (strcmp(name, ".") == 0 ||
        (strcmp(name, "..") == 0 && fs->cwd_cluster == fs->bpb.root_cluster)) {
        return;
    }
    DirEntry entry;
    int status = dir_find(fs, fs->cwd_cluster, name, &entry);
    if (status < 0) {
        fprintf(stderr, "Error: unable to read current directory\n");
        return;
    }
    if (status == 0) {
        fprintf(stderr, "Error: directory %s does not exist\n", name);
        return;
    }
    if (!dir_is_directory(&entry)) {
        fprintf(stderr, "Error: %s is not a directory\n", name);
        return;
    }
    uint32_t cluster = dir_first_cluster(&entry);
    bool parent = strcmp(name, "..") == 0;
    if (parent && cluster == 0) {
        cluster = fs->bpb.root_cluster;
    }
    if (!valid_cluster(fs, cluster)) {
        fprintf(stderr, "Error: invalid directory cluster\n");
        return;
    }
    /* Do not change the working directory until all checks have succeeded. */
    if (parent) {
        if (cluster == fs->bpb.root_cluster) {
            strcpy(fs->cwd_path, "/");
        } else {
            size_t end = strlen(fs->cwd_path);
            if (end > 1) {
                end--;
                while (end > 0 && fs->cwd_path[end - 1] != '/') {
                    end--;
                }
            }
            fs->cwd_path[end] = '\0';
        }
    } else {
        char canonical[13];
        dir_name(&entry, canonical);
        size_t end = strlen(fs->cwd_path);
        size_t length = strlen(canonical);
        if (end + length + 2 > sizeof(fs->cwd_path)) {
            fprintf(stderr, "Error: directory path is too long\n");
            return;
        }
        memcpy(fs->cwd_path + end, canonical, length);
        fs->cwd_path[end + length] = '/';
        fs->cwd_path[end + length + 1] = '\0';
    }
    fs->cwd_cluster = cluster;
}
