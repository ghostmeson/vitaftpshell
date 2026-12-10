/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_CARD_H
#define VFTP_UI_CARD_H

#include "gfx/draw.h"
#include "gfx/type.h"

/*
 * The one floating card shell (R35-R37). It draws the offset shadow, the
 * raised frame, the stencil title bar, the optional right keycap, the
 * hairline, and the inset, and returns the body rect for the caller's own
 * band or rows. It holds no state.
 *
 * The chrome is one system for every surface: a cyan frame and a yellow
 * title. Only the title string, its role, the optional right keycap, and the
 * body differ.
 *
 * `title_role` is a fixed-chrome stencil role: TEXT_TITLE 2.0 for PREVIEW and
 * PASSWORD, TEXT_EMPHASIS 3.0 for a confirm. `keycap` and `key_label` are
 * both NULL for a surface with no right key, as a confirm has.
 */
Rect ui_card_draw(Rect outer, const char *title, TextRole title_role,
               const char *keycap, const char *key_label);

/*
 * The same shell with an explicit keycap label colour. `ui_card_draw`
 * delegates with C_DIM, so the confirm and password surfaces keep their
 * settled chrome; the preview passes C_RED only for CLOSE (R8).
 */
Rect ui_card_draw_labeled(Rect outer, const char *title, TextRole title_role,
                          const char *keycap, const char *key_label,
                          uint32_t key_color);

#endif
