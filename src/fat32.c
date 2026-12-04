#include "fat32.h"
#include <limits.h>

uint16_t read_le16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

uint32_t read_le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void put_le16(unsigned char *p, uint16_t value) {
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

void put_le32(unsigned char *p, uint32_t value) {
    for (unsigned int i = 0; i < 4; i++) {
        p[i] = (unsigned char)(value >> (8 * i));
    }
}

/* Each operation uses an absolute offset, so no caller relies on ftell. */
static bool seek_image(Fat32 *fs, uint64_t offset, size_t size) {
    if (offset > fs->image_size || size > fs->image_size - offset ||
        offset > LONG_MAX) {
        return false;
    }
    return fseek(fs->image, (long)offset, SEEK_SET) == 0;
}

bool image_read(Fat32 *fs, uint64_t offset, void *buf, size_t size) {
    return seek_image(fs, offset, size) && fread(buf, 1, size, fs->image) == size;
}

bool image_write(Fat32 *fs, uint64_t offset, const void *buf, size_t size) {
    return seek_image(fs, offset, size) && fwrite(buf, 1, size, fs->image) == size &&
           fflush(fs->image) == 0;
}

bool valid_cluster(const Fat32 *fs, uint32_t cluster) {
    return cluster >= 2 && cluster - 2 < fs->data_clusters &&
           cluster < fs->fat_entries && cluster < 0x0FFFFFF0u;
}

bool cluster_offset(const Fat32 *fs, uint32_t cluster, uint64_t *offset) {
    if (!valid_cluster(fs, cluster)) {
        return false;
    }
    *offset = fs->first_data_sector * fs->bpb.bytes_per_sector +
              (uint64_t)(cluster - 2) * fs->cluster_size;
    return true;
}

bool fat_get(Fat32 *fs, uint32_t cluster, uint32_t *next) {
    unsigned char raw[4];
    if (!valid_cluster(fs, cluster)) {
        return false;
    }
    /* When mirroring is disabled, read the active FAT. */
    unsigned int active = (fs->bpb.ext_flags & 0x80) ? fs->bpb.ext_flags & 0x0F : 0;
    uint64_t sector = fs->bpb.reserved_sectors +
                      (uint64_t)active * fs->bpb.sectors_per_fat;
    uint64_t offset = sector * fs->bpb.bytes_per_sector + (uint64_t)cluster * 4;
    if (!image_read(fs, offset, raw, sizeof(raw))) {
        return false;
    }
    *next = read_le32(raw) & FAT_MASK;
    return true;
}

int find_open_file(const Fat32 *fs, uint64_t entry_offset) {
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (fs->open_files[i].used && fs->open_files[i].entry_offset == entry_offset) {
            return i;
        }
    }
    return -1;
}

bool directory_has_open_file(const Fat32 *fs, uint32_t cluster) {
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (fs->open_files[i].used && fs->open_files[i].parent_cluster == cluster) {
            return true;
        }
    }
    return false;
}
