/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/password.h"

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/card.h"
#include "ui/parts.h"

/*
 * U11/R25-R37: the one-field read prompt inside the shared floating shell.
 * The shell owns the frame, shadow, title bar, hairline, and inset; this file
 * draws the archive band, the single masked row, and the footer that says why
 * the read stopped. The card never decides whether a value is right: the
 * worker validates it and re-requests with WRONG PASSWORD.
 *
 * The geometry is the PASSWORD section of docs/DESIGN.md. The field is the
 * only focusable row, so its bar is always drawn; there is deliberately no
 * second field for the d-pad to reach.
 */

#define PASSWORD_CONTEXT_LABEL_Y 4.0f
#define PASSWORD_ARCHIVE_BASELINE 36.5f
#define PASSWORD_RULE_Y 43.0f

#define PASSWORD_FIELD_Y 56.0f
#define PASSWORD_FIELD_H 34.0f
#define PASSWORD_LABEL_INSET 14.0f
#define PASSWORD_LABEL_DROP 9.0f
#define PASSWORD_VALUE_DROP 10.0f
#define PASSWORD_VALUE_INSET 14.0f
#define PASSWORD_BAR_W 2.0f

#define PASSWORD_FOOTER_DROP 148.0f
#define PASSWORD_HINT_DROP 182.0f

/* R25: one fixed ten-dot mask. The dots do not leak the value's length. */
#define PASSWORD_MASK ".........."

static uint32_t footer_color(UiPasswordError error)
{
    switch (error) {
    case UI_PASSWORD_ERROR_NONE:
        return C_DIM;
    case UI_PASSWORD_ERROR_REQUIRED:
        return C_YELLOW;
    case UI_PASSWORD_ERROR_WRONG:
    case UI_PASSWORD_ERROR_TOO_LONG:
    case UI_PASSWORD_ERROR_IME_UNAVAILABLE:
    default:
        return C_RED;
    }
}

void password_draw(const UiState *state)
{
    unsigned count = 0;
    const LayoutRect *r;
    const UiPassword *password;
    Rect safe;
    Rect body;
    float left;
    float right;
    float field_y;
    float value_right;

    if (state == NULL || state->screen != UI_SCREEN_PASSWORD)
        return;

    r = layout_regions(LAYOUT_PASSWORD, &count);
    if (r == NULL || count < 1)
        return;

    password = &state->password;
    safe.x = (float)r[0].x;
    safe.y = (float)r[0].y;
    safe.w = (float)r[0].w;
    safe.h = (float)r[0].h;

    body = ui_card_draw(safe, "PASSWORD", TEXT_TITLE, "O", "CANCEL");
    left = body.x;
    right = body.x + body.w;

    /* The archive name is context, not a value: stencil label, reading-zone
     * name, exactly like the preview band. */
    font_text_role(TEXT_TITLE, "ARCHIVE", left,
                   body.y + PASSWORD_CONTEXT_LABEL_Y, C_DIM, TEXT_TRACK_NONE);
    if (password->archive[0] != '\0') {
        char fitted[PATH_NAME_MAX + 4];
        font_fit_role(TEXT_READING, password->archive, body.w, fitted,
                      sizeof(fitted), TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, fitted, left,
                                body.y + PASSWORD_ARCHIVE_BASELINE, C_CYAN,
                                TEXT_TRACK_NONE);
    }
    ui_hair(left, body.y + PASSWORD_RULE_Y, body.w);

    field_y = body.y + PASSWORD_FIELD_Y;
    ui_wash(left, field_y, body.w, PASSWORD_FIELD_H, 0.06f);
    draw_rect(left, field_y, PASSWORD_BAR_W, PASSWORD_FIELD_H, C_WHITE);
    font_text_role(TEXT_TITLE, "PASSWORD", left + PASSWORD_LABEL_INSET,
                   field_y + PASSWORD_LABEL_DROP, C_WHITE, TEXT_TRACK_NONE);

    value_right = right - PASSWORD_VALUE_INSET;
    if (password->len > 0 && password->value[0] != '\0') {
        font_text_role_right(TEXT_READING, PASSWORD_MASK, value_right,
                             field_y + PASSWORD_VALUE_DROP, C_WHITE,
                             TEXT_TRACK_NONE);
    } else {
        font_text_role_right(TEXT_TITLE, "NOT SET", value_right,
                             field_y + PASSWORD_VALUE_DROP, C_DIM,
                             TEXT_TRACK_NONE);
    }

    if (password->error[0] != '\0') {
        font_text_role(TEXT_LABEL, password->error, left,
                       body.y + PASSWORD_FOOTER_DROP,
                       footer_color(password->error_kind), TEXT_TRACK_NONE);
    }
    font_text_role(TEXT_SMALL, "X  TYPE PASSWORD", left,
                   body.y + PASSWORD_HINT_DROP, C_DIM, TEXT_TRACK_NONE);
}
