#include "reader.h"

#include "board.h"
#include "font.h"
#include "lcd.h"
#include "text.h"

#include <string.h>

typedef enum {
    CHAR_NORMAL = 0,
    CHAR_NEWLINE,
    CHAR_SPACE,
} char_kind_t;

typedef struct {
    uint32_t codepoint;
    uint16_t glyph;
    uint8_t advance_units;
    char_kind_t kind;
} reader_unit_t;

static void display_title(const char *name, char *title, size_t capacity)
{
    size_t length = 0U;
    while (length + 1U < capacity && name[length] != '\0') {
        ++length;
    }
    if (length >= 4U && name[length - 4U] == '.') {
        length -= 4U;
    }
    if (length >= capacity) {
        length = capacity - 1U;
    }
    memcpy(title, name, length);
    title[length] = '\0';
}

static reader_encoding_t detect_encoding(fat32_file_t *file)
{
    uint8_t sample[8192];
    size_t length = 0U;
    fat32_file_start(file);
    int value = 0;

    /* Skip an arbitrarily long ASCII preface before testing non-ASCII data. */
    while ((value = fat32_file_getc(file)) >= 0) {
        if ((uint8_t)value >= 0x80U) {
            sample[length++] = (uint8_t)value;
            break;
        }
    }
    if (length == 0U) {
        fat32_file_start(file);
        return READER_ENCODING_UTF8;
    }
    while (length < sizeof(sample) &&
           (value = fat32_file_getc(file)) >= 0) {
        sample[length++] = (uint8_t)value;
    }
    fat32_file_start(file);
    return text_utf8_valid(sample, length)
               ? READER_ENCODING_UTF8
               : READER_ENCODING_GB2312;
}

static bool next_unit(
    fat32_file_t *file, reader_encoding_t encoding, reader_unit_t *unit)
{
    int first;
    do {
        first = fat32_file_getc(file);
        if (first < 0) {
            return false;
        }
        /* The BOM is only special at byte zero, not for EF-prefixed text. */
        if (encoding == READER_ENCODING_UTF8 && (uint8_t)first == 0xEFU &&
            file->position == 1U) {
            const int second = fat32_file_getc(file);
            const int third = fat32_file_getc(file);
            if (second == 0xBB && third == 0xBF) {
                continue;
            }
            if (second < 0 || third < 0) {
                return false;
            }
            const uint8_t bytes[3] = {
                0xEFU, (uint8_t)second, (uint8_t)third};
            memset(unit, 0, sizeof(*unit));
            (void)text_utf8_decode(bytes, sizeof(bytes), &unit->codepoint);
            unit->glyph = font_glyph_unicode(unit->codepoint);
            unit->advance_units = unit->glyph < 95U ? 1U : 2U;
            unit->kind = CHAR_NORMAL;
            return true;
        }
        break;
    } while (true);

    memset(unit, 0, sizeof(*unit));
    if (encoding == READER_ENCODING_GB2312 && (uint8_t)first >= 0x81U) {
        const int second = fat32_file_getc(file);
        if (second < 0) {
            return false;
        }
        unit->glyph = font_glyph_gb2312(
            (uint16_t)(((uint16_t)(uint8_t)first << 8) | (uint8_t)second));
        unit->advance_units = 2U;
        unit->kind = CHAR_NORMAL;
        return true;
    }

    if ((uint8_t)first < 0x80U) {
        unit->codepoint = (uint8_t)first;
        unit->glyph = font_glyph_unicode(unit->codepoint);
        unit->advance_units =
            unit->glyph < 95U ? 1U : 2U;
        if (first == '\n') {
            unit->kind = CHAR_NEWLINE;
        } else if (first == ' ' || first == '\t') {
            unit->kind = CHAR_SPACE;
            if (first == '\t') {
                unit->advance_units = 4U;
            }
        } else {
            unit->kind = CHAR_NORMAL;
        }
        return true;
    }

    uint8_t bytes[4] = {(uint8_t)first, 0U, 0U, 0U};
    size_t expected = 1U;
    if (((uint8_t)first & 0xE0U) == 0xC0U) {
        expected = 2U;
    } else if (((uint8_t)first & 0xF0U) == 0xE0U) {
        expected = 3U;
    } else if (((uint8_t)first & 0xF8U) == 0xF0U) {
        expected = 4U;
    }
    for (size_t i = 1U; i < expected; ++i) {
        const int next = fat32_file_getc(file);
        if (next < 0) {
            return false;
        }
        bytes[i] = (uint8_t)next;
    }
    (void)text_utf8_decode(bytes, expected, &unit->codepoint);
    unit->glyph = font_glyph_unicode(unit->codepoint);
    unit->advance_units =
        unit->glyph < 95U ? 1U : 2U;
    unit->kind = CHAR_NORMAL;
    return true;
}

