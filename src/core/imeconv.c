/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/imeconv.h"

#include <string.h>

/* Bounded UTF-8 to UTF-16LE. The input is the adapter's seed text; invalid
 * bytes become U+FFFD and a value that does not fit is cut at a code-point
 * boundary. */
void imeconv_utf8_to_utf16(const char *src, uint16_t *dst, size_t cap)
{
    size_t out = 0;
    const unsigned char *p;

    if (dst == NULL || cap == 0)
        return;

    dst[0] = 0;
    if (src == NULL)
        return;

    p = (const unsigned char *)src;
    while (*p != 0 && out + 1 < cap) {
        uint32_t code;
        size_t need;

        if (*p < 0x80) {
            code = *p;
            need = 1;
        } else if ((*p & 0xE0) == 0xC0) {
            code = (uint32_t)(*p & 0x1Fu);
            need = 2;
        } else if ((*p & 0xF0) == 0xE0) {
            code = (uint32_t)(*p & 0x0Fu);
            need = 3;
        } else if ((*p & 0xF8) == 0xF0) {
            code = (uint32_t)(*p & 0x07u);
            need = 4;
        } else {
            code = 0xFFFD;
            need = 1;
        }

        if (need > 1) {
            size_t i;
            for (i = 1; i < need; ++i) {
                if ((p[i] & 0xC0) != 0x80) {
                    code = 0xFFFD;
                    need = 1;
                    break;
                }
                code = (code << 6) | (uint32_t)(p[i] & 0x3Fu);
            }
        }

        if ((need == 2 && code < 0x80) || (need == 3 && code < 0x800) ||
            (need == 4 && (code < 0x10000 || code > 0x10FFFF)) ||
            (code >= 0xD800 && code <= 0xDFFF))
            code = 0xFFFD;

        p += need;

        if (code >= 0x10000) {
            if (out + 2 >= cap)
                break;
            code -= 0x10000;
            dst[out++] = (uint16_t)(0xD800 + (code >> 10));
            dst[out++] = (uint16_t)(0xDC00 + (code & 0x3FF));
        } else {
            dst[out++] = (uint16_t)code;
        }
    }

    dst[out] = 0;
}

size_t imeconv_utf16_to_utf8(const uint16_t *src, char *dst, size_t cap,
                             int *truncated)
{
    size_t out = 0;

    if (truncated != NULL)
        *truncated = 0;
    if (dst == NULL || cap == 0) {
        if (truncated != NULL && src != NULL && src[0] != 0)
            *truncated = 1;
        return 0;
    }

    dst[0] = '\0';
    if (src == NULL)
        return 0;

    for (size_t i = 0; src[i] != 0; ++i) {
        uint32_t code = src[i];

        if (code >= 0xD800 && code <= 0xDBFF && src[i + 1] >= 0xDC00 &&
            src[i + 1] <= 0xDFFF) {
            code = 0x10000 + ((code - 0xD800) << 10) +
                   ((uint32_t)src[++i] - 0xDC00);
        } else if (code >= 0xD800 && code <= 0xDFFF) {
            code = 0xFFFD;
        }

        unsigned char encoded[4];
        size_t len;

        if (code < 0x80) {
            encoded[0] = (unsigned char)code;
            len = 1;
        } else if (code < 0x800) {
            encoded[0] = (unsigned char)(0xC0 | (code >> 6));
            encoded[1] = (unsigned char)(0x80 | (code & 0x3F));
            len = 2;
        } else if (code < 0x10000) {
            encoded[0] = (unsigned char)(0xE0 | (code >> 12));
            encoded[1] = (unsigned char)(0x80 | ((code >> 6) & 0x3F));
            encoded[2] = (unsigned char)(0x80 | (code & 0x3F));
            len = 3;
        } else {
            encoded[0] = (unsigned char)(0xF0 | (code >> 18));
            encoded[1] = (unsigned char)(0x80 | ((code >> 12) & 0x3F));
            encoded[2] = (unsigned char)(0x80 | ((code >> 6) & 0x3F));
            encoded[3] = (unsigned char)(0x80 | (code & 0x3F));
            len = 4;
        }

        if (out + len + 1 > cap) {
            if (truncated != NULL)
                *truncated = 1;
            break;
        }

        memcpy(dst + out, encoded, len);
        out += len;
    }

    dst[out] = '\0';
    return out;
}
