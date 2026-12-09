/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Portions adapted from COCKPIT, Copyright (c) 2026 ghostmeson,
 * licensed under the MIT License. See LICENSES/COCKPIT-MIT.txt.
 */

#ifndef VFTP_GFX_DRAW_H
#define VFTP_GFX_DRAW_H

#include <stdint.h>

/*
 * Renderer primitives. Adapted from COCKPIT (MIT); see docs/THIRD_PARTY.md.
 *
 * Rectangles, lines, triangles, additive blending, and clipping. The renderer
 * uses exactly two GPU primitives, vita2d_draw_rectangle and vita2d_draw_line;
 * batching through vita2d_draw_array produced nothing on hardware (COCKPIT D31).
 */

typedef struct {
    float x, y, w, h;
} Rect;

/*
 * Frame lifetime. These are the only vita2d calls outside the primitives, so
 * the composition root never names vita2d and the host shim can stand in.
 */
int draw_init(void);
void draw_shutdown(void);
void draw_begin_frame(void);
void draw_present(void);

uint32_t draw_dim(uint32_t c, float f);

void draw_rect(float x, float y, float w, float h, uint32_t c);
void draw_rects(const Rect *rects, int count, uint32_t c);
void draw_line(float x0, float y0, float x1, float y1, uint32_t c);
void draw_tri(float x0, float y0, float x1, float y1, float x2, float y2,
              uint32_t c);

void draw_set_additive(int on);

/* Pack `color`'s RGB with `alpha` as the ABGR alpha byte, clamped 0..1. */
uint32_t draw_alpha(uint32_t color, float alpha);

/*
 * The card's image slot (KTD13, U4). Bytes in, pixels out: the texture handle
 * never leaves this module. Upload takes tightly packed RGBA rows, refuses a
 * zero or above-ceiling size, and returns 0 when the allocation fails. A draw
 * with no uploaded image draws nothing; release is idempotent.
 */
#define DRAW_IMAGE_MAX_DIM 4096
int draw_image_upload(const unsigned char *rgba, int width, int height);
void draw_image(float x, float y, float w, float h);
void draw_image_release(void);

/*
 * The emission layer (R36-R39, KTD9/KTD10). Two resident masks, a 64x64
 * radial falloff and an 8x64 vertical ramp, are created in draw_init and freed
 * in draw_shutdown, so no frame allocates. Both primitives draw one tinted
 * scaled quad under additive blending and restore normal blending; the colour
 * argument is opaque and the alpha arguments own the coverage.
 *
 * draw_glow's peak is the tint times the mask, whose centre is about 0.96 of
 * the request; a site keeps it at or below 0.18 (R37). draw_fade maps the ramp
 * between alpha_top at y and alpha_bottom at y + h in either direction: when
 * the bottom is the brighter end the quad flips so the requested pair still
 * runs top to bottom. A missing mask makes draw_glow draw nothing and a
 * draw_fade fall back to the mean flat wash (R38).
 */
void draw_glow(float x, float y, float w, float h, uint32_t color,
               float alpha);
void draw_fade(float x, float y, float w, float h, uint32_t color,
               float alpha_top, float alpha_bottom);

/*
 * The system-face text port. The renderer owns the PVF handle so no platform
 * type crosses into the type policy. A draw takes a baseline; the role layer
 * derives it from the face ascent. The host shim implements the same port with
 * the preview stand-in.
 */
int draw_text_init(void);
void draw_text_shutdown(void);
int draw_text_ready(void);
void draw_text_set_ready_for_test(int ready);
const char *draw_text_face_name(void);
float draw_text_native_height(void);
float draw_text_native_ascent(void);
float draw_text_width(float px, const char *s);
float draw_text_codepoint_width(float px, uint32_t codepoint);
void draw_text(float x, float baseline, float px, uint32_t color,
               const char *s);
void draw_text_tracked(float x, float baseline, float px, float track,
                       uint32_t color, const char *s);

#endif
