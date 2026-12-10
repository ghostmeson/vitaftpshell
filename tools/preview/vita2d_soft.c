/* SPDX-License-Identifier: GPL-3.0-only */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vita2d.h"
#include "gfx/font_spleen.h"

/*
 * Software stand-in for vita2d, used only by tools/preview. Adapted from
 * COCKPIT (MIT); see docs/THIRD_PARTY.md.
 *
 * It implements the calls gfx/draw.c makes, with the same semantics: colours
 * are ABGR, rectangles and lines replace under alpha blending, and additive
 * mode adds the source RGB at full strength with the source alpha discarded
 * (the console's ONE/ONE blend, D155). It is not a GXM emulator; it exists so
 * the layout and type can be looked at without a console.
 */

#define FB_W_BASE 960
#define FB_H_BASE 544
#define FB_SCALE_MAX 2
#define FB_W (FB_W_BASE * FB_SCALE_MAX)
#define FB_H (FB_H_BASE * FB_SCALE_MAX)

static uint32_t s_fb[FB_W * FB_H];
static int s_w = FB_W_BASE;
static int s_h = FB_H_BASE;
static int s_scale = 1;
static int s_additive;
static int s_draw_calls;
static int s_clip_on;
static int s_clip_x0, s_clip_y0, s_clip_x1, s_clip_y1;

#define TRACE_MAX 65536
static PreviewTrace s_trace[TRACE_MAX];
static int s_trace_count;

static void trace_push(PreviewTraceKind kind, float x, float y, float w,
                       float h, unsigned int color)
{
    if (s_trace_count >= TRACE_MAX)
        return;
    PreviewTrace *t = &s_trace[s_trace_count++];
    t->kind = kind;
    t->x = x;
    t->y = y;
    t->w = w;
    t->h = h;
    t->color = color;
    t->additive = s_additive;
}

void preview_trace_reset(void)
{
    s_trace_count = 0;
}

int preview_trace_count(void)
{
    return s_trace_count;
}

int preview_trace_get(int index, PreviewTrace *out)
{
    if (index < 0 || index >= s_trace_count || out == NULL)
        return 0;
    *out = s_trace[index];
    return 1;
}

static uint8_t clamp_u8(int v)
{
    if (v < 0)
        return 0;
    if (v > 255)
        return 255;
    return (uint8_t)v;
}

static void put(int x, int y, uint32_t c)
{
    if (x < 0 || y < 0 || x >= s_w || y >= s_h)
        return;
    if (s_clip_on && (x < s_clip_x0 || x > s_clip_x1 || y < s_clip_y0 ||
                      y > s_clip_y1))
        return;

    uint32_t *p = &s_fb[y * s_w + x];
    int sr = (int)(c & 0xFF);
    int sg = (int)((c >> 8) & 0xFF);
    int sb = (int)((c >> 16) & 0xFF);
    int sa = (int)((c >> 24) & 0xFF);
    int dr = (int)(*p & 0xFF);
    int dg = (int)((*p >> 8) & 0xFF);
    int db = (int)((*p >> 16) & 0xFF);

    if (s_additive) {
        /*
         * GXM's additive blend is ONE/ONE (D155): the source RGB is added at
         * full strength and the source alpha is discarded. Scaling by `sa`
         * here is what let the preview show a falloff the console could not
         * draw.
         */
        dr = clamp_u8(dr + sr);
        dg = clamp_u8(dg + sg);
        db = clamp_u8(db + sb);
    } else {
        dr = clamp_u8((sr * sa + dr * (255 - sa)) / 255);
        dg = clamp_u8((sg * sa + dg * (255 - sa)) / 255);
        db = clamp_u8((sb * sa + db * (255 - sa)) / 255);
    }

    *p = 0xFF000000u | ((uint32_t)db << 16) | ((uint32_t)dg << 8) | (uint32_t)dr;
}

struct vita2d_texture {
    unsigned int w;
    unsigned int h;
    unsigned int stride;
    unsigned char *data;
};

static int s_live_textures;

vita2d_texture *vita2d_create_empty_texture(unsigned int w, unsigned int h)
{
    vita2d_texture *texture;

    if (w == 0 || h == 0)
        return NULL;
    texture = calloc(1, sizeof(*texture));
    if (texture == NULL)
        return NULL;
    texture->w = w;
    texture->h = h;
    texture->stride = w * 4;
    texture->data = calloc((size_t)h, texture->stride);
    if (texture->data == NULL) {
        free(texture);
        return NULL;
    }
    ++s_live_textures;
    return texture;
}

void vita2d_free_texture(vita2d_texture *texture)
{
    if (texture == NULL)
        return;
    free(texture->data);
    free(texture);
    --s_live_textures;
}

