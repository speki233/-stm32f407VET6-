#include "font.h"

#include <stddef.h>

extern const uint8_t _binary_assets_font24_afnt_start[];
extern const uint8_t _binary_assets_font24_afnt_end[];
extern const uint8_t _binary_assets_unicode_to_glyph_bin_start[];
extern const uint8_t _binary_assets_unicode_to_glyph_bin_end[];
extern const uint8_t _binary_assets_gb2312_to_glyph_bin_start[];
extern const uint8_t _binary_assets_gb2312_to_glyph_bin_end[];

static font_info_t info;
static const uint8_t *glyph_data;
static uint32_t unicode_map_count;
static uint32_t gb_map_count;

static uint16_t read_le16(const uint8_t *data)
{
    return (uint16_t)data[0] | ((uint16_t)data[1] << 8);
}

static uint32_t read_le32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) |
           ((uint32_t)data[3] << 24);
}

bool font_init(void)
{
    const uint8_t *data = _binary_assets_font24_afnt_start;
    const size_t length =
        (size_t)((uintptr_t)_binary_assets_font24_afnt_end -
                 (uintptr_t)_binary_assets_font24_afnt_start);

    if (length < 12U || data[0] != 'A' || data[1] != 'F' ||
        data[2] != 'N' || data[3] != '1' || data[4] != 1U) {
        info.ready = false;
        return false;
    }

    info.width = data[5];
    info.height = data[6];
    info.glyph_bytes =
        (uint16_t)(((uint16_t)info.width * info.height) / 8U);
    info.glyph_count = (uint16_t)read_le32(data + 8);
    glyph_data = data + 12;
    const size_t expected =
        12U + (size_t)info.glyph_count * info.glyph_bytes;
    if (info.width != 24U || info.height != 24U || length < expected) {
        info.ready = false;
        return false;
    }

    unicode_map_count =
        (uint32_t)((uintptr_t)_binary_assets_unicode_to_glyph_bin_end -
                   (uintptr_t)_binary_assets_unicode_to_glyph_bin_start) /
        4U;
    gb_map_count =
        (uint32_t)((uintptr_t)_binary_assets_gb2312_to_glyph_bin_end -
                   (uintptr_t)_binary_assets_gb2312_to_glyph_bin_start) /
        4U;
    info.ready = unicode_map_count > 0U && gb_map_count > 0U;
    return info.ready;
}

const font_info_t *font_info(void)
{
    return &info;
}

uint16_t font_glyph_unicode(uint32_t codepoint)
{
    if (codepoint >= ' ' && codepoint <= '~') {
        return (uint16_t)(codepoint - ' ');
    }
    if (codepoint > 0xFFFFU) {
        return FONT_INVALID_GLYPH;
    }

    uint32_t first = 0U;
    uint32_t last = unicode_map_count;
    while (first < last) {
        const uint32_t middle = first + (last - first) / 2U;
        const uint8_t *entry =
            _binary_assets_unicode_to_glyph_bin_start + middle * 4U;
        const uint16_t value = read_le16(entry);
        if (value < codepoint) {
            first = middle + 1U;
        } else {
            last = middle;
        }
    }
    if (first >= unicode_map_count) {
        return FONT_INVALID_GLYPH;
    }
    const uint8_t *entry =
        _binary_assets_unicode_to_glyph_bin_start + first * 4U;
    if (read_le16(entry) != codepoint) {
        return FONT_INVALID_GLYPH;
    }
    return read_le16(entry + 2);
}

uint16_t font_glyph_gb2312(uint16_t code)
{
    uint32_t first = 0U;
    uint32_t last = gb_map_count;
    while (first < last) {
        const uint32_t middle = first + (last - first) / 2U;
        const uint8_t *entry =
            _binary_assets_gb2312_to_glyph_bin_start + middle * 4U;
        const uint16_t value = read_le16(entry);
        if (value < code) {
            first = middle + 1U;
        } else {
            last = middle;
        }
    }
    if (first >= gb_map_count) {
        return FONT_INVALID_GLYPH;
    }
    const uint8_t *entry =
        _binary_assets_gb2312_to_glyph_bin_start + first * 4U;
    if (read_le16(entry) != code) {
        return FONT_INVALID_GLYPH;
    }
    return read_le16(entry + 2);
}

const uint8_t *font_bitmap(uint16_t glyph_index)
{
    if (!info.ready || glyph_index >= info.glyph_count) {
        return NULL;
    }
    return glyph_data + (size_t)glyph_index * info.glyph_bytes;
}

uint8_t font_advance_half_units(uint16_t glyph_index)
{
    return glyph_index < 95U ? 1U : 2U;
}
