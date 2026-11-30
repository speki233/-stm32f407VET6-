#include "ui.h"

#include "board.h"
#include "keys.h"
#include "font.h"
#include "lcd.h"
#include "reader.h"
#include "sdio_disk.h"
#include "settings.h"
#include "storage_types.h"
#include "stm32f4xx_hal.h"
#include "text.h"
#include "touch.h"
#include "usb_storage.h"

#include <stdio.h>
#include <string.h>

typedef enum {
    SCREEN_LIBRARY = 0,
    SCREEN_READER = 1,
    SCREEN_MENU = 2,
    SCREEN_STORAGE_ERROR = 3,
    SCREEN_STORAGE_WAIT = 4,
} screen_t;

typedef struct {
    fat32_entry_t entry;
    storage_source_t source;
} ui_book_t;

typedef struct {
    fat32_fs_t *tf_fs;
    fat32_fs_t *usb_fs;
    bool tf_ready;
    bool usb_ready;
    fat32_entry_t scan_entries[FAT32_MAX_BOOKS];
    ui_book_t books[FAT32_MAX_BOOKS];
    size_t book_count;
    size_t selected;
    size_t list_top;
    reader_book_t reader;
    storage_source_t reader_source;
    settings_data_t *settings;
    screen_t screen;
    uint8_t menu_index;
    uint16_t foreground;
    uint16_t background;
    uint16_t panel;
    uint16_t muted;
    bool dirty;
    uint32_t last_activity;
} ui_state_t;

static ui_state_t ui;

static void draw_library(void);
static void auto_open_last_book(void);
static void scan_library(void);
static void save_reading_state(void);

static uint16_t draw_text(
    uint16_t x, uint16_t y, const char *text, uint8_t font_px,
    uint16_t foreground, uint16_t background, uint16_t max_x)
{
    const uint8_t *cursor = (const uint8_t *)text;
    const uint8_t *end = cursor + strlen(text);
    while (cursor < end) {
        uint32_t codepoint = 0U;
        const size_t used = text_utf8_decode(
            cursor, (size_t)(end - cursor), &codepoint);
        if (used == 0U) {
            break;
        }
        const uint16_t glyph = font_glyph_unicode(codepoint);
        const uint16_t advance =
            glyph < 95U ? (uint16_t)(font_px / 2U) : font_px;
        if ((uint32_t)x + advance > max_x) {
            break;
        }
        if (codepoint != ' ') {
            lcd_draw_glyph(
                x, y, glyph, font_px, foreground, background);
        }
        x = (uint16_t)(x + advance);
        cursor += used;
    }
    return x;
}

static void draw_centered(
    uint16_t y, const char *text, uint8_t font_px,
    uint16_t foreground, uint16_t background)
{
    const uint8_t *cursor = (const uint8_t *)text;
    const uint8_t *end = cursor + strlen(text);
    uint16_t width = 0U;
    while (cursor < end) {
        uint32_t codepoint = 0U;
        const size_t used = text_utf8_decode(
            cursor, (size_t)(end - cursor), &codepoint);
        const uint16_t glyph = font_glyph_unicode(codepoint);
        width = (uint16_t)(
            width + (glyph < 95U ? font_px / 2U : font_px));
        cursor += used;
    }
    const uint16_t x =
        width < LCD_WIDTH ? (uint16_t)((LCD_WIDTH - width) / 2U) : 0U;
    (void)draw_text(
        x, y, text, font_px, foreground, background, LCD_WIDTH);
}

static void colors_for_theme(void)
{
    if (ui.settings->theme == READER_THEME_NIGHT) {
        ui.background = COLOR_NIGHT;
        ui.panel = COLOR_NIGHT_2;
        ui.foreground = COLOR_NIGHT_INK;
        ui.muted = COLOR_NIGHT_MUTED;
    } else {
        ui.background = COLOR_PAPER;
        ui.panel = COLOR_PAPER_DARK;
        ui.foreground = COLOR_INK;
        ui.muted = COLOR_MUTED;
    }
}

