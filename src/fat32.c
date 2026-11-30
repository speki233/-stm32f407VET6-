#include "fat32.h"

#include "board.h"
#include "text.h"

#include <ctype.h>
#include <string.h>

#define ATTR_READ_ONLY 0x01U
#define ATTR_HIDDEN    0x02U
#define ATTR_SYSTEM    0x04U
#define ATTR_VOLUME_ID 0x08U
#define ATTR_DIRECTORY 0x10U
#define ATTR_LONG_NAME 0x0FU
#define ATTR_ARCHIVE   0x20U

static uint16_t le16(const uint8_t *data)
{
    return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

static uint32_t le32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) |
           ((uint32_t)data[3] << 24);
}

static bool is_power_of_two(uint32_t value)
{
    return value != 0U && (value & (value - 1U)) == 0U;
}

static bool read_block(
    fat32_fs_t *fs, uint32_t lba, uint8_t data[512])
{
    return fs->read_block != NULL && fs->read_block(lba, data);
}

static bool ascii_equal_ignore_case(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0') {
        if (tolower((unsigned char)*left) !=
            tolower((unsigned char)*right)) {
            return false;
        }
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

static uint32_t cluster_to_lba(
    const fat32_fs_t *fs, uint32_t cluster, uint32_t sector_in_cluster)
{
    return fs->data_lba +
           (cluster - 2U) * fs->sectors_per_cluster +
           sector_in_cluster;
}

static uint32_t fat_next(fat32_fs_t *fs, uint32_t cluster)
{
    const uint32_t fat_offset = cluster * 4U;
    const uint32_t sector =
        fs->fat_lba + fat_offset / 512U;
    const uint32_t offset = fat_offset % 512U;
    if (!fs->fat_cache_valid || fs->fat_cache_sector != sector) {
        if (!read_block(fs, sector, fs->fat_cache)) {
            return 0x0FFFFFFFU;
        }
        fs->fat_cache_sector = sector;
        fs->fat_cache_valid = true;
    }
    return le32(fs->fat_cache + offset) & 0x0FFFFFFFU;
}

static bool valid_cluster(const fat32_fs_t *fs, uint32_t cluster)
{
    return cluster >= 2U && cluster < (fs->cluster_count + 2U);
}

static void short_name_to_text(const uint8_t *entry, char *output)
{
    size_t used = 0U;
    for (size_t i = 0U; i < 8U && entry[i] != ' '; ++i) {
        output[used++] = (char)tolower(entry[i]);
    }
    if (entry[8] != ' ') {
        output[used++] = '.';
        for (size_t i = 8U; i < 11U && entry[i] != ' '; ++i) {
            output[used++] = (char)tolower(entry[i]);
        }
    }
    output[used] = '\0';
}

typedef bool (*dir_callback_t)(
    void *context, const fat32_entry_t *entry, uint8_t attributes);

static bool walk_directory(
    fat32_fs_t *fs, uint32_t first_cluster, dir_callback_t callback,
    void *context)
{
    if (!valid_cluster(fs, first_cluster)) {
        return false;
    }

    uint8_t entry_buffer[512];
    uint8_t long_utf16[256];
    char long_name[FAT32_NAME_LENGTH];
    bool long_active = false;
    bool long_complete = false;
    uint32_t cluster = first_cluster;
    uint32_t chain_guard = 0U;

    while (valid_cluster(fs, cluster) && chain_guard++ < fs->cluster_count) {
        for (uint32_t sector_index = 0U;
             sector_index < fs->sectors_per_cluster; ++sector_index) {
            const uint32_t lba =
                cluster_to_lba(fs, cluster, sector_index);
            if (!read_block(fs, lba, entry_buffer)) {
                return false;
            }

            for (size_t offset = 0U; offset < 512U; offset += 32U) {
                const uint8_t *record = entry_buffer + offset;
                if (record[0] == 0x00U) {
                    return true;
                }
                if (record[0] == 0xE5U) {
                    long_active = false;
                    long_complete = false;
                    continue;
                }

                const uint8_t attributes = record[11] & 0x3FU;
                if (attributes == ATTR_LONG_NAME) {
                    const uint8_t order = record[0] & 0x1FU;
                    if ((record[0] & 0x40U) != 0U) {
                        memset(long_utf16, 0xFF, sizeof(long_utf16));
                        long_active = true;
                        long_complete = false;
                    }
                    if (!long_active || order == 0U || order > 20U) {
                        continue;
                    }
                    static const uint8_t source_offsets[13] = {
                        1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
                    for (uint8_t i = 0U; i < 13U; ++i) {
                        const uint32_t target =
                            (uint32_t)(order - 1U) * 26U + i * 2U;
                        if (target + 1U < sizeof(long_utf16)) {
                            long_utf16[target] =
                                record[source_offsets[i]];
                            long_utf16[target + 1U] =
                                record[source_offsets[i] + 1U];
                        }
                    }
                    long_complete = true;
                    continue;
                }

                if ((attributes & ATTR_VOLUME_ID) != 0U) {
                    continue;
                }

                fat32_entry_t entry = {0};
                if (long_complete) {
                    bool text_ok = text_utf16le_to_utf8(
                        long_utf16, sizeof(long_utf16) / 2U,
                        long_name, sizeof(long_name));
                    if (!text_ok) {
                        short_name_to_text(record, long_name);
                    }
                    strncpy(entry.name, long_name, sizeof(entry.name) - 1U);
                } else {
                    short_name_to_text(record, entry.name);
                }
                entry.first_cluster =
                    ((uint32_t)le16(record + 20U) << 16) |
                    le16(record + 26U);
                entry.size = le32(record + 28U);
                long_active = false;
                long_complete = false;

                if (callback(context, &entry, attributes)) {
                    return true;
                }
            }
        }
        cluster = fat_next(fs, cluster);
    }
    return true;
}

typedef struct {
    const char *name;
    uint32_t cluster;
    bool found;
} find_context_t;

static bool find_directory_callback(
    void *context, const fat32_entry_t *entry, uint8_t attributes)
{
    find_context_t *find = (find_context_t *)context;
    if ((attributes & ATTR_DIRECTORY) != 0U &&
        ascii_equal_ignore_case(entry->name, find->name)) {
        find->cluster = entry->first_cluster;
        find->found = true;
        return true;
    }
    return false;
}

static bool has_txt_extension(const char *name)
{
    const size_t length = strlen(name);
    if (length < 5U) {
        return false;
    }
    const char *extension = name + length - 4U;
    return tolower((unsigned char)extension[0]) == '.' &&
           tolower((unsigned char)extension[1]) == 't' &&
           tolower((unsigned char)extension[2]) == 'x' &&
           tolower((unsigned char)extension[3]) == 't';
}

typedef struct {
    fat32_fs_t *fs;
    fat32_entry_t *books;
    size_t count;
    size_t capacity;
} list_context_t;

static bool list_book_callback(
    void *context, const fat32_entry_t *entry, uint8_t attributes)
{
    list_context_t *list = (list_context_t *)context;
    if ((attributes & (ATTR_DIRECTORY | ATTR_HIDDEN | ATTR_SYSTEM)) != 0U ||
        !has_txt_extension(entry->name) || entry->size == 0U ||
        !valid_cluster(list->fs, entry->first_cluster)) {
        return false;
    }
    if (list->count < list->capacity) {
        list->books[list->count++] = *entry;
    }
    return list->count >= list->capacity;
}

static bool mount_from_boot_sector(
    fat32_fs_t *fs, uint32_t partition_lba, const uint8_t *boot)
{
    const uint16_t bytes_per_sector = le16(boot + 11U);
    const uint8_t sectors_per_cluster = boot[13U];
    const uint16_t reserved_sectors = le16(boot + 14U);
    const uint8_t number_of_fats = boot[16U];
    const uint16_t root_entries = le16(boot + 17U);
    const uint32_t total_sectors =
        (le16(boot + 19U) != 0U) ? le16(boot + 19U) : le32(boot + 32U);
    const uint32_t fat_sectors = le32(boot + 36U);

    if (memcmp(boot + 3U, "EXFAT   ", 8U) == 0 ||
        bytes_per_sector != 512U ||
        !is_power_of_two(sectors_per_cluster) ||
        sectors_per_cluster > 128U ||
        reserved_sectors == 0U ||
        number_of_fats == 0U ||
        root_entries != 0U ||
        fat_sectors == 0U ||
        total_sectors == 0U ||
        boot[510] != 0x55U || boot[511] != 0xAAU) {
        return false;
    }

    fs->volume_lba = partition_lba;
    fs->fat_lba = partition_lba + reserved_sectors;
    fs->data_lba = fs->fat_lba + number_of_fats * fat_sectors;
    fs->root_cluster = le32(boot + 44U);
    fs->total_sectors = total_sectors;
    fs->sectors_per_cluster = sectors_per_cluster;
    fs->cluster_bytes = sectors_per_cluster * 512U;
    fs->number_of_fats = number_of_fats;
    fs->cluster_count =
        (total_sectors > (fs->data_lba - partition_lba))
            ? (total_sectors - (fs->data_lba - partition_lba)) /
                  sectors_per_cluster
            : 0U;
    fs->fat_cache_valid = false;
    fs->ready = valid_cluster(fs, fs->root_cluster);
    return fs->ready;
}

bool fat32_mount(fat32_fs_t *fs, fat32_block_read_t read_block_fn)
{
    memset(fs, 0, sizeof(*fs));
    fs->read_block = read_block_fn;
    if (read_block_fn == NULL) {
        return false;
    }
    uint8_t sector[512];
    if (!read_block(fs, 0U, sector)) {
        return false;
    }

    if (mount_from_boot_sector(fs, 0U, sector)) {
        board_log(
            "FAT32 superfloppy: root=%lu cluster=%lu\r\n",
            (unsigned long)fs->root_cluster,
            (unsigned long)fs->cluster_bytes);
        return true;
    }

    if (sector[510] != 0x55U || sector[511] != 0xAAU) {
        return false;
    }
    for (size_t index = 0U; index < 4U; ++index) {
        const uint8_t *partition = sector + 446U + index * 16U;
        const uint8_t type = partition[4U];
        if (type != 0x0BU && type != 0x0CU) {
            continue;
        }
        const uint32_t lba = le32(partition + 8U);
        if (lba == 0U || !read_block(fs, lba, sector)) {
            continue;
        }
        if (mount_from_boot_sector(fs, lba, sector)) {
            board_log(
                "FAT32 partition LBA %lu, root=%lu, cluster=%lu\r\n",
                (unsigned long)lba,
                (unsigned long)fs->root_cluster,
                (unsigned long)fs->cluster_bytes);
            return true;
        }
    }
    return false;
}

size_t fat32_list_books(
    fat32_fs_t *fs, fat32_entry_t *books, size_t capacity)
{
    if (!fs->ready || capacity == 0U) {
        return 0U;
    }
    find_context_t find = {.name = "books", .cluster = 0U, .found = false};
    (void)walk_directory(fs, fs->root_cluster, find_directory_callback, &find);
    if (!find.found) {
        board_log("FAT32: /books not found\r\n");
        return 0U;
    }

    list_context_t list = {
        .fs = fs, .books = books, .count = 0U, .capacity = capacity};
    (void)walk_directory(fs, find.cluster, list_book_callback, &list);
    for (size_t i = 1U; i < list.count; ++i) {
        fat32_entry_t current = list.books[i];
        size_t j = i;
        while (j > 0U &&
               strcmp(list.books[j - 1U].name, current.name) > 0) {
            list.books[j] = list.books[j - 1U];
            --j;
        }
        list.books[j] = current;
    }
    board_log("FAT32: %lu books\r\n", (unsigned long)list.count);
    return list.count;
}

void fat32_file_init(
    fat32_file_t *file, fat32_fs_t *fs, const fat32_entry_t *entry)
{
    memset(file, 0, sizeof(*file));
    file->fs = fs;
    file->first_cluster = entry->first_cluster;
    file->size = entry->size;
    fat32_file_start(file);
}

void fat32_file_start(fat32_file_t *file)
{
    file->position = 0U;
    file->current_cluster = file->first_cluster;
    file->remaining_in_cluster = file->fs->cluster_bytes;
    file->cache_valid = false;
}

void fat32_file_position(fat32_file_t *file, uint32_t offset)
{
    uint32_t cluster = file->first_cluster;
    uint32_t skip = offset / file->fs->cluster_bytes;
    uint32_t guard = 0U;
    while (skip > 0U && valid_cluster(file->fs, cluster) &&
           guard++ < file->fs->cluster_count) {
        cluster = fat_next(file->fs, cluster);
        --skip;
    }
    if (!valid_cluster(file->fs, cluster)) {
        fat32_file_start(file);
        return;
    }
    fat32_file_position_cluster(file, offset, cluster);
}

void fat32_file_position_cluster(
    fat32_file_t *file, uint32_t offset, uint32_t cluster)
{
    if (offset > file->size || !valid_cluster(file->fs, cluster)) {
        return;
    }
    const uint32_t local = offset % file->fs->cluster_bytes;
    file->position = offset;
    file->current_cluster = cluster;
    file->remaining_in_cluster = file->fs->cluster_bytes - local;
    file->cache_valid = false;
}

int fat32_file_getc(fat32_file_t *file)
{
    if (file == NULL || file->position >= file->size) {
        return -1;
    }
    if (file->remaining_in_cluster == 0U) {
        const uint32_t next = fat_next(file->fs, file->current_cluster);
        if (!valid_cluster(file->fs, next)) {
            return -1;
        }
        file->current_cluster = next;
        file->remaining_in_cluster = file->fs->cluster_bytes;
    }

    const uint32_t local = file->position % file->fs->cluster_bytes;
    const uint32_t sector_index = local / 512U;
    const uint16_t index = (uint16_t)(local % 512U);
    const uint32_t lba =
        cluster_to_lba(file->fs, file->current_cluster, sector_index);
    if (!file->cache_valid || file->cache_lba != lba) {
        if (!read_block(file->fs, lba, file->cache)) {
            return -1;
        }
        file->cache_lba = lba;
        file->cache_index = 0U;
        file->cache_valid = true;
    }
    file->cache_index = index;
    const uint8_t value = file->cache[file->cache_index];
    ++file->position;
    --file->remaining_in_cluster;
    return value;
}

uint32_t fat32_file_tell(const fat32_file_t *file)
{
    return file->position;
}

uint32_t fat32_file_cluster(fat32_file_t *file)
{
    if (file->remaining_in_cluster == 0U &&
        file->position < file->size) {
        const uint32_t next = fat_next(file->fs, file->current_cluster);
        if (valid_cluster(file->fs, next)) {
            file->current_cluster = next;
            file->remaining_in_cluster = file->fs->cluster_bytes;
        }
    }
    return file->current_cluster;
}