static bool append_page(
    reader_book_t *book, uint32_t offset, uint32_t cluster)
{
    if (book->page_count >= READER_MAX_PAGES) {
        book->truncated = true;
        return false;
    }
    book->page_offsets[book->page_count] = offset;
    book->page_clusters[book->page_count] = cluster;
    ++book->page_count;
    return true;
}

static bool build_pages(
    reader_book_t *book, reader_progress_fn progress)
{
    uint32_t page_offset = 0U;
    uint32_t page_cluster = book->entry.first_cluster;
    book->page_count = 0U;
    book->truncated = false;
    (void)append_page(book, page_offset, page_cluster);
    fat32_file_start(&book->file);

    const uint32_t line_height = book->font_px + 10U;
    book->line_height = (uint8_t)line_height;
    const uint32_t half_width = book->font_px / 2U;
    uint32_t x = 0U;
    uint32_t y = 0U;
    uint32_t last_progress = 0U;

    while (book->file.position < book->file.size) {
        const uint32_t char_offset = fat32_file_tell(&book->file);
        const uint32_t char_cluster = fat32_file_cluster(&book->file);
        if (char_offset - last_progress >= 65536U && progress != NULL) {
            progress(char_offset, book->file.size);
            last_progress = char_offset;
        }

        reader_unit_t unit;
        if (!next_unit(&book->file, book->encoding, &unit)) {
            break;
        }

        if (unit.kind == CHAR_NEWLINE) {
            x = 0U;
            y += line_height;
            if (y + line_height > READER_TEXT_HEIGHT) {
                page_offset = book->file.position;
                page_cluster = fat32_file_cluster(&book->file);
                if (page_offset < book->file.size &&
                    !append_page(book, page_offset, page_cluster)) {
                    break;
                }
                y = 0U;
            }
            continue;
        }

        if (unit.kind == CHAR_SPACE && x == 0U) {
            continue;
        }
        const uint32_t advance = (uint32_t)unit.advance_units * half_width;
        if (x + advance > READER_TEXT_WIDTH && x > 0U) {
            x = 0U;
            y += line_height;
        }
        if (y + line_height > READER_TEXT_HEIGHT) {
            page_offset = char_offset;
            page_cluster = char_cluster;
            if (!append_page(book, page_offset, page_cluster)) {
                break;
            }
            x = 0U;
            y = 0U;
        }
        x += advance;
    }

    if (book->truncated) {
        board_log("Reader: page limit %u reached\r\n", READER_MAX_PAGES);
    } else {
        const uint32_t current_start =
            book->page_count > 0U
                ? book->page_offsets[book->page_count - 1U]
                : 0U;
        if (book->page_count > 1U && current_start >= book->file.size) {
            --book->page_count;
        }
    }
    if (book->page_count == 0U) {
        (void)append_page(book, 0U, book->entry.first_cluster);
    }
    if (progress != NULL) {
        progress(book->file.size, book->file.size);
    }
    board_log(
        "Reader: %s, encoding %s, font %u, pages %u%s\r\n",
        book->title,
        book->encoding == READER_ENCODING_UTF8 ? "UTF-8" : "GB2312",
        book->font_px,
        book->page_count,
        book->truncated ? "+" : "");
    return book->page_count > 0U;
}