static void draw_border(
    uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    lcd_hline(x, y, width, color);
    lcd_hline(x, (uint16_t)(y + height - 1U), width, color);
    lcd_vline(x, y, height, color);
    lcd_vline((uint16_t)(x + width - 1U), y, height, color);
}

static void format_size(char *text, size_t capacity, uint32_t bytes)
{
    if (bytes >= 1024U * 1024U) {
        (void)snprintf(
            text, capacity, "%lu.%lu MB",
            (unsigned long)(bytes / (1024U * 1024U)),
            (unsigned long)((bytes / 1024U) % 1024U / 100U));
    } else {
        (void)snprintf(
            text, capacity, "%lu KB", (unsigned long)(bytes / 1024U));
    }
}

static void draw_storage_wait(void)
{
    ui.screen = SCREEN_STORAGE_WAIT;
    colors_for_theme();
    lcd_fill(ui.background);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, 8U, COLOR_ACCENT);
    draw_centered(
        150U, "\346\255\243\345\234\250\346\243\200\346\265\213\345\255\230\345\202\250", 32U, ui.foreground, ui.background);
    draw_centered(
        210U, "TF \345\215\241 / U\347\233\230", 24U, ui.muted, ui.background);
}

static void draw_storage_error(void)
{
    ui.screen = SCREEN_STORAGE_ERROR;
    colors_for_theme();
    lcd_fill(ui.background);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, 8U, COLOR_ACCENT);
    draw_centered(
        105U, "\346\234\252\346\211\276\345\210\260\345\217\257\350\257\273\345\255\230\345\202\250", 32U, ui.foreground, ui.background);
    draw_centered(
        170U, "TF \345\215\241\346\210\226 U\347\233\230\345\277\205\351\241\273\346\230\257 FAT32 \346\240\274\345\274\217", 24U,
        ui.foreground, ui.background);
    draw_centered(
        214U, "\346\240\271\347\233\256\345\275\225\345\273\272\347\253\213 books \346\226\207\344\273\266\345\244\271\345\271\266\346\224\276\345\205\245 TXT \346\226\207\344\273\266", 24U,
        ui.muted, ui.background);
    draw_centered(
        280U, "U\347\233\230\350\257\267\346\216\245\345\274\200\345\217\221\346\235\277 USB_HOST \345\217\243", 24U,
        ui.muted, ui.background);
    draw_centered(
        326U, "\345\271\266\347\241\256\350\256\244 P5 \350\267\263\347\272\277\351\200\211\346\213\251 USB", 24U,
        ui.muted, ui.background);
    draw_centered(
        392U, "\346\214\211 UP \351\207\215\346\226\260\346\211\253\346\217\217", 24U, COLOR_ACCENT, ui.background);
}

static fat32_fs_t *fs_for_source(storage_source_t source)
{
    if (source == STORAGE_SOURCE_TF && ui.tf_ready) {
        return ui.tf_fs;
    }
    if (source == STORAGE_SOURCE_USB && ui.usb_ready) {
        return ui.usb_fs;
    }
    return NULL;
}

static bool storage_available(void)
{
    return ui.tf_ready || ui.usb_ready;
}

static void refresh_tf(void)
{
    if (!ui.tf_ready && sdio_disk_init()) {
        ui.tf_ready = fat32_mount(ui.tf_fs, sdio_read_block);
    }
}

static void retry_usb_filesystem(void)
{
    if (!ui.usb_ready && usb_storage_is_ready()) {
        ui.usb_ready =
            fat32_mount(ui.usb_fs, usb_storage_read_block);
    }
}

