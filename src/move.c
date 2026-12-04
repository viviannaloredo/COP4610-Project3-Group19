#include "fat32.h"
#include <string.h>

/* Mark the old short entry and its long-name slots as deleted. */
static bool clear_slots(Fat32 *fs, const DirEntry *slots, size_t count) {
    unsigned char marker = 0xE5;
    for (size_t i = 0; i < count; i++) {
        if (!image_write(fs, slots[i].offset, &marker, 1)) {
            return false;
        }
    }
    return true;
}

/* A moved directory's ".." entry must point at its new parent (0 for root). */
static bool update_parent_link(Fat32 *fs, uint32_t dir_cluster, uint32_t parent) {
    DirEntry dotdot;
    uint64_t base;
    if (!cluster_offset(fs, dir_cluster, &base)) {
        return false;
    }
    dotdot.offset = base + DIR_ENTRY_SIZE;
    if (!image_read(fs, dotdot.offset, dotdot.raw, DIR_ENTRY_SIZE)) {
        return false;
    }
    if (memcmp(dotdot.raw, "..         ", 11) != 0) {
        return true;
    }
    dir_set_cluster(&dotdot, parent == fs->bpb.root_cluster ? 0 : parent);
    return image_write(fs, dotdot.offset, dotdot.raw, DIR_ENTRY_SIZE);
}

/* Rename in place: rewrite the 8.3 name and drop any stale long name. */
static void rename_entry(Fat32 *fs, DirEntry *entry, const char *new_name) {
    unsigned char raw_name[11];
    DirEntry slots[21];
    size_t count;
    if (!dir_encode_name(new_name, raw_name)) {
        fprintf(stderr, "Error: invalid name %s\n", new_name);
        return;
    }
    if (!dir_entry_slots(fs, fs->cwd_cluster, entry, slots, &count)) {
        fprintf(stderr, "Error: unable to read current directory\n");
        return;
    }
    memcpy(entry->raw, raw_name, 11);
    if (!dir_is_directory(entry)) {
        entry->raw[11] |= ATTR_ARCHIVE;
    }
    if (!image_write(fs, entry->offset, entry->raw, DIR_ENTRY_SIZE) ||
        !clear_slots(fs, slots, count - 1)) {
        fprintf(stderr, "Error: unable to rename entry\n");
    }
}

/* Copy the entry into TARGET, then remove it from the current directory. */
static void move_entry(Fat32 *fs, DirEntry *entry, const char *source,
                       const char *destination, uint32_t target) {
    DirEntry existing, copy, slots[21];
    size_t count;
    char name[13];
    dir_name(entry, name);
    int found = dir_find(fs, target, name, &existing);
    if (found > 0) {
        fprintf(stderr, "Error: %s already exists in %s\n", name, destination);
        return;
    }
    if (found < 0) {
        fprintf(stderr, "Error: unable to search %s\n", destination);
        return;
    }
    if (!dir_entry_slots(fs, fs->cwd_cluster, entry, slots, &count)) {
        fprintf(stderr, "Error: unable to read current directory\n");
        return;
    }
    copy = *entry;
    if (!dir_insert(fs, target, &copy)) {
        fprintf(stderr, "Error: unable to add %s to %s\n", source, destination);
        return;
    }
    uint32_t cluster = dir_first_cluster(entry);
    if (dir_is_directory(entry) && !update_parent_link(fs, cluster, target)) {
        clear_slots(fs, &copy, 1);
        fprintf(stderr, "Error: unable to update %s\n", source);
        return;
    }
    if (!clear_slots(fs, slots, count)) {
        fprintf(stderr, "Error: unable to remove old entry for %s\n", source);
    }
}

void cmd_mv(Fat32 *fs, const char *source, const char *destination) {
    DirEntry entry, dest;
    if (strcmp(source, ".") == 0 || strcmp(source, "..") == 0) {
        fprintf(stderr, "Error: cannot move %s\n", source);
        return;
    }
    int found = dir_find(fs, fs->cwd_cluster, source, &entry);
    if (found == 0) {
        fprintf(stderr, "Error: %s does not exist\n", source);
        return;
    }
    if (found < 0) {
        fprintf(stderr, "Error: unable to search directory\n");
        return;
    }
    /* Files must be closed; a directory must not contain an open file. */
    if (find_open_file(fs, entry.offset) >= 0) {
        fprintf(stderr, "Error: %s must be closed before it can be moved\n", source);
        return;
    }
    if (dir_is_directory(&entry)) {
        char path[PATH_CAPACITY + 16];
        char name[13];
        dir_name(&entry, name);
        snprintf(path, sizeof(path), "%s%s/", fs->cwd_path, name);
        if (path_has_open_file(fs, path)) {
            fprintf(stderr, "Error: %s contains an open file\n", source);
            return;
        }
    }
    found = dir_find(fs, fs->cwd_cluster, destination, &dest);
    if (found < 0) {
        fprintf(stderr, "Error: unable to search directory\n");
        return;
    }
    if (found == 0) {
        rename_entry(fs, &entry, destination);
        return;
    }
    if (dest.offset == entry.offset) {
        return;
    }
    if (!dir_is_directory(&dest)) {
        fprintf(stderr, "Error: %s is a file\n", destination);
        return;
    }
    uint32_t target = dir_first_cluster(&dest);
    if (target == 0) {
        target = fs->bpb.root_cluster;
    }
    if (target == fs->cwd_cluster) {
        fprintf(stderr, "Error: %s is already in %s\n", source, destination);
        return;
    }
    move_entry(fs, &entry, source, destination, target);
}
