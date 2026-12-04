#include "fat32.h"
#include <string.h>
#include <time.h>

/* The assignment requires short names without extensions or spaces. */
bool dir_encode_name(const char *name, unsigned char raw[11]) {
    size_t length = strlen(name);
    if (length == 0 || length > 8) {
        return false;
    }
    memset(raw, ' ', 11);
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c <= 32 || c >= 127 || strchr("\"*+,./:;<=>?[\\]|", c)) {
            return false;
        }
        raw[i] = c >= 'a' && c <= 'z' ? (unsigned char)(c - 'a' + 'A') : c;
    }
    return true;
}

void dir_set_cluster(DirEntry *entry, uint32_t cluster) {
    put_le16(entry->raw + 20, (uint16_t)(cluster >> 16));
    put_le16(entry->raw + 26, (uint16_t)cluster);
}

static void init_entry(DirEntry *entry, const unsigned char name[11],
                       unsigned char attr, uint32_t cluster) {
    memset(entry, 0, sizeof(*entry));
    memcpy(entry->raw, name, 11);
    entry->raw[11] = attr;
    dir_set_cluster(entry, cluster);
    /* Use a valid FAT date when the system clock is available. */
    time_t now = time(NULL);
    struct tm *date = localtime(&now);
    if (date && date->tm_year >= 80 && date->tm_year <= 207) {
        uint16_t day = (uint16_t)(((date->tm_year - 80) << 9) |
                       ((date->tm_mon + 1) << 5) | date->tm_mday);
        uint16_t clock = (uint16_t)((date->tm_hour << 11) |
                         (date->tm_min << 5) | (date->tm_sec / 2));
        put_le16(entry->raw + 14, clock);
        put_le16(entry->raw + 16, day);
        put_le16(entry->raw + 18, day);
        put_le16(entry->raw + 22, clock);
        put_le16(entry->raw + 24, day);
    }
}

/* Initialize the two special entries; root is represented by cluster zero. */
static bool init_directory(Fat32 *fs, uint32_t cluster) {
    DirEntry dot, parent;
    uint64_t offset;
    uint32_t parent_cluster = fs->cwd_cluster == fs->bpb.root_cluster ?
                              0 : fs->cwd_cluster;
    init_entry(&dot, (const unsigned char *)".          ", ATTR_DIRECTORY, cluster);
    init_entry(&parent, (const unsigned char *)"..         ", ATTR_DIRECTORY,
               parent_cluster);
    return cluster_offset(fs, cluster, &offset) &&
           image_write(fs, offset, dot.raw, DIR_ENTRY_SIZE) &&
           image_write(fs, offset + DIR_ENTRY_SIZE, parent.raw, DIR_ENTRY_SIZE);
}

static void create_entry(Fat32 *fs, const char *name, bool directory) {
    unsigned char raw_name[11];
    DirEntry entry;
    if (!dir_encode_name(name, raw_name)) {
        fprintf(stderr, "Error: invalid short name %s\n", name);
        return;
    }
    int found = dir_find(fs, fs->cwd_cluster, name, &entry);
    if (found != 0) {
        if (found > 0) {
            fprintf(stderr, "Error: %s already exists\n", name);
        } else {
            fprintf(stderr, "Error: unable to search directory\n");
        }
        return;
    }
    uint32_t cluster = 0;
    if (directory && !fat_allocate(fs, &cluster)) {
        fprintf(stderr, "Error: unable to allocate directory cluster\n");
        return;
    }
    init_entry(&entry, raw_name, directory ? ATTR_DIRECTORY : ATTR_ARCHIVE, cluster);
    if ((directory && !init_directory(fs, cluster)) ||
        !dir_insert(fs, fs->cwd_cluster, &entry)) {
        if (cluster != 0) {
            fat_set(fs, cluster, 0);
        }
        fprintf(stderr, "Error: unable to create %s\n", name);
    }
}

void cmd_mkdir(Fat32 *fs, const char *name) {
    create_entry(fs, name, true);
}

void cmd_creat(Fat32 *fs, const char *name) {
    create_entry(fs, name, false);
}
