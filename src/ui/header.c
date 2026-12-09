/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/header.h"

#include <stdio.h>

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/parts.h"
#include "ui/render.h"

#define HEADER_NAME_Y 42.0f
#define HEADER_SERVER_Y 46.0f
#define HEADER_GROUP_GAP 24.0f

/* The wordmark's pool: the stencil is 284 x 28 at the 4.0 step, and the glow
 * quad pads it by 20 px on every side so the radial falloff reaches zero
 * before the header's edges (R37, KTD12). */
#define WORDMARK_TEXT "VITAFTPSHELL"
#define WORDMARK_Y 8.0f
#define WORDMARK_W ((float)(sizeof(WORDMARK_TEXT) - 1u) * (float)FONT_ADVANCE * \
                        PX_HERO - PX_HERO)
#define WORDMARK_H ((float)FONT_GLYPH_H * PX_HERO)
#define WORDMARK_GLOW_PAD 20.0f
#define WORDMARK_GLOW_ALPHA 0.12f

static uint32_t alpha_color(uint32_t color, float alpha)
{
    if (alpha <= 0.0f)
        return 0;
    if (alpha > 1.0f)
        alpha = 1.0f;
    uint32_t a = (uint32_t)(alpha * 255.0f + 0.5f);
    return (a << 24) | (color & 0x00FFFFFFu);
}

static void wordmark(void)
{
    const char *text = WORDMARK_TEXT;
    const float x = (float)LAYOUT_MARGIN;
    const float y = WORDMARK_Y;

    /* One radial pool behind the stencil; the four hard-offset copies are
     * retired (R36, R40). */
    draw_glow(x - WORDMARK_GLOW_PAD, y - WORDMARK_GLOW_PAD,
              WORDMARK_W + 2.0f * WORDMARK_GLOW_PAD,
              WORDMARK_H + 2.0f * WORDMARK_GLOW_PAD, C_YELLOW,
              WORDMARK_GLOW_ALPHA);

    /* Chroma: one offset per side, as in the settled header. */
    font_wordmark(text, x - 2.0f, y, alpha_color(C_YELLOW, 0.45f));
    font_wordmark(text, x + 2.0f, y, alpha_color(C_CYAN, 0.35f));
    font_wordmark(text, x, y, C_YELLOW);
}

static void server_line(const UiState *state)
{
    int connected = state->panes[ui_pane_remote_view()].connected;
    const char *connection = connected ? "CONNECTED" : "NOT CONNECTED";
    int on = state->server.run != UI_SERVER_OFF;
    const char *word = state->server.run == UI_SERVER_STARTING
                           ? "STARTING"
                           : (on ? "ON" : "OFF");
    float rx = (float)LAYOUT_RIGHT;

    if (state->server.run == UI_SERVER_ON) {
        char clients[24];
        if (state->server.clients == 1)
            snprintf(clients, sizeof(clients), "1 CLIENT");
        else
            snprintf(clients, sizeof(clients), "%d CLIENTS",
                     state->server.clients);
        float w = font_width_role(TEXT_SMALL, clients, TEXT_TRACK_NONE);
        font_text_role(TEXT_SMALL, clients, rx - w, HEADER_SERVER_Y, C_WHITE,
                       TEXT_TRACK_NONE);
        rx -= w + 12.0f;
    }

    float word_w = font_width_role(TEXT_SMALL, word, TEXT_TRACK_NONE);
    uint32_t word_color = state->server.run == UI_SERVER_STARTING
                              ? C_YELLOW
                              : (on ? C_GREEN : C_DIM);
    font_text_role(TEXT_SMALL, word, rx - word_w, HEADER_SERVER_Y, word_color,
                   TEXT_TRACK_NONE);
    float server_right = rx - word_w - 12.0f;
    font_text_role_right(TEXT_SMALL, "SERVER", server_right, HEADER_SERVER_Y,
                         C_DIM, TEXT_TRACK_NONE);

    /* The connection state shares the line, laid out inward from the server
     * block so the two measured runs cannot meet. */
    float block_left =
        server_right -
        font_width_role(TEXT_SMALL, "SERVER", TEXT_TRACK_NONE);
    float connection_w = font_width_role(TEXT_SMALL, connection,
                                         TEXT_TRACK_NONE);
    float connection_x = block_left - HEADER_GROUP_GAP - connection_w;
    if (connection_x >= (float)LAYOUT_MARGIN)
        font_text_role(TEXT_SMALL, connection, connection_x, HEADER_SERVER_Y,
                       connected ? C_GREEN : C_DIM, TEXT_TRACK_NONE);
}

void header_draw(const UiState *state)
{
    if (state == NULL)
        return;

    wordmark();
    font_text_role(TEXT_TITLE, ui_screen_name(state->screen),
                   (float)LAYOUT_MARGIN, HEADER_NAME_Y, C_WHITE,
                   TEXT_TRACK_SCREEN);

    int connected = state->panes[ui_pane_remote_view()].connected;
    if (connected)
        ui_header_identity(state->site_host, state->site_port);
    server_line(state);
}
