/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/server.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "core/path.h"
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

static const char *server_address(const UiServer *server)
{
    return server->address_known && server->address[0] != '\0'
               ? server->address
               : "--";
}

/* R10: one `host:port` format; the colon attaches to the host. */
static void port_suffix(const UiServer *server, char *out, size_t cap)
{
    snprintf(out, cap, ":%d", server->port);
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

    UiBand title_band = {"STATUS", C_DIM, NULL, 0, NULL, 0, NULL, 0, 0};
    (void)ui_band(panel, &title_band);

    font_text_role(TEXT_HERO, state_word(server), 32.0f, 108.0f,
                   state_color(server), TEXT_TRACK_NONE);

    /* R28: the address the console reports is already a host, not a URL, so
     * it reads as `host:port` with no protocol prefix. */
    const char *address = server_address(server);
    font_text_role(TEXT_EMPHASIS, address, 32.0f, 156.0f,
                   server->run == UI_SERVER_ON ? C_CYAN : C_DIM,
                   TEXT_TRACK_NONE);
    char port[16];
    port_suffix(server, port, sizeof(port));
    font_text_role(TEXT_LABEL, port,
                   32.0f + font_width_role(TEXT_EMPHASIS, address,
                                           TEXT_TRACK_NONE),
                   166.5f, server->run == UI_SERVER_ON ? C_CYAN_DIM : C_DIM,
                   TEXT_TRACK_NONE);

    if (server->error[0] != '\0')
        font_text_runtime(TEXT_LABEL, server->error, 32.0f,
                          190.0f + font_ascent_role(TEXT_LABEL), C_RED,
                          TEXT_TRACK_NONE);

    /* R13: the readouts close on the same 14 px inset as every other panel
     * in the column, not the panel-local width. */
    float right = (float)(r->x + r->w - LAYOUT_INSET);
    if (!server->focus_start) {
        ui_wash(26.0f, 210.0f, right - 26.0f, 30.0f, 0.04f);
        draw_rect(26.0f, 210.0f, 2.0f, 30.0f, C_WHITE);
    }

    char value[32];
    snprintf(value, sizeof(value), "%d", server->port);
    font_text_role(TEXT_TITLE, "PORT", 32.0f, 214.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_EMPHASIS, value, right, 214.0f, C_WHITE,
                         TEXT_TRACK_NONE);

    snprintf(value, sizeof(value), "%d", server->clients);
    font_text_role(TEXT_TITLE, "CLIENTS", 32.0f, 244.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_EMPHASIS, value, right, 244.0f, C_WHITE,
                         TEXT_TRACK_NONE);

    font_text_role(TEXT_TITLE, "ACCESS", 32.0f, 274.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_EMPHASIS, "READ-WRITE", right, 274.0f,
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
    ui_slab(TEXT_TITLE, 32.0f, 340.0f, 488.0f, 40.0f, slab_label, primary,
            server->focus_start);
}

/* The server lists its roots in the upper-case spelling it answers with. */
static void volume_label(Volume volume, char *out, size_t cap)
{
    snprintf(out, cap, "%s", path_volume_name(volume));
    for (char *p = out; *p != '\0'; ++p) {
        if (*p >= 'a' && *p <= 'z')
            *p = (char)(*p - 'a' + 'A');
    }
}

/*
 * R13/AE5: the idle client panel states what the server serves. The volume
 * names come from the same exposure table the server resolves against,
 * filtered by the live mount set the local root listing captured. Before that
 * listing lands the table is the only fact the UI has; once it has landed an
 * absent mount is an absent name.
 */
static void idle_facts_draw(const UiState *state, const UiServer *server)
{
    const float x = 596.0f;

    font_text_role(TEXT_LABEL, "SERVING", x, 160.0f, C_DIM, TEXT_TRACK_NONE);

    float cursor = x;
    int named = 0;
    for (int v = 0; v < VOLUME_COUNT; ++v) {
        if (!path_volume_is_server_exposed((Volume)v))
            continue;
        if (state->mounts_known && (state->mounts & (1u << v)) == 0)
            continue;
        char name[16];
        volume_label((Volume)v, name, sizeof(name));
        font_text_role(TEXT_READING, name, cursor, 182.0f, C_WHITE,
                       TEXT_TRACK_NONE);
        cursor += font_width_role(TEXT_READING, name, TEXT_TRACK_NONE) + 12.0f;
        ++named;
    }
    if (!named)
        font_text_role(TEXT_READING, "--", x, 182.0f, C_DIM, TEXT_TRACK_NONE);

    font_text_role(TEXT_LABEL, "LISTEN", x, 210.0f, C_DIM, TEXT_TRACK_NONE);

    const char *address = server_address(server);
    char port[16];
    char listen[48];
    port_suffix(server, port, sizeof(port));
    snprintf(listen, sizeof(listen), "%s%s", address, port);
    font_text_role(TEXT_READING, listen, x, 232.0f,
                   server->run == UI_SERVER_ON ? C_CYAN : C_DIM,
                   TEXT_TRACK_NONE);
}

static void client_draw(const UiState *state, const LayoutRect *r)
{
    const UiServer *server = &state->server;

    Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(panel, 0, C_CYAN);

    UiBand title_band = {
        "CLIENT",
        C_DIM,
        server->client_active ? "CONNECTED" : NULL,
        C_GREEN,
        NULL,
        0,
        NULL,
        0,
        0,
    };
    (void)ui_band(panel, &title_band);

    if (!server->client_active) {
        font_text_role(TEXT_TITLE, "NO CLIENT", 596.0f, 108.0f, C_DIM,
                   TEXT_TRACK_NONE);
        font_text_role(TEXT_LABEL, "UP TO 4 CLIENTS", 596.0f, 130.0f, C_DIM,
                   TEXT_TRACK_NONE);
        idle_facts_draw(state, server);
        return;
    }

    char fitted_addr[64];
    const char *client_addr =
        server->client_addr[0] != '\0' ? server->client_addr : "--";
    font_text_runtime_fit(TEXT_TITLE, client_addr,
                          (float)LAYOUT_RIGHT - 596.0f, fitted_addr,
                          sizeof(fitted_addr), 596.0f,
                          108.0f + font_ascent_role(TEXT_TITLE), C_WHITE,
                          TEXT_TRACK_NONE);

    const char *op = server->client_op[0] != '\0' ? server->client_op
                                                  : "BROWSING";
    font_text_role(TEXT_TITLE, op, 596.0f, 130.0f, C_WHITE,
                   TEXT_TRACK_NONE);
    float path_x = 596.0f + font_width_role(TEXT_TITLE, op, TEXT_TRACK_NONE) +
                   10.0f;
    char fitted_path[PATH_MAX_LEN + 4];
    font_fit_role(TEXT_READING, server->client_path,
                  (float)LAYOUT_RIGHT - path_x, fitted_path,
                  sizeof(fitted_path), TEXT_TRACK_NONE);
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
    } else if (server->run == UI_SERVER_ON) {
        p.word = "RUNNING";
        p.word_color = C_GREEN;
        snprintf(clients, sizeof(clients), "%d CLIENT%s", server->clients,
                 server->clients == 1 ? "" : "S");
        p.subject = clients;
    } else {
        p.word = "IDLE";
        p.word_color = C_DIM;
        p.subject = "SERVER OFF";
    }

    /* R7: the dock hint follows the focused control, not only the run state. */
    if (!server->focus_start)
        p.left = "X TO EDIT PORT";
    else if (server->run == UI_SERVER_STARTING)
        p.left = "X TO CANCEL";
    else if (server->run == UI_SERVER_ON)
        p.left = "X TO STOP";
    else
        p.left = "X TO START";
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
    if (!state->server.focus_start)
        x = ui_keycap("X", "EDIT PORT", x, (float)LAYOUT_LEGEND_Y);
    else if (state->server.run == UI_SERVER_STARTING)
        x = ui_keycap("X", "CANCEL", x, (float)LAYOUT_LEGEND_Y);
    else if (state->server.run == UI_SERVER_ON)
        x = ui_keycap("X", "STOP SERVER", x, (float)LAYOUT_LEGEND_Y);
    else
        x = ui_keycap("X", "START SERVER", x, (float)LAYOUT_LEGEND_Y);

    x = ui_keycap("O", "CLOSE", x, (float)LAYOUT_LEGEND_Y);
    (void)ui_keycap("UP/DOWN", state->server.focus_start ? "START" : "PORT", x,
                    (float)LAYOUT_LEGEND_Y);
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
