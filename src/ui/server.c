/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/server.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"

static const char *state_word(const UiServer *server)
{
    switch (server->run) {
    case UI_SERVER_STARTING:
        return "STARTING";
    case UI_SERVER_ON:
        return "ON";
    case UI_SERVER_OFF:
    default:
        return "OFF";
    }
}

static uint32_t state_color(const UiServer *server)
{
    switch (server->run) {
    case UI_SERVER_STARTING:
        return C_YELLOW;
    case UI_SERVER_ON:
        return C_GREEN;
    case UI_SERVER_OFF:
    default:
        return C_DIM;
    }
}

static void status_draw(const UiState *state, const LayoutRect *r)
{
    const UiServer *server = &state->server;

    Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(panel, 0, C_CYAN);

    font_text_role(TEXT_TITLE, "STATUS", 32.0f, 84.0f, C_DIM,
                   TEXT_TRACK_TITLE);
    if (draw_text_ready()) {
        float word_w = font_width_role(TEXT_HERO, state_word(server),
                                       TEXT_TRACK_NONE);
        draw_rect(28.0f, 108.0f, word_w + 8.0f, TEXT_PX,
                  state_color(server));
        font_text_role(TEXT_HERO, state_word(server), 32.0f, 108.0f, C_FIELD,
                       TEXT_TRACK_NONE);
    } else {
        font_text_role(TEXT_HERO, state_word(server), 32.0f, 108.0f,
                       state_color(server), TEXT_TRACK_NONE);
    }

    font_text_role(TEXT_LABEL, "FTP://", 32.0f, 156.0f, C_DIM,
                   TEXT_TRACK_NONE);
    float ip_x = 32.0f + font_width_role(TEXT_LABEL, "FTP://",
                                        TEXT_TRACK_NONE) + 8.0f;
    const char *address =
        server->address_known && server->address[0] != '\0'
            ? server->address
            : "--";
    font_text_role(TEXT_EMPHASIS, address, ip_x, 156.0f,
                   server->run == UI_SERVER_ON ? C_CYAN : C_DIM,
                   TEXT_TRACK_NONE);
    char port[16];
    snprintf(port, sizeof(port), ":%d", server->port);
    font_text_role(TEXT_LABEL, port,
                   ip_x + font_width_role(TEXT_EMPHASIS, address,
                                          TEXT_TRACK_NONE) + 6.0f,
                   156.0f, server->run == UI_SERVER_ON ? C_CYAN_DIM : C_DIM,
                   TEXT_TRACK_NONE);

    if (server->error[0] != '\0')
        font_text_role(TEXT_LABEL, server->error, 32.0f, 190.0f, C_RED,
                       TEXT_TRACK_NONE);

    if (server->port_focus) {
        ui_wash(26.0f, 210.0f, 516.0f, 30.0f, 0.04f);
        draw_rect(26.0f, 210.0f, 2.0f, 30.0f, C_WHITE);
    }

    char value[32];
    snprintf(value, sizeof(value), "%d", server->port);
    font_text_role(TEXT_TITLE, "PORT", 32.0f, 214.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_EMPHASIS, value, 538.0f, 214.0f, C_WHITE,
                         TEXT_TRACK_NONE);

    snprintf(value, sizeof(value), "%d", server->clients);
    font_text_role(TEXT_TITLE, "CLIENTS", 32.0f, 244.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_EMPHASIS, value, 538.0f, 244.0f, C_WHITE,
                         TEXT_TRACK_NONE);

    font_text_role(TEXT_TITLE, "ACCESS", 32.0f, 274.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_EMPHASIS, "READ-WRITE", 538.0f, 274.0f,
                         C_WHITE, TEXT_TRACK_NONE);

    const char *slab_label;
    int primary = 0;
    if (server->run == UI_SERVER_OFF) {
        slab_label = "START SERVER";
        primary = 1;
    } else if (server->run == UI_SERVER_STARTING) {
        slab_label = "CANCEL";
        primary = 1;
    } else {
        slab_label = "STOP SERVER";
    }
    ui_slab(32.0f, 340.0f, 488.0f, 40.0f, slab_label, primary,
            server->focus_start);
}

