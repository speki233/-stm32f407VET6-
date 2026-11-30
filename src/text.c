#include "text.h"

size_t text_utf8_decode(
    const uint8_t *text, size_t length, uint32_t *codepoint)
{
    if (length == 0U) {
        *codepoint = 0U;
        return 0U;
    }
    const uint8_t first = text[0];
    if (first < 0x80U) {
        *codepoint = first;
        return 1U;
    }
    if ((first & 0xE0U) == 0xC0U && length >= 2U &&
        (text[1] & 0xC0U) == 0x80U) {
        const uint32_t value =
            ((uint32_t)(first & 0x1FU) << 6) | (text[1] & 0x3FU);
        if (value >= 0x80U) {
            *codepoint = value;
            return 2U;
        }
    } else if ((first & 0xF0U) == 0xE0U && length >= 3U &&
               (text[1] & 0xC0U) == 0x80U &&
               (text[2] & 0xC0U) == 0x80U) {
        const uint32_t value =
            ((uint32_t)(first & 0x0FU) << 12) |
            ((uint32_t)(text[1] & 0x3FU) << 6) |
            (text[2] & 0x3FU);
        if (value >= 0x800U && !(value >= 0xD800U && value <= 0xDFFFU)) {
            *codepoint = value;
            return 3U;
        }
    } else if ((first & 0xF8U) == 0xF0U && length >= 4U &&
               (text[1] & 0xC0U) == 0x80U &&
               (text[2] & 0xC0U) == 0x80U &&
               (text[3] & 0xC0U) == 0x80U) {
        const uint32_t value =
            ((uint32_t)(first & 0x07U) << 18) |
            ((uint32_t)(text[1] & 0x3FU) << 12) |
            ((uint32_t)(text[2] & 0x3FU) << 6) |
            (text[3] & 0x3FU);
        if (value >= 0x10000U && value <= 0x10FFFFU) {
            *codepoint = value;
            return 4U;
        }
    }

    *codepoint = 0xFFFDU;
    return 1U;
}

size_t text_utf8_from_cp(uint32_t codepoint, uint8_t out[4])
{
    if (codepoint <= 0x7FU) {
        out[0] = (uint8_t)codepoint;
        return 1U;
    }
    if (codepoint <= 0x7FFU) {
        out[0] = (uint8_t)(0xC0U | (codepoint >> 6));
        out[1] = (uint8_t)(0x80U | (codepoint & 0x3FU));
        return 2U;
    }
    if (codepoint >= 0xD800U && codepoint <= 0xDFFFU) {
        codepoint = 0xFFFDU;
    }
    if (codepoint <= 0xFFFFU) {
        out[0] = (uint8_t)(0xE0U | (codepoint >> 12));
        out[1] = (uint8_t)(0x80U | ((codepoint >> 6) & 0x3FU));
        out[2] = (uint8_t)(0x80U | (codepoint & 0x3FU));
        return 3U;
    }
    if (codepoint > 0x10FFFFU) {
        codepoint = 0xFFFDU;
        return text_utf8_from_cp(codepoint, out);
    }
    out[0] = (uint8_t)(0xF0U | (codepoint >> 18));
    out[1] = (uint8_t)(0x80U | ((codepoint >> 12) & 0x3FU));
    out[2] = (uint8_t)(0x80U | ((codepoint >> 6) & 0x3FU));
    out[3] = (uint8_t)(0x80U | (codepoint & 0x3FU));
    return 4U;
}

bool text_utf8_valid(const uint8_t *data, size_t length)
{
    size_t index = 0U;
    if (length >= 3U && data[0] == 0xEFU && data[1] == 0xBBU &&
        data[2] == 0xBFU) {
        index = 3U;
    }
    bool non_ascii = false;
    while (index < length) {
        uint32_t cp = 0U;
        const size_t used = text_utf8_decode(data + index, length - index, &cp);
        if (used == 0U || cp == 0xFFFDU) {
            const uint8_t first = data[index];
            size_t required = 1U;
            if ((first & 0xE0U) == 0xC0U) {
                required = 2U;
            } else if ((first & 0xF0U) == 0xE0U) {
                required = 3U;
            } else if ((first & 0xF8U) == 0xF0U) {
                required = 4U;
            }
            /* Encoding detection may end in the middle of a UTF-8 char. */
            if (required > length - index) {
                return true;
            }
            return false;
        }
        if (used > 1U) {
            non_ascii = true;
        }
        index += used;
    }
    return non_ascii || length > 0U;
}

static void append_byte(char *out, size_t out_size, size_t *used, uint8_t value)
{
    if (*used + 1U < out_size) {
        out[(*used)++] = (char)value;
    }
}

bool text_utf16le_to_utf8(
    const uint8_t *utf16, size_t units, char *out, size_t out_size)
{
    if (out_size == 0U) {
        return false;
    }
    size_t used = 0U;
    for (size_t i = 0U; i < units; ++i) {
        uint32_t cp =
            (uint32_t)utf16[i * 2U] | ((uint32_t)utf16[i * 2U + 1U] << 8);
        if (cp == 0U) {
            break;
        }
        if (cp >= 0xD800U && cp <= 0xDBFFU && i + 1U < units) {
            const uint32_t low =
                (uint32_t)utf16[(i + 1U) * 2U] |
                ((uint32_t)utf16[(i + 1U) * 2U + 1U] << 8);
            if (low >= 0xDC00U && low <= 0xDFFFU) {
                cp = 0x10000U + ((cp - 0xD800U) << 10) + (low - 0xDC00U);
                ++i;
            } else {
                cp = 0xFFFDU;
            }
        }
        uint8_t bytes[4];
        const size_t count = text_utf8_from_cp(cp, bytes);
        for (size_t j = 0U; j < count; ++j) {
            append_byte(out, out_size, &used, bytes[j]);
        }
    }
    out[used] = '\0';
    return used > 0U;
}
