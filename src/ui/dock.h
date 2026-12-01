/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_DOCK_H
#define VFTP_UI_DOCK_H

#include <stdint.h>

#include "core/uistate.h"

/*
 * The 64 px transfer strip. `dock_draw` is the WORKSPACE dock with its five
 * settled states; `dock_panel_draw` is the same anatomy for the other screens,
 * which supply their own words.
 */
typedef struct {
    const char *word;
    uint32_t word_color;
    const char *subject;
    /* R11: the subject takes the reading face only when it is a transfer item
     * name; the idle/waiting labels and the `n ITEMS` counts stay stencil. */
    int subject_is_name;
    const char *path;

    const char *right_a;
    uint32_t right_a_color;
    const char *right_b;
    uint32_t right_b_color;

    const char *left;
    uint32_t left_color;
    const char *left2;
    const char *right_text;
    uint32_t right_text_color;
    /* A compact local-lane badge on line three while the network lane is the
     * full dock (KTD22). It reserves its width from the right. */
    const char *badge;
    uint32_t badge_color;

    float progress; /* 0..1; ignored when progress_valid is 0 */
    int progress_valid;
    uint32_t bar_color;
    int focused;
} DockPanel;

void dock_panel_draw(const DockPanel *panel);
void dock_draw(const UiState *state);
/* Draw the local-lane badge over another screen's own dock panel. */
void dock_badge_draw(const UiState *state);

#endif
