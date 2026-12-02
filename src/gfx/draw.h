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
