/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Portions adapted from COCKPIT, Copyright (c) 2026 ghostmeson,
 * licensed under the MIT License. See LICENSES/COCKPIT-MIT.txt.
 */

#include "gfx/draw.h"

#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>

#include <vita2d.h>

/*
 * Adapted from COCKPIT (MIT). This is the only file that includes vita2d.h.
 * See docs/THIRD_PARTY.md.
 */

/*
 * The PVF raster is 18 px at scale 1.0 even though libvita2d reports its
 * text height as 10.125: the face is set to 10.125 pt at 128 dpi. [C] The
 * wrapper does not expose the raster, so the constant is confirmed on the
 * console; the host stand-in returns 18 and would hide a scaled port.
 */
#define PVF_NATIVE_PX 18.0f

/* [C] The face ascent is not exposed by libvita2d; measured on the console. */
#define PVF_ASCENT_PX 13.5f

static vita2d_pvf *s_pvf;
/* The worker measures text for wrapping while the UI thread draws; libvita2d's
 * PVF state is not thread-safe, so every width/measure/draw call serializes.
 * [C] The concurrent PVF query is unverified on hardware; the host shim is
 * single-threaded, so the console pass is the evidence for this lock. */
static pthread_mutex_t s_text_lock = PTHREAD_MUTEX_INITIALIZER;
static const char *s_face_name = "none";
static int s_text_ready;
static int s_text_ready_override = -1;

/* The one card image. The thread that uploads owns it; the draw only reads. */
static vita2d_texture *s_image;
static int s_image_w;
static int s_image_h;

/* The two resident emission masks (KTD9). White with alpha; the draw tints. */
#define MASK_GLOW_DIM 64
#define MASK_FADE_W 8
#define MASK_FADE_H 64

static vita2d_texture *s_glow_mask;
static vita2d_texture *s_fade_mask;

/*
 * The radial mask's alpha is (1 - r)^2 with r measured from the quad's centre
 * to its edge midpoint, so the edge texels are zero and no rectangle boundary
 * can show (R37).
 */
static vita2d_texture *create_glow_mask(void)
{
    const float half = (float)MASK_GLOW_DIM * 0.5f;
    unsigned stride;
    unsigned char *data;
    vita2d_texture *texture = vita2d_create_empty_texture(MASK_GLOW_DIM,
                                                          MASK_GLOW_DIM);

    if (texture == NULL)
        return NULL;
    stride = vita2d_texture_get_stride(texture);
    data = vita2d_texture_get_datap(texture);
    if (data == NULL) {
        vita2d_free_texture(texture);
        return NULL;
    }

    for (int y = 0; y < MASK_GLOW_DIM; ++y) {
        for (int x = 0; x < MASK_GLOW_DIM; ++x) {
            float dx = ((float)x + 0.5f) / half - 1.0f;
            float dy = ((float)y + 0.5f) / half - 1.0f;
            float r = sqrtf(dx * dx + dy * dy);
            float a = r < 1.0f ? (1.0f - r) * (1.0f - r) : 0.0f;
            unsigned char *p = data + (size_t)y * stride + (size_t)x * 4;

            p[0] = 0xFF;
            p[1] = 0xFF;
            p[2] = 0xFF;
            p[3] = (unsigned char)(a * 255.0f + 0.5f);
        }
    }
    vita2d_texture_set_filters(texture, SCE_GXM_TEXTURE_FILTER_LINEAR,
                               SCE_GXM_TEXTURE_FILTER_LINEAR);
    return texture;
}

/*
 * The vertical ramp's alpha is 1 - t from the top row to the bottom row. A
 * draw samples the part whose alpha runs from alpha_top to alpha_bottom, so one
 * quad covers any pair.
 */
static vita2d_texture *create_fade_mask(void)
{
    unsigned stride;
    unsigned char *data;
    vita2d_texture *texture = vita2d_create_empty_texture(MASK_FADE_W,
                                                          MASK_FADE_H);

    if (texture == NULL)
        return NULL;
    stride = vita2d_texture_get_stride(texture);
    data = vita2d_texture_get_datap(texture);
    if (data == NULL) {
        vita2d_free_texture(texture);
        return NULL;
    }

    for (int y = 0; y < MASK_FADE_H; ++y) {
        float t = ((float)y + 0.5f) / (float)MASK_FADE_H;
        unsigned char alpha = (unsigned char)((1.0f - t) * 255.0f + 0.5f);

        for (int x = 0; x < MASK_FADE_W; ++x) {
            unsigned char *p = data + (size_t)y * stride + (size_t)x * 4;

            p[0] = 0xFF;
            p[1] = 0xFF;
            p[2] = 0xFF;
            p[3] = alpha;
        }
    }
    vita2d_texture_set_filters(texture, SCE_GXM_TEXTURE_FILTER_LINEAR,
                               SCE_GXM_TEXTURE_FILTER_LINEAR);
    return texture;
}

