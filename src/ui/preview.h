/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_PREVIEW_H
#define VFTP_UI_PREVIEW_H

#include "core/uistate.h"

/*
 * The preview card (KTD1, U7). It is workspace state, not a screen: the card
 * covers the pane region and the workspace draws it above the panes and below
 * the dock. The legend is the card's own, because R22 lists exactly the keys a
 * card state accepts. An image body draws the slot draw.c already holds; the
 * caller uploads the payload's pixels before the frame (U8).
 */
void preview_draw(const UiState *state);
void preview_legend_draw(const UiState *state);

#endif
