/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/card.h"

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/parts.h"

/*
 * The shared floating card shell (R35-R37). The geometry lives in layout.h and
 * the shadow's offset, colour, and alpha in theme.h; this file only draws that
 * anatomy. The frame floats inside the surface rect, so the workspace shows
 * around it and the offset shadow has something to fall on. The title bar is a
 * filled strip with a 4 px leading accent edge (R10); the fill stops at the
 * frame's top-right chamfer instead of repainting the corner, so the satellite
 * frame stays the one owner of the cut.
 */

/* The satellite frame's chamfer; ui_panel_frame draws the same cut. */
#define CARD_CHAMFER 14.0f
/* R10: the leading accent edge of the filled bar. */
#define CARD_BAR_ACCENT_W 4.0f
/* Keep a useful run of the surface title beside the right keycap. */
#define CARD_MIN_TITLE_W 96.0f
/* One shell means one chrome: the frame is the structural cyan and the title
 * keeps the confirm's yellow. Only the title string, role, keycap, and body
 * change. */
#define CARD_FRAME_ACCENT C_CYAN
#define CARD_TITLE_COLOR C_YELLOW
/* The bar's edge is the title's accent, so the strip and the title read as one
 * heading block rather than a second frame line. */
#define CARD_BAR_ACCENT CARD_TITLE_COLOR

static uint32_t shadow_fill(void)
{
    float a = CARD_SHADOW_ALPHA;

    if (a < 0.0f)
        a = 0.0f;
    if (a > 1.0f)
        a = 1.0f;
    return (CARD_SHADOW_COLOR & 0x00FFFFFFu) |
           ((uint32_t)(a * 255.0f + 0.5f) << 24);
}

static float title_track(TextRole role)
{
    return role == TEXT_TITLE ? TEXT_TRACK_TITLE : TEXT_TRACK_NONE;
}

Rect ui_card_draw(Rect safe, const char *title, TextRole title_role,
                  const char *keycap, const char *key_label)
{
    return ui_card_draw_labeled(safe, title, title_role, keycap, key_label,
                                C_DIM);
}

Rect ui_card_draw_labeled(Rect safe, const char *title, TextRole title_role,
                          const char *keycap, const char *key_label,
                          uint32_t key_color)
{
    /* Every settled card rect is integer geometry from layout.c. The cast
     * keeps the frame, body, and shadow on the same pixel grid. */
    LayoutRect safe_l = {(int)safe.x, (int)safe.y, (int)safe.w, (int)safe.h};
    LayoutRect frame_l = layout_card_frame(safe_l);
    LayoutRect shadow_l = layout_card_shadow(safe_l);
    LayoutRect body_l = layout_card_body(safe_l);
    Rect frame = {(float)frame_l.x, (float)frame_l.y, (float)frame_l.w,
                  (float)frame_l.h};
    Rect shadow = {(float)shadow_l.x, (float)shadow_l.y, (float)shadow_l.w,
                   (float)shadow_l.h};
    Rect body = {(float)body_l.x, (float)body_l.y, (float)body_l.w,
                 (float)body_l.h};
    const char *glyph = (keycap != NULL && keycap[0] != '\0' &&
                         key_label != NULL && key_label[0] != '\0')
                            ? keycap
                            : NULL;
    float left = frame.x + (float)LAYOUT_CARD_BODY_INSET;
    float right = frame.x + frame.w - (float)LAYOUT_CARD_BODY_INSET;
    float key_x;
    float title_max;

    draw_rect(shadow.x, shadow.y, shadow.w, shadow.h, shadow_fill());
    ui_panel_frame(frame, 0, CARD_FRAME_ACCENT);

    /* R10: the filled strip, then its 4 px leading accent edge. */
    draw_rect(frame.x + 1.0f, frame.y + 1.0f,
              frame.w - 1.0f - CARD_CHAMFER,
              (float)LAYOUT_CARD_TITLE_H - 1.0f, C_HAIR);
    draw_rect(frame.x + 1.0f, frame.y + 1.0f, CARD_BAR_ACCENT_W,
              (float)LAYOUT_CARD_TITLE_H - 1.0f, CARD_BAR_ACCENT);
    ui_hair(left, frame.y + (float)LAYOUT_CARD_TITLE_H,
            frame.w - 2.0f * (float)LAYOUT_CARD_BODY_INSET);

    if (glyph != NULL) {
        key_x = ui_keycap_right_color(glyph, key_label, right,
                                      frame.y + (float)LAYOUT_CARD_KEYCAP_Y,
                                      left + CARD_MIN_TITLE_W, key_color);
    } else {
        key_x = right;
    }

    title_max = (key_x < right ? key_x - (float)LAYOUT_CARD_TITLE_GAP : right) -
                left;
    if (title_max < 0.0f)
        title_max = 0.0f;
    if (title != NULL && title[0] != '\0') {
        char fitted[256];
        float track = title_track(title_role);

        font_fit_role(title_role, title, title_max, fitted, sizeof(fitted),
                      track);
        font_text_role_baseline(title_role, fitted, left,
                                frame.y + (float)LAYOUT_CARD_TITLE_BASELINE,
                                CARD_TITLE_COLOR, track);
    }

    return body;
}
