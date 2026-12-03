/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_UI_CONFIRM_H
#define VFTP_UI_CONFIRM_H

#include "core/uistate.h"

/* CONFIRM: the one interrupt, drawn in the shared floating card shell at the
 * settled 600 x 300 safe rect. The shell draws the chrome; this screen draws
 * the confirm's context, item list, count, warning, and choices. */
void confirm_draw(const UiState *state);

#endif
