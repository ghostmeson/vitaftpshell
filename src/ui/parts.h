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

/* Repaint a hero card's top-right chamfer after its band, so the strip
 * cannot paint into the cut. */
void ui_chamfer_cut(Rect r, float chamfer, uint32_t accent);

/* The hero card's name, host, and footer rows inside the band body. */
void ui_card_rows(Rect body, float *name_y, float *host_y, float *footer_y);

/* One panel band: a 22 px tinted strip carrying the title and its optional
 * metric, an optional subject line with its value, and a closing rule.
 * Returns the body rect below the band. */
typedef struct {
    const char *title;
    uint32_t title_color;
    const char *metric;
    uint32_t metric_color;
    const char *subject;
    uint32_t subject_color;
    const char *value;
    uint32_t value_color;
    int full;
} UiBand;

Rect ui_band(Rect r, const UiBand *band);

/* The 12 px focus light above a pane or the editor's focused panel: zero at
 * the gap, UI_FOCUS_GLOW_ALPHA at the panel's top edge. */
void ui_focus_bloom(float x, float y, float w, uint32_t color);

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

/* The keycap's settled shape: an 18 px minimum frame with its label 4 px after
 * it. A multi-character glyph widens the plate to hold it. */
#define UI_KEYCAP_SIZE 18.0f
#define UI_KEYCAP_LABEL_GAP 4.0f
#define UI_KEYCAP_LABEL_X (UI_KEYCAP_SIZE + UI_KEYCAP_LABEL_GAP)

/* The hero card's right-column label x. The LOGIN value fits between this
 * label's right edge plus 12 px and the shared right edge. */
#define UI_LOGIN_LABEL_X 600.0f

/* The plate width a glyph needs: 18 px for the two shape glyphs and single
 * characters, wider for a multi-character key such as `L/R` or `START`. */
float ui_keycap_plate_width(const char *glyph);

/* An 18 px keycap and its label. `glyph` is "X", "O", "SQUARE", "TRIANGLE", or
 * a multi-character key. Returns the x after the label. */
float ui_keycap(const char *glyph, const char *label, float x, float y);

/* The keycap with an explicit label colour; `ui_keycap` delegates with C_DIM.
 * The preview uses this so only its CLOSE action is red (R8). */
float ui_keycap_color(const char *glyph, const char *label, float x, float y,
                      uint32_t label_color);

/* A keycap and label right-aligned to `x_right` and kept at or right of
 * `min_x`. A label too wide for the run truncates; nothing is drawn when the
 * run cannot fit. Returns the x where the drawn run starts, or `x_right` when
 * nothing was drawn. */
float ui_keycap_right(const char *glyph, const char *label, float x_right,
                      float y, float min_x);

/* The right-aligned keycap with an explicit label colour. */
float ui_keycap_right_color(const char *glyph, const char *label,
                            float x_right, float y, float min_x,
                            uint32_t label_color);

/* A right-aligned legend run, returning the x of its left edge. */
float ui_legend_right(TextRole role, const char *text, float x_right, float y,
                      uint32_t color);

/* Draw wrapped-free micro copy at a fixed stride. */
void ui_lines(TextRole role, const char *const *lines, int count, float x,
              float y, float stride, uint32_t color);

/* The header identity line, shared by every screen. */
void ui_header_identity(const char *host, int port);

/* The SITES and SITE EDITOR login value: ANONYMOUS or -- on TITLE, a username
 * on READING, right-aligned at 928 on the `y` row. */
void ui_login_value(const char *username, int anonymous, float y);

#endif
