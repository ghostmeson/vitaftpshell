/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Portions adapted from COCKPIT, Copyright (c) 2026 ghostmeson,
 * licensed under the MIT License. See LICENSES/COCKPIT-MIT.txt.
 */

#include "gfx/draw.h"

#include <math.h>
#include <stddef.h>

#include <vita2d.h>

/*
 * Adapted from COCKPIT (MIT). This is the only file that includes vita2d.h.
 * See docs/THIRD_PARTY.md.
 */

static vita2d_pgf *s_pgf;
static int s_text_ready;
static int s_text_ready_override = -1;

int draw_init(void)
{
    vita2d_init();
    vita2d_set_clear_color(0xFF000000u); /* C_FIELD; theme.h includes us. */
    (void)draw_text_init();
    return 1;
}

void draw_shutdown(void)
{
    draw_text_shutdown();
    vita2d_fini();
}

int draw_text_init(void)
{
    s_pgf = vita2d_load_default_pgf();
    s_text_ready = s_pgf != NULL;
    s_text_ready_override = -1;
    return s_text_ready;
}

void draw_text_shutdown(void)
{
    if (s_pgf != NULL)
        vita2d_free_pgf(s_pgf);
    s_pgf = NULL;
    s_text_ready = 0;
    s_text_ready_override = -1;
}

int draw_text_ready(void)
{
    return s_text_ready_override >= 0 ? s_text_ready_override : s_text_ready;
}

void draw_text_set_ready_for_test(int ready)
{
    s_text_ready_override = ready < 0 ? -1 : (ready ? 1 : 0);
}

float draw_text_native_height(void)
{
    if (s_pgf == NULL)
        return 0.0f;
    return (float)vita2d_pgf_text_height(s_pgf, 1.0f, "M");
}

float draw_text_native_ascent(void)
{
    float h = draw_text_native_height();

    /*
     * libvita2d does not expose the PGF ascent. The ratio is a [C] adapter
     * claim measured on the D95 pass; the role layer uses it only to derive a
     * top-origin baseline. If the measurement disagrees, only this value moves.
     */
    return h * 0.75f;
}

static float text_scale(float px)
{
    float native = draw_text_native_height();

    if (native <= 0.0f || px <= 0.0f)
        return 0.0f;
    return px / native;
}

float draw_text_width(float px, const char *s)
{
    float scale;

    if (s_pgf == NULL || s == NULL || s[0] == '\0')
        return 0.0f;
    scale = text_scale(px);
    if (scale <= 0.0f)
        return 0.0f;
    return (float)vita2d_pgf_text_width(s_pgf, scale, s);
}

static size_t text_utf8_next(const char *s, uint32_t *cp)
{
    const unsigned char *p = (const unsigned char *)s;
    unsigned char b0 = p[0];

    if (b0 < 0x80u) {
        *cp = b0;
        return 1;
    }
    if (b0 >= 0xC2u && b0 <= 0xDFu && (p[1] & 0xC0u) == 0x80u) {
        *cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(p[1] & 0x3Fu);
        return 2;
    }
    if (b0 >= 0xE0u && b0 <= 0xEFu && (p[1] & 0xC0u) == 0x80u &&
        (p[2] & 0xC0u) == 0x80u) {
        uint32_t v = ((uint32_t)(b0 & 0x0Fu) << 12) |
                     ((uint32_t)(p[1] & 0x3Fu) << 6) |
                     (uint32_t)(p[2] & 0x3Fu);
        if (v >= 0x800u && (v < 0xD800u || v > 0xDFFFu)) {
            *cp = v;
            return 3;
        }
    }
    if (b0 >= 0xF0u && b0 <= 0xF4u && (p[1] & 0xC0u) == 0x80u &&
        (p[2] & 0xC0u) == 0x80u && (p[3] & 0xC0u) == 0x80u) {
        uint32_t v = ((uint32_t)(b0 & 0x07u) << 18) |
                     ((uint32_t)(p[1] & 0x3Fu) << 12) |
                     ((uint32_t)(p[2] & 0x3Fu) << 6) |
                     (uint32_t)(p[3] & 0x3Fu);
        if (v >= 0x10000u && v <= 0x10FFFFu) {
            *cp = v;
            return 4;
        }
    }
    *cp = 0xFFFFFFFFu;
    return 1;
}

static size_t text_utf8_put(char out[5], uint32_t cp)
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

