#include "fat32.h"
#include <inttypes.h>
#include <string.h>

/* Accept only plain decimal digits that fit in 32 bits. */
bool parse_uint32(const char *text, uint32_t *value) {
    uint64_t result = 0;
    if (!*text) {
        return false;
    }
    for (const char *p = text; *p; p++) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        result = result * 10 + (uint64_t)(*p - '0');
        if (result > UINT32_MAX) {
            return false;
        }
    }
    *value = (uint32_t)result;
    return true;
}

static bool valid_mode(const char *flags) {
    return strcmp(flags, "-r") == 0 || strcmp(flags, "-w") == 0 ||
           strcmp(flags, "-rw") == 0 || strcmp(flags, "-wr") == 0;
}

/* Find NAME in the current directory as a regular file. Prints its own errors. */
static int find_regular_file(Fat32 *fs, const char *name, DirEntry *entry) {
    int found = dir_find(fs, fs->cwd_cluster, name, entry);
    if (found < 0) {
        fprintf(stderr, "Error: unable to search directory\n");
        return -1;
    }
    if (found == 0) {
        fprintf(stderr, "Error: %s does not exist\n", name);
        return -1;
    }
    if (dir_is_directory(entry)) {
        fprintf(stderr, "Error: %s is a directory\n", name);
        return -1;
    }
    return 0;
}

/* Shared by lseek, read and write: returns the open-table index or -1.
 * needed_mode is 'r', 'w', or 0 when any mode is fine. */
int lookup_open_file(Fat32 *fs, const char *name, char needed_mode, DirEntry *entry) {
    if (find_regular_file(fs, name, entry) < 0) {
        return -1;
    }
    int index = find_open_file(fs, entry->offset);
    if (index < 0) {
        fprintf(stderr, "Error: %s is not open\n", name);
        return -1;
    }
    if (needed_mode && !strchr(fs->open_files[index].mode, needed_mode)) {
        fprintf(stderr, "Error: %s is not open for %s\n", name,
                needed_mode == 'r' ? "reading" : "writing");
        return -1;
    }
    return index;
}

/* True if any open file lives in DIR_PATH or below it. */
bool path_has_open_file(const Fat32 *fs, const char *dir_path) {
    size_t length = strlen(dir_path);
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (fs->open_files[i].used &&
            strncmp(fs->open_files[i].path, dir_path, length) == 0) {
            return true;
        }
    }
    return false;
}

void cmd_open(Fat32 *fs, const char *name, const char *flags) {
    DirEntry entry;
    if (!valid_mode(flags)) {
        fprintf(stderr, "Error: invalid mode %s (use -r, -w, -rw or -wr)\n", flags);
        return;
    }
    if (find_regular_file(fs, name, &entry) < 0) {
        return;
    }
    if (find_open_file(fs, entry.offset) >= 0) {
        fprintf(stderr, "Error: %s is already open\n", name);
        return;
    }
    int slot = -1;
    for (int i = 0; i < MAX_OPEN_FILES && slot < 0; i++) {
        if (!fs->open_files[i].used) {
            slot = i;
        }
    }
    if (slot < 0) {
        fprintf(stderr, "Error: too many open files (max %d)\n", MAX_OPEN_FILES);
        return;
    }
    OpenFile *file = &fs->open_files[slot];
    memset(file, 0, sizeof(*file));
    file->used = true;
    dir_name(&entry, file->name);
    strcpy(file->mode, flags + 1);
    file->offset = 0;
    file->parent_cluster = fs->cwd_cluster;
    file->entry_offset = entry.offset;
    strcpy(file->path, fs->cwd_path);
}

void cmd_close(Fat32 *fs, const char *name) {
    DirEntry entry;
    int index = lookup_open_file(fs, name, 0, &entry);
    if (index >= 0) {
        memset(&fs->open_files[index], 0, sizeof(fs->open_files[index]));
    }
}

void cmd_lsof(const Fat32 *fs) {
    bool any = false;
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        const OpenFile *file = &fs->open_files[i];
        if (!file->used) {
            continue;
        }
        if (!any) {
            printf("%-6s %-12s %-5s %-10s %s\n", "INDEX", "NAME", "MODE", "OFFSET", "PATH");
            any = true;
        }
        printf("%-6d %-12s %-5s %-10" PRIu32 " %s%s\n", i, file->name, file->mode,
               file->offset, file->path, file->name);
    }
    if (!any) {
        printf("No files are currently open.\n");
    }
}

void cmd_lseek(Fat32 *fs, const char *name, const char *offset) {
    DirEntry entry;
    uint32_t value;
    if (!parse_uint32(offset, &value)) {
        fprintf(stderr, "Error: invalid offset %s\n", offset);
        return;
    }
    int index = lookup_open_file(fs, name, 0, &entry);
    if (index < 0) {
        return;
    }
    if (value > dir_file_size(&entry)) {
        fprintf(stderr, "Error: offset %" PRIu32 " is larger than the size of %s (%"
                PRIu32 " bytes)\n", value, name, dir_file_size(&entry));
        return;
    }
    fs->open_files[index].offset = value;
}
