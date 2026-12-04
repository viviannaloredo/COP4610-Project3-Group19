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

/* A short directory entry and its exact byte location in the image. */
typedef struct {
    unsigned char raw[DIR_ENTRY_SIZE];
    uint64_t offset;
} DirEntry;

typedef struct {
    uint32_t cluster;
    uint32_t position;
    uint32_t visited;
    bool done;
} DirIterator;

/* Iterator returns 1 for an entry, 0 at end, -1 on image/chain error. */
void dir_iter_init(DirIterator *iter, uint32_t cluster);
int dir_iter_next(Fat32 *fs, DirIterator *iter, DirEntry *entry);
void dir_name(const DirEntry *entry, char name[13]);
uint32_t dir_first_cluster(const DirEntry *entry);
uint32_t dir_file_size(const DirEntry *entry);
bool dir_is_directory(const DirEntry *entry);
/* Lookup returns 1 if found, 0 if absent, -1 on error. */
int dir_find(Fat32 *fs, uint32_t cluster, const char *name, DirEntry *entry);
void cmd_ls(Fat32 *fs);
void cmd_cd(Fat32 *fs, const char *name);

bool fat_set(Fat32 *fs, uint32_t cluster, uint32_t value);
bool fat_allocate(Fat32 *fs, uint32_t *cluster);
bool dir_encode_name(const char *name, unsigned char raw[11]);
void dir_set_cluster(DirEntry *entry, uint32_t cluster);
bool dir_insert(Fat32 *fs, uint32_t cluster, DirEntry *entry);
void cmd_mkdir(Fat32 *fs, const char *name);
void cmd_creat(Fat32 *fs, const char *name);

/* Finds a short entry plus the long-name slots stored right before it. */
bool dir_entry_slots(Fat32 *fs, uint32_t dir_cluster, const DirEntry *target,
                     DirEntry slots[21], size_t *count);
void cmd_rm(Fat32 *fs, const char *name);
void cmd_rmdir(Fat32 *fs, const char *name);

/* Part 4: open file table and reading. */
bool parse_uint32(const char *text, uint32_t *value);
int lookup_open_file(Fat32 *fs, const char *name, char needed_mode, DirEntry *entry);
bool path_has_open_file(const Fat32 *fs, const char *dir_path);
void cmd_open(Fat32 *fs, const char *name, const char *flags);
void cmd_close(Fat32 *fs, const char *name);
void cmd_lsof(const Fat32 *fs);
void cmd_lseek(Fat32 *fs, const char *name, const char *offset);
bool chain_cluster_at(Fat32 *fs, uint32_t first, uint32_t index, uint32_t *cluster);
void cmd_read(Fat32 *fs, const char *name, const char *size);

/* Part 5: updating files and moving entries. */
void cmd_write(Fat32 *fs, const char *name, const char *string);
void cmd_mv(Fat32 *fs, const char *source, const char *destination);

#endif
