/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/workspace.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "core/fileicon.h"
#include "gfx/file_icons.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"
#include "ui/preview.h"

#define PANE_Y 76.0f
#define PANE_TITLE_Y 4.0f
#define PANE_INFO_Y 22.5f
#define PANE_PATH_BASELINE 36.5f
#define PANE_READOUT_GAP 8.0f
#define PANE_PATH_GAP 8.0f
#define PANE_PATH_RESERVE_CELLS 12.0f
#define PANE_RULE_Y 43.0f
#define PANE_ROWS_Y 48.0f
#define PANE_INSET 14.0f
#define PANE_CHAMFER 14.0f

static void pane_outline(const LayoutRect *r, uint32_t color, float offset)
{
    float x = (float)r->x + offset;
    float y = (float)r->y + offset;
    float right = (float)(r->x + r->w) + offset;
    float bottom = (float)(r->y + r->h) + offset;

    draw_line(x, y, right - PANE_CHAMFER, y, color);
    draw_line(right - PANE_CHAMFER, y, right, y + PANE_CHAMFER, color);
    draw_line(right, y + PANE_CHAMFER, right, bottom, color);
    draw_line(right, bottom, x, bottom, color);
    draw_line(x, bottom, x, y, color);
}

static void pane_frame(const UiPaneState *p, const LayoutRect *r, int active)
{
    draw_rect((float)r->x, (float)r->y, (float)r->w, (float)r->h, C_PANEL);
    draw_tri((float)(r->x + r->w) - PANE_CHAMFER, (float)r->y, (float)(r->x + r->w),
             (float)r->y + PANE_CHAMFER, (float)(r->x + r->w), (float)r->y,
             C_FIELD);

    pane_outline(r, draw_dim(C_CYAN, 0.45f), 0.0f);

    if (active) {
        pane_outline(r, C_YELLOW, 0.0f);
        pane_outline(r, C_YELLOW, 1.0f);
        if (!p->session_lost) {
            draw_set_additive(1);
            pane_outline(r, draw_dim(C_YELLOW, 0.22f), -2.0f);
            pane_outline(r, draw_dim(C_YELLOW, 0.14f), -1.0f);
            draw_set_additive(0);
        }
    } else {
        ui_wash((float)r->x + 2.0f, (float)r->y + PANE_RULE_Y + 1.0f,
                (float)r->w - 4.0f, (float)r->h - PANE_RULE_Y - 1.0f, 0.025f);
    }
}

static int pane_risk(const UiRow *row)
{
    return row->risk != 0 || row->unsafe != 0;
}

static int row_path(UiPane pane, const UiPaneState *pane_state,
                    const char *name, char *out, size_t cap)
{
    if (ui_pane_is_local(pane)) {
        if (strcmp(pane_state->path, "*") == 0) {
            int n = snprintf(out, cap, "%s", name);
            return n > 0 && (size_t)n < cap;
        }
        Path joined;
        if (path_join(pane_state->path, name, &joined) != PATH_OK)
            return 0;
        int n = snprintf(out, cap, "%s", joined.text);
        return n > 0 && (size_t)n < cap;
    }

    size_t len = strlen(pane_state->path);
    int slash = len > 0 && pane_state->path[len - 1] == '/';
    int n;
    if (strcmp(pane_state->path, "/") == 0)
        n = snprintf(out, cap, "/%s", name);
    else if (slash)
        n = snprintf(out, cap, "%s%s", pane_state->path, name);
    else
        n = snprintf(out, cap, "%s/%s", pane_state->path, name);
    return n > 0 && (size_t)n < cap;
}

static void diamond(float cx, float cy, float r, uint32_t color)
{
    draw_tri(cx, cy - r, cx + r, cy, cx - r, cy, color);
    draw_tri(cx - r, cy, cx + r, cy, cx, cy + r, color);
}

static void risk_diamond(float x, float y, uint32_t color)
{
    diamond(x + 4.0f, y + 4.0f, 4.0f, color);
}

static void risk_cutout(float x, float y)
{
    diamond(x + 4.0f, y + 4.0f, 5.0f, C_FIELD);
}

