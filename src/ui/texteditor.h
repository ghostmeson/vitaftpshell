/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_TEXTEDITOR_H
#define VFTP_UI_TEXTEDITOR_H

#include "core/uistate.h"

/*
 * U6/KTD7: the ninth surface. It owns its header (path, line position, dirty),
 * its 700 px line list, its 212 px command rail, and the shared dock and
 * legend. The renderer only reads the copied window; the reducer owns every
 * cursor, pan, rail, and find fact.
 */
void texteditor_draw(const UiState *state);

#endif
