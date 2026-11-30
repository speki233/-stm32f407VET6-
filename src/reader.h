#ifndef READER_H
#define READER_H

#include "fat32.h"
#include "settings.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define READER_MAX_PAGES 8192U
#define READER_TEXT_X 52U
#define READER_TEXT_Y 56U
#define READER_TEXT_WIDTH 696U
#define READER_TEXT_HEIGHT 382U
#define READER_TITLE_BYTES 96U

typedef enum {
    READER_ENCODING_UTF8 = 0,
    READER_ENCODING_GB2312 = 1,
} reader_encoding_t;

typedef struct {
    fat32_entry_t entry;
    fat32_file_t file;
    char title[READER_TITLE_BYTES];
    uint32_t page_offsets[READER_MAX_PAGES];
    uint32_t page_clusters[READER_MAX_PAGES];
    uint16_t page_count;
    uint16_t current_page;
    uint8_t font_px;
    uint8_t line_height;
    reader_encoding_t encoding;
    bool ready;
    bool truncated;
} reader_book_t;

typedef void (*reader_progress_fn)(uint32_t bytes, uint32_t total);

bool reader_open(
    reader_book_t *book, fat32_fs_t *fs, const fat32_entry_t *entry,
    uint8_t font_px, reader_progress_fn progress);
void reader_close(reader_book_t *book);
void reader_render_page(
    reader_book_t *book, uint16_t foreground, uint16_t background);
bool reader_next_page(reader_book_t *book);
bool reader_previous_page(reader_book_t *book);
bool reader_goto_page(reader_book_t *book, uint16_t page);
uint16_t reader_page_count(const reader_book_t *book);
uint16_t reader_current_page(const reader_book_t *book);
uint8_t reader_progress_percent(const reader_book_t *book);
const char *reader_encoding_name(const reader_book_t *book);

#endif