float draw_text_codepoint_width(float px, uint32_t codepoint)
{
    char buf[5];
    float scale;

    /*
     * libvita2d's UTF-8 decoder handles one to three bytes. Re-encoding a
     * four-byte codepoint would draw its lead byte as a Latin-1 glyph and
     * return a wrong advance, so the port refuses it and the role layer
     * draws one tofu box instead.
     */
    if (s_pgf == NULL || codepoint == 0xFFFFFFFFu || codepoint > 0xFFFFu)
        return 0.0f;
    text_utf8_put(buf, codepoint);
    scale = text_scale(px);
    if (scale <= 0.0f)
        return 0.0f;
    return (float)vita2d_pgf_text_width(s_pgf, scale, buf);
}

void draw_text(float x, float baseline, float px, uint32_t color,
               const char *s)
{
    float scale;

    if (s_pgf == NULL || s == NULL || s[0] == '\0' || !draw_text_ready())
        return;
    scale = text_scale(px);
    if (scale <= 0.0f)
        return;
    vita2d_pgf_draw_text(s_pgf, (int)x, (int)baseline, color, scale, s);
}

void draw_text_tracked(float x, float baseline, float px, float track,
                       uint32_t color, const char *s)
{
    float pen = x;
    float scale;

    if (s_pgf == NULL || s == NULL || !draw_text_ready())
        return;
    scale = text_scale(px);
    if (scale <= 0.0f)
        return;

    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        char buf[5];
        size_t len = text_utf8_next(p, &cp);

        if (cp != 0xFFFFFFFFu && cp <= 0xFFFFu) {
            text_utf8_put(buf, cp);
            float advance = (float)vita2d_pgf_text_width(s_pgf, scale, buf);
            if (advance > 0.0f)
                vita2d_pgf_draw_text(s_pgf, (int)pen, (int)baseline, color,
                                     scale, buf);
            pen += advance + track;
        }
        p += len;
    }
}

void draw_begin_frame(void)
{
    vita2d_start_drawing();
    vita2d_clear_screen();
}

void draw_present(void)
{
    vita2d_end_drawing();
    /* The system IME is a common-dialog overlay. It only advances while the
     * app supplies the current framebuffer; the SDK's IME sample calls this
     * every frame. It is harmless when no dialog is active. */
    (void)vita2d_common_dialog_update();
    vita2d_swap_buffers();
}

uint32_t draw_dim(uint32_t c, float f)
{
    if (f <= 0.0f)
        return 0x00000000u;
    if (f > 1.0f)
        f = 1.0f;

    uint32_t r = (uint32_t)((float)(c & 0xFF) * f);
    uint32_t g = (uint32_t)((float)((c >> 8) & 0xFF) * f);
    uint32_t b = (uint32_t)((float)((c >> 16) & 0xFF) * f);
    uint32_t a = (c >> 24) & 0xFF;

    return (a << 24) | (b << 16) | (g << 8) | r;
}

void draw_rect(float x, float y, float w, float h, uint32_t c)
{
    if (w <= 0.0f || h <= 0.0f)
        return;
    vita2d_draw_rectangle(x, y, w, h, c);
}

void draw_rects(const Rect *rects, int count, uint32_t c)
{
    if (rects == NULL || count <= 0)
        return;

    for (int i = 0; i < count; ++i)
        draw_rect(rects[i].x, rects[i].y, rects[i].w, rects[i].h, c);
}

void draw_line(float x0, float y0, float x1, float y1, uint32_t c)
{
    vita2d_draw_line(x0, y0, x1, y1, c);
}

void draw_tri(float x0, float y0, float x1, float y1, float x2, float y2,
              uint32_t c)
{
    const float px[3] = {x0, x1, x2};
    const float py[3] = {y0, y1, y2};

    float min_y = y0 < y1 ? y0 : y1;
    if (y2 < min_y)
        min_y = y2;

    float max_y = y0 > y1 ? y0 : y1;
    if (y2 > max_y)
        max_y = y2;

    int y_start = (int)floorf(min_y);
    int y_end = (int)ceilf(max_y);

    for (int y = y_start; y < y_end; ++y) {
        float sy = (float)y + 0.5f;
        float lo = 0.0f;
        float hi = 0.0f;
        int hits = 0;

        for (int e = 0; e < 3; ++e) {
            float ax = px[e];
            float ay = py[e];
            float bx = px[(e + 1) % 3];
            float by = py[(e + 1) % 3];

            if ((ay <= sy && by > sy) || (by <= sy && ay > sy)) {
                float t = (sy - ay) / (by - ay);
                float x = ax + t * (bx - ax);

                if (hits == 0) {
                    lo = x;
                    hi = x;
                } else {
                    if (x < lo)
                        lo = x;
                    if (x > hi)
                        hi = x;
                }
                ++hits;
            }
        }

        if (hi > lo)
            draw_rect(lo, (float)y, hi - lo, 1.0f, c);
    }
}

void draw_set_additive(int on)
{
    vita2d_set_blend_mode_add(on ? 1 : 0);
}