unsigned int vita2d_texture_get_stride(const vita2d_texture *texture)
{
    return texture != NULL ? texture->stride : 0;
}

void *vita2d_texture_get_datap(const vita2d_texture *texture)
{
    return texture != NULL ? texture->data : NULL;
}

void vita2d_texture_set_filters(vita2d_texture *texture,
                                SceGxmTextureFilter min_filter,
                                SceGxmTextureFilter mag_filter)
{
    /* The stand-in samples bilinearly, matching the linear filters the console
     * sets on the masks (KTD9/KTD11). */
    (void)texture;
    (void)min_filter;
    (void)mag_filter;
}

/*
 * Bilinear sample at normalised (u, v), clamped at the edges. The console's
 * masks are linear-filtered, so this is the sampling the falloff is judged by
 * on the Mac (KTD11, R39).
 */
static void sample_texture(const vita2d_texture *texture, float u, float v,
                           float rgba[4])
{
    float fx = u * (float)texture->w - 0.5f;
    float fy = v * (float)texture->h - 0.5f;
    int x0 = (int)floorf(fx);
    int y0 = (int)floorf(fy);
    float tx = fx - (float)x0;
    float ty = fy - (float)y0;
    int x1 = x0 + 1;
    int y1 = y0 + 1;

    if (x0 < 0) {
        x0 = 0;
        tx = 0.0f;
    }
    if (y0 < 0) {
        y0 = 0;
        ty = 0.0f;
    }
    if (x0 >= (int)texture->w) {
        x0 = (int)texture->w - 1;
        tx = 0.0f;
    }
    if (y0 >= (int)texture->h) {
        y0 = (int)texture->h - 1;
        ty = 0.0f;
    }
    if (x1 < 0)
        x1 = 0;
    if (y1 < 0)
        y1 = 0;
    if (x1 >= (int)texture->w) {
        x1 = (int)texture->w - 1;
        tx = 0.0f;
    }
    if (y1 >= (int)texture->h) {
        y1 = (int)texture->h - 1;
        ty = 0.0f;
    }

    for (int c = 0; c < 4; ++c) {
        const unsigned char *p00 =
            texture->data + (size_t)y0 * texture->stride + (size_t)x0 * 4;
        const unsigned char *p10 =
            texture->data + (size_t)y0 * texture->stride + (size_t)x1 * 4;
        const unsigned char *p01 =
            texture->data + (size_t)y1 * texture->stride + (size_t)x0 * 4;
        const unsigned char *p11 =
            texture->data + (size_t)y1 * texture->stride + (size_t)x1 * 4;
        float top = (float)p00[c] * (1.0f - tx) + (float)p10[c] * tx;
        float bottom = (float)p01[c] * (1.0f - tx) + (float)p11[c] * tx;

        rgba[c] = top * (1.0f - ty) + bottom * ty;
    }
}

/*
 * One textured quad. A tint modulates the sampled RGBA; a non-tinted draw
 * keeps the white sentinel (KTD11).
 */
static void draw_texture_quad(const vita2d_texture *texture, float x, float y,
                              float w, float h, float tex_x, float tex_y,
                              float tex_w, float tex_h, unsigned int tint,
                              int tinted)
{
    int x0;
    int y0;
    int dw;
    int dh;

    if (texture == NULL || texture->data == NULL || w <= 0.0f || h == 0.0f ||
        tex_w == 0.0f || tex_h == 0.0f)
        return;

    /*
     * A negative height is a vertically flipped quad: normalise the
     * destination and walk the source region upward. draw_fade's inverted
     * ramp uses this so a bloom anchored at the bottom still samples the
     * one-way ramp in its forward direction.
     */
    if (h < 0.0f) {
        y += h;
        h = -h;
        tex_y += tex_h;
        tex_h = -tex_h;
    }

    ++s_draw_calls;
    trace_push(PREVIEW_TRACE_RECT, x, y, w, h,
               tinted ? tint : 0xFFFFFFFFu);

    x0 = (int)lroundf(x * (float)s_scale);
    y0 = (int)lroundf(y * (float)s_scale);
    dw = (int)lroundf((x + w) * (float)s_scale) - x0;
    dh = (int)lroundf((y + h) * (float)s_scale) - y0;
    for (int yy = 0; yy < dh; ++yy) {
        float v = (tex_y + ((float)yy + 0.5f) * tex_h / (float)dh) /
                  (float)texture->h;
        for (int xx = 0; xx < dw; ++xx) {
            float u = (tex_x + ((float)xx + 0.5f) * tex_w / (float)dw) /
                      (float)texture->w;
            float rgba[4];
            uint32_t c;

            sample_texture(texture, u, v, rgba);
            if (tinted) {
                rgba[0] *= (float)(tint & 0xFFu) / 255.0f;
                rgba[1] *= (float)((tint >> 8) & 0xFFu) / 255.0f;
                rgba[2] *= (float)((tint >> 16) & 0xFFu) / 255.0f;
                rgba[3] *= (float)((tint >> 24) & 0xFFu) / 255.0f;
            }
            c = ((uint32_t)(int)(rgba[0] + 0.5f)) |
                ((uint32_t)(int)(rgba[1] + 0.5f) << 8) |
                ((uint32_t)(int)(rgba[2] + 0.5f) << 16) |
                ((uint32_t)(int)(rgba[3] + 0.5f) << 24);
            put(x0 + xx, y0 + yy, c);
        }
    }
}