static void draw_mask_release(void)
{
    if (s_glow_mask != NULL)
        vita2d_free_texture(s_glow_mask);
    if (s_fade_mask != NULL)
        vita2d_free_texture(s_fade_mask);
    s_glow_mask = NULL;
    s_fade_mask = NULL;
}

static void draw_mask_init(void)
{
    draw_mask_release();
    s_glow_mask = create_glow_mask();
    s_fade_mask = create_fade_mask();
}

int draw_init(void)
{
    vita2d_init();
    vita2d_set_clear_color(0xFF000000u); /* C_FIELD; theme.h includes us. */
    draw_mask_init();
    (void)draw_text_init();
    return 1;
}

void draw_shutdown(void)
{
    draw_mask_release();
    draw_image_release();
    draw_text_shutdown();
    vita2d_fini();
}

int draw_image_upload(const unsigned char *rgba, int width, int height)
{
    unsigned stride;
    unsigned char *dst;
    vita2d_texture *texture;

    if (rgba == NULL || width <= 0 || height <= 0)
        return 0;
    if (width > DRAW_IMAGE_MAX_DIM || height > DRAW_IMAGE_MAX_DIM)
        return 0;

    draw_image_release();
    texture = vita2d_create_empty_texture((unsigned)width, (unsigned)height);
    if (texture == NULL)
        return 0;
    stride = vita2d_texture_get_stride(texture);
    dst = vita2d_texture_get_datap(texture);
    if (dst == NULL) {
        vita2d_free_texture(texture);
        return 0;
    }
    for (int y = 0; y < height; ++y)
        memcpy(dst + (size_t)y * stride, rgba + (size_t)y * width * 4,
               (size_t)width * 4);
    s_image = texture;
    s_image_w = width;
    s_image_h = height;
    return 1;
}

void draw_image(float x, float y, float w, float h)
{
    if (s_image == NULL || s_image_w <= 0 || s_image_h <= 0 || w <= 0.0f ||
        h <= 0.0f)
        return;
    vita2d_draw_texture_scale(s_image, x, y, w / (float)s_image_w,
                              h / (float)s_image_h);
}

void draw_image_release(void)
{
    if (s_image != NULL)
        vita2d_free_texture(s_image);
    s_image = NULL;
    s_image_w = 0;
    s_image_h = 0;
}

static int is_cjk(unsigned int c)
{
    return c >= 0x2E80u;
}

int draw_text_init(void)
{
    vita2d_system_pvf_config cfg[2];

    /* Japanese + Latin; a Japanese-only face; then the default face. */
    memset(cfg, 0, sizeof(cfg));
    cfg[0].code = SCE_PVF_LANGUAGE_J;
    cfg[0].in_font_group = is_cjk;
    cfg[1].code = SCE_PVF_LANGUAGE_LATIN;
    cfg[1].in_font_group = NULL;
    s_face_name = "japanese+latin";
    s_pvf = vita2d_load_system_pvf(2, cfg);
    if (s_pvf == NULL) {
        s_face_name = "japanese";
        memset(cfg, 0, sizeof(cfg));
        cfg[0].code = SCE_PVF_LANGUAGE_J;
        cfg[0].in_font_group = NULL;
        s_pvf = vita2d_load_system_pvf(1, cfg);
    }
    if (s_pvf == NULL) {
        s_face_name = "default";
        s_pvf = vita2d_load_default_pvf();
    }
    if (s_pvf == NULL)
        s_face_name = "none";
    s_text_ready = s_pvf != NULL;
    s_text_ready_override = -1;
    return s_text_ready;
}