bool reader_open(
    reader_book_t *book, fat32_fs_t *fs, const fat32_entry_t *entry,
    uint8_t font_px, reader_progress_fn progress)
{
    memset(book, 0, sizeof(*book));
    if (font_px < 24U || font_px > 32U) {
        font_px = 24U;
    }
    book->entry = *entry;
    book->font_px = font_px;
    display_title(entry->name, book->title, sizeof(book->title));
    fat32_file_init(&book->file, fs, entry);
    book->encoding = detect_encoding(&book->file);
    book->ready = build_pages(book, progress);
    book->current_page = 0U;
    return book->ready;
}

void reader_close(reader_book_t *book)
{
    book->ready = false;
    book->current_page = 0U;
}

static void start_page(reader_book_t *book, uint16_t page)
{
    fat32_file_position_cluster(
        &book->file, book->page_offsets[page], book->page_clusters[page]);
}

void reader_render_page(
    reader_book_t *book, uint16_t foreground, uint16_t background)
{
    if (!book->ready || book->current_page >= book->page_count) {
        return;
    }
    lcd_fill_rect(
        READER_TEXT_X, READER_TEXT_Y, READER_TEXT_WIDTH, READER_TEXT_HEIGHT,
        background);
    start_page(book, book->current_page);
    const uint32_t page_end =
        (book->current_page + 1U < book->page_count)
            ? book->page_offsets[book->current_page + 1U]
            : book->file.size;
    const uint32_t line_height = book->line_height;
    const uint32_t half_width = book->font_px / 2U;
    uint32_t x = 0U;
    uint32_t y = 0U;

    while (fat32_file_tell(&book->file) < page_end) {
        reader_unit_t unit;
        if (!next_unit(&book->file, book->encoding, &unit)) {
            break;
        }
        if (unit.kind == CHAR_NEWLINE) {
            x = 0U;
            y += line_height;
            continue;
        }
        if (unit.kind == CHAR_SPACE && x == 0U) {
            continue;
        }
        const uint32_t advance = (uint32_t)unit.advance_units * half_width;
        if (x + advance > READER_TEXT_WIDTH && x > 0U) {
            x = 0U;
            y += line_height;
        }
        if (y + line_height > READER_TEXT_HEIGHT) {
            break;
        }
        if (unit.kind != CHAR_SPACE) {
            lcd_draw_glyph(
                (uint16_t)(READER_TEXT_X + x),
                (uint16_t)(READER_TEXT_Y + y),
                unit.glyph, book->font_px, foreground, background);
        }
        x += advance;
    }
}

bool reader_next_page(reader_book_t *book)
{
    if (!book->ready || book->current_page + 1U >= book->page_count) {
        return false;
    }
    ++book->current_page;
    return true;
}

bool reader_previous_page(reader_book_t *book)
{
    if (!book->ready || book->current_page == 0U) {
        return false;
    }
    --book->current_page;
    return true;
}

bool reader_goto_page(reader_book_t *book, uint16_t page)
{
    if (!book->ready || page >= book->page_count) {
        return false;
    }
    book->current_page = page;
    return true;
}

uint16_t reader_page_count(const reader_book_t *book)
{
    return book->page_count;
}

uint16_t reader_current_page(const reader_book_t *book)
{
    return book->current_page;
}

uint8_t reader_progress_percent(const reader_book_t *book)
{
    if (book->page_count <= 1U) {
        return 100U;
    }
    return (uint8_t)(
        ((uint32_t)book->current_page * 100U) /
        (uint32_t)(book->page_count - 1U));
}

const char *reader_encoding_name(const reader_book_t *book)
{
    return book->encoding == READER_ENCODING_UTF8 ? "UTF-8" : "GB2312";
}
