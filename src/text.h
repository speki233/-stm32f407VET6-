#ifndef TEXT_H
#define TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t codepoint;
    uint16_t glyph;
    uint8_t bytes;
} text_unit_t;

size_t text_utf8_decode(
    const uint8_t *text, size_t length, uint32_t *codepoint);
size_t text_utf8_from_cp(uint32_t codepoint, uint8_t out[4]);
bool text_utf8_valid(const uint8_t *data, size_t length);
bool text_utf16le_to_utf8(
    const uint8_t *utf16, size_t units, char *out, size_t out_size);

#endif