static void client_draw(const UiState *state, const LayoutRect *r)
{
    const UiServer *server = &state->server;

    Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(panel, 0, C_CYAN);

    font_text_role(TEXT_TITLE, "CLIENT", 596.0f, 84.0f, C_DIM,
                   TEXT_TRACK_TITLE);

    if (!server->client_active) {
        font_text_role(TEXT_TITLE, "NO CLIENT", 596.0f, 108.0f, C_DIM,
                   TEXT_TRACK_NONE);
        font_text_role(TEXT_LABEL, "UP TO 4 CLIENTS", 596.0f, 130.0f, C_DIM,
                   TEXT_TRACK_NONE);
        return;
    }

    font_text_role_right(TEXT_LABEL, "CONNECTED", 928.0f, 84.0f, C_GREEN,
                         TEXT_TRACK_NONE);
    font_text_role(TEXT_READING,
                   server->client_addr[0] != '\0' ? server->client_addr
                                                   : "--",
                   596.0f, 108.0f, C_WHITE, TEXT_TRACK_NONE);

    const char *op = server->client_op[0] != '\0' ? server->client_op
                                                  : "BROWSING";
    font_text_role(TEXT_TITLE, op, 596.0f, 130.0f, C_WHITE,
                   TEXT_TRACK_NONE);
    float path_x = 596.0f + font_width_role(TEXT_TITLE, op, TEXT_TRACK_NONE) +
                   10.0f;
    char fitted_path[PATH_MAX_LEN + 4];
    font_fit_role(TEXT_READING, server->client_path, 928.0f - path_x,
                  fitted_path, sizeof(fitted_path), TEXT_TRACK_NONE);
    font_text_role_baseline(TEXT_READING, fitted_path, path_x, 144.0f,
                            C_CYAN, TEXT_TRACK_NONE);

    char bytes[96];
    if (server->client_total_known) {
        char done[32];
        char total[32];
        fmt_size(done, sizeof(done), server->client_bytes, 1);
        fmt_size(total, sizeof(total), server->client_total, 1);
        snprintf(bytes, sizeof(bytes), "%s OF %s", done, total);
        font_text_role(TEXT_LABEL, bytes, 596.0f, 150.0f, C_WHITE,
                       TEXT_TRACK_NONE);
    } else {
        font_text_role(TEXT_LABEL, "NO TRANSFER", 596.0f, 150.0f, C_DIM,
                       TEXT_TRACK_NONE);
    }

    font_text_role(TEXT_LABEL, "UP TO 4 CLIENTS", 596.0f, 170.0f, C_DIM,
                       TEXT_TRACK_NONE);
}

static void dock_server(const UiState *state)
{
    const UiServer *server = &state->server;

    if (state->dock.active &&
        (state->dock.direction == XFER_DIR_SERVER_UPLOAD ||
         state->dock.direction == XFER_DIR_SERVER_DOWNLOAD)) {
        dock_draw(state);
        return;
    }

    DockPanel p;
    memset(&p, 0, sizeof(p));
    char clients[32];
    char port[24];

    if (server->run == UI_SERVER_STARTING) {
        p.word = "STARTING";
        p.word_color = C_YELLOW;
        p.subject = "SERVER";
        p.left = "X TO CANCEL";
    } else if (server->run == UI_SERVER_ON) {
        p.word = "RUNNING";
        p.word_color = C_GREEN;
        snprintf(clients, sizeof(clients), "%d CLIENT%s", server->clients,
                 server->clients == 1 ? "" : "S");
        p.subject = clients;
        p.left = "X TO STOP";
    } else {
        p.word = "IDLE";
        p.word_color = C_DIM;
        p.subject = "SERVER OFF";
        p.left = "X TO START";
    }

    p.left_color = C_WHITE;
    snprintf(port, sizeof(port), "PORT %d", server->port);
    p.right_a = port;
    p.right_a_color = C_DIM;
    dock_panel_draw(&p);
    dock_badge_draw(state);
}

static void legend_draw(const UiState *state)
{
    float x = (float)LAYOUT_MARGIN;
    if (state->server.run == UI_SERVER_STARTING)
        x = ui_keycap("X", "CANCEL", x, 510.0f);
    else if (state->server.run == UI_SERVER_ON)
        x = ui_keycap("X", "STOP SERVER", x, 510.0f);
    else
        x = ui_keycap("X", "START SERVER", x, 510.0f);

    x = ui_keycap("O", "CLOSE", x, 510.0f);

    font_text_role(TEXT_SMALL, "UP/DOWN", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "UP/DOWN", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, state->server.focus_start ? "START" : "PORT", x,
                   512.0f, C_DIM, TEXT_TRACK_NONE);
}

void server_draw(const UiState *state)
{
    if (state == NULL)
        return;

    unsigned count = 0;
    const LayoutRect *r = layout_regions(LAYOUT_SERVER, &count);
    if (count < 5)
        return;

    status_draw(state, &r[1]);
    client_draw(state, &r[2]);
    dock_server(state);
    legend_draw(state);
}