static void usb_storage_update(void)
{
    usb_storage_poll();
    const usb_storage_event_t event = usb_storage_take_event();
    if (event == USB_STORAGE_EVENT_ATTACHED) {
        ui.usb_ready =
            fat32_mount(ui.usb_fs, usb_storage_read_block);
        board_log(
            "USB filesystem: %s\r\n",
            ui.usb_ready ? "FAT32 ready" : "not FAT32");
        scan_library();
        if (ui.screen != SCREEN_READER && ui.screen != SCREEN_MENU) {
            if (storage_available()) {
                draw_library();
            } else {
                draw_storage_error();
            }
        }
    } else if (event == USB_STORAGE_EVENT_DETACHED ||
               event == USB_STORAGE_EVENT_ERROR) {
        ui.usb_ready = false;
        memset(ui.usb_fs, 0, sizeof(*ui.usb_fs));
        scan_library();
        if (ui.reader_source == STORAGE_SOURCE_USB &&
            (ui.screen == SCREEN_READER || ui.screen == SCREEN_MENU)) {
            save_reading_state();
            reader_close(&ui.reader);
            ui.reader_source = STORAGE_SOURCE_NONE;
            if (storage_available()) {
                draw_library();
            } else {
                draw_storage_error();
            }
        } else if (
            ui.screen != SCREEN_READER && ui.screen != SCREEN_MENU) {
            if (storage_available()) {
                draw_library();
            } else {
                draw_storage_error();
            }
        }
    }
}

static void scan_library(void)
{
    ui.book_count = 0U;

    if (ui.tf_ready) {
        const size_t count = fat32_list_books(
            ui.tf_fs, ui.scan_entries,
            FAT32_MAX_BOOKS - ui.book_count);
        for (size_t i = 0U; i < count; ++i) {
            ui.books[ui.book_count].entry = ui.scan_entries[i];
            ui.books[ui.book_count].source = STORAGE_SOURCE_TF;
            ++ui.book_count;
        }
    }
    if (ui.usb_ready && ui.book_count < FAT32_MAX_BOOKS) {
        const size_t count = fat32_list_books(
            ui.usb_fs, ui.scan_entries,
            FAT32_MAX_BOOKS - ui.book_count);
        for (size_t i = 0U; i < count; ++i) {
            ui.books[ui.book_count].entry = ui.scan_entries[i];
            ui.books[ui.book_count].source = STORAGE_SOURCE_USB;
            ++ui.book_count;
        }
    }

    for (size_t i = 1U; i < ui.book_count; ++i) {
        ui_book_t current = ui.books[i];
        size_t j = i;
        while (j > 0U &&
               strcmp(ui.books[j - 1U].entry.name, current.entry.name) > 0) {
            ui.books[j] = ui.books[j - 1U];
            --j;
        }
        ui.books[j] = current;
    }
    if (ui.selected >= ui.book_count) {
        ui.selected = ui.book_count > 0U ? ui.book_count - 1U : 0U;
    }
}

static void draw_library(void)
{
    ui.screen = SCREEN_LIBRARY;
    colors_for_theme();
    lcd_fill(ui.background);
    lcd_fill_rect(0U, 0U, LCD_WIDTH, 8U, COLOR_ACCENT);
    (void)draw_text(
        52U, 20U, "\345\216\237\345\255\220\351\230\205\350\257\273\345\231\250", 32U, ui.foreground, ui.background, 420U);
    (void)draw_text(
        574U, 27U, "TF+USB", 24U, ui.muted, ui.background, 748U);
    lcd_hline(52U, 67U, READER_TEXT_WIDTH, ui.muted);

    if (ui.book_count == 0U) {
        draw_centered(
            190U, "\344\271\246\346\236\266\350\277\230\346\230\257\347\251\272\347\232\204", 32U, ui.foreground, ui.background);
        draw_centered(
            245U, "\346\212\212 TXT \346\226\207\344\273\266\346\224\276\350\277\233 TF \345\215\241\346\210\226 U\347\233\230 books \347\233\256\345\275\225", 24U,
            ui.muted, ui.background);
        draw_centered(
            294U, "\347\204\266\345\220\216\346\214\211 UP \345\210\267\346\226\260", 24U, COLOR_ACCENT, ui.background);
    } else {
        const size_t visible = 6U;
        if (ui.selected < ui.list_top) {
            ui.list_top = ui.selected;
        } else if (ui.selected >= ui.list_top + visible) {
            ui.list_top = ui.selected - visible + 1U;
        }
        for (size_t row = 0U; row < visible; ++row) {
            const size_t index = ui.list_top + row;
            if (index >= ui.book_count) {
                break;
            }
            const uint16_t y = (uint16_t)(84U + row * 58U);
            if (index == ui.selected) {
                lcd_fill_rect(40U, y, 720U, 52U, ui.panel);
                lcd_fill_rect(40U, y, 5U, 52U, COLOR_ACCENT);
            }
            (void)draw_text(
                62U, (uint16_t)(y + 4U), ui.books[index].entry.name, 24U,
                ui.foreground, index == ui.selected ? ui.panel : ui.background,
                620U);
            char size_text[24];
            format_size(
                size_text, sizeof(size_text), ui.books[index].entry.size);
            (void)draw_text(
                62U, (uint16_t)(y + 30U), size_text, 24U, ui.muted,
                index == ui.selected ? ui.panel : ui.background, 260U);
            (void)draw_text(
                650U, (uint16_t)(y + 14U),
                storage_source_label(ui.books[index].source), 24U,
                ui.muted,
                index == ui.selected ? ui.panel : ui.background, 724U);
            (void)draw_text(
                738U, (uint16_t)(y + 14U), ">", 24U,
                index == ui.selected ? COLOR_ACCENT : ui.muted,
                index == ui.selected ? ui.panel : ui.background, 758U);
        }
    }
    lcd_hline(52U, 440U, READER_TEXT_WIDTH, ui.muted);
    (void)draw_text(
        52U, 448U, "K0/K1 \351\200\211\346\213\251  K2 \346\211\223\345\274\200  UP \345\210\267\346\226\260", 24U,
        ui.muted, ui.background, 748U);
}

