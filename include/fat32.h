#ifndef FAT32_H
#define FAT32_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define MAX_OPEN_FILES 10
#define FAT_MASK 0x0FFFFFFFu
#define FAT_EOC 0x0FFFFFF8u
#define DIR_ENTRY_SIZE 32u
#define ATTR_DIRECTORY 0x10u
#define ATTR_ARCHIVE 0x20u
#define ATTR_LONG_NAME 0x0Fu
#define ATTR_VOLUME_ID 0x08u
#define PATH_CAPACITY 4096

/* BPB values decoded from the image, not a native on-disk struct. */
typedef struct {
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t num_fats;
    uint32_t total_sectors;
    uint32_t sectors_per_fat;
    uint16_t ext_flags;
    uint32_t root_cluster;
    uint16_t fsinfo_sector;
    uint16_t backup_boot_sector;
} BPB;

/* Shared table for Parts 4, 5 and 6. Directory offsets identify files. */
typedef struct {
    bool used;
    char name[13];
    char mode[4];
    uint32_t offset;
    uint32_t parent_cluster;
    uint64_t entry_offset;
    char path[PATH_CAPACITY];
} OpenFile;

typedef struct {
    FILE *image;
    const char *image_name;
    BPB bpb;
    uint64_t image_size;
    uint64_t first_data_sector;
    uint32_t cluster_size;
    uint32_t data_clusters;
    uint32_t fat_entries;
    uint32_t cwd_cluster;
    char cwd_path[PATH_CAPACITY];
    OpenFile open_files[MAX_OPEN_FILES];
} Fat32;

bool mount_image(Fat32 *fs, const char *path);
bool unmount_image(Fat32 *fs);
void cmd_info(const Fat32 *fs);
uint16_t read_le16(const unsigned char *p);
uint32_t read_le32(const unsigned char *p);
void put_le16(unsigned char *p, uint16_t value);
void put_le32(unsigned char *p, uint32_t value);
bool image_read(Fat32 *fs, uint64_t offset, void *buf, size_t size);
bool image_write(Fat32 *fs, uint64_t offset, const void *buf, size_t size);
bool valid_cluster(const Fat32 *fs, uint32_t cluster);
bool cluster_offset(const Fat32 *fs, uint32_t cluster, uint64_t *offset);
bool fat_get(Fat32 *fs, uint32_t cluster, uint32_t *next);
int find_open_file(const Fat32 *fs, uint64_t entry_offset);
bool directory_has_open_file(const Fat32 *fs, uint32_t cluster);

#endif
