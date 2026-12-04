#include "fat32.h"
#include <inttypes.h>
#include <string.h>

static bool parse_bpb(Fat32 *fs) {
    unsigned char boot[512];
    if (!image_read(fs, 0, boot, sizeof(boot))) {
        return false;
    }
    BPB *b = &fs->bpb;
    b->bytes_per_sector = read_le16(boot + 11);
    b->sectors_per_cluster = boot[13];
    b->reserved_sectors = read_le16(boot + 14);
    b->num_fats = boot[16];
    b->total_sectors = read_le16(boot + 19);
    if (b->total_sectors == 0) {
        b->total_sectors = read_le32(boot + 32);
    }
    b->sectors_per_fat = read_le32(boot + 36);
    b->ext_flags = read_le16(boot + 40);
    b->root_cluster = read_le32(boot + 44);
    b->fsinfo_sector = read_le16(boot + 48);
    b->backup_boot_sector = read_le16(boot + 50);

    /* Check geometry before calculating offsets or dividing by cluster size. */
    if (boot[510] != 0x55 || boot[511] != 0xAA ||
        (b->bytes_per_sector != 512 && b->bytes_per_sector != 1024 &&
         b->bytes_per_sector != 2048 && b->bytes_per_sector != 4096) ||
        b->sectors_per_cluster == 0 || b->sectors_per_cluster > 128 ||
        (b->sectors_per_cluster & (b->sectors_per_cluster - 1)) != 0 ||
        b->reserved_sectors == 0 || b->num_fats == 0 || b->sectors_per_fat == 0 ||
        read_le16(boot + 17) != 0 || read_le16(boot + 22) != 0 ||
        ((b->ext_flags & 0x80) && (b->ext_flags & 0x0F) >= b->num_fats)) {
        return false;
    }
    fs->first_data_sector = b->reserved_sectors +
                            (uint64_t)b->num_fats * b->sectors_per_fat;
    if (fs->first_data_sector >= b->total_sectors ||
        (uint64_t)b->total_sectors * b->bytes_per_sector > fs->image_size) {
        return false;
    }
    fs->cluster_size = (uint32_t)b->bytes_per_sector * b->sectors_per_cluster;
    fs->data_clusters = (uint32_t)((b->total_sectors - fs->first_data_sector) /
                                  b->sectors_per_cluster);
    uint64_t entries = (uint64_t)b->sectors_per_fat * b->bytes_per_sector / 4;
    if (entries > UINT32_MAX || entries < (uint64_t)fs->data_clusters + 2) {
        return false;
    }
    fs->fat_entries = (uint32_t)entries;
    return valid_cluster(fs, b->root_cluster);
}

bool mount_image(Fat32 *fs, const char *path) {
    memset(fs, 0, sizeof(*fs));
    fs->image = fopen(path, "r+b");
    if (!fs->image) {
        fprintf(stderr, "Error: cannot open image %s\n", path);
        return false;
    }
    long length = -1;
    if (fseek(fs->image, 0, SEEK_END) == 0) {
        length = ftell(fs->image);
    }
    if (length >= 0) {
        fs->image_size = (uint64_t)length;
    }
    if (length < 0 || !parse_bpb(fs)) {
        fprintf(stderr, "Error: invalid or unreadable FAT32 image\n");
        unmount_image(fs);
        return false;
    }
    const char *base = strrchr(path, '/');
    fs->image_name = base ? base + 1 : path;
    fs->cwd_cluster = fs->bpb.root_cluster;
    strcpy(fs->cwd_path, "/");
    return true;
}

bool unmount_image(Fat32 *fs) {
    memset(fs->open_files, 0, sizeof(fs->open_files));
    if (!fs->image) {
        return true;
    }
    int result = fclose(fs->image);
    fs->image = NULL;
    return result == 0;
}

void cmd_info(const Fat32 *fs) {
    printf("Position of root cluster: %" PRIu32 "\n", fs->bpb.root_cluster);
    printf("Bytes per sector: %u\n", (unsigned)fs->bpb.bytes_per_sector);
    printf("Sectors per cluster: %u\n", (unsigned)fs->bpb.sectors_per_cluster);
    printf("Total clusters in data region: %" PRIu32 "\n", fs->data_clusters);
    printf("Entries in one FAT: %" PRIu32 "\n", fs->fat_entries);
    printf("Size of image (in bytes): %" PRIu64 "\n", fs->image_size);
}
