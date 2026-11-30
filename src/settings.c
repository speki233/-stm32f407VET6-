#include "settings.h"

#include "board.h"
#include "stm32f4xx_hal.h"

#include <string.h>

#define SETTINGS_FLASH_ADDR 0x080E0000UL
#define SETTINGS_FLASH_SECTOR FLASH_SECTOR_11
#define SETTINGS_MAGIC 0x31524452UL
#define SETTINGS_VERSION 2U

static settings_data_t stored;
#define STATIC_ASSERT(condition, name) \
    typedef char static_assert_##name[(condition) ? 1 : -1]
STATIC_ASSERT(
    sizeof(settings_data_t) % 2U == 0U,
    settings_flash_halfword_aligned);

static uint32_t crc32(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 0U; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            const uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1) ^ (0xEDB88320UL & mask);
        }
    }
    return ~crc;
}

static bool settings_valid(const settings_data_t *data)
{
    if (data->magic != SETTINGS_MAGIC ||
        data->version != SETTINGS_VERSION ||
        data->font_px < 24U || data->font_px > 32U ||
        data->theme > READER_THEME_NIGHT ||
        data->last_source > STORAGE_SOURCE_USB ||
        data->bookmark_count > SETTINGS_BOOKMARKS ||
        data->crc != crc32(
                         (const uint8_t *)data,
                         offsetof(settings_data_t, crc))) {
        return false;
    }
    for (size_t i = 0U; i < data->bookmark_count; ++i) {
        if (data->bookmarks[i].source > STORAGE_SOURCE_USB) {
            return false;
        }
    }
    return true;
}

void settings_defaults(void)
{
    memset(&stored, 0, sizeof(stored));
    stored.magic = SETTINGS_MAGIC;
    stored.version = SETTINGS_VERSION;
    stored.font_px = 24U;
    stored.theme = READER_THEME_PAPER;
    stored.last_source = STORAGE_SOURCE_NONE;
}

void settings_load(void)
{
    memcpy(&stored, (const void *)SETTINGS_FLASH_ADDR, sizeof(stored));
    if (!settings_valid(&stored)) {
        board_log("Settings: defaults\r\n");
        settings_defaults();
    }
}

settings_data_t *settings_data(void)
{
    return &stored;
}

bool settings_save(void)
{
    stored.magic = SETTINGS_MAGIC;
    stored.version = SETTINGS_VERSION;
    stored.crc = crc32(
        (const uint8_t *)&stored, offsetof(settings_data_t, crc));

    FLASH_EraseInitTypeDef erase = {0};
    uint32_t sector_error = 0U;
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR |
                           FLASH_FLAG_WRPERR | FLASH_FLAG_PGAERR |
                           FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.Sector = SETTINGS_FLASH_SECTOR;
    erase.NbSectors = 1U;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    if (HAL_FLASHEx_Erase(&erase, &sector_error) != HAL_OK) {
        HAL_FLASH_Lock();
        board_log("Settings: erase failed %lu\r\n",
                  (unsigned long)sector_error);
        return false;
    }

    /* Half-words are safe on the STM32F407 Flash when VDD is 3.3 V. */
    const uint8_t *source = (const uint8_t *)&stored;
    for (size_t offset = 0U; offset < sizeof(stored); offset += 2U) {
        uint16_t halfword = source[offset];
        if (offset + 1U < sizeof(stored)) {
            halfword |= (uint16_t)source[offset + 1U] << 8;
        }
        if (HAL_FLASH_Program(
                FLASH_TYPEPROGRAM_HALFWORD,
                SETTINGS_FLASH_ADDR + offset, halfword) != HAL_OK) {
            HAL_FLASH_Lock();
            board_log("Settings: write failed\r\n");
            return false;
        }
    }
    HAL_FLASH_Lock();
    board_log("Settings: saved\r\n");
    return true;
}

bool settings_bookmark_find(
    const settings_data_t *settings, storage_source_t source,
    uint32_t cluster, uint32_t size, size_t *index)
{
    for (size_t i = 0U; i < settings->bookmark_count; ++i) {
        if (settings->bookmarks[i].source == (uint8_t)source &&
            settings->bookmarks[i].first_cluster == cluster &&
            settings->bookmarks[i].book_size == size) {
            if (index != NULL) {
                *index = i;
            }
            return true;
        }
    }
    return false;
}

bool settings_bookmark_toggle(
    settings_data_t *settings, storage_source_t source,
    uint32_t cluster, uint32_t size, uint32_t page, const char *title)
{
    size_t index = 0U;
    if (settings_bookmark_find(
            settings, source, cluster, size, &index)) {
        for (size_t i = index; i + 1U < settings->bookmark_count; ++i) {
            settings->bookmarks[i] = settings->bookmarks[i + 1U];
        }
        --settings->bookmark_count;
        memset(&settings->bookmarks[settings->bookmark_count], 0,
               sizeof(reader_bookmark_t));
        return false;
    }
    if (settings->bookmark_count >= SETTINGS_BOOKMARKS) {
        for (size_t i = 0U; i + 1U < settings->bookmark_count; ++i) {
            settings->bookmarks[i] = settings->bookmarks[i + 1U];
        }
        --settings->bookmark_count;
    }
    reader_bookmark_t *bookmark =
        &settings->bookmarks[settings->bookmark_count++];
    memset(bookmark, 0, sizeof(*bookmark));
    bookmark->first_cluster = cluster;
    bookmark->book_size = size;
    bookmark->page = page;
    bookmark->source = (uint8_t)source;
    strncpy(bookmark->title, title, sizeof(bookmark->title) - 1U);
    return true;
}