static void pagination_progress(uint32_t bytes, uint32_t total)
{
    const uint8_t percent =
        total == 0U ? 100U : (uint8_t)((uint64_t)bytes * 100U / total);
    lcd_fill_rect(112U, 250U, 576U, 15U, ui.panel);
    lcd_fill_rect(
        112U, 250U, (uint16_t)(576U * percent / 100U), 15U,
        COLOR_ACCENT);
    char text[24];
    (void)snprintf(text, sizeof(text), "%u%%", percent);
    (void)draw_text(
        368U, 211U, text, 24U, ui.muted, ui.background, 500U);
}

static void draw_pagination_screen(void)
{
    colors_for_theme();
    lcd_fill(ui.background);
    draw_centered(
        140U, "\346\255\243\345\234\250\346\225\264\347\220\206\344\271\246\351\241\265", 32U, ui.foreground, ui.background);
    lcd_fill_rect(112U, 250U, 576U, 15U, ui.panel);
}

static void draw_reader_chrome(void)
{
    colors_for_theme();
    lcd_fill(ui.background);
    (void)draw_text(
        34U, 12U, ui.reader.title, 24U, ui.foreground, ui.background, 590U);
    char pages[48];
    (void)snprintf(
        pages, sizeof(pages), "%u/%u%s",
        (unsigned)ui.reader.current_page + 1U,
        (unsigned)ui.reader.page_count,
        ui.reader.truncated ? "+" : "");
    (void)draw_text(
        635U, 12U, pages, 24U, ui.muted, ui.background, 773U);
    lcd_hline(34U, 44U, 732U, ui.muted);

    const uint8_t percent = reader_progress_percent(&ui.reader);
    lcd_hline(52U, 445U, READER_TEXT_WIDTH, ui.panel);
    lcd_hline(
        52U, 445U, (uint16_t)(READER_TEXT_WIDTH * percent / 100U),
        COLOR_ACCENT);
    char progress[32];
    (void)snprintf(
        progress, sizeof(progress), "%u%%  %s  %s",
        percent, storage_source_label(ui.reader_source),
        reader_encoding_name(&ui.reader));
    (void)draw_text(
        52U, 449U, progress, 24U, ui.muted, ui.background, 300U);
}

static void draw_reader(void)
{
    ui.screen = SCREEN_READER;
    colors_for_theme();
    draw_reader_chrome();
    reader_render_page(&ui.reader, ui.foreground, ui.background);
}

static bool bookmark_exists(void)
{
    return settings_bookmark_find(
        ui.settings, ui.reader_source, ui.reader.entry.first_cluster,
        ui.reader.entry.size, NULL);
}

