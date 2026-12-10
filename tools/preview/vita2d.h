/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef PREVIEW_VITA2D_H
#define PREVIEW_VITA2D_H

/*
 * Host stand-in for the vita2d entry points gfx/draw.c calls. The preview
 * rasteriser implements these into a plain 960x544 ABGR buffer.
 */

void vita2d_draw_rectangle(float x, float y, float w, float h,
                           unsigned int color);
void vita2d_draw_line(float x0, float y0, float x1, float y1,
                      unsigned int color);
void vita2d_set_blend_mode_add(int enable);

/*
 * Texture stand-ins for the card's image slot (U4). The shim keeps tightly
 * packed RGBA and composites the draw into the preview buffer, so an image
 * state renders as the image rather than a placeholder.
 */
typedef struct vita2d_texture vita2d_texture;

/* The SDK's filter enum, mirrored so gfx/draw.c compiles against the shim.
 * The stand-in always samples bilinearly; the setter records nothing. */
typedef enum {
    SCE_GXM_TEXTURE_FILTER_POINT = 0,
    SCE_GXM_TEXTURE_FILTER_LINEAR = 1
} SceGxmTextureFilter;

vita2d_texture *vita2d_create_empty_texture(unsigned int w, unsigned int h);
void vita2d_free_texture(vita2d_texture *texture);
unsigned int vita2d_texture_get_stride(const vita2d_texture *texture);
void *vita2d_texture_get_datap(const vita2d_texture *texture);
void vita2d_texture_set_filters(vita2d_texture *texture,
                                SceGxmTextureFilter min_filter,
                                SceGxmTextureFilter mag_filter);
void vita2d_draw_texture_scale(const vita2d_texture *texture, float x,
                               float y, float x_scale, float y_scale);
void vita2d_draw_texture_tint_scale(const vita2d_texture *texture, float x,
                                    float y, float x_scale, float y_scale,
                                    unsigned int color);
void vita2d_draw_texture_tint_part_scale(const vita2d_texture *texture,
                                         float x, float y, float tex_x,
                                         float tex_y, float tex_w,
                                         float tex_h, float x_scale,
                                         float y_scale, unsigned int color);

void vita2d_enable_clipping(void);
void vita2d_disable_clipping(void);
void vita2d_set_clip_rectangle(int x_min, int y_min, int x_max, int y_max);

/* PVF stand-ins used by gfx/draw.c. The software shim draws the host-only
 * Spleen face at 18 px; the real build links libvita2d's PVF path. */
typedef enum {
    SCE_PVF_DEFAULT_LANGUAGE_CODE = 0,
    SCE_PVF_LANGUAGE_J = 1,
    SCE_PVF_LANGUAGE_LATIN = 2,
    SCE_PVF_LANGUAGE_K = 3,
    SCE_PVF_LANGUAGE_C = 4,
    SCE_PVF_LANGUAGE_CJK = 5
} ScePvfLanguageCode;

typedef struct {
    ScePvfLanguageCode code;
    int (*in_font_group)(unsigned int c);
} vita2d_system_pvf_config;

typedef struct vita2d_pvf vita2d_pvf;
vita2d_pvf *vita2d_load_system_pvf(int numFonts,
                                   const vita2d_system_pvf_config *configs);
vita2d_pvf *vita2d_load_default_pvf(void);
void vita2d_free_pvf(vita2d_pvf *font);
int vita2d_pvf_draw_text(vita2d_pvf *font, int x, int y, unsigned int color,
                         float scale, const char *text);
void vita2d_pvf_text_dimensions(vita2d_pvf *font, float scale,
                                const char *text, int *width, int *height);
int vita2d_pvf_text_width(vita2d_pvf *font, float scale, const char *text);
int vita2d_pvf_text_height(vita2d_pvf *font, float scale, const char *text);

void vita2d_init(void);
void vita2d_fini(void);
void vita2d_set_clear_color(unsigned int color);
void vita2d_start_drawing(void);
void vita2d_clear_screen(void);
void vita2d_end_drawing(void);
int vita2d_common_dialog_update(void);
void vita2d_swap_buffers(void);

/* Draw-call trace for geometry assertions. A rectangle records x,y,w,h; a
 * line records x,y as the start and w,h as the end. `additive` records the
 * blend mode the draw used, so a test can prove a mask quad is not additive
 * (D155). */
typedef enum {
    PREVIEW_TRACE_RECT = 0,
    PREVIEW_TRACE_LINE
} PreviewTraceKind;

typedef struct {
    PreviewTraceKind kind;
    float x, y, w, h;
    unsigned int color;
    int additive;
} PreviewTrace;

void preview_trace_reset(void);
int preview_trace_count(void);
int preview_trace_get(int index, PreviewTrace *out);

/* Preview-only accessors. */
void preview_clear(void);
void preview_set_scale(int scale);
const unsigned int *preview_pixels(void);
int preview_width(void);
int preview_height(void);
int preview_draw_calls(void);
int preview_live_textures(void);

#endif
