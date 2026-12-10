/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Portions adapted from COCKPIT, Copyright (c) 2026 ghostmeson,
 * licensed under the MIT License. See LICENSES/COCKPIT-MIT.txt.
 */

#include "gfx/font.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "gfx/draw.h"
#include "gfx/theme.h"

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

static const uint8_t *lookup_exact(char ch)
{
    for (size_t i = 0; i < sizeof(GLYPHS) / sizeof(GLYPHS[0]); ++i) {
        if (GLYPHS[i].ch == ch)
            return GLYPHS[i].rows;
    }
    return NULL;
}

static const uint8_t *lookup(char ch)
{
    if (ch >= 'a' && ch <= 'z')
        ch = (char)(ch - 'a' + 'A');
    return lookup_exact(ch);
}

static int emit_glyph(const uint8_t *rows, int row_count, int cols, float x,
                      float y, float px, Rect *out, int max, int n)
{
    for (int row = 0; row < row_count; ++row) {
        uint8_t bits = rows[row];
        int col = 0;

        while (col < cols) {
            uint32_t mask = 1u << (cols - 1 - col);

            if ((bits & mask) == 0) {
                ++col;
                continue;
            }

            int start = col;
            while (col < cols && (bits & (1u << (cols - 1 - col))))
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
    int n = emit_glyph(rows, FONT_GLYPH_H, FONT_GLYPH_W, x, y, px, runs,
                       FONT_MAX_RUNS, 0);

    if (n > FONT_MAX_RUNS)
        n = FONT_MAX_RUNS;

    draw_rects(runs, n, c);
}

static void stencil_run(const char *s, float x, float y, float px,
                        uint32_t c, float extra)
{
    float cx = x;

    for (const char *p = s; *p != '\0'; ++p) {
        const uint8_t *rows = lookup(*p);
        if (rows != NULL)
            draw_glyph(rows, cx, y, px, c);
        cx += (float)FONT_ADVANCE * px + extra;
    }
}

void font_text_tracked(const char *s, float x, float y, float px, uint32_t c,
                       float extra)
{
    if (s == NULL || px <= 0.0f)
        return;

    if (s_trace != NULL)
        s_trace(s, x, y, px, c, FONT_STENCIL, -1, extra);

    stencil_run(s, x, y, px, c, extra);
}

/* --- The reading face ---------------------------------------------------- */

/* The design's reading step; R5 fixes the tofu box in its pixels. */
#define FALLBACK_BOX_STEP 1.5f
#define FONT_CP_INVALID 0xFFFFFFFFu

#define TOFU_INSET_X 1.0f
#define TOFU_TOP 2.5f
#define TOFU_W 7.0f
#define TOFU_H 10.0f
#define TOFU_STROKE 1.0f

static int is_continuation(unsigned char b)
{
    return (b & 0xC0u) == 0x80u;
}

/* Invalid, overlong, surrogate, out-of-range, and truncated sequences consume
 * one byte and report FONT_CP_INVALID. */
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

static void stencil_text(const char *s, float x, float y, float px,
                         uint32_t c)
{
    stencil_run(s, x, y, px, c, 0.0f);
}

void font_text_face(FontFace face, const char *s, float x, float y, float px,
                    uint32_t c)
{
    if (s == NULL || px <= 0.0f)
        return;

    if (s_trace != NULL)
        s_trace(s, x, y, px, c, face, -1, 0.0f);

    (void)face;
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

float font_wordmark_width(const char *text, float px)
{
    return font_width(text, px);
}

float font_width(const char *s, float px)
{
    return font_width_tracked(s, px, 0.0f);
}

void font_text_right(const char *s, float x_right, float y, float px,
                     uint32_t c)
{
    font_text_right_face(FONT_STENCIL, s, x_right, y, px, c);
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

    (void)face;
    return font_width(s, px);
}

float font_advance_face(FontFace face, float px)
{
    if (px <= 0.0f)
        return 0.0f;

    (void)face;
    return (float)FONT_ADVANCE * px;
}

void font_text_face_baseline(FontFace face, const char *s, float x,
                             float baseline, float px, uint32_t c)
{
    (void)face;
    font_text_face(FONT_STENCIL, s, x, baseline - (float)FONT_GLYPH_H * px,
                   px, c);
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
    (void)face;
    font_fit(s, px, max_w, out, out_n);
}

/* --- The D113 role API --------------------------------------------------- */

static size_t utf8_put(char out[5], uint32_t cp)
{
    if (cp < 0x80u) {
        out[0] = (char)cp;
        out[1] = '\0';
        return 1;
    }
    if (cp < 0x800u) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        out[2] = '\0';
        return 2;
    }
    if (cp < 0x10000u) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        out[3] = '\0';
        return 3;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    out[4] = '\0';
    return 4;
}

static int role_is_system(const TypeSpec *spec)
{
    return spec->face == FONT_SYSTEM && draw_text_ready();
}

static float role_draw_px(const TypeSpec *spec)
{
    if (role_is_system(spec))
        return spec->px;
    return spec->face == FONT_SYSTEM ? spec->fallback_px : spec->px;
}

static float role_draw_ascent(const TypeSpec *spec)
{
    if (role_is_system(spec))
        return draw_text_native_ascent();
    return (float)FONT_GLYPH_H * role_draw_px(spec);
}

static float role_ascent(TextRole role)
{
    const TypeSpec *spec = type_spec(role);

    if (spec == NULL)
        return 0.0f;
    return role_draw_ascent(spec);
}

static void tofu_box_role(float x, float y, float px, uint32_t c)
{
    float s = px / 18.0f;

    if (s < 0.5f)
        s = 0.5f;
    float left = x + 1.0f * s;
    float top = y + 2.5f * s;
    float w = 7.0f * s;
    float h = 10.0f * s;
    float stroke = 1.0f * s;
    Rect runs[4] = {
        {left, top, w, stroke},
        {left, top + h - stroke, w, stroke},
        {left, top, stroke, h},
        {left + w - stroke, top, stroke, h},
    };

    if (stroke < 1.0f)
        stroke = 1.0f;
    runs[0].h = stroke;
    runs[1].h = stroke;
    runs[2].w = stroke;
    runs[3].w = stroke;
    draw_rects(runs, 4, c);
}

static void tofu_box_stencil(float x, float y, float px, uint32_t c)
{
    float scale = px / FALLBACK_BOX_STEP;
    float left = x + TOFU_INSET_X * scale;
    float top = y + TOFU_TOP * scale;
    float w = TOFU_W * scale;
    float h = TOFU_H * scale;
    float stroke = TOFU_STROKE * scale;

    Rect runs[4] = {
        {left, top, w, stroke},
        {left, top + h - stroke, w, stroke},
        {left, top, stroke, h},
        {left + w - stroke, top, stroke, h},
    };

    draw_rects(runs, 4, c);
}

/*
 * The advance the role draw uses for one codepoint. A codepoint the face
 * refuses draws a box and advances by `M`, so measurement and drawing agree.
 */
static float system_advance(float px, uint32_t cp)
{
    float advance = draw_text_codepoint_width(px, cp);

    if (advance <= 0.0f)
        advance = draw_text_codepoint_width(px, 'M');
    if (advance <= 0.0f)
        advance = px;
    return advance;
}

static void role_system_text(const TypeSpec *spec, const char *s, float x,
                             float y, uint32_t c, float track)
{
    float pen = x;
    float baseline = y + role_draw_ascent(spec);
    float px = spec->px;

    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        char buf[5];
        size_t len = utf8_next(p, &cp);
        float advance;

        if (cp == FONT_CP_INVALID) {
            tofu_box_role(pen, y, px, c);
            advance = system_advance(px, 'M');
        } else {
            advance = draw_text_codepoint_width(px, cp);
            if (advance <= 0.0f) {
                tofu_box_role(pen, y, px, c);
                advance = system_advance(px, 'M');
            } else {
                utf8_put(buf, cp);
                draw_text(pen, baseline, px, c, buf);
            }
        }
        pen += advance + track;
        p += len;
    }
}

static void role_stencil_text(const char *s, float x, float y, float px,
                              uint32_t c, float track)
{
    float pen = x;

    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        size_t len = utf8_next(p, &cp);
        const uint8_t *rows = NULL;

        if (cp < 0x80u)
            rows = lookup((char)cp);
        if (rows != NULL)
            draw_glyph(rows, pen, y, px, c);
        else
            tofu_box_stencil(pen, y, px, c);
        pen += (float)FONT_ADVANCE * px + track;
        p += len;
    }
}

