#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "storage_types.h"

#define SETTINGS_BOOKMARKS 8U
#define SETTINGS_TITLE_BYTES 64U

typedef enum {
    READER_THEME_PAPER = 0,
    READER_THEME_NIGHT = 1,
} reader_theme_t;

typedef struct {
    uint32_t first_cluster;
    uint32_t book_size;
    uint32_t page;
    uint8_t source;
    char title[SETTINGS_TITLE_BYTES];
} reader_bookmark_t;

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t font_px;
    uint8_t theme;
    uint8_t last_source;
    uint32_t last_cluster;
    uint32_t last_size;
    uint32_t last_page;
    char last_title[SETTINGS_TITLE_BYTES];
    uint32_t bookmark_count;
    reader_bookmark_t bookmarks[SETTINGS_BOOKMARKS];
    uint32_t crc;
} settings_data_t;

void settings_load(void);
settings_data_t *settings_data(void);
bool settings_save(void);
void settings_defaults(void);

bool settings_bookmark_find(
    const settings_data_t *settings, storage_source_t source,
    uint32_t cluster, uint32_t size, size_t *index);
bool settings_bookmark_toggle(
    settings_data_t *settings, storage_source_t source,
    uint32_t cluster, uint32_t size, uint32_t page, const char *title);

#endif
