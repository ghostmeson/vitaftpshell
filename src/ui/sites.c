/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/sites.h"

#include <stdio.h>
#include <string.h>

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"

static void card_draw(const UiState *state, const LayoutRect *r)
{
    const UiSiteList *sites = &state->sites;
    const UiSiteRow *site = NULL;
    if (sites->count > 0 && sites->selected >= 0 &&
        sites->selected < sites->count)
        site = &sites->rows[sites->selected];

    Rect card = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(card, 1, C_CYAN);

    font_text_role(TEXT_LABEL, "SELECTED SITE", 32.0f, 86.0f, C_DIM,
                   TEXT_TRACK_NONE);

    if (site == NULL) {
        font_text_role(TEXT_EMPHASIS, "NO SITE", 32.0f, 104.0f, C_DIM,
                   TEXT_TRACK_NONE);
        return;
    }

    char name[128];
    font_fit_role(TEXT_READING, site->name, 540.0f, name, sizeof(name),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, name, 32.0f, 104.0f, C_WHITE,
                   TEXT_TRACK_NONE);

    char host[192];
    char fitted_host[192];
    snprintf(host, sizeof(host), "%s:%u", site->host,
             (unsigned)site->port);
    font_fit_role(TEXT_READING, host, 540.0f, fitted_host,
                  sizeof(fitted_host), TEXT_TRACK_NONE);
    font_text_role_baseline(TEXT_READING, fitted_host, 32.0f, 138.5f,
                            C_CYAN, TEXT_TRACK_NONE);

    font_text_role(TEXT_TITLE, "LOGIN", 600.0f, 104.0f, C_DIM,
                   TEXT_TRACK_NONE);
    if (site->anonymous) {
        font_text_role_right(TEXT_TITLE, "ANONYMOUS", 928.0f, 104.0f, C_WHITE,
                             TEXT_TRACK_NONE);
    } else if (site->username[0] != '\0') {
        char fitted_user[128];
        font_fit_role(TEXT_READING, site->username, 328.0f, fitted_user,
                      sizeof(fitted_user), TEXT_TRACK_NONE);
        font_text_role_right(TEXT_READING, fitted_user, 928.0f, 104.0f, C_WHITE,
                             TEXT_TRACK_NONE);
    } else {
        font_text_role_right(TEXT_TITLE, "--", 928.0f, 104.0f, C_WHITE,
                             TEXT_TRACK_NONE);
    }

    font_text_role(TEXT_TITLE, "PASSWORD", 600.0f, 134.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role_right(TEXT_TITLE,
                         site->anonymous
                             ? "NOT NEEDED"
                             : (site->password_set ? "STORED" : "NOT SET"),
                         928.0f, 134.0f, C_WHITE, TEXT_TRACK_NONE);

    if (sites->connecting) {
        font_text_role(TEXT_LABEL, "CONNECTING...", 32.0f, 160.0f, C_CYAN,
                       TEXT_TRACK_NONE);
    } else if (sites->login_failed) {
        char footer[192];
        char fitted_footer[192];
        snprintf(footer, sizeof(footer), "LOGIN FAILED  -  %s",
                 sites->reply[0] != '\0' ? sites->reply : "NO REPLY");
        font_fit_runtime(TEXT_LABEL, footer, 700.0f, fitted_footer,
                         sizeof(fitted_footer), TEXT_TRACK_NONE);
        font_text_runtime(TEXT_LABEL, fitted_footer, 32.0f,
                          160.0f + font_height_role(TEXT_LABEL), C_RED,
                          TEXT_TRACK_NONE);
    } else if (site->anonymous) {
        font_text_role(TEXT_LABEL, "NO PASSWORD STORED", 32.0f, 160.0f, C_DIM,
                       TEXT_TRACK_NONE);
    } else {
        font_text_role(TEXT_LABEL, "PASSWORDS ARE STORED UNENCRYPTED", 32.0f,
                       160.0f, C_DIM, TEXT_TRACK_NONE);
    }

    font_text_role_right(TEXT_LABEL, "SQUARE TO EDIT", 928.0f, 160.0f, C_DIM,
                         TEXT_TRACK_NONE);
}

static void row_draw(const UiSiteList *sites, const LayoutRect *r, int index,
                     int position)
{
    const UiSiteRow *site = &sites->rows[index];
    float y = 246.0f + (float)position * 30.0f;
    int selected = index == sites->selected;

    if (selected)
        ui_row_select((float)r->x + 1.0f, y, (float)r->w - 2.0f, 30.0f);

    char name[128];
    font_fit_role(TEXT_READING, site->name, 268.0f, name, sizeof(name),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, name, (float)r->x + 32.0f, y + 8.0f,
                   selected ? C_FIELD : C_WHITE, TEXT_TRACK_NONE);

    char host[192];
    char fitted_host[192];
    snprintf(host, sizeof(host), "%s:%u", site->host, (unsigned)site->port);
    font_fit_role(TEXT_READING, host, 520.0f, fitted_host,
                  sizeof(fitted_host), TEXT_TRACK_NONE);
    font_text_role_baseline(TEXT_READING, fitted_host, (float)r->x + 300.0f,
                            y + 22.0f, selected ? C_FIELD : C_CYAN_DIM,
                            TEXT_TRACK_NONE);

    const char *badge = site->anonymous ? "ANON" : "LOGIN";
    font_text_role_right(TEXT_LABEL, badge, (float)(r->x + r->w) - 14.0f,
                         y + 8.0f,
                         selected ? C_FIELD
                                  : (site->anonymous ? C_DIM : C_CYAN),
                         TEXT_TRACK_NONE);
}

static void table_draw(const UiState *state, const LayoutRect *r)
{
    const UiSiteList *sites = &state->sites;

    Rect table = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(table, 0, C_CYAN);

    font_text_role(TEXT_TITLE, "ALL SITES", 32.0f, 206.0f, C_DIM,
                   TEXT_TRACK_TITLE);
    if (sites->save_unavailable)
        font_text_role(TEXT_TITLE, "SAVE UNAVAILABLE", 178.0f, 206.0f, C_RED,
                   TEXT_TRACK_NONE);

    char count[32];
    snprintf(count, sizeof(count), "%d %s", sites->count,
             sites->save_unavailable ? "IN MEMORY" : "SAVED");
    font_text_role_right(TEXT_LABEL, count, 928.0f, 206.0f, C_DIM,
                         TEXT_TRACK_NONE);

    ui_hair(32.0f, 241.0f, 896.0f);

    int first = sites->first;
    if (first < 0)
        first = 0;
    if (first > sites->count - UI_SITES_VISIBLE)
        first = sites->count > UI_SITES_VISIBLE
                    ? sites->count - UI_SITES_VISIBLE
                    : 0;
    for (int i = first;
         i < sites->count && i < first + UI_SITES_VISIBLE; ++i)
        row_draw(sites, r, i, i - first);

    if (sites->count > UI_SITES_VISIBLE) {
        float track_h = (float)UI_SITES_VISIBLE * 30.0f;
        float thumb = track_h * (float)UI_SITES_VISIBLE /
                      (float)sites->count;
        if (thumb < 24.0f)
            thumb = 24.0f;
        float max_first = (float)(sites->count - UI_SITES_VISIBLE);
        float pos = (track_h - thumb) * (float)first /
                    (max_first > 0.0f ? max_first : 1.0f);
        draw_rect((float)(r->x + r->w) - 6.0f, 246.0f, 2.0f, track_h, C_HAIR);
        draw_rect((float)(r->x + r->w) - 6.0f, 246.0f + pos, 2.0f, thumb,
                  C_DIM);
    }
}

static void empty_draw(const UiState *state, const LayoutRect *r)
{
    Rect panel = {18.0f, 76.0f, 924.0f, 352.0f};
    ui_panel_frame(panel, 0, C_CYAN);

    font_text_role(TEXT_TITLE, "ALL SITES", 32.0f, 84.0f, C_DIM,
                   TEXT_TRACK_TITLE);
    font_text_role_right(TEXT_LABEL,
                         state->sites.save_unavailable ? "0 IN MEMORY"
                                                       : "0 SAVED",
                         928.0f, 84.0f, C_DIM, TEXT_TRACK_NONE);
    ui_hair(32.0f, 119.0f, 896.0f);

    float y = 76.0f + (352.0f - 44.0f) * 0.5f - 8.0f;
    ui_center(TEXT_TITLE, "NO SITES", 18.0f, 924.0f, y, C_DIM);
    ui_center(TEXT_LABEL, "TRIANGLE TO ADD A SITE", 18.0f, 924.0f, y + 22.0f,
              C_DIM);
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
    x = ui_keycap("X", "CONNECT", x, 510.0f);
    x = ui_keycap("SQUARE", "EDIT", x, 510.0f);
    x = ui_keycap("TRIANGLE", "NEW", x, 510.0f);
    font_text_role(TEXT_SMALL, "SELECT", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "SELECT", TEXT_TRACK_NONE) + 8.0f;
    font_text_role(TEXT_SMALL, "DELETE", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "DELETE", TEXT_TRACK_NONE) + 20.0f;
    x = ui_keycap("O", "CLOSE", x, 510.0f);
    font_text_role(TEXT_SMALL, "START", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "START", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "SERVER", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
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
