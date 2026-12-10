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
#include "gfx/type.h"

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
 * The raw draw entry points. UI screens use the role API below; these stay for
 * the stencil table, the wordmark wrapper, and the failure fallback.
 * `FONT_SYSTEM` marks a system-face trace; `FONT_STENCIL` marks a stencil run.
 */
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
/* The wordmark's pixel width at its stencil step, so the glow and the
 * stencil share one measurement. */
float font_wordmark_width(const char *text, float px);
float font_width_face(FontFace face, const char *s, float px);

float font_advance_face(FontFace face, float px);

/*
 * Position the stencil by its baseline. The draw origin is the 7-row ascent;
 * the role API derives the system face's origin from the measured ascent.
 */
void font_text_face_baseline(FontFace face, const char *s, float x,
                             float baseline, float px, uint32_t c);


/*
 * The two-zone role API. Every screen string chooses a role, a top origin, and
 * a per-call track. A stencil role draws the 5x7 face at its own step; READING
 * draws the system face at 18 px when it is ready and the stencil fallback at
 * 1.5 otherwise. The wordmark uses font_wordmark.
 */
void font_text_role(TextRole role, const char *s, float x, float y,
                    uint32_t c, float track);
void font_text_role_right(TextRole role, const char *s, float x_right, float y,
                          uint32_t c, float track);
void font_text_role_baseline(TextRole role, const char *s, float x,
                             float baseline, uint32_t c, float track);
float font_width_role(TextRole role, const char *s, float track);
float font_advance_role(TextRole role);
float font_height_role(TextRole role);
float font_ascent_role(TextRole role);
void font_fit_role(TextRole role, const char *s, float max_w, char *out,
                   size_t out_n, float track);

/*
 * The tail-keeping fit: when the whole string does not fit, the head is
 * dropped on a UTF-8 boundary and the result begins with `..`, so the end of a
 * path stays readable. A string that fits is copied unchanged.
 */
void font_fit_role_start(TextRole role, const char *s, float max_w, char *out,
                         size_t out_n, float track);

/*
 * Greedy word wrap to at most two lines at the role's own face and width.
 * Returns the number of lines written (0, 1, or 2). A line breaks at a space,
 * never inside a word, and a string longer than two lines ends its second line
 * with `..` on a word boundary. The buffers must hold a whole line; 128 bytes
 * is enough for every sentence the UI draws.
 */
int font_wrap_role(TextRole role, const char *s, float max_w, char *line1,
                   size_t line1_n, char *line2, size_t line2_n, float track);
void font_stencil_text(const char *s, float x, float y, float px, uint32_t c);

/*
 * The wordmark's one stencil step. The wrapper keeps the direct stencil call
 * out of src/ui and owns the 4.0 scale.
 */
void font_wordmark(const char *s, float x, float y, uint32_t c);

/*
 * Runtime text. The fixed chrome passes its recorded stencil role; a string
 * whose every codepoint has an exact 5x7 glyph draws that role, and any other
 * string draws READING at 18 on the same baseline. The width and fit helpers
 * choose the same face, so measurement and drawing agree.
 */
int font_stencil_supports_exact(const char *s);
void font_text_runtime(TextRole role, const char *s, float x, float baseline,
                       uint32_t c, float track);
void font_text_runtime_right(TextRole role, const char *s, float x_right,
                             float baseline, uint32_t c, float track);
float font_width_runtime(TextRole role, const char *s, float track);
void font_fit_runtime(TextRole role, const char *s, float max_w, char *out,
                      size_t out_n, float track);
void font_text_runtime_fit(TextRole role, const char *s, float max_w,
                           char *out, size_t out_n, float x, float baseline,
                           uint32_t c, float track);

/*
 * Host-test trace hook. The render suites assert that a required label was
 * drawn at the settled position and colour; the glyph rectangles alone cannot
 * name the string or the face, so both are recorded. The app leaves this NULL,
 * so the hook costs one branch.
 */
typedef void (*FontTraceFn)(const char *text, float x, float y, float px,
                            uint32_t color, FontFace face, int role,
                            float track);
void font_set_trace(FontTraceFn fn);

/*
 * The stencil fit. The role fit (`font_fit_role`) decodes UTF-8, draws a box
 * for an unsupported codepoint, and never cuts a codepoint.
 */
void font_fit(const char *s, float px, float max_w, char *out, size_t out_n);
void font_fit_face(FontFace face, const char *s, float px, float max_w,
                   char *out, size_t out_n);

#endif
