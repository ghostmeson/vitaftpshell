/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_PASSWORD_H
#define VFTP_UI_PASSWORD_H

#include "core/uistate.h"

/*
 * U11/R25-R37: the one-field archive read prompt. It draws inside the shared
 * floating shell with a PASSWORD title, the archive name as the band, one
 * masked row, and a footer that names why the prompt is open. The system IME
 * supplies the value; this surface never holds a second field.
 */
void password_draw(const UiState *state);

#endif