static void band_path(const char *text, const LayoutRect *r, float x,
                      float max, uint32_t color)
{
    char fitted[PATH_MAX_LEN + 4];

    font_fit_role(TEXT_READING, text, max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    font_text_role_baseline(TEXT_READING, fitted, x, (float)r->y + 36.5f,
                            color, TEXT_TRACK_NONE);
}

static void band(const UiState *state, UiPane pane, const LayoutRect *r)
{
    const UiPaneState *p = &state->panes[pane];
    int active = state->active_pane == pane;
    uint32_t title_color = active ? C_YELLOW : C_DIM;
    uint32_t path_color = active ? C_CYAN : C_CYAN_DIM;

    if (p->session_lost)
        path_color = C_DIM;

    const char *title = ui_pane_is_local(pane) ? "LOCAL" : "REMOTE";
    font_text_role(TEXT_READING, title, (float)r->x + PANE_INSET,
                   (float)r->y + PANE_TITLE_Y, title_color, TEXT_TRACK_TITLE);

    float right = (float)(r->x + r->w) - PANE_INSET;
    float mark_left = right;

    if (p->mark_count > 0) {
        char size[32];
        char count[32];
        fmt_size(size, sizeof(size), p->marked_bytes, p->marked_bytes_known);
        snprintf(count, sizeof(count), "%d MARKED", p->mark_count);
        font_text_role_right(TEXT_READING, size, right, (float)r->y + 4.0f,
                             C_WHITE, TEXT_TRACK_NONE);
        float size_w = font_width_role(TEXT_READING, size, TEXT_TRACK_NONE);
        font_text_role_right(TEXT_READING, count, right - size_w - 12.0f,
                             (float)r->y + 4.0f, C_YELLOW, TEXT_TRACK_NONE);
        mark_left = right - size_w - 12.0f -
                    font_width_role(TEXT_READING, count, TEXT_TRACK_NONE);
    }

    if (p->truncated) {
        float first_w = font_width_role(TEXT_READING, "FIRST 2000",
                                        TEXT_TRACK_NONE);
        float first_x = mark_left - 12.0f - first_w;
        if (p->mark_count == 0)
            first_x = right - first_w;
        font_text_role(TEXT_READING, "FIRST 2000", first_x,
                       (float)r->y + 4.0f, C_YELLOW, TEXT_TRACK_NONE);
    }

    int show_error = p->error[0] != '\0' && !p->loading && !p->session_lost;
    if (show_error) {
        /* A failed action keeps its rows, so the inline failure lives in the
         * path line instead of the empty-pane state. It stays until the next
         * key or a successful listing. */
        char fitted[128];
        font_fit_role(TEXT_READING, p->error, (float)r->w - 2.0f * PANE_INSET,
                      fitted, sizeof(fitted), TEXT_TRACK_NONE);
        font_text_role(TEXT_READING, fitted, (float)r->x + PANE_INSET,
                       (float)r->y + PANE_INFO_Y, C_RED,
                       TEXT_TRACK_NONE);
    } else if (ui_pane_is_local(pane)) {
        const char *path_text = strcmp(p->path, "*") == 0 ? "ALL DRIVES"
                                                          : p->path;
        float text_x = (float)r->x + PANE_INSET;
        float text_max = right - text_x;

        char free_text[32];
        float free_w = 0.0f;
        if (p->free_known) {
            snprintf(free_text, sizeof(free_text), "%s", p->free_text);
            free_w = font_width_role(TEXT_READING, free_text, TEXT_TRACK_NONE);
            float readout = right - free_w - PANE_READOUT_GAP -
                            font_width_role(TEXT_READING, "FREE",
                                            TEXT_TRACK_NONE);
            text_max = readout - PANE_PATH_GAP - text_x;
        }
        if (text_max < 0.0f)
            text_max = 0.0f;

        band_path(path_text, r, text_x, text_max, path_color);

        if (p->free_known) {
            font_text_role_right(TEXT_READING, free_text, right,
                                 (float)r->y + PANE_INFO_Y, C_WHITE,
                                 TEXT_TRACK_NONE);
            font_text_role_right(TEXT_READING, "FREE",
                                 right - free_w - PANE_READOUT_GAP,
                                 (float)r->y + PANE_INFO_Y, C_DIM,
                                 TEXT_TRACK_NONE);
        }
    } else {
        float text_x = (float)r->x + PANE_INSET;
        float text_max = right - text_x;

        if (p->site[0] != '\0') {
            float reserve = PANE_PATH_RESERVE_CELLS *
                            font_advance_role(TEXT_READING);
            char host[128];
            float host_max = text_max - PANE_PATH_GAP - reserve;
            if (host_max < 0.0f)
                host_max = 0.0f;
            font_fit_role(TEXT_READING, p->site, host_max, host,
                          sizeof(host), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, host, text_x,
                                    (float)r->y + PANE_PATH_BASELINE,
                                    C_DIM, TEXT_TRACK_NONE);
            text_x += font_width_role(TEXT_READING, host, TEXT_TRACK_NONE) +
                      PANE_PATH_GAP;
            text_max = right - text_x;
        }
        if (text_max < 0.0f)
            text_max = 0.0f;

        band_path(p->path, r, text_x, text_max, path_color);
    }

    draw_rect((float)r->x + PANE_INSET, (float)r->y + PANE_RULE_Y,
              (float)r->w - 2.0f * PANE_INSET, 1.0f, C_HAIR);
}

static void row_draw(const UiState *state, UiPane pane, const LayoutRect *r,
                     int index)
{
    const UiPaneState *p = &state->panes[pane];
    const UiRow *row = &p->rows[index];
    int active = state->active_pane == pane;
    int selected = index == p->selected;
    int marked = 0;
    char full[PATH_MAX_LEN];

    if (row->type != UI_ROW_UP &&
        row_path(pane, p, row->name, full, sizeof(full)) &&
        ui_state_is_marked(state, pane, full))
        marked = 1;

    float row_y = (float)r->y + PANE_ROWS_Y +
                  (float)(index - p->scroll) * (float)LAYOUT_ROW_H;

    int slab = selected && active;
    if (slab) {
        ui_row_select((float)r->x + 1.0f, row_y, (float)r->w - 2.0f,
                      (float)LAYOUT_ROW_H);
    } else if (selected) {
        ui_wash((float)r->x + 1.0f, row_y, (float)r->w - 2.0f,
                (float)LAYOUT_ROW_H, 0.025f);
        draw_rect((float)r->x + LAYOUT_ROW_CURSOR_X, row_y, 2.0f,
                  (float)LAYOUT_ROW_H, C_HAIR);
    }

    FileIcon icon = file_icon_for(row->name, (UiRowType)row->type, row->debris);
    uint32_t icon_color = slab ? C_FIELD
                               : ((row->type == UI_ROW_DIR ||
                                   row->type == UI_ROW_VOLUME ||
                                   row->type == UI_ROW_UP)
                                      ? C_WHITE
                                      : C_DIM);
    file_icon_draw(icon, (float)r->x + LAYOUT_ROW_ICON_X,
                   row_y + LAYOUT_ROW_ICON_Y, icon_color);

    if (marked) {
        if (slab)
            draw_rect((float)r->x + LAYOUT_ROW_MARK_X - 1.0f,
                      row_y + LAYOUT_ROW_MARK_Y - 1.0f, 8.0f, 8.0f, C_FIELD);
        draw_rect((float)r->x + LAYOUT_ROW_MARK_X,
                  row_y + LAYOUT_ROW_MARK_Y, 6.0f, 6.0f, C_YELLOW);
    }
    if (pane_risk(row)) {
        float x = (float)r->x + LAYOUT_ROW_RISK_X;
        float y = row_y + LAYOUT_ROW_RISK_Y;

        if (slab)
            risk_cutout(x, y);
        risk_diamond(x, y, C_RED);
    }

    float value_right = (float)(r->x + r->w) - PANE_INSET;
    char value[32];
    uint32_t value_color = slab ? C_FIELD : C_DIM;
    if (row->type == UI_ROW_UP) {
        snprintf(value, sizeof(value), "UP");
    } else if (row->type == UI_ROW_DIR) {
        snprintf(value, sizeof(value), "DIR");
    } else if (row->type == UI_ROW_VOLUME) {
        snprintf(value, sizeof(value), "%s", row->readonly ? "DRIVE RO"
                                                              : "DRIVE");
    } else if (row->debris) {
        /* A kept aside is reachable but is never mistaken for the user's
         * file: it names itself in place of a size (D81). */
        snprintf(value, sizeof(value), "ASIDE");
        value_color = slab ? C_FIELD : C_YELLOW;
    } else {
        fmt_size(value, sizeof(value), row->size, row->size_known);
        value_color = row->size_known ? C_WHITE : C_DIM;
    }

    float name_x = (float)r->x + LAYOUT_ROW_NAME_X;
    float name_max = value_right -
                     font_width_role(TEXT_READING, value, TEXT_TRACK_NONE) -
                     12.0f - name_x;
    if (name_max < 24.0f)
        name_max = 24.0f;
    char fitted[PATH_NAME_MAX + 4];
    font_fit_role(TEXT_READING, row->name, name_max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);

    uint32_t name_color =
        slab ? C_FIELD : (row->type == UI_ROW_UP ? C_DIM : C_WHITE);
    font_text_role_baseline(TEXT_READING, fitted, name_x, row_y + 22.0f,
                            name_color, TEXT_TRACK_NONE);
    font_text_role_right(TEXT_READING, value, value_right, row_y + 8.0f,
                         value_color, TEXT_TRACK_NONE);
}

static void rows_draw(const UiState *state, UiPane pane, const LayoutRect *r)
{
    const UiPaneState *p = &state->panes[pane];

    if (p->rows == NULL || p->row_count <= 0)
        return;

    int shown = 0;
    for (int i = p->scroll;
         i < p->row_count && shown < LAYOUT_ROWS_VISIBLE; ++i, ++shown)
        row_draw(state, pane, r, i);

    if (p->row_count > LAYOUT_ROWS_VISIBLE) {
        float track_y = (float)r->y + PANE_ROWS_Y;
        float track_h =
            (float)LAYOUT_ROWS_VISIBLE * (float)LAYOUT_ROW_H;
        float thumb = track_h * (float)LAYOUT_ROWS_VISIBLE /
                      (float)p->row_count;
        if (thumb < 24.0f)
            thumb = 24.0f;
        float max_scroll = (float)(p->row_count - LAYOUT_ROWS_VISIBLE);
        float pos = (track_h - thumb) * (float)p->scroll /
                    (max_scroll > 0.0f ? max_scroll : 1.0f);
        draw_rect((float)(r->x + r->w) - 6.0f, track_y, 2.0f, track_h,
                  C_HAIR);
        draw_rect((float)(r->x + r->w) - 6.0f, track_y + pos, 2.0f, thumb,
                  C_DIM);
    }
}

static void centered_state(const UiState *state, UiPane pane,
                           const LayoutRect *r)
{
    const UiPaneState *p = &state->panes[pane];
    float x = (float)r->x;
    float w = (float)r->w;
    float top = (float)r->y + PANE_ROWS_Y;
    float bottom = (float)(r->y + r->h);
    float y = top + (bottom - top) * 0.5f - 20.0f;

    ui_center(TEXT_READING, "SESSION LOST", x, w, y, C_RED);

    char fitted[128];
    const char *detail = p->error[0] != '\0'
                             ? p->error
                             : "THE SERVER CLOSED THE CONTROL CHANNEL";
    font_fit_role(TEXT_READING, detail, w - 2.0f * PANE_INSET, fitted,
                  sizeof(fitted), TEXT_TRACK_NONE);
    ui_center(TEXT_READING, fitted, x, w, y + 24.0f, C_DIM);

    const char *keys = "X RECONNECT  O DISMISS";
    float kw = font_width_role(TEXT_READING, keys, TEXT_TRACK_NONE);
    float kx = x + (w - kw) * 0.5f;
    font_text_role(TEXT_READING, keys, kx, y + 48.0f, C_DIM,
                   TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, "X", kx, y + 48.0f, C_WHITE,
                   TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, "O",
                   kx + font_width_role(TEXT_READING, "X RECONNECT  ",
                                        TEXT_TRACK_NONE),
                   y + 48.0f, C_WHITE, TEXT_TRACK_NONE);
}

static void not_connected(const UiState *state, const LayoutRect *r)
{
    float x = (float)r->x;
    float w = (float)r->w;
    float y = (float)r->y + 150.0f;
    if (state->sites.connecting) {
        ui_center(TEXT_READING, "CONNECTING", x, w, y, C_YELLOW);
        ui_center(TEXT_READING, "PLEASE WAIT", x, w, y + 24.0f, C_DIM);
        return;
    }
    ui_center(TEXT_READING, "NOT CONNECTED", x, w, y, C_DIM);
    ui_center(TEXT_READING, "TRIANGLE SITES TO CONNECT", x, w, y + 24.0f,
              C_DIM);
}

static void pane_draw(const UiState *state, UiPane pane, const LayoutRect *r)
{
    const UiPaneState *p = &state->panes[pane];
    int active = state->active_pane == pane;

    pane_frame(p, r, active);
    band(state, pane, r);

    if (p->session_lost) {
        centered_state(state, pane, r);
    } else if (!ui_pane_is_local(pane) && !p->connected) {
        not_connected(state, r);
    } else if (p->loading) {
        ui_center(TEXT_READING, "READING", (float)r->x, (float)r->w,
                  (float)r->y + 180.0f, C_WHITE);
    } else if (p->empty && p->error[0] != '\0') {
        ui_center(TEXT_READING, "LISTING FAILED", (float)r->x, (float)r->w,
                  (float)r->y + 170.0f, C_RED);
        font_text_role(TEXT_READING, p->error, (float)r->x + PANE_INSET,
                       (float)r->y + 210.0f, C_DIM, TEXT_TRACK_NONE);
    } else if (p->empty) {
        ui_center(TEXT_READING, "EMPTY FOLDER", (float)r->x, (float)r->w,
                  (float)r->y + 180.0f, C_DIM);
    } else {
        rows_draw(state, pane, r);
    }
}

static void legend_standard(int both_local)
{
    float x = (float)LAYOUT_MARGIN;
    x = ui_keycap("X", both_local ? "OPEN" : "OPEN/SEND", x, 510.0f);
    x = ui_keycap("O", "UP", x, 510.0f);
    x = ui_keycap("SQUARE", "MARK", x, 510.0f);
    x = ui_keycap("TRIANGLE", "ACTIONS", x, 510.0f);
    font_text_role(TEXT_SMALL, "L/R", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "L/R", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "PANE", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "PANE", TEXT_TRACK_NONE) + 20.0f;
    font_text_role(TEXT_SMALL, "START", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "START", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "SERVER", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "SERVER", TEXT_TRACK_NONE) + 20.0f;
    font_text_role(TEXT_SMALL, "SELECT", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "SELECT", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "SITES", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
}

static void legend_font_failure(void)
{
    font_text_role(TEXT_SMALL,
                   "FONT FAILURE - NAMES UPPERCASE ONLY. NON-ASCII BOXED",
                   (float)LAYOUT_MARGIN, 512.0f, C_RED, TEXT_TRACK_NONE);
}

static void legend_reconnect(void)
{
    float x = (float)LAYOUT_MARGIN;
    x = ui_keycap("X", "RECONNECT", x, 510.0f);
    x = ui_keycap("O", "DISMISS", x, 510.0f);
    font_text_role(TEXT_SMALL, "L/R", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "L/R", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "PANE", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "PANE", TEXT_TRACK_NONE) + 20.0f;
    font_text_role(TEXT_SMALL, "START", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "START", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "SERVER", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "SERVER", TEXT_TRACK_NONE) + 20.0f;
    font_text_role(TEXT_SMALL, "SELECT", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "SELECT", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "SITES", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
}

void workspace_draw(const UiState *state)
{
    if (state == NULL)
        return;

    unsigned count = 0;
    const LayoutRect *r = layout_regions(LAYOUT_WORKSPACE, &count);
    if (count < 5)
        return;

    if (state->preview.state == UI_PREVIEW_CLOSED) {
        pane_draw(state, UI_PANE_LOCAL, &r[1]);
        pane_draw(state, ui_pane_right_view(state), &r[2]);
    }

    /* KTD1/R3: the card covers the pane region; drawing it before the dock
     * leaves the transfer lane and the legend visible. */
    preview_draw(state);

    dock_draw(state);

    if (state->preview.state != UI_PREVIEW_CLOSED)
        preview_legend_draw(state);
    else if (!state->font_ready)
        legend_font_failure();
    else if (state->panes[state->active_pane].session_lost)
        legend_reconnect();
    else
        legend_standard(state->right_view != ui_pane_remote_view());
}
