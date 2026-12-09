/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_GFX_LAYOUT_H
#define VFTP_GFX_LAYOUT_H

/*
 * The settled geometry from docs/DESIGN.md. Panels and screens read these
 * constants; they do not invent a coordinate. Any change here is a design
 * change and must land in docs/DESIGN.md first.
 */

#define LAYOUT_SCREEN_W 960
#define LAYOUT_SCREEN_H 544

#define LAYOUT_MARGIN 18
#define LAYOUT_GUTTER 12
#define LAYOUT_DOCK_GAP 12
#define LAYOUT_LEGEND_GAP 8

#define LAYOUT_HEADER_H 64
#define LAYOUT_PANE_W 456
#define LAYOUT_PANE_H 352
#define LAYOUT_DOCK_H 64
#define LAYOUT_LEGEND_H 22
#define LAYOUT_DOCK_Y 440
#define LAYOUT_LEGEND_Y 510

/*
 * The shared vertical rhythm (D140). Every screen reads these instead of its
 * own band height, row pitch, right inset, or floor clearance; a value that is
 * not here is a named exception in docs/DESIGN.md.
 */
#define LAYOUT_BAND_STRIP_H 22
#define LAYOUT_BAND_H 52
#define LAYOUT_BAND_COMPACT_H 29
#define LAYOUT_ROW_H 32
#define LAYOUT_ACTIONS_ROW_H 30
#define LAYOUT_INSET 14
#define LAYOUT_FLOOR_CLEARANCE 8
#define LAYOUT_RIGHT (LAYOUT_SCREEN_W - LAYOUT_MARGIN - LAYOUT_INSET)

/* The bloom's settled height (U11/R37): it is exactly the gap between the
 * header and the pane tops, so a pane's fade cannot cross the header. */
#define LAYOUT_GLOW_H 12

#define LAYOUT_ROW_NAME_X 42
#define LAYOUT_ROW_VALUE_INSET 14
#define LAYOUT_ROW_ICON_X 14
#define LAYOUT_ROW_ICON_Y 7
#define LAYOUT_ROW_MARK_X 31
#define LAYOUT_ROW_MARK_Y 18
#define LAYOUT_ROW_RISK_X 31
#define LAYOUT_ROW_RISK_Y 4
#define LAYOUT_ROW_CURSOR_X 8
#define LAYOUT_ROW_SCROLL_X 6

/*
 * The floating card shell (R35-R37). Every card-like surface draws in this
 * anatomy inside its settled surface rect: an 8 px floating inset leaves the
 * workspace visible, a 34 px stencil title bar sits in the frame, and a
 * hairline divides it from the body. The body is inset on the left, right, and
 * bottom only, so a surface's own band begins at the body top. The shadow
 * offset, colour, and alpha live in gfx/theme.h.
 */
#define LAYOUT_CARD_FLOAT 8
#define LAYOUT_CARD_INSET 8
#define LAYOUT_CARD_ROW_H 24
#define LAYOUT_CARD_TITLE_H 34
#define LAYOUT_CARD_TITLE_BASELINE 24
#define LAYOUT_CARD_BODY_INSET 14
#define LAYOUT_CARD_HAIRLINE_H 1
#define LAYOUT_CARD_KEYCAP_Y 7
#define LAYOUT_CARD_TITLE_GAP 12
#define LAYOUT_CARD_BODY_TOP (LAYOUT_CARD_TITLE_H + LAYOUT_CARD_HAIRLINE_H)

typedef struct {
    int x, y, w, h;
} LayoutRect;

/*
 * The settled card regions. `safe` is the surface rect from docs/DESIGN.md; it
 * is the safe area that every drawn pixel must stay inside. The frame is the
 * safe rect minus the floating inset; the body lives inside the frame.
 */
LayoutRect layout_card_frame(LayoutRect safe);
LayoutRect layout_card_title_bar(LayoutRect safe);
LayoutRect layout_card_body(LayoutRect safe);
LayoutRect layout_card_shadow(LayoutRect safe);

typedef enum {
    LAYOUT_WORKSPACE = 0,
    LAYOUT_SITES,
    LAYOUT_SITE_EDITOR,
    LAYOUT_SERVER,
    LAYOUT_ACTIONS,
    LAYOUT_CONFIRM,
    LAYOUT_TEXT_ENTRY,
    /* The preview card covers the pane region; the dock and legend stay. */
    LAYOUT_PREVIEW,
    /* U11/R37: the one-field archive read prompt, centred over the preview
     * or the workspace. */
    LAYOUT_PASSWORD,
    /* U6/KTD7: the ninth surface. A 700 px line list, a 212 px command rail,
     * and the shared dock and legend. */
    LAYOUT_TEXT_EDITOR,
    LAYOUT_SURFACE_COUNT
} LayoutSurface;

/* Returns the surface's settled regions, or NULL with count 0. */
const LayoutRect *layout_regions(LayoutSurface surface, unsigned *count);
const char *layout_surface_name(LayoutSurface surface);

#endif
