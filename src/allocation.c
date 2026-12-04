#include "fat32.h"
#include <stdlib.h>

/* FSInfo is a cache: update valid counts and the allocation hint. */
static bool update_fsinfo(Fat32 *fs, uint32_t cluster, bool allocated) {
    uint32_t sector = fs->bpb.fsinfo_sector;
    if (sector == 0 || sector >= fs->bpb.reserved_sectors) {
        return true;
    }
    uint64_t offset = (uint64_t)sector * fs->bpb.bytes_per_sector;
    unsigned char raw[512];
    if (!image_read(fs, offset, raw, sizeof(raw))) {
        return false;
    }
    if (read_le32(raw) != 0x41615252u || read_le32(raw + 484) != 0x61417272u ||
        read_le32(raw + 508) != 0xAA550000u) {
        return true;
    }
    uint32_t count = read_le32(raw + 488);
    if (count <= fs->data_clusters) {
        if (allocated && count > 0) {
            count--;
        } else if (!allocated && count < fs->data_clusters) {
            count++;
        } else {
            count = UINT32_MAX;
        }
    } else {
        count = UINT32_MAX;
    }
    put_le32(raw + 488, count);
    uint32_t hint = allocated ? cluster + 1 : cluster;
    put_le32(raw + 492, valid_cluster(fs, hint) ? hint : 2);
    return image_write(fs, offset + 488, raw + 488, 8);
}

static uint64_t fat_position(Fat32 *fs, unsigned int copy, uint32_t cluster) {
    uint64_t sector = fs->bpb.reserved_sectors +
                      (uint64_t)copy * fs->bpb.sectors_per_fat;
    return sector * fs->bpb.bytes_per_sector + (uint64_t)cluster * 4;
}

/* Preserve the high four bits and update all mirrored copies. */
bool fat_set(Fat32 *fs, uint32_t cluster, uint32_t value) {
    if (!valid_cluster(fs, cluster) || (value != 0 && value < FAT_EOC &&
        !valid_cluster(fs, value)) || value > FAT_MASK) {
        return false;
    }
    unsigned int first = 0, end = fs->bpb.num_fats;
    if (fs->bpb.ext_flags & 0x80) {
        first = fs->bpb.ext_flags & 0x0F;
        end = first + 1;
    }
    unsigned char old[256][4], raw[4];
    for (unsigned int i = first; i < end; i++) {
        if (!image_read(fs, fat_position(fs, i, cluster), old[i], 4)) {
            return false;
        }
    }
    uint32_t previous = read_le32(old[first]) & FAT_MASK;
    unsigned int i;
    for (i = first; i < end; i++) {
        put_le32(raw, (read_le32(old[i]) & ~FAT_MASK) | value);
        if (!image_write(fs, fat_position(fs, i, cluster), raw, 4)) {
            break;
        }
    }
    if (i == end && ((previous == 0) == (value == 0) ||
        update_fsinfo(fs, cluster, value != 0))) {
        return true;
    }
    /* Best effort rollback if a write fails. */
    for (unsigned int j = first; j < end && j <= i; j++) {
        image_write(fs, fat_position(fs, j, cluster), old[j], 4);
    }
    return false;
}

/* Allocate a zero-filled cluster and mark it as the end of a chain. */
bool fat_allocate(Fat32 *fs, uint32_t *cluster) {
    for (uint32_t n = 2; valid_cluster(fs, n); n++) {
        uint32_t value;
        if (!fat_get(fs, n, &value)) {
            return false;
        }
        if (value != 0) {
            continue;
        }
        unsigned char *zero = calloc(1, fs->cluster_size);
        uint64_t offset;
        if (!zero) {
            return false;
        }
        bool ok = cluster_offset(fs, n, &offset) &&
                  image_write(fs, offset, zero, fs->cluster_size);
        free(zero);
        if (!ok || !fat_set(fs, n, FAT_MASK)) {
            return false;
        }
        *cluster = n;
        return true;
    }
    return false;
}
