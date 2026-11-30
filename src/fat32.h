#ifndef FAT32_H
#define FAT32_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FAT32_MAX_BOOKS 64
#define FAT32_NAME_LENGTH 96

typedef bool (*fat32_block_read_t)(uint32_t block, uint8_t *data);

typedef struct {
    char name[FAT32_NAME_LENGTH];
    uint32_t first_cluster;
    uint32_t size;
} fat32_entry_t;

typedef struct {
    uint32_t volume_lba;
    uint32_t fat_lba;
    uint32_t data_lba;
    uint32_t root_cluster;
    uint32_t total_sectors;
    uint32_t cluster_count;
    uint32_t sectors_per_cluster;
    uint32_t cluster_bytes;
    uint8_t number_of_fats;
    bool ready;
    fat32_block_read_t read_block;
    uint32_t fat_cache_sector;
    bool fat_cache_valid;
    uint8_t fat_cache[512];
} fat32_fs_t;

typedef struct {
    fat32_fs_t *fs;
    uint32_t first_cluster;
    uint32_t size;
    uint32_t position;
    uint32_t current_cluster;
    uint32_t remaining_in_cluster;
    uint32_t cache_lba;
    uint16_t cache_index;
    bool cache_valid;
    uint8_t cache[512];
} fat32_file_t;

bool fat32_mount(fat32_fs_t *fs, fat32_block_read_t read_block);
size_t fat32_list_books(
    fat32_fs_t *fs, fat32_entry_t *books, size_t capacity);
void fat32_file_init(fat32_file_t *file, fat32_fs_t *fs,
                     const fat32_entry_t *entry);
void fat32_file_start(fat32_file_t *file);
void fat32_file_position(fat32_file_t *file, uint32_t offset);
void fat32_file_position_cluster(
    fat32_file_t *file, uint32_t offset, uint32_t cluster);
int fat32_file_getc(fat32_file_t *file);
uint32_t fat32_file_tell(const fat32_file_t *file);
uint32_t fat32_file_cluster(fat32_file_t *file);

#endif
