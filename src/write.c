#include "fat32.h"
#include <string.h>
#include <time.h>

/* Free clusters added by a failed write and end the old chain at OLD_LAST. */
static void undo_growth(Fat32 *fs, uint32_t old_last, uint32_t first_added) {
    uint32_t cluster = first_added;
    for (uint32_t i = 0; cluster != 0 && i < fs->data_clusters; i++) {
        uint32_t next = 0;
        if (!fat_get(fs, cluster, &next)) {
            break;
        }
        fat_set(fs, cluster, 0);
        cluster = next < FAT_EOC ? next : 0;
    }
    if (old_last != 0) {
        fat_set(fs, old_last, FAT_MASK);
    }
}

/* Make sure the chain starting at *FIRST has at least NEEDED clusters.
 * Updates *FIRST when the file had no clusters yet. */
static bool grow_chain(Fat32 *fs, uint32_t *first, uint32_t needed) {
    uint32_t have = 0, last = 0;
    if (*first != 0) {
        uint32_t cluster = *first;
        while (true) {
            uint32_t next;
            if (!valid_cluster(fs, cluster) || !fat_get(fs, cluster, &next) ||
                have >= fs->data_clusters) {
                return false;
            }
            have++;
            last = cluster;
            if (next >= FAT_EOC) {
                break;
            }
            cluster = next;
        }
    }
    uint32_t first_added = 0, tail = last;
    while (have < needed) {
        uint32_t added;
        if (!fat_allocate(fs, &added)) {
            undo_growth(fs, last, first_added);
            return false;
        }
        if (tail != 0 && !fat_set(fs, tail, added)) {
            fat_set(fs, added, 0);
            undo_growth(fs, last, first_added);
            return false;
        }
        if (first_added == 0) {
            first_added = added;
        }
        tail = added;
        have++;
    }
    if (*first == 0) {
        *first = first_added;
    }
    return true;
}

/* Copy LENGTH bytes from DATA into the file starting at byte OFFSET. */
static bool write_file_data(Fat32 *fs, uint32_t first, uint32_t offset,
                            const char *data, uint32_t length) {
    uint32_t cluster, done = 0;
    if (!chain_cluster_at(fs, first, offset / fs->cluster_size, &cluster)) {
        return false;
    }
    uint32_t within = offset % fs->cluster_size;
    while (done < length) {
        uint64_t base;
        uint32_t chunk = fs->cluster_size - within;
        if (chunk > length - done) {
            chunk = length - done;
        }
        if (!cluster_offset(fs, cluster, &base) ||
            !image_write(fs, base + within, data + done, chunk)) {
            return false;
        }
        done += chunk;
        within = 0;
        if (done < length && !chain_cluster_at(fs, cluster, 1, &cluster)) {
            return false;
        }
    }
    return true;
}

/* Set the modified and last-access dates and the archive bit. */
static void touch_entry(DirEntry *entry) {
    time_t now = time(NULL);
    struct tm *date = localtime(&now);
    entry->raw[11] |= ATTR_ARCHIVE;
    if (date && date->tm_year >= 80 && date->tm_year <= 207) {
        uint16_t day = (uint16_t)(((date->tm_year - 80) << 9) |
                       ((date->tm_mon + 1) << 5) | date->tm_mday);
        uint16_t clock = (uint16_t)((date->tm_hour << 11) |
                         (date->tm_min << 5) | (date->tm_sec / 2));
        put_le16(entry->raw + 18, day);
        put_le16(entry->raw + 22, clock);
        put_le16(entry->raw + 24, day);
    }
}

void cmd_write(Fat32 *fs, const char *name, const char *string) {
    DirEntry entry;
    size_t quoted = strlen(string);
    if (quoted < 2 || string[0] != '"' || string[quoted - 1] != '"') {
        fprintf(stderr, "Error: STRING must be enclosed in \"\"\n");
        return;
    }
    int index = lookup_open_file(fs, name, 'w', &entry);
    if (index < 0) {
        return;
    }
    OpenFile *file = &fs->open_files[index];
    const char *data = string + 1;
    uint64_t end = (uint64_t)file->offset + (quoted - 2);
    if (end > UINT32_MAX) {
        fprintf(stderr, "Error: write would exceed the maximum file size\n");
        return;
    }
    uint32_t length = (uint32_t)(quoted - 2);
    if (length == 0) {
        return;
    }
    /* Allocate any extra clusters first, so a full disk leaves the file unchanged. */
    uint32_t first = dir_first_cluster(&entry);
    uint32_t needed = (uint32_t)((end + fs->cluster_size - 1) / fs->cluster_size);
    if (!grow_chain(fs, &first, needed)) {
        fprintf(stderr, "Error: not enough free space to write to %s\n", name);
        return;
    }
    if (!write_file_data(fs, first, file->offset, data, length)) {
        fprintf(stderr, "Error: unable to write to %s\n", name);
        return;
    }
    dir_set_cluster(&entry, first);
    if (end > dir_file_size(&entry)) {
        put_le32(entry.raw + 28, (uint32_t)end);
    }
    touch_entry(&entry);
    if (!image_write(fs, entry.offset, entry.raw, DIR_ENTRY_SIZE)) {
        fprintf(stderr, "Error: unable to update directory entry for %s\n", name);
        return;
    }
    file->offset = (uint32_t)end;
}
