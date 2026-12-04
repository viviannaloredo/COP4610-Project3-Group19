#include "fat32.h"
#include <stdlib.h>
#include <string.h>

/* Validate and save the full chain before changing any allocation entries. */
typedef struct {
    uint32_t cluster;
    uint32_t next;
} ChainLink;

static bool collect_chain(Fat32 *fs, uint32_t start, ChainLink **links,
                          size_t *count) {
    *links = NULL;
    *count = 0;
    if (start == 0) {
        return true;
    }
    unsigned char *seen = calloc((size_t)fs->data_clusters + 2, 1);
    if (!seen) {
        return false;
    }
    size_t capacity = 0;
    uint32_t cluster = start;
    bool ok = false;
    while (valid_cluster(fs, cluster) && !seen[cluster] &&
           cluster != fs->bpb.root_cluster && cluster != fs->cwd_cluster) {
        uint32_t next;
        if (!fat_get(fs, cluster, &next)) {
            break;
        }
        if (*count == capacity) {
            size_t new_capacity = capacity ? capacity * 2 : 16;
            if (new_capacity > fs->data_clusters) {
                new_capacity = fs->data_clusters;
            }
            ChainLink *grown = realloc(*links, new_capacity * sizeof(**links));
            if (!grown) {
                break;
            }
            *links = grown;
            capacity = new_capacity;
        }
        seen[cluster] = 1;
        (*links)[(*count)++] = (ChainLink){cluster, next};
        if (next >= FAT_EOC) {
            ok = true;
            break;
        }
        cluster = next;
    }
    free(seen);
    if (!ok) {
        free(*links);
        *links = NULL;
        *count = 0;
    }
    return ok;
}

/* Long-name records precede the short entry and share its checksum. */
static unsigned char name_checksum(const unsigned char *name) {
    unsigned char sum = 0;
    for (int i = 0; i < 11; i++) {
        sum = (unsigned char)(((sum & 1u) << 7) + (sum >> 1) + name[i]);
    }
    return sum;
}

/* Scan physical slots, including long-name entries across cluster boundaries. */
bool dir_entry_slots(Fat32 *fs, uint32_t dir_cluster, const DirEntry *target,
                     DirEntry slots[21], size_t *count) {
    uint32_t cluster = dir_cluster;
    size_t pending = 0;
    for (uint32_t visited = 0; visited < fs->data_clusters; visited++) {
        uint64_t base;
        if (!cluster_offset(fs, cluster, &base)) {
            return false;
        }
        for (uint32_t pos = 0; pos < fs->cluster_size; pos += DIR_ENTRY_SIZE) {
            DirEntry entry;
            entry.offset = base + pos;
            if (!image_read(fs, entry.offset, entry.raw, DIR_ENTRY_SIZE) ||
                entry.raw[0] == 0) {
                return false;
            }
            if (entry.offset == target->offset) {
                unsigned char sum = name_checksum(target->raw);
                bool match = pending > 0;
                for (size_t i = 0; i < pending; i++) {
                    unsigned char ordinal = (unsigned char)(pending - i);
                    if (i == 0) {
                        ordinal |= 0x40;
                    }
                    if (slots[i].raw[0] != ordinal || slots[i].raw[13] != sum) {
                        match = false;
                    }
                }
                if (!match) {
                    pending = 0;
                }
                slots[pending] = entry;
                *count = pending + 1;
                return true;
            }
            if (entry.raw[0] != 0xE5 && entry.raw[11] == ATTR_LONG_NAME) {
                if (entry.raw[0] & 0x40) {
                    pending = 0;
                }
                if (pending < 20) {
                    slots[pending++] = entry;
                } else {
                    pending = 0;
                }
            } else {
                pending = 0;
            }
        }
        uint32_t next;
        if (!fat_get(fs, cluster, &next) || !valid_cluster(fs, next)) {
            return false;
        }
        cluster = next;
    }
    return false;
}

/* Return 1 for empty, 0 for nonempty, and -1 for an unreadable directory. */
static int directory_empty(Fat32 *fs, uint32_t cluster) {
    DirIterator iter;
    DirEntry entry;
    dir_iter_init(&iter, cluster);
    int result;
    while ((result = dir_iter_next(fs, &iter, &entry)) == 1) {
        char name[13];
        dir_name(&entry, name);
        if (!dir_is_directory(&entry) ||
            (strcmp(name, ".") != 0 && strcmp(name, "..") != 0)) {
            return 0;
        }
    }
    return result < 0 ? -1 : 1;
}

/* Mark the entries deleted and release the chain; restore on ordinary I/O error. */
static bool remove_entry(Fat32 *fs, const DirEntry *entry) {
    ChainLink *links;
    size_t count, slot_count;
    DirEntry slots[21];
    if (!dir_entry_slots(fs, fs->cwd_cluster, entry, slots, &slot_count) ||
        !collect_chain(fs, dir_first_cluster(entry), &links, &count)) {
        return false;
    }
    unsigned char marker = 0xE5;
    size_t marked = 0, remaining = count;
    for (; marked < slot_count; marked++) {
        if (!image_write(fs, slots[marked].offset, &marker, 1)) {
            goto rollback;
        }
    }
    /* Save links first and free from the end of the chain toward its head. */
    while (remaining > 0) {
        ChainLink link = links[remaining - 1];
        if (!fat_set(fs, link.cluster, 0)) {
            goto rollback;
        }
        remaining--;
    }
    free(links);
    return true;

rollback:
    for (size_t i = remaining; i < count; i++) {
        fat_set(fs, links[i].cluster, links[i].next);
    }
    for (size_t i = 0; i < slot_count && i <= marked; i++) {
        image_write(fs, slots[i].offset, slots[i].raw, 1);
    }
    free(links);
    return false;
}

static void delete_entry(Fat32 *fs, const char *name, bool directory) {
    DirEntry entry;
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        fprintf(stderr, "Error: cannot remove %s\n", name);
        return;
    }
    int found = dir_find(fs, fs->cwd_cluster, name, &entry);
    if (found <= 0) {
        if (found == 0) {
            fprintf(stderr, "Error: %s does not exist\n", name);
        } else {
            fprintf(stderr, "Error: unable to search directory\n");
        }
        return;
    }
    if (dir_is_directory(&entry) != directory) {
        fprintf(stderr, "Error: %s is %s directory\n", name, directory ? "not a" : "a");
        return;
    }
    uint32_t cluster = dir_first_cluster(&entry);
    if (find_open_file(fs, entry.offset) >= 0 ||
        (directory && directory_has_open_file(fs, cluster))) {
        fprintf(stderr, "Error: %s is open or contains an open file\n", name);
        return;
    }
    if (directory) {
        if (!valid_cluster(fs, cluster) || cluster == fs->bpb.root_cluster ||
            cluster == fs->cwd_cluster) {
            fprintf(stderr, "Error: invalid directory cluster\n");
            return;
        }
        int empty = directory_empty(fs, cluster);
        if (empty != 1) {
            fprintf(stderr, "Error: %s\n", empty == 0 ? "directory is not empty" :
                    "unable to read directory");
            return;
        }
    } else if (cluster == 0 && dir_file_size(&entry) != 0) {
        fprintf(stderr, "Error: invalid file cluster\n");
        return;
    }
    if (!remove_entry(fs, &entry)) {
        fprintf(stderr, "Error: unable to remove %s\n", name);
    }
}

void cmd_rm(Fat32 *fs, const char *name) {
    delete_entry(fs, name, false);
}

void cmd_rmdir(Fat32 *fs, const char *name) {
    delete_entry(fs, name, true);
}
