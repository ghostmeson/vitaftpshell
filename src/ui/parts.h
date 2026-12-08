/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_PARTS_H
#define VFTP_UI_PARTS_H

#include <stddef.h>
#include <stdint.h>

#include "gfx/draw.h"
#include "gfx/type.h"

/*
 * Small shared drawing pieces. They know positions and colours, never state:
 * a screen passes the values it read from UiState. This keeps the seven screen
 * files from each reinventing a keycap or a wash.
 */

/* The settled panel chrome without the generic title: satellites get a 14 px
 * top-right chamfer, heroes a 28 px chamfer plus brackets. */
void ui_panel_frame(Rect r, int hero, uint32_t accent);

/* A 1 px rule inside a panel. */
void ui_hair(float x, float y, float w);

/* A 40 px slab button. `primary` is the yellow commit; `focused` adds the
 * 2 px white outline offset 4. */
void ui_slab(TextRole role, float x, float y, float w, float h,
             const char *label, int primary, int focused);

/* A white wash over a panel; alpha is 0..1. */
void ui_wash(float x, float y, float w, float h, float alpha);

/* The cursor row: a cyan slab with near-black content. */
void ui_row_select(float x, float y, float w, float h);

/* Centre a string in [x, x + w] on the role's line. */
void ui_center(TextRole role, const char *s, float x, float w, float y,
               uint32_t color);

/* The keycap's settled shape: an 18 px frame with its label 4 px after it. */
#define UI_KEYCAP_SIZE 18.0f
#define UI_KEYCAP_LABEL_GAP 4.0f
#define UI_KEYCAP_LABEL_X (UI_KEYCAP_SIZE + UI_KEYCAP_LABEL_GAP)

/* An 18 px keycap and its label. `glyph` is "X", "O", "SQUARE", or "TRIANGLE".
 * Returns the x after the label. */
float ui_keycap(const char *glyph, const char *label, float x, float y);

/* A keycap and label right-aligned to `x_right` and kept at or right of
 * `min_x`. A label too wide for the run truncates; nothing is drawn when the
 * run cannot fit. Returns the x where the drawn run starts, or `x_right` when
 * nothing was drawn. */
float ui_keycap_right(const char *glyph, const char *label, float x_right,
                      float y, float min_x);

/* A right-aligned legend run, returning the x of its left edge. */
float ui_legend_right(TextRole role, const char *text, float x_right, float y,
                      uint32_t color);

/* Draw wrapped-free micro copy at a fixed stride. */
void ui_lines(TextRole role, const char *const *lines, int count, float x,
              float y, float stride, uint32_t color);

/* The header identity line, shared by every screen. */
void ui_header_identity(const char *host, int port, const char *state,
                        int connected);

/* The SITES and SITE EDITOR login value: ANONYMOUS or -- on TITLE, a username
 * on READING, right-aligned at 928 on the LOGIN row. */
void ui_login_value(const char *username, int anonymous);

#endif