void font_text_role(TextRole role, const char *s, float x, float y,
                    uint32_t c, float track)
{
    const TypeSpec *spec = type_spec(role);
    int system;

    if (spec == NULL || s == NULL || s[0] == '\0')
        return;
    system = role_is_system(spec);
    if (s_trace != NULL)
        s_trace(s, x, y, role_draw_px(spec), c,
                system ? FONT_SYSTEM : FONT_STENCIL, (int)role, track);
    if (system)
        role_system_text(spec, s, x, y, c, track);
    else
        role_stencil_text(s, x, y, role_draw_px(spec), c, track);
}

void font_text_role_right(TextRole role, const char *s, float x_right, float y,
                          uint32_t c, float track)
{
    font_text_role(role, s, x_right - font_width_role(role, s, track), y, c,
                   track);
}

void font_text_role_baseline(TextRole role, const char *s, float x,
                             float baseline, uint32_t c, float track)
{
    font_text_role(role, s, x, baseline - role_ascent(role), c, track);
}

float font_width_role(TextRole role, const char *s, float track)
{
    const TypeSpec *spec = type_spec(role);
    size_t cells = 0;
    float w = 0.0f;

    if (spec == NULL || s == NULL || s[0] == '\0')
        return 0.0f;
    if (role_is_system(spec)) {
        for (const char *p = s; *p != '\0';) {
            uint32_t cp;
            p += utf8_next(p, &cp);
            w += system_advance(spec->px, cp);
            ++cells;
        }
        if (cells == 0)
            return 0.0f;
        return w + track * (float)(cells - 1);
    }
    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        p += utf8_next(p, &cp);
        ++cells;
    }
    if (cells == 0)
        return 0.0f;
    {
        float px = role_draw_px(spec);
        w = (float)cells * (float)FONT_ADVANCE * px - px;
        return w + track * (float)(cells - 1);
    }
}