static void draw_menu(void)
{
    ui.screen = SCREEN_MENU;
    colors_for_theme();
    const uint16_t x = 438U;
    const uint16_t y = 58U;
    const uint16_t width = 318U;
    const uint16_t height = 372U;
    lcd_fill_rect(x, y, width, height, ui.panel);
    draw_border(x, y, width, height, ui.muted);
    (void)draw_text(
        462U, 76U, "\351\230\205\350\257\273\350\217\234\345\215\225", 32U, ui.foreground, ui.panel, 720U);
    lcd_hline(456U, 119U, 282U, ui.muted);

    char font_option[32];
    (void)snprintf(
        font_option, sizeof(font_option), "\345\255\227\345\217\267  %u", ui.reader.font_px);
    const char *options[] = {
        "\347\273\247\347\273\255\351\230\205\350\257\273",
        font_option,
        ui.settings->theme == READER_THEME_PAPER
            ? "\344\270\273\351\242\230  \347\272\270\345\274\240"
            : "\344\270\273\351\242\230  \345\244\234\351\227\264",
        bookmark_exists() ? "\347\247\273\351\231\244\344\271\246\347\255\276" : "\346\267\273\345\212\240\344\271\246\347\255\276",
        "\344\277\235\345\255\230\345\271\266\350\277\224\345\233\236\344\271\246\346\236\266",
    };
    for (uint8_t index = 0U; index < 5U; ++index) {
        const uint16_t row_y = (uint16_t)(137U + index * 52U);
        if (index == ui.menu_index) {
            lcd_fill_rect(452U, row_y, 290U, 44U, ui.background);
            lcd_fill_rect(452U, row_y, 5U, 44U, COLOR_ACCENT);
        }
        (void)draw_text(
            470U, (uint16_t)(row_y + 5U), options[index], 24U,
            ui.foreground, index == ui.menu_index ? ui.background : ui.panel,
            730U);
    }
}

static void save_reading_state(void)
{
    if (!ui.reader.ready) {
        return;
    }
    ui.settings->last_cluster = ui.reader.entry.first_cluster;
    ui.settings->last_size = ui.reader.entry.size;
    ui.settings->last_page = ui.reader.current_page;
    ui.settings->last_source = (uint8_t)ui.reader_source;
    strncpy(
        ui.settings->last_title, ui.reader.title,
        sizeof(ui.settings->last_title) - 1U);
    ui.settings->last_title[sizeof(ui.settings->last_title) - 1U] = '\0';
    ui.dirty = true;
}

static void persist_if_due(bool force)
{
    const uint32_t now = HAL_GetTick();
    const uint32_t quiet = now - ui.last_activity;
    if (ui.dirty && (force || quiet >= 4000U)) {
        save_reading_state();
        if (settings_save()) {
            ui.dirty = false;
        }
        ui.last_activity = now;
    }
}

static void show_progress_prepare(const fat32_entry_t *entry)
{
    draw_pagination_screen();
    draw_centered(
        173U, entry->name, 24U, ui.muted, ui.background);
}

static void open_book(size_t index)
{
    const ui_book_t *book = &ui.books[index];
    fat32_fs_t *fs = fs_for_source(book->source);
    if (fs == NULL) {
        draw_storage_error();
        return;
    }
    show_progress_prepare(&book->entry);
    if (!reader_open(
            &ui.reader, fs, &book->entry, ui.settings->font_px,
            pagination_progress)) {
        draw_centered(
            220U, "\350\277\231\346\234\254\344\271\246\346\227\240\346\263\225\346\211\223\345\274\200", 32U, ui.foreground, ui.background);
        HAL_Delay(900);
        draw_library();
        return;
    }
    ui.reader_source = book->source;
    if (ui.settings->last_source == (uint8_t)book->source &&
        ui.settings->last_cluster == book->entry.first_cluster &&
        ui.settings->last_size == book->entry.size) {
        (void)reader_goto_page(&ui.reader, ui.settings->last_page);
    }
    save_reading_state();
    draw_reader();
}

static void return_to_library(void)
{
    save_reading_state();
    persist_if_due(true);
    reader_close(&ui.reader);
    scan_library();
    draw_library();
}

