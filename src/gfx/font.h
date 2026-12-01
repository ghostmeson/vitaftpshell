/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Portions adapted from COCKPIT, Copyright (c) 2026 ghostmeson,
 * licensed under the MIT License. See LICENSES/COCKPIT-MIT.txt.
 */

#ifndef VFTP_GFX_FONT_H
#define VFTP_GFX_FONT_H

#include <stddef.h>
#include <stdint.h>

#include "gfx/draw.h"

/*
 * The hand-built 5x7 bitmap face. Adapted from COCKPIT (MIT); see
 * docs/THIRD_PARTY.md.
 *
 * A glyph is 5*px wide and 7*px tall; it advances 6*px. The face has no `?` or
 * `!`: a UI title is a statement (`DELETE 3 ITEMS`, `DISCARD CHANGES`).
 */

#define FONT_GLYPH_W 5
#define FONT_GLYPH_H 7
#define FONT_ADVANCE 6
#define FONT_MAX_RUNS 24

/*
 * Two faces, two jobs (R8, R11). The stencil keeps the app's voice: labels,
 * titles, values, and buttons. The Spleen reading face carries names, paths,
 * and hosts at the 1.5 step; it decodes UTF-8 and draws a tofu box for a
 * codepoint it does not carry. A face is chosen by role, never by screen.
 */
typedef enum {
    FONT_STENCIL = 0,
    FONT_SPLEEN = 1
} FontFace;

void font_text(const char *s, float x, float y, float px, uint32_t c);
void font_text_tracked(const char *s, float x, float y, float px, uint32_t c,
                       float extra);
void font_text_right(const char *s, float x_right, float y, float px,
                     uint32_t c);

void font_text_face(FontFace face, const char *s, float x, float y, float px,
                    uint32_t c);
void font_text_right_face(FontFace face, const char *s, float x_right, float y,
                          float px, uint32_t c);

float font_width(const char *s, float px);
float font_width_face(FontFace face, const char *s, float px);

/* One cell's advance, the measure a fit budget counts in (R7). */
float font_advance_face(FontFace face, float px);

/*
 * Position a face by its baseline. The draw origin is derived from the face's
 * ascent (Spleen 9 rows, stencil 7), so a call site states the line's baseline
 * once and both faces agree (KTD3).
 */
void font_text_face_baseline(FontFace face, const char *s, float x,
                             float baseline, float px, uint32_t c);


/*
 * Host-test trace hook. The render suites assert that a required label was
 * drawn at the settled position and colour; the glyph rectangles alone cannot
 * name the string or the face, so both are recorded. The app leaves this NULL,
 * so the hook costs one branch.
 */
typedef void (*FontTraceFn)(const char *text, float x, float y, float px,
                            uint32_t color, FontFace face);
void font_set_trace(FontTraceFn fn);

/*
 * Copy the longest prefix of `s` that fits `max_w` at `px`, appending `..` when
 * it was truncated. The result never exceeds `max_w`. The stencil advances
 * over a glyph it does not have; the reading face decodes UTF-8, draws a tofu
 * box for an unsupported codepoint, and never cuts a codepoint when fitting.
 */
void font_fit(const char *s, float px, float max_w, char *out, size_t out_n);
void font_fit_face(FontFace face, const char *s, float px, float max_w,
                   char *out, size_t out_n);

#endif