void vita2d_draw_texture_scale(const vita2d_texture *texture, float x,
                               float y, float x_scale, float y_scale)
{
    if (texture == NULL || x_scale <= 0.0f || y_scale <= 0.0f)
        return;
    draw_texture_quad(texture, x, y, (float)texture->w * x_scale,
                      (float)texture->h * y_scale, 0.0f, 0.0f,
                      (float)texture->w, (float)texture->h, 0xFFFFFFFFu, 0);
}

void vita2d_draw_texture_tint_scale(const vita2d_texture *texture, float x,
                                    float y, float x_scale, float y_scale,
                                    unsigned int color)
{
    if (texture == NULL || x_scale <= 0.0f || y_scale <= 0.0f)
        return;
    draw_texture_quad(texture, x, y, (float)texture->w * x_scale,
                      (float)texture->h * y_scale, 0.0f, 0.0f,
                      (float)texture->w, (float)texture->h, color, 1);
}

void vita2d_draw_texture_tint_part_scale(const vita2d_texture *texture,
                                         float x, float y, float tex_x,
                                         float tex_y, float tex_w,
                                         float tex_h, float x_scale,
                                         float y_scale, unsigned int color)
{
    if (texture == NULL || x_scale == 0.0f || y_scale == 0.0f ||
        tex_w == 0.0f || tex_h == 0.0f)
        return;
    draw_texture_quad(texture, x, y, tex_w * x_scale, tex_h * y_scale, tex_x,
                      tex_y, tex_w, tex_h, color, 1);
}

void vita2d_draw_rectangle(float x, float y, float w, float h,
                           unsigned int color)
{
    ++s_draw_calls;
    trace_push(PREVIEW_TRACE_RECT, x, y, w, h, color);
    int x0 = (int)lroundf(x * (float)s_scale);
    int y0 = (int)lroundf(y * (float)s_scale);
    int x1 = (int)lroundf((x + w) * (float)s_scale);
    int y1 = (int)lroundf((y + h) * (float)s_scale);

    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx)
            put(xx, yy, color);
}

