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
    const char *text = "VITAFTPSHELL";
    const float x = (float)LAYOUT_MARGIN;
    const float y = 8.0f;

    draw_set_additive(1);
    font_wordmark(text, x - 2.0f, y, alpha_color(C_YELLOW, 0.10f));
    font_wordmark(text, x + 2.0f, y, alpha_color(C_YELLOW, 0.10f));
    font_wordmark(text, x, y - 2.0f, alpha_color(C_YELLOW, 0.10f));
    font_wordmark(text, x, y + 2.0f, alpha_color(C_YELLOW, 0.10f));
    draw_set_additive(0);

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