float font_advance_role(TextRole role)
{
    const TypeSpec *spec = type_spec(role);

    if (spec == NULL)
        return 0.0f;
    if (role_is_system(spec))
        return system_advance(spec->px, 'M');
    return (float)FONT_ADVANCE * role_draw_px(spec);
}

float font_height_role(TextRole role)
{
    const TypeSpec *spec = type_spec(role);

    if (spec == NULL)
        return 0.0f;
    if (role_is_system(spec))
        return draw_text_native_height();
    return (float)FONT_GLYPH_H * role_draw_px(spec);
}

float font_ascent_role(TextRole role)
{
    const TypeSpec *spec = type_spec(role);

    if (spec == NULL)
        return 0.0f;
    return role_draw_ascent(spec);
}

void font_fit_role(TextRole role, const char *s, float max_w, char *out,
                   size_t out_n, float track)
{
    const TypeSpec *spec = type_spec(role);
    char candidate[256];

    if (spec == NULL || out == NULL || out_n == 0)
        return;
    out[0] = '\0';
    if (s == NULL || max_w <= 0.0f || out_n < 3)
        return;
    if (font_width_role(role, s, track) <= max_w) {
        strncpy(out, s, out_n - 1);
        out[out_n - 1] = '\0';
        return;
    }

    size_t used = 0;
    candidate[0] = '\0';
    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        size_t len = utf8_next(p, &cp);
        char next[256];

        if (used + len + 3 > sizeof(candidate) || used + len + 3 > out_n)
            break;
        memcpy(next, candidate, used);
        memcpy(next + used, p, len);
        next[used + len] = '\0';
        strncat(next, "..", sizeof(next) - strlen(next) - 1);
        if (font_width_role(role, next, track) > max_w)
            break;
        memcpy(candidate, next, strlen(next) + 1);
        used += len;
        p += len;
    }
    memcpy(out, candidate, used);
    out[used] = '.';
    out[used + 1] = '.';
    out[used + 2] = '\0';
}

