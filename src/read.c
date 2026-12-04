#include "fat32.h"
#include <stdlib.h>

/* Follow a cluster chain INDEX links from FIRST. Fails on a broken chain. */
bool chain_cluster_at(Fat32 *fs, uint32_t first, uint32_t index, uint32_t *cluster) {
    uint32_t current = first;
    for (uint32_t i = 0; i < index; i++) {
        uint32_t next;
        if (!fat_get(fs, current, &next) || next >= FAT_EOC || !valid_cluster(fs, next)) {
            return false;
        }
        current = next;
    }
    if (!valid_cluster(fs, current)) {
        return false;
    }
    *cluster = current;
    return true;
}

/* Copy LENGTH bytes starting at byte OFFSET of a file into BUF. */
static bool read_file_data(Fat32 *fs, uint32_t first, uint32_t offset,
                           unsigned char *buf, uint32_t length) {
    uint32_t done = 0;
    uint32_t cluster;
    if (length == 0) {
        return true;
    }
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
            !image_read(fs, base + within, buf + done, chunk)) {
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

void cmd_read(Fat32 *fs, const char *name, const char *size) {
    DirEntry entry;
    uint32_t requested;
    if (!parse_uint32(size, &requested)) {
        fprintf(stderr, "Error: invalid size %s\n", size);
        return;
    }
    int index = lookup_open_file(fs, name, 'r', &entry);
    if (index < 0) {
        return;
    }
    OpenFile *file = &fs->open_files[index];
    uint32_t file_size = dir_file_size(&entry);
    uint32_t offset = file->offset > file_size ? file_size : file->offset;
    /* Stop at the end of the file if SIZE would go past it. */
    uint32_t length = file_size - offset;
    if (requested < length) {
        length = requested;
    }
    unsigned char *buf = malloc(length ? length : 1);
    if (!buf) {
        fprintf(stderr, "Error: out of memory\n");
        return;
    }
    if (!read_file_data(fs, dir_first_cluster(&entry), offset, buf, length)) {
        fprintf(stderr, "Error: unable to read %s\n", name);
        free(buf);
        return;
    }
    fwrite(buf, 1, length, stdout);
    printf("\n");
    free(buf);
    file->offset = offset + length;
}
