#include "fat32.h"

void dir_iter_init(DirIterator *iter, uint32_t cluster) {
    *iter = (DirIterator){cluster, 0, 1, false};
}

/* Walk every cluster in the directory, skipping unused and long-name slots. */
int dir_iter_next(Fat32 *fs, DirIterator *iter, DirEntry *entry) {
    while (!iter->done) {
        if (iter->position >= fs->cluster_size) {
            uint32_t next;
            if (!fat_get(fs, iter->cluster, &next)) {
                return -1;
            }
            if (next >= FAT_EOC) {
                iter->done = true;
                return 0;
            }
            if (!valid_cluster(fs, next) || iter->visited >= fs->data_clusters) {
                return -1;
            }
            iter->cluster = next;
            iter->position = 0;
            iter->visited++;
        }
        uint64_t base;
        if (!cluster_offset(fs, iter->cluster, &base)) {
            return -1;
        }
        entry->offset = base + iter->position;
        iter->position += DIR_ENTRY_SIZE;
        if (!image_read(fs, entry->offset, entry->raw, DIR_ENTRY_SIZE)) {
            return -1;
        }
        unsigned char first = entry->raw[0];
        unsigned char attr = entry->raw[11];
        if (first == 0) {
            iter->done = true;
            return 0;
        }
        if (first == 0xE5 || attr == ATTR_LONG_NAME || (attr & ATTR_VOLUME_ID)) {
            continue;
        }
        return 1;
    }
    return 0;
}

/* Convert the space-padded 8.3 name into a normal C string. */
void dir_name(const DirEntry *entry, char name[13]) {
    size_t length = 8;
    while (length > 0 && entry->raw[length - 1] == ' ') {
        length--;
    }
    for (size_t i = 0; i < length; i++) {
        name[i] = (char)entry->raw[i];
    }
    if (length && entry->raw[0] == 0x05) {
        name[0] = (char)0xE5;
    }
    size_t ext = 3;
    while (ext > 0 && entry->raw[8 + ext - 1] == ' ') {
        ext--;
    }
    if (ext > 0) {
        name[length++] = '.';
        for (size_t i = 0; i < ext; i++) {
            name[length++] = (char)entry->raw[8 + i];
        }
    }
    name[length] = '\0';
}

uint32_t dir_first_cluster(const DirEntry *entry) {
    return (((uint32_t)read_le16(entry->raw + 20) << 16) |
            read_le16(entry->raw + 26)) & FAT_MASK;
}

uint32_t dir_file_size(const DirEntry *entry) {
    return read_le32(entry->raw + 28);
}

bool dir_is_directory(const DirEntry *entry) {
    return (entry->raw[11] & ATTR_DIRECTORY) != 0;
}

static unsigned char upper_ascii(unsigned char c) {
    return c >= 'a' && c <= 'z' ? (unsigned char)(c - 'a' + 'A') : c;
}

static bool names_equal(const char *a, const char *b) {
    while (*a && *b) {
        if (upper_ascii((unsigned char)*a++) != upper_ascii((unsigned char)*b++)) {
            return false;
        }
    }
    return *a == *b;
}

int dir_find(Fat32 *fs, uint32_t cluster, const char *name, DirEntry *entry) {
    DirIterator iter;
    dir_iter_init(&iter, cluster);
    int status;
    while ((status = dir_iter_next(fs, &iter, entry)) == 1) {
        char current[13];
        dir_name(entry, current);
        if (names_equal(current, name)) {
            return 1;
        }
    }
    return status;
}

/* Insert into a deleted/end slot, or extend a full directory's cluster chain. */
bool dir_insert(Fat32 *fs, uint32_t cluster, DirEntry *entry) {
    for (uint32_t visited = 0; visited < fs->data_clusters; visited++) {
        uint64_t base;
        uint32_t next;
        if (!cluster_offset(fs, cluster, &base) || !fat_get(fs, cluster, &next)) {
            return false;
        }
        for (uint32_t pos = 0; pos < fs->cluster_size; pos += DIR_ENTRY_SIZE) {
            unsigned char first;
            uint64_t offset = base + pos;
            if (!image_read(fs, offset, &first, 1)) {
                return false;
            }
            if (first != 0 && first != 0xE5) {
                continue;
            }
            /* Preserve an end marker if another physical slot follows it. */
            if (first == 0) {
                unsigned char zero = 0;
                uint64_t following = offset + DIR_ENTRY_SIZE;
                bool exists = pos + DIR_ENTRY_SIZE < fs->cluster_size;
                if (!exists && next < FAT_EOC) {
                    if (!cluster_offset(fs, next, &following)) {
                        return false;
                    }
                    exists = true;
                }
                if (exists && !image_write(fs, following, &zero, 1)) {
                    return false;
                }
            }
            entry->offset = offset;
            return image_write(fs, offset, entry->raw, DIR_ENTRY_SIZE);
        }
        if (next >= FAT_EOC) {
            uint32_t added;
            uint64_t offset;
            if (!fat_allocate(fs, &added)) {
                return false;
            }
            if (!cluster_offset(fs, added, &offset) ||
                !image_write(fs, offset, entry->raw, DIR_ENTRY_SIZE) ||
                !fat_set(fs, cluster, added)) {
                fat_set(fs, added, 0);
                return false;
            }
            entry->offset = offset;
            return true;
        }
        if (!valid_cluster(fs, next)) {
            return false;
        }
        cluster = next;
    }
    return false;
}