void draw_text_shutdown(void)
{
    if (s_pvf != NULL)
        vita2d_free_pvf(s_pvf);
    s_pvf = NULL;
    s_face_name = "none";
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

const char *draw_text_face_name(void)
{
    return s_face_name;
}

float draw_text_native_height(void)
{
    if (s_pvf == NULL)
        return 0.0f;
    return PVF_NATIVE_PX;
}

float draw_text_native_ascent(void)
{
    if (s_pvf == NULL)
        return 0.0f;
    /* [C] Measured on the console; the leading pass uses this value. */
    return PVF_ASCENT_PX;
}

static float text_scale(float px)
{
    if (px <= 0.0f)
        return 0.0f;
    return px / PVF_NATIVE_PX;
}

float draw_text_width(float px, const char *s)
{
    float scale;

    if (s_pvf == NULL || s == NULL || s[0] == '\0')
        return 0.0f;
    scale = text_scale(px);
    if (scale <= 0.0f)
        return 0.0f;
    pthread_mutex_lock(&s_text_lock);
    float width = (float)vita2d_pvf_text_width(s_pvf, scale, s);
    pthread_mutex_unlock(&s_text_lock);
    return width;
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
    if (s_pvf == NULL || codepoint == 0xFFFFFFFFu || codepoint > 0xFFFFu)
        return 0.0f;
    text_utf8_put(buf, codepoint);
    scale = text_scale(px);
    if (scale <= 0.0f)
        return 0.0f;
    pthread_mutex_lock(&s_text_lock);
    float width = (float)vita2d_pvf_text_width(s_pvf, scale, buf);
    pthread_mutex_unlock(&s_text_lock);
    return width;
}

void draw_text(float x, float baseline, float px, uint32_t color,
               const char *s)
{
    float scale;

    if (s_pvf == NULL || s == NULL || s[0] == '\0' || !draw_text_ready())
        return;
    scale = text_scale(px);
    if (scale <= 0.0f)
        return;
    pthread_mutex_lock(&s_text_lock);
    vita2d_pvf_draw_text(s_pvf, (int)x, (int)baseline, color, scale, s);
    pthread_mutex_unlock(&s_text_lock);
}

void draw_text_tracked(float x, float baseline, float px, float track,
                       uint32_t color, const char *s)
{
    float pen = x;
    float scale;

    if (s_pvf == NULL || s == NULL || !draw_text_ready())
        return;
    scale = text_scale(px);
    if (scale <= 0.0f)
        return;

    pthread_mutex_lock(&s_text_lock);
    for (const char *p = s; *p != '\0';) {
        uint32_t cp;
        char buf[5];
        size_t len = text_utf8_next(p, &cp);

        if (cp != 0xFFFFFFFFu && cp <= 0xFFFFu) {
            text_utf8_put(buf, cp);
            float advance = (float)vita2d_pvf_text_width(s_pvf, scale, buf);
            if (advance > 0.0f)
                vita2d_pvf_draw_text(s_pvf, (int)pen, (int)baseline, color,
                                     scale, buf);
            pen += advance + track;
        }
        p += len;
    }
    pthread_mutex_unlock(&s_text_lock);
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

static uint32_t draw_alpha_color(uint32_t color, float alpha)
{
    if (alpha <= 0.0f)
        return 0;
    if (alpha > 1.0f)
        alpha = 1.0f;
    return ((uint32_t)(alpha * 255.0f + 0.5f) << 24) |
           (color & 0x00FFFFFFu);
}

static void draw_flat_wash(float x, float y, float w, float h, uint32_t color,
                           float alpha)
{
    uint32_t tint = draw_alpha_color(color, alpha);

    if ((tint >> 24) == 0)
        return;
    draw_set_additive(1);
    draw_rect(x, y, w, h, tint);
    draw_set_additive(0);
}

void draw_glow(float x, float y, float w, float h, uint32_t color, float alpha)
{
    uint32_t tint;

    if (s_glow_mask == NULL || w <= 0.0f || h <= 0.0f)
        return;
    tint = draw_alpha_color(color, alpha);
    if ((tint >> 24) == 0)
        return;

    draw_set_additive(1);
    vita2d_draw_texture_tint_scale(s_glow_mask, x, y,
                                   w / (float)MASK_GLOW_DIM,
                                   h / (float)MASK_GLOW_DIM, tint);
    draw_set_additive(0);
}

void draw_fade(float x, float y, float w, float h, uint32_t color,
               float alpha_top, float alpha_bottom)
{
    float span;
    float tex_y;
    float tex_h;
    float quad_y;
    float y_scale;

    if (w <= 0.0f || h <= 0.0f)
        return;
    if (alpha_top < 0.0f)
        alpha_top = 0.0f;
    if (alpha_top > 1.0f)
        alpha_top = 1.0f;
    if (alpha_bottom < 0.0f)
        alpha_bottom = 0.0f;
    if (alpha_bottom > 1.0f)
        alpha_bottom = 1.0f;

    /* A missing mask falls back to the mean flat wash (R38). */
    if (s_fade_mask == NULL || alpha_top == alpha_bottom) {
        draw_flat_wash(x, y, w, h, color,
                       (alpha_top + alpha_bottom) * 0.5f);
        return;
    }

    /*
     * The mask's alpha at texture coordinate v is 1 - v, so sampling the part
     * from (1 - alpha_top) to (1 - alpha_bottom) makes one quad run between
     * the two requested alphas (KTD10). A fade whose bright end is the base
     * flips the quad vertically, so the bright end sits at the base and the
     * free edge keeps the requested alpha (R37).
     * [C] The negative y scale is a vertical flip on the console; the host
     * shim mirrors it, and the console run is the evidence.
     */
    if (alpha_top > alpha_bottom) {
        span = alpha_top - alpha_bottom;
        tex_y = (1.0f - alpha_top) * (float)MASK_FADE_H;
        quad_y = y;
        y_scale = h / (span * (float)MASK_FADE_H);
    } else {
        span = alpha_bottom - alpha_top;
        tex_y = (1.0f - alpha_bottom) * (float)MASK_FADE_H;
        quad_y = y + h;
        y_scale = -h / (span * (float)MASK_FADE_H);
    }
    tex_h = span * (float)MASK_FADE_H;

    draw_set_additive(1);
    vita2d_draw_texture_tint_part_scale(s_fade_mask, x, quad_y, 0.0f, tex_y,
                                        (float)MASK_FADE_W, tex_h,
                                        w / (float)MASK_FADE_W, y_scale,
                                        draw_alpha_color(color, 1.0f));
    draw_set_additive(0);
}