static void change_font(void)
{
    const uint32_t old_offset =
        ui.reader.page_offsets[ui.reader.current_page];
    const fat32_entry_t entry = ui.reader.entry;
    const storage_source_t source = ui.reader_source;
    fat32_fs_t *fs = fs_for_source(source);
    if (fs == NULL) {
        return_to_library();
        return;
    }
    ui.settings->font_px =
        ui.settings->font_px == 24U ? 32U : 24U;
    show_progress_prepare(&entry);
    if (!reader_open(
            &ui.reader, fs, &entry, ui.settings->font_px,
            pagination_progress)) {
        reader_close(&ui.reader);
        return_to_library();
        return;
    }
    uint16_t target = 0U;
    for (uint16_t i = 0U; i < ui.reader.page_count; ++i) {
        if (ui.reader.page_offsets[i] <= old_offset) {
            target = i;
        } else {
            break;
        }
    }
    (void)reader_goto_page(&ui.reader, target);
    ui.dirty = true;
    draw_reader();
}

static void toggle_theme(void)
{
    ui.settings->theme =
        ui.settings->theme == READER_THEME_PAPER
            ? READER_THEME_NIGHT
            : READER_THEME_PAPER;
    ui.dirty = true;
    draw_reader();
}

static void toggle_bookmark(void)
{
    (void)settings_bookmark_toggle(
        ui.settings, ui.reader_source, ui.reader.entry.first_cluster,
        ui.reader.entry.size, ui.reader.current_page, ui.reader.title);
    ui.dirty = true;
}

static void menu_activate(void)
{
    switch (ui.menu_index) {
    case 0U:
        draw_reader();
        break;
    case 1U:
        change_font();
        break;
    case 2U:
        toggle_theme();
        break;
    case 3U:
        toggle_bookmark();
        draw_reader();
        break;
    default:
        return_to_library();
        break;
    }
}

static void page_changed(void)
{
    save_reading_state();
    draw_reader();
    ui.last_activity = HAL_GetTick();
}

static void handle_key(key_event_t event)
{
    if (ui.screen == SCREEN_STORAGE_ERROR ||
        ui.screen == SCREEN_STORAGE_WAIT) {
        if (event == KEY_EVENT_HOME) {
            refresh_tf();
            usb_storage_update();
            retry_usb_filesystem();
            scan_library();
            if (storage_available()) {
                draw_library();
            } else {
                draw_storage_error();
            }
        }
        return;
    }

    if (ui.screen == SCREEN_LIBRARY) {
        if (event == KEY_EVENT_UP && ui.book_count > 0U) {
            if (ui.selected == 0U) {
                ui.selected = ui.book_count - 1U;
            } else {
                --ui.selected;
            }
            draw_library();
        } else if (event == KEY_EVENT_DOWN && ui.book_count > 0U) {
            ui.selected = (ui.selected + 1U) % ui.book_count;
            draw_library();
        } else if (event == KEY_EVENT_OK && ui.book_count > 0U) {
            open_book(ui.selected);
        } else if (event == KEY_EVENT_HOME) {
            refresh_tf();
            usb_storage_update();
            retry_usb_filesystem();
            scan_library();
            if (storage_available()) {
                draw_library();
            } else {
                draw_storage_error();
            }
        }
        ui.last_activity = HAL_GetTick();
        return;
    }

    if (ui.screen == SCREEN_MENU) {
        if (event == KEY_EVENT_UP) {
            ui.menu_index =
                ui.menu_index == 0U ? 4U : (uint8_t)(ui.menu_index - 1U);
            draw_menu();
        } else if (event == KEY_EVENT_DOWN) {
            ui.menu_index = (uint8_t)((ui.menu_index + 1U) % 5U);
            draw_menu();
        } else if (event == KEY_EVENT_OK) {
            menu_activate();
        } else if (event == KEY_EVENT_HOME) {
            draw_reader();
        }
        ui.last_activity = HAL_GetTick();
        return;
    }

    if (event == KEY_EVENT_UP && reader_previous_page(&ui.reader)) {
        page_changed();
    } else if (event == KEY_EVENT_DOWN && reader_next_page(&ui.reader)) {
        page_changed();
    } else if (event == KEY_EVENT_OK) {
        ui.menu_index = 0U;
        draw_menu();
    } else if (event == KEY_EVENT_HOME) {
        return_to_library();
    }
}

