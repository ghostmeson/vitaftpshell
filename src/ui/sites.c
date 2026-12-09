/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/sites.h"

#include <stdio.h>
#include <string.h>

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"

/* The hero card's content inset and row pitch: both on the shared 4 px scale,
 * measured from the band's body so the block stays balanced (R15). */
#define CARD_INSET 8.0f
#define CARD_ROW_PITCH 24.0f

static void card_draw(const UiState *state, const LayoutRect *r)
{
    const UiSiteList *sites = &state->sites;
    const UiSiteRow *site = NULL;
    if (sites->count > 0 && sites->selected >= 0 &&
        sites->selected < sites->count)
        site = &sites->rows[sites->selected];

    Rect card = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(card, 1, C_CYAN);

    /* R12/R26: the hero card takes the compact band. The site name is its
     * subject line, so the redundant `SELECTED SITE` heading is gone. */
    UiBand band = {NULL, 0, NULL, 0, NULL, 0, NULL, 0, 0};
    Rect body = ui_band(card, &band);

    float name_y = body.y + CARD_INSET;
    float host_y = name_y + CARD_ROW_PITCH;
    float footer_y = body.y + body.h - CARD_INSET -
                     font_height_role(TEXT_LABEL);

    if (site == NULL) {
        font_text_role(TEXT_EMPHASIS, "NO SITE", 32.0f, name_y, C_DIM,
                       TEXT_TRACK_NONE);
        return;
    }

    char name[128];
    font_fit_role(TEXT_READING, site->name, 540.0f, name, sizeof(name),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, name, 32.0f, name_y, C_WHITE,
                   TEXT_TRACK_NONE);

    char host[192];
    char fitted_host[192];
    snprintf(host, sizeof(host), "%s:%u", site->host,
             (unsigned)site->port);
    font_fit_role(TEXT_READING, host, 540.0f, fitted_host,
                  sizeof(fitted_host), TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, fitted_host, 32.0f, host_y,
                   C_CYAN, TEXT_TRACK_NONE);

    font_text_role(TEXT_TITLE, "LOGIN", 600.0f, name_y, C_DIM,
                   TEXT_TRACK_NONE);
    ui_login_value(site->username, site->anonymous, name_y);

    font_text_role(TEXT_TITLE, "PASSWORD", 600.0f, host_y, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_TITLE,
                         site->anonymous
                             ? "NOT NEEDED"
                             : (site->password_set ? "STORED" : "NOT SET"),
                         (float)LAYOUT_RIGHT, host_y, C_WHITE, TEXT_TRACK_NONE);

    if (sites->connecting) {
        font_text_role(TEXT_LABEL, "CONNECTING...", 32.0f, footer_y, C_CYAN,
                       TEXT_TRACK_NONE);
    } else if (sites->login_failed) {
        char footer[192];
        char fitted_footer[192];
        snprintf(footer, sizeof(footer), "LOGIN FAILED  -  %s",
                 sites->reply[0] != '\0' ? sites->reply : "NO REPLY");
        font_text_runtime_fit(TEXT_LABEL, footer, 700.0f, fitted_footer,
                              sizeof(fitted_footer), 32.0f,
                              footer_y + font_ascent_role(TEXT_LABEL), C_RED,
                              TEXT_TRACK_NONE);
    } else if (site->anonymous) {
        font_text_role(TEXT_LABEL, "NO PASSWORD STORED", 32.0f, footer_y, C_DIM,
                       TEXT_TRACK_NONE);
    } else {
        font_text_role(TEXT_LABEL, "PASSWORDS ARE STORED UNENCRYPTED", 32.0f,
                       footer_y, C_DIM, TEXT_TRACK_NONE);
    }

    font_text_role_right(TEXT_LABEL, "SQUARE TO EDIT", (float)LAYOUT_RIGHT,
                         footer_y, C_DIM, TEXT_TRACK_NONE);
}

static void row_draw(const UiSiteList *sites, const Rect *body, int index,
                     int position)
{
    const UiSiteRow *site = &sites->rows[index];
    float y = body->y + (float)position * (float)LAYOUT_ROW_H;
    int selected = index == sites->selected;

    if (selected)
        ui_row_select(body->x + 1.0f, y, body->w - 2.0f,
                      (float)LAYOUT_ROW_H);

    char name[128];
    font_fit_role(TEXT_READING, site->name, 268.0f, name, sizeof(name),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, name, body->x + 32.0f, y + 8.0f,
                   selected ? C_FIELD : C_WHITE, TEXT_TRACK_NONE);

    char host[192];
    char fitted_host[192];
    snprintf(host, sizeof(host), "%s:%u", site->host, (unsigned)site->port);
    font_fit_role(TEXT_READING, host, 520.0f, fitted_host,
                  sizeof(fitted_host), TEXT_TRACK_NONE);
    font_text_role_baseline(TEXT_READING, fitted_host, body->x + 300.0f,
                            y + 22.0f, selected ? C_FIELD : C_CYAN_DIM,
                            TEXT_TRACK_NONE);

    const char *badge = site->anonymous ? "ANON" : "LOGIN";
    font_text_role_right(TEXT_LABEL, badge,
                         body->x + body->w - 14.0f, y + 11.5f,
                         selected ? C_FIELD
                                  : (site->anonymous ? C_DIM : C_CYAN),
                         TEXT_TRACK_NONE);
}