/* KTD4: the mirror fit keeps the tail, so a path's leaf stays visible. The
 * scan walks backward over whole UTF-8 code points and stops at the longest
 * tail that, prefixed with `..`, still fits. */
void font_fit_role_start(TextRole role, const char *s, float max_w, char *out,
                         size_t out_n, float track)
{
    const TypeSpec *spec = type_spec(role);
    size_t len;
    size_t limit;
    size_t start;
    size_t best_start = 0;
    int any = 0;
    char candidate[256];

    if (spec == NULL || out == NULL || out_n == 0)
        return;
    out[0] = '\0';
    if (s == NULL || max_w <= 0.0f || out_n < 3)
        return;
    if (font_width_role(role, s, track) <= max_w) {
        strncpy(out, s, out_n - 1);
        out[out_n - 1] = '\0';
        return;
    }

    len = strlen(s);
    limit = out_n - 3;
    if (limit > sizeof(candidate) - 3)
        limit = sizeof(candidate) - 3;

    start = len;
    for (;;) {
        size_t used = len - start;

        if (used > limit)
            break;
        memcpy(candidate, "..", 2);
        memcpy(candidate + 2, s + start, used);
        candidate[2 + used] = '\0';
        if (font_width_role(role, candidate, track) > max_w)
            break;
        best_start = start;
        any = 1;
        if (start == 0)
            break;
        --start;
        while (start > 0 && is_continuation((unsigned char)s[start]))
            --start;
    }

    if (!any) {
        out[0] = '.';
        out[1] = '.';
        out[2] = '\0';
        return;
    }

    memcpy(out, "..", 2);
    memcpy(out + 2, s + best_start, len - best_start);
    out[2 + (len - best_start)] = '\0';
}

/* U6/R14: one whole-line run for the wrap. It writes the words that fit and
 * returns the start of the first word that did not; a single word wider than
 * the line is fitted so the caller can never loop forever. */
static int wrap_line(TextRole role, const char *s, float max_w, float track,
                     char *out, size_t out_n, const char **rest)
{
    const char *p = s;
    int any = 0;

    out[0] = '\0';
    for (;;) {
        char cand[256];
        char word[256];
        size_t len;

        while (*p == ' ')
            ++p;
        if (*p == '\0') {
            *rest = p;
            return any;
        }

        len = strcspn(p, " ");
        if (len >= sizeof(word))
            len = sizeof(word) - 1;
        snprintf(word, sizeof(word), "%.*s", (int)len, p);

        if (any)
            snprintf(cand, sizeof(cand), "%s %s", out, word);
        else
            snprintf(cand, sizeof(cand), "%s", word);

        if (font_width_role(role, cand, track) > max_w) {
            if (!any) {
                font_fit_role(role, word, max_w, out, out_n, track);
                p += len;
                *rest = p;
                return 1;
            }
            *rest = p;
            return 1;
        }

        snprintf(out, out_n, "%s", cand);
        any = 1;
        p += len;
    }
}

/* Drop whole words until the appended `..` fits; a lone over-wide word keeps
 * the role fit, which is the only place a word may be cut. */
static void wrap_ellipsis(TextRole role, float max_w, float track,
                          char *line, size_t line_n, const char *rest)
{
    char cand[256];

    if (line[0] == '\0') {
        if (rest != NULL)
            font_fit_role(role, rest, max_w, line, line_n, track);
        return;
    }

    for (;;) {
        char *space;

        snprintf(cand, sizeof(cand), "%s..", line);
        if (font_width_role(role, cand, track) <= max_w) {
            snprintf(line, line_n, "%s", cand);
            return;
        }
        space = strrchr(line, ' ');
        if (space == NULL) {
            font_fit_role(role, line, max_w, line, line_n, track);
            return;
        }
        *space = '\0';
    }
}