void vita2d_draw_line(float x0f, float y0f, float x1f, float y1f,
                      unsigned int color)
{
    ++s_draw_calls;
    trace_push(PREVIEW_TRACE_LINE, x0f, y0f, x1f, y1f, color);
    int x0 = (int)lroundf(x0f * (float)s_scale);
    int y0 = (int)lroundf(y0f * (float)s_scale);
    int x1 = (int)lroundf(x1f * (float)s_scale);
    int y1 = (int)lroundf(y1f * (float)s_scale);
    int dx = abs(x1 - x0);
    int dy = -abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    for (;;) {
        put(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;

        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void vita2d_set_blend_mode_add(int enable)
{
    s_additive = enable ? 1 : 0;
}

void vita2d_enable_clipping(void)
{
    s_clip_on = 1;
}

void vita2d_disable_clipping(void)
{
    s_clip_on = 0;
}

void vita2d_set_clip_rectangle(int x_min, int y_min, int x_max, int y_max)
{
    s_clip_x0 = x_min * s_scale;
    s_clip_y0 = y_min * s_scale;
    s_clip_x1 = x_max * s_scale;
    s_clip_y1 = y_max * s_scale;
}

/* Frame lifetime. The preview rasterises into its own buffer; these exist so
 * gfx/draw.c links unchanged. */
void vita2d_init(void)
{
}

void vita2d_fini(void)
{
}

void vita2d_set_clear_color(unsigned int color)
{
    (void)color;
}

void vita2d_start_drawing(void)
{
}

void vita2d_clear_screen(void)
{
    preview_clear();
}

void vita2d_end_drawing(void)
{
}

int vita2d_common_dialog_update(void)
{
    return 0;
}

void vita2d_swap_buffers(void)
{
}

void preview_clear(void)
{
    memset(s_fb, 0, sizeof(s_fb));
    s_additive = 0;
    s_draw_calls = 0;
    s_clip_on = 0;
}

/*
 * The 2x mode renders the same 960x544 frame at 1920x1088: every rectangle and
 * line doubles in geometry, and the PNG is written at the scaled size. The
 * draw trace keeps the logical 960x544 coordinates, so the render assertions
 * do not change with the scale.
 */
void preview_set_scale(int scale)
{
    if (scale < 1)
        scale = 1;
    if (scale > FB_SCALE_MAX)
        scale = FB_SCALE_MAX;

    s_scale = scale;
    s_w = FB_W_BASE * scale;
    s_h = FB_H_BASE * scale;
    preview_clear();
}

int preview_draw_calls(void)
{
    return s_draw_calls;
}

int preview_live_textures(void)
{
    return s_live_textures;
}

const uint32_t *preview_pixels(void)
{
    return s_fb;
}

int preview_width(void)
{
    return s_w;
}

int preview_height(void)
{
    return s_h;
}

/* --- PVF stand-in -------------------------------------------------------- */

struct vita2d_pvf {
    int unused;
};

static struct vita2d_pvf s_pvf;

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

vita2d_pvf *vita2d_load_system_pvf(int numFonts,
                                   const vita2d_system_pvf_config *configs)
{
    (void)numFonts;
    (void)configs;
    return &s_pvf;
}

vita2d_pvf *vita2d_load_default_pvf(void)
{
    return &s_pvf;
}

void vita2d_free_pvf(vita2d_pvf *font)
{
    (void)font;
}

int vita2d_pvf_text_width(vita2d_pvf *font, float scale, const char *text)
{
    int cells = 0;

    /*
     * The stencil is drawn by font.c through draw_rect; this shim stands in
     * only for the PVF face: Spleen 6x12 at 1.5 (18 px) per 1.0 PVF scale.
     */
    (void)font;
    if (text == NULL || scale <= 0.0f)
        return 0;
    for (const char *p = text; *p != '\0';) {
        uint32_t cp;
        p += text_utf8_next(p, &cp);
        if (font_spleen_lookup(cp) != NULL)
            ++cells;
    }
    return (int)((float)cells * (float)FONT_SPLEEN_ADVANCE * 1.5f * scale +
                 0.5f);
}

int vita2d_pvf_text_height(vita2d_pvf *font, float scale, const char *text)
{
    (void)font;
    (void)text;
    if (scale <= 0.0f)
        return 0;
    return (int)((float)FONT_SPLEEN_ROWS * 1.5f * scale + 0.5f);
}

void vita2d_pvf_text_dimensions(vita2d_pvf *font, float scale,
                                const char *text, int *width, int *height)
{
    if (width != NULL)
        *width = vita2d_pvf_text_width(font, scale, text);
    if (height != NULL)
        *height = vita2d_pvf_text_height(font, scale, text);
}

int vita2d_pvf_draw_text(vita2d_pvf *font, int x, int y, unsigned int color,
                         float scale, const char *text)
{
    float s;
    float baseline = (float)y;
    float pen = (float)x;

    (void)font;
    if (text == NULL || scale <= 0.0f)
        return 0;
    s = 1.5f * scale;
    for (const char *p = text; *p != '\0';) {
        uint32_t cp;
        const uint8_t *rows;
        size_t len = text_utf8_next(p, &cp);

        rows = font_spleen_lookup(cp);
        if (rows != NULL) {
            float top = baseline - (float)FONT_SPLEEN_ASCENT * s;
            for (int row = 0; row < FONT_SPLEEN_ROWS; ++row) {
                for (int col = 0; col < FONT_SPLEEN_ADVANCE; ++col) {
                    if ((rows[row] & (1u << (FONT_SPLEEN_ADVANCE - 1 - col))) == 0)
                        continue;
                    int x0 = (int)lroundf((pen + (float)col * s) * (float)s_scale);
                    int x1 = (int)lroundf((pen + (float)(col + 1) * s) * (float)s_scale);
                    int y0 = (int)lroundf((top + (float)row * s) * (float)s_scale);
                    int y1 = (int)lroundf((top + (float)(row + 1) * s) * (float)s_scale);
                    for (int yy = y0; yy < y1; ++yy)
                        for (int xx = x0; xx < x1; ++xx)
                            put(xx, yy, color);
                }
            }
            pen += (float)FONT_SPLEEN_ADVANCE * s;
        }
        p += len;
    }
    return (int)(pen - (float)x);
}