static void table_draw(const UiState *state, const LayoutRect *r)
{
    const UiSiteList *sites = &state->sites;

    Rect table = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(table, 0, C_CYAN);

    char count[32];
    snprintf(count, sizeof(count), "%d %s", sites->count,
             sites->save_unavailable ? "IN MEMORY" : "SAVED");
    UiBand title_band = {
        "ALL SITES",
        C_DIM,
        count,
        C_DIM,
        NULL,
        0,
        NULL,
        0,
        0,
    };
    Rect body = ui_band(table, &title_band);

    if (sites->save_unavailable)
        font_text_role(TEXT_TITLE, "SAVE UNAVAILABLE", 178.0f, 202.0f, C_RED,
                   TEXT_TRACK_NONE);

    int first = sites->first;
    if (first < 0)
        first = 0;
    if (first > sites->count - UI_SITES_VISIBLE)
        first = sites->count > UI_SITES_VISIBLE
                    ? sites->count - UI_SITES_VISIBLE
                    : 0;
    for (int i = first;
         i < sites->count && i < first + UI_SITES_VISIBLE; ++i)
        row_draw(sites, &body, i, i - first);

    if (sites->count > UI_SITES_VISIBLE) {
        float track_h = (float)UI_SITES_VISIBLE * (float)LAYOUT_ROW_H;
        float thumb = track_h * (float)UI_SITES_VISIBLE /
                      (float)sites->count;
        if (thumb < 24.0f)
            thumb = 24.0f;
        float max_first = (float)(sites->count - UI_SITES_VISIBLE);
        float pos = (track_h - thumb) * (float)first /
                    (max_first > 0.0f ? max_first : 1.0f);
        draw_rect(body.x + body.w - 6.0f, body.y, 2.0f, track_h, C_HAIR);
        draw_rect(body.x + body.w - 6.0f, body.y + pos, 2.0f, thumb, C_DIM);
    }
}

static void empty_draw(const UiState *state, const LayoutRect *r)
{
    Rect panel = {18.0f, 76.0f, 924.0f, 352.0f};
    ui_panel_frame(panel, 0, C_CYAN);

    char count[32];
    snprintf(count, sizeof(count), "%s",
             state->sites.save_unavailable ? "0 IN MEMORY" : "0 SAVED");
    UiBand title_band = {
        "ALL SITES",
        C_DIM,
        count,
        C_DIM,
        NULL,
        0,
        NULL,
        0,
        0,
    };
    Rect body = ui_band(panel, &title_band);

    float block_h = font_height_role(TEXT_TITLE) + 8.0f + UI_KEYCAP_SIZE;
    float y = body.y + (body.h - block_h) * 0.5f;
    float hint_y = y + font_height_role(TEXT_TITLE) + 8.0f;
    const char *hint = "ADD YOUR FIRST SITE";
    float hint_w = ui_keycap_plate_width("TRIANGLE") + UI_KEYCAP_LABEL_GAP +
                   font_width_role(TEXT_SMALL, hint, TEXT_TRACK_NONE);
    float hint_x = panel.x + (panel.w - hint_w) * 0.5f;

    ui_center(TEXT_TITLE, "NO SITES", panel.x, panel.w, y, C_DIM);
    (void)ui_keycap("TRIANGLE", hint, hint_x, hint_y);
    (void)r;
}

static void dock_sites(const UiState *state)
{
    DockPanel p;
    memset(&p, 0, sizeof(p));

    const UiSiteList *sites = &state->sites;
    const UiSiteRow *site = NULL;
    if (sites->count > 0 && sites->selected >= 0 &&
        sites->selected < sites->count)
        site = &sites->rows[sites->selected];

    if (site == NULL) {
        p.word = "IDLE";
        p.word_color = C_DIM;
        p.subject = "NO SITES";
        p.left = "TRIANGLE TO ADD A SITE";
        p.left_color = C_DIM;
    } else {
        static char host[192];
        p.word = "READY";
        p.word_color = C_DIM;
        p.subject = site->name;
        p.subject_is_name = 1;
        snprintf(host, sizeof(host), "%s:%u", site->host,
                 (unsigned)site->port);
        p.path = host;
        p.right_a = site->anonymous ? "ANON" : "LOGIN";
        p.right_a_color = site->anonymous ? C_DIM : C_CYAN;
        p.left = "X TO CONNECT";
        p.left_color = C_DIM;
    }

    dock_panel_draw(&p);
    dock_badge_draw(state);
}

static void legend_draw(void)
{
    float x = (float)LAYOUT_MARGIN;
    x = ui_keycap("X", "CONNECT", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("SQUARE", "EDIT", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("TRIANGLE", "NEW", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("SELECT", "DELETE", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("O", "CLOSE", x, (float)LAYOUT_LEGEND_Y);
    (void)ui_keycap("START", "SERVER", x, (float)LAYOUT_LEGEND_Y);
}

void sites_draw(const UiState *state)
{
    if (state == NULL)
        return;

    unsigned count = 0;
    const LayoutRect *r = layout_regions(LAYOUT_SITES, &count);
    if (count < 5)
        return;

    if (state->sites.count == 0)
        empty_draw(state, &r[1]);
    else {
        card_draw(state, &r[1]);
        table_draw(state, &r[2]);
    }

    dock_sites(state);
    legend_draw();
}