int font_wrap_role(TextRole role, const char *s, float max_w, char *line1,
                   size_t line1_n, char *line2, size_t line2_n, float track)
{
    const char *rest = NULL;
    const char *rest2 = NULL;

    if (line1 == NULL || line1_n == 0)
        return 0;
    line1[0] = '\0';
    if (line2 != NULL && line2_n > 0)
        line2[0] = '\0';
    if (s == NULL || s[0] == '\0' || max_w <= 0.0f)
        return 0;

    if (font_width_role(role, s, track) <= max_w) {
        strncpy(line1, s, line1_n - 1);
        line1[line1_n - 1] = '\0';
        return 1;
    }

    if (!wrap_line(role, s, max_w, track, line1, line1_n, &rest))
        return 0;
    if (rest == NULL || *rest == '\0' || line2 == NULL || line2_n == 0)
        return 1;

    (void)wrap_line(role, rest, max_w, track, line2, line2_n, &rest2);
    if (rest2 != NULL && *rest2 != '\0')
        wrap_ellipsis(role, max_w, track, line2, line2_n, rest2);
    return 2;
}

int font_stencil_supports_exact(const char *s)
{
    if (s == NULL)
        return 1;
    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        size_t len = utf8_next(p, &cp);

        if (cp == FONT_CP_INVALID || cp >= 0x80u ||
            lookup_exact((char)cp) == NULL)
            return 0;
        p += len;
    }
    return 1;
}

void font_text_runtime(TextRole role, const char *s, float x, float baseline,
                       uint32_t c, float track)
{
    if (type_spec(role) == NULL || s == NULL || s[0] == '\0')
        return;
    if (font_stencil_supports_exact(s))
        font_text_role_baseline(role, s, x, baseline, c, track);
    else
        font_text_role_baseline(TEXT_READING, s, x, baseline, c, track);
}

void font_text_runtime_right(TextRole role, const char *s, float x_right,
                             float baseline, uint32_t c, float track)
{
    font_text_runtime(role, s, x_right - font_width_runtime(role, s, track),
                      baseline, c, track);
}

float font_width_runtime(TextRole role, const char *s, float track)
{
    if (type_spec(role) == NULL)
        return 0.0f;
    if (font_stencil_supports_exact(s))
        return font_width_role(role, s, track);
    return font_width_role(TEXT_READING, s, track);
}

void font_fit_runtime(TextRole role, const char *s, float max_w, char *out,
                      size_t out_n, float track)
{
    if (type_spec(role) == NULL) {
        if (out != NULL && out_n > 0)
            out[0] = '\0';
        return;
    }
    if (font_stencil_supports_exact(s))
        font_fit_role(role, s, max_w, out, out_n, track);
    else
        font_fit_role(TEXT_READING, s, max_w, out, out_n, track);
}

void font_text_runtime_fit(TextRole role, const char *s, float max_w,
                           char *out, size_t out_n, float x, float baseline,
                           uint32_t c, float track)
{
    TextRole draw_role;

    if (type_spec(role) == NULL || out == NULL || out_n == 0)
        return;
    draw_role = font_stencil_supports_exact(s) ? role : TEXT_READING;
    font_fit_role(draw_role, s, max_w, out, out_n, track);
    font_text_role_baseline(draw_role, out, x, baseline, c, track);
}

void font_stencil_text(const char *s, float x, float y, float px, uint32_t c)
{
    if (s == NULL || px <= 0.0f)
        return;
    if (s_trace != NULL)
        s_trace(s, x, y, px, c, FONT_STENCIL, -1, 0.0f);
    stencil_run(s, x, y, px, c, 0.0f);
}

void font_wordmark(const char *s, float x, float y, uint32_t c)
{
    font_stencil_text(s, x, y, PX_HERO, c);
}
