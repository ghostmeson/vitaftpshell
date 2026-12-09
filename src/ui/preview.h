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
 *
 * The shell's returned body carries the band and then the state content. The
 * worker wraps text and bounds an image against the same content rect the
 * renderer draws, so the scroll flag and the drawn window cannot disagree.
 */
#define PREVIEW_BAND_H 82.0f
/* R3: the preview body uses a 26 px line pitch, seven lines in the 205 px
 * content rect. */
#define PREVIEW_LINE_H 26.0f

void preview_draw(const UiState *state);
void preview_legend_draw(const UiState *state);

#endif
