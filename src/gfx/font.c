/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Portions adapted from COCKPIT, Copyright (c) 2026 ghostmeson,
 * licensed under the MIT License. See LICENSES/COCKPIT-MIT.txt.
 */

#include "gfx/font.h"

#include <stddef.h>
#include <string.h>

#include "gfx/draw.h"
#include "gfx/font_spleen.h"

/*
 * Adapted from COCKPIT (MIT). See docs/THIRD_PARTY.md.
 *
 * Rows are 5-bit, bit 4 is the leftmost column. Latin uppercase, digits, and
 * the punctuation the HUD actually uses.
 */

typedef struct {
    char ch;
    uint8_t rows[FONT_GLYPH_H];
} Glyph;

static const Glyph GLYPHS[] = {
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},

    {'0', {0x0E, 0x13, 0x15, 0x15, 0x15, 0x19, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},

    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04}},
    {'%', {0x19, 0x1A, 0x02, 0x04, 0x08, 0x0B, 0x13}},
    {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {',', {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}},
    {'&', {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}},
    {'[', {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}},
    {']', {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
    {'|', {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
};

static FontTraceFn s_trace;

void font_set_trace(FontTraceFn fn)
{
    s_trace = fn;
}

static const uint8_t *lookup(char ch)
{
    if (ch >= 'a' && ch <= 'z')
        ch = (char)(ch - 'a' + 'A');

    for (size_t i = 0; i < sizeof(GLYPHS) / sizeof(GLYPHS[0]); ++i) {
        if (GLYPHS[i].ch == ch)
            return GLYPHS[i].rows;
    }
    return NULL;
}

static int emit_glyph(const uint8_t *rows, float x, float y, float px,
                      Rect *out, int max, int n)
{
    for (int row = 0; row < FONT_GLYPH_H; ++row) {
        uint8_t bits = rows[row];
        int col = 0;

        while (col < FONT_GLYPH_W) {
            uint32_t mask = 1u << (FONT_GLYPH_W - 1 - col);

            if ((bits & mask) == 0) {
                ++col;
                continue;
            }

            int start = col;
            while (col < FONT_GLYPH_W &&
                   (bits & (1u << (FONT_GLYPH_W - 1 - col))))
                ++col;

            if (n < max && out != NULL) {
                out[n].x = x + (float)start * px;
                out[n].y = y + (float)row * px;
                out[n].w = (float)(col - start) * px;
                out[n].h = px;
            }

            ++n;
        }
    }

    return n;
}

static void draw_glyph(const uint8_t *rows, float x, float y, float px,
                       uint32_t c)
{
    Rect runs[FONT_MAX_RUNS];
    int n = emit_glyph(rows, x, y, px, runs, FONT_MAX_RUNS, 0);

    if (n > FONT_MAX_RUNS)
        n = FONT_MAX_RUNS;

    draw_rects(runs, n, c);
}

void font_text_tracked(const char *s, float x, float y, float px, uint32_t c,
                       float extra)
{
    if (s == NULL || px <= 0.0f)
        return;

    if (s_trace != NULL)
        s_trace(s, x, y, px, c, FONT_STENCIL);

    float cx = x;
    for (const char *p = s; *p != '\0'; ++p) {
        const uint8_t *rows = lookup(*p);
        if (rows != NULL)
            draw_glyph(rows, cx, y, px, c);
        cx += (float)FONT_ADVANCE * px + extra;
    }
}

/* --- The reading face ---------------------------------------------------- */

/*
 * The reading face is only used at the 1.5 step, and R5 fixes the tofu box in
 * that step's pixels. Scale it with px so a future larger step stays
 * proportional; at 1.5 the box is exactly 7x10 px with a 1 px stroke.
 */
#define FONT_SPLEEN_STEP 1.5f
#define FONT_CP_INVALID 0xFFFFFFFFu

static int is_continuation(unsigned char b)
{
    return (b & 0xC0u) == 0x80u;
}

/*
 * Decode one UTF-8 codepoint. Invalid, overlong, surrogate, out-of-range, and
 * truncated sequences consume one byte and report FONT_CP_INVALID, so a bad
 * byte draws one tofu box instead of a silent cell per byte.
 */
static size_t utf8_next(const char *s, uint32_t *cp)
{
    const unsigned char *p = (const unsigned char *)s;
    unsigned char b0 = p[0];

    if (b0 < 0x80u) {
        *cp = b0;
        return 1;
    }

    if (b0 >= 0xC2u && b0 <= 0xDFu) {
        if (is_continuation(p[1])) {
            *cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(p[1] & 0x3Fu);
            return 2;
        }
    } else if (b0 >= 0xE0u && b0 <= 0xEFu) {
        if (is_continuation(p[1]) && is_continuation(p[2])) {
            uint32_t v = ((uint32_t)(b0 & 0x0Fu) << 12) |
                         ((uint32_t)(p[1] & 0x3Fu) << 6) |
                         (uint32_t)(p[2] & 0x3Fu);
            if (v >= 0x800u && (v < 0xD800u || v > 0xDFFFu)) {
                *cp = v;
                return 3;
            }
        }
    } else if (b0 >= 0xF0u && b0 <= 0xF4u) {
        if (is_continuation(p[1]) && is_continuation(p[2]) &&
            is_continuation(p[3])) {
            uint32_t v = ((uint32_t)(b0 & 0x07u) << 18) |
                         ((uint32_t)(p[1] & 0x3Fu) << 12) |
                         ((uint32_t)(p[2] & 0x3Fu) << 6) |
                         (uint32_t)(p[3] & 0x3Fu);
            if (v >= 0x10000u && v <= 0x10FFFFu) {
                *cp = v;
                return 4;
            }
        }
    }

    *cp = FONT_CP_INVALID;
    return 1;
}

static void spleen_glyph(const uint8_t *rows, float x, float y, float px,
                         uint32_t c)
{
    Rect runs[FONT_SPLEEN_MAX_RUNS];
    int n = 0;

    for (int row = 0; row < FONT_SPLEEN_ROWS; ++row) {
        uint8_t bits = rows[row];
        int col = 0;

        while (col < FONT_SPLEEN_ADVANCE) {
            uint32_t mask = 1u << (FONT_SPLEEN_ADVANCE - 1 - col);

            if ((bits & mask) == 0) {
                ++col;
                continue;
            }

            int start = col;
            while (col < FONT_SPLEEN_ADVANCE &&
                   (bits & (1u << (FONT_SPLEEN_ADVANCE - 1 - col))))
                ++col;

            if (n < FONT_SPLEEN_MAX_RUNS) {
                runs[n].x = x + (float)start * px;
                runs[n].y = y + (float)row * px;
                runs[n].w = (float)(col - start) * px;
                runs[n].h = px;
            }
            ++n;
        }
    }

    if (n > FONT_SPLEEN_MAX_RUNS)
        n = FONT_SPLEEN_MAX_RUNS;

    draw_rects(runs, n, c);
}

/* One hollow box per unsupported codepoint, inset in the 9 px cell (R5). */
static void tofu_box(float x, float y, float px, uint32_t c)
{
    float scale = px / FONT_SPLEEN_STEP;
    float left = x + 1.0f * scale;
    float top = y + 2.5f * scale;
    float w = 7.0f * scale;
    float h = 10.0f * scale;
    float stroke = 1.0f * scale;

    Rect runs[4] = {
        {left, top, w, stroke},
        {left, top + h - stroke, w, stroke},
        {left, top, stroke, h},
        {left + w - stroke, top, stroke, h},
    };

    draw_rects(runs, 4, c);
}

static void spleen_text(const char *s, float x, float y, float px, uint32_t c)
{
    float cx = x;

    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        size_t len = utf8_next(p, &cp);
        const uint8_t *rows = font_spleen_lookup(cp);

        if (rows != NULL)
            spleen_glyph(rows, cx, y, px, c);
        else
            tofu_box(cx, y, px, c);

        cx += (float)FONT_SPLEEN_ADVANCE * px;
        p += len;
    }
}

static void stencil_text(const char *s, float x, float y, float px, uint32_t c)
{
    float cx = x;

    for (const char *p = s; *p != '\0'; ++p) {
        const uint8_t *rows = lookup(*p);
        if (rows != NULL)
            draw_glyph(rows, cx, y, px, c);
        cx += (float)FONT_ADVANCE * px;
    }
}

void font_text_face(FontFace face, const char *s, float x, float y, float px,
                    uint32_t c)
{
    if (s == NULL || px <= 0.0f)
        return;

    if (s_trace != NULL)
        s_trace(s, x, y, px, c, face);

    if (face == FONT_SPLEEN)
        spleen_text(s, x, y, px, c);
    else
        stencil_text(s, x, y, px, c);
}

void font_text(const char *s, float x, float y, float px, uint32_t c)
{
    font_text_face(FONT_STENCIL, s, x, y, px, c);
}

static float font_width_tracked(const char *s, float px, float extra)
{
    if (s == NULL || px <= 0.0f)
        return 0.0f;

    size_t n = strlen(s);
    if (n == 0)
        return 0.0f;

    return ((float)n * ((float)FONT_ADVANCE * px + extra)) - px - extra;
}

float font_width(const char *s, float px)
{
    return font_width_tracked(s, px, 0.0f);
}

void font_text_right(const char *s, float x_right, float y, float px,
                     uint32_t c)
{
    font_text(s, x_right - font_width(s, px), y, px, c);
}

void font_text_right_face(FontFace face, const char *s, float x_right, float y,
                          float px, uint32_t c)
{
    font_text_face(face, s, x_right - font_width_face(face, s, px), y, px, c);
}

float font_width_face(FontFace face, const char *s, float px)
{
    if (s == NULL || px <= 0.0f)
        return 0.0f;

    if (face != FONT_SPLEEN)
        return font_width(s, px);

    size_t n = 0;
    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        p += utf8_next(p, &cp);
        ++n;
    }

    return (float)n * (float)FONT_SPLEEN_ADVANCE * px;
}

float font_advance_face(FontFace face, float px)
{
    if (px <= 0.0f)
        return 0.0f;

    if (face == FONT_SPLEEN)
        return (float)FONT_SPLEEN_ADVANCE * px;
    return (float)FONT_ADVANCE * px;
}

void font_text_face_baseline(FontFace face, const char *s, float x,
                             float baseline, float px, uint32_t c)
{
    float ascent = (face == FONT_SPLEEN) ? (float)FONT_SPLEEN_ASCENT
                                         : (float)FONT_GLYPH_H;

    font_text_face(face, s, x, baseline - ascent * px, px, c);
}

void font_fit(const char *s, float px, float max_w, char *out, size_t out_n)
{
    if (out == NULL || out_n == 0)
        return;

    out[0] = '\0';
    if (s == NULL || px <= 0.0f || max_w <= 0.0f || out_n < 3)
        return;

    if (font_width(s, px) <= max_w) {
        strncpy(out, s, out_n - 1);
        out[out_n - 1] = '\0';
        return;
    }

    float cell = (float)FONT_ADVANCE * px;
    float ellipsis = (float)(2 * FONT_ADVANCE - 1) * px;
    if (ellipsis > max_w)
        return;

    int cells = (int)((max_w + px) / cell);
    int keep = cells - 2;
    if (keep < 0)
        keep = 0;

    size_t len = strlen(s);
    if ((size_t)keep > len)
        keep = (int)len;

    if ((size_t)keep + 3 > out_n)
        keep = (int)out_n - 3;
    if (keep < 0)
        keep = 0;

    memcpy(out, s, (size_t)keep);
    memcpy(out + keep, "..", 2);
    out[keep + 2] = '\0';
}

void font_fit_face(FontFace face, const char *s, float px, float max_w,
                   char *out, size_t out_n)
{
    if (face != FONT_SPLEEN) {
        font_fit(s, px, max_w, out, out_n);
        return;
    }

    if (out == NULL || out_n == 0)
        return;

    out[0] = '\0';
    if (s == NULL || px <= 0.0f || max_w <= 0.0f || out_n < 3)
        return;

    size_t len = strlen(s);
    if (font_width_face(FONT_SPLEEN, s, px) <= max_w && len + 1 <= out_n) {
        memcpy(out, s, len + 1);
        return;
    }

    float cell = (float)FONT_SPLEEN_ADVANCE * px;
    float ellipsis = 2.0f * cell;
    if (ellipsis > max_w)
        return;

    /* No last-cell correction: every codepoint fills one cell at 1.5. */
    int cells = (int)(max_w / cell + 0.001f);
    int keep = cells - 2;
    if (keep < 0)
        keep = 0;

    size_t used = 0;
    int kept = 0;
    for (const char *p = s; *p != '\0' && kept < keep;) {
        uint32_t cp;
        size_t n = utf8_next(p, &cp);

        if (used + n + 3 > out_n)
            break;
        memcpy(out + used, p, n);
        used += n;
        p += n;
        ++kept;
    }

    out[used] = '.';
    out[used + 1] = '.';
    out[used + 2] = '\0';
}