static void handle_touch(void)
{
    uint16_t x = 0U;
    uint16_t y = 0U;
    if (!touch_poll_tap(&x, &y)) {
        return;
    }
    ui.last_activity = HAL_GetTick();

    if (ui.screen == SCREEN_READER) {
        if (x < LCD_WIDTH * 30U / 100U && reader_previous_page(&ui.reader)) {
            page_changed();
        } else if (
            x > LCD_WIDTH * 70U / 100U && reader_next_page(&ui.reader)) {
            page_changed();
        } else {
            ui.menu_index = 0U;
            draw_menu();
        }
    } else if (ui.screen == SCREEN_MENU) {
        if (x < 438U || x >= 756U || y < 128U || y >= 400U) {
            draw_reader();
            return;
        }
        const uint8_t index = (uint8_t)((y - 137U) / 52U);
        if (index < 5U) {
            ui.menu_index = index;
            menu_activate();
        }
    } else if (ui.screen == SCREEN_LIBRARY && ui.book_count > 0U) {
        for (uint8_t row = 0U; row < 6U; ++row) {
            const uint16_t row_y = (uint16_t)(84U + row * 58U);
            if (y >= row_y && y < row_y + 52U &&
                ui.list_top + row < ui.book_count) {
                ui.selected = ui.list_top + row;
                open_book(ui.selected);
                return;
            }
        }
    } else if (
        (ui.screen == SCREEN_STORAGE_ERROR ||
         ui.screen == SCREEN_STORAGE_WAIT) &&
        y > 320U) {
        refresh_tf();
        usb_storage_update();
        retry_usb_filesystem();
        scan_library();
        if (storage_available()) {
            draw_library();
        } else {
            draw_storage_error();
        }
    }
}

static void auto_open_last_book(void)
{
    if (ui.settings->last_cluster == 0U ||
        ui.settings->last_source == STORAGE_SOURCE_NONE) {
        return;
    }
    for (size_t i = 0U; i < ui.book_count; ++i) {
        if (ui.books[i].source ==
                (storage_source_t)ui.settings->last_source &&
            ui.books[i].entry.first_cluster ==
                ui.settings->last_cluster &&
            ui.books[i].entry.size == ui.settings->last_size) {
            ui.selected = i;
            open_book(i);
            return;
        }
    }
}

void ui_run(
    fat32_fs_t *tf_fs, bool tf_ready, fat32_fs_t *usb_fs)
{
    memset(&ui, 0, sizeof(ui));
    ui.tf_fs = tf_fs;
    ui.usb_fs = usb_fs;
    ui.tf_ready = tf_ready;
    ui.usb_ready = false;
    ui.reader_source = STORAGE_SOURCE_NONE;
    ui.settings = settings_data();
    ui.last_activity = HAL_GetTick();
    colors_for_theme();

    usb_storage_poll();
    if (usb_storage_take_event() == USB_STORAGE_EVENT_ATTACHED) {
        ui.usb_ready =
            fat32_mount(ui.usb_fs, usb_storage_read_block);
    }
    scan_library();
    if (!storage_available()) {
        draw_storage_wait();
        const uint32_t started = HAL_GetTick();
        while (!storage_available() &&
               (HAL_GetTick() - started) < 2500U) {
            usb_storage_poll();
            const usb_storage_event_t event = usb_storage_take_event();
            if (event == USB_STORAGE_EVENT_ATTACHED) {
                ui.usb_ready =
                    fat32_mount(ui.usb_fs, usb_storage_read_block);
                if (ui.usb_ready) {
                    break;
                }
            }
            HAL_Delay(1U);
        }
        scan_library();
    }

    if (storage_available()) {
        draw_library();
        auto_open_last_book();
    } else {
        draw_storage_error();
    }

    while (true) {
        usb_storage_update();
        handle_key(keys_poll());
        handle_touch();
        persist_if_due(false);
        __WFI();
    }
}
