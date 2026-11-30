#ifndef FONT_H
#define FONT_H

#include <stdbool.h>
#include <stdint.h>

#define FONT_INVALID_GLYPH 0xFFFFU

typedef struct {
    uint8_t width;
    uint8_t height;
    uint16_t glyph_count;
    uint16_t glyph_bytes;
    bool ready;
} font_info_t;

bool font_init(void);
const font_info_t *font_info(void);
uint16_t font_glyph_unicode(uint32_t codepoint);
uint16_t font_glyph_gb2312(uint16_t code);
const uint8_t *font_bitmap(uint16_t glyph_index);
uint8_t font_advance_half_units(uint16_t glyph_index);

#endif
