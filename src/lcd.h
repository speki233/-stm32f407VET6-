#ifndef LCD_H
#define LCD_H

#include <stdbool.h>
#include <stdint.h>

#define LCD_WIDTH  800U
#define LCD_HEIGHT 480U

#define RGB565(r, g, b) \
    ((uint16_t)((((uint16_t)(r) & 0xF8U) << 8) | \
                (((uint16_t)(g) & 0xFCU) << 3) | \
                (((uint16_t)(b) & 0xF8U) >> 3)))

#define COLOR_BLACK       0x0000U
#define COLOR_WHITE       0xFFFFU
#define COLOR_PAPER       RGB565(244, 240, 230)
#define COLOR_PAPER_DARK  RGB565(224, 216, 200)
#define COLOR_INK         RGB565(39, 35, 31)
#define COLOR_MUTED       RGB565(126, 116, 103)
#define COLOR_ACCENT      RGB565(156, 74, 45)
#define COLOR_NIGHT       RGB565(24, 25, 24)
#define COLOR_NIGHT_2     RGB565(36, 38, 36)
#define COLOR_NIGHT_INK   RGB565(211, 205, 191)
#define COLOR_NIGHT_MUTED RGB565(133, 132, 123)

typedef struct {
    uint16_t id;
    uint16_t width;
    uint16_t height;
    bool ready;
} lcd_info_t;

bool lcd_init(void);
const lcd_info_t *lcd_info(void);
void lcd_backlight(bool enabled);
void lcd_fill(uint16_t color);
void lcd_fill_rect(
    uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);
void lcd_hline(uint16_t x, uint16_t y, uint16_t width, uint16_t color);
void lcd_vline(uint16_t x, uint16_t y, uint16_t height, uint16_t color);
void lcd_draw_glyph(
    uint16_t x, uint16_t y, uint16_t glyph, uint8_t font_px,
    uint16_t foreground, uint16_t background);
uint16_t lcd_glyph_width(uint16_t glyph, uint8_t font_px);

#endif
