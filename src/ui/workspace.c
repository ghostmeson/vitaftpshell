/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/workspace.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "core/fileicon.h"
#include "core/listing.h"
#include "gfx/file_icons.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"
#include "ui/preview.h"

#define PANE_Y 76.0f
#define PANE_PATH_RESERVE_CELLS 12.0f
#define PANE_PATH_GAP 8.0f
#define PANE_INSET ((float)LAYOUT_INSET)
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
        /* One 12 px fade above the active pane, base-bright; a lost session
         * keeps its settled suppression (R36/KTD12). */
        if (!p->session_lost)
            ui_focus_bloom((float)r->x, (float)r->y, (float)r->w, C_YELLOW);
        pane_outline(r, C_YELLOW, 0.0f);
    } else {
        ui_wash((float)r->x + 2.0f, (float)r->y + (float)LAYOUT_BAND_H,
                (float)r->w - 4.0f,
                (float)r->h - (float)LAYOUT_BAND_H, 0.025f);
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

static void append(char *out, size_t cap, const char *text)
{
    size_t used = strlen(out);
    size_t len = strlen(text);

    if (used + len + 1 > cap)
        return;
    memcpy(out + used, text, len + 1);
}

static Rect band(const UiState *state, UiPane pane, const LayoutRect *r)
{
    const UiPaneState *p = &state->panes[pane];
    int active = state->active_pane == pane;
    uint32_t title_color = active ? C_YELLOW : C_DIM;
    uint32_t path_color = active ? C_CYAN : C_CYAN_DIM;
    char metric[96];
    char subject[PATH_MAX_LEN + 192];
    char value[48];
    uint32_t metric_color = C_DIM;
    uint32_t value_color = C_WHITE;
    float left = (float)r->x + PANE_INSET;
    float right = (float)(r->x + r->w) - PANE_INSET;
    float width = right - left;

    if (p->session_lost)
        path_color = C_DIM;

    metric[0] = '\0';
    subject[0] = '\0';
    value[0] = '\0';

    if (p->truncated) {
        append(metric, sizeof(metric), "FIRST 2000");
        metric_color = C_YELLOW;
    }
    if (p->mark_count > 0) {
        char size[32];
        char count[32];

        fmt_size(size, sizeof(size), p->marked_bytes, p->marked_bytes_known);
        snprintf(count, sizeof(count), "%d MARKED", p->mark_count);
        if (metric[0] != '\0')
            append(metric, sizeof(metric), "  ");
        append(metric, sizeof(metric), count);
        append(metric, sizeof(metric), "  ");
        append(metric, sizeof(metric), size);
        metric_color = C_YELLOW;
    }

    if (p->error[0] != '\0' && !p->loading && !p->session_lost) {
        /* A failed action keeps its rows, so the inline failure lives in the
         * subject line instead of the empty-pane state. It stays until the
         * next key or a successful listing. */
        font_fit_role(TEXT_READING, p->error, width, subject, sizeof(subject),
                      TEXT_TRACK_NONE);
        path_color = C_RED;
    } else if (ui_pane_is_local(pane)) {
        const char *path_text = strcmp(p->path, "*") == 0 ? "ALL DRIVES"
                                                          : p->path;
        float text_max = width;

        if (p->free_known) {
            snprintf(value, sizeof(value), "FREE %s", p->free_text);
            text_max -= font_width_role(TEXT_READING, value,
                                        TEXT_TRACK_NONE) +
                        PANE_PATH_GAP;
        }
        if (text_max < 0.0f)
            text_max = 0.0f;
        font_fit_role(TEXT_READING, path_text, text_max, subject,
                      sizeof(subject), TEXT_TRACK_NONE);
    } else {
        float text_max = width;

        /* U10/R13: a folder whose known permissions grant no write bit says
         * so in the value slot; the name and path are never hidden. Unknown
         * permissions draw no badge. */
        if (p->perm_known && (p->perm_mask & LISTING_PERM_WRITES) == 0) {
            snprintf(value, sizeof(value), "READ ONLY");
            value_color = C_RED;
            text_max -= font_width_role(TEXT_READING, value,
                                        TEXT_TRACK_NONE) +
                        PANE_PATH_GAP;
            if (text_max < 0.0f)
                text_max = 0.0f;
        }

        if (p->site[0] != '\0') {
            char host[128];
            const char *separator = "  ";
            float separator_w = font_width_role(TEXT_READING, separator,
                                                TEXT_TRACK_NONE);
            float reserve = PANE_PATH_RESERVE_CELLS *
                            font_advance_role(TEXT_READING);
            float host_max = text_max - separator_w - reserve;

            if (host_max < 0.0f)
                host_max = 0.0f;
            font_fit_role(TEXT_READING, p->site, host_max, host,
                          sizeof(host), TEXT_TRACK_NONE);
            append(subject, sizeof(subject), host);
            append(subject, sizeof(subject), separator);
            text_max -= font_width_role(TEXT_READING, host, TEXT_TRACK_NONE) +
                        separator_w;
        }
        if (text_max < 0.0f)
            text_max = 0.0f;

        {
            char fitted[PATH_MAX_LEN + 4];

            font_fit_role(TEXT_READING, p->path, text_max, fitted,
                          sizeof(fitted), TEXT_TRACK_NONE);
            append(subject, sizeof(subject), fitted);
        }
    }

    {
        Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
        UiBand band = {
            ui_pane_is_local(pane) ? "LOCAL" : "REMOTE",
            title_color,
            metric[0] != '\0' ? metric : NULL,
            metric_color,
            subject[0] != '\0' ? subject : NULL,
            path_color,
            value[0] != '\0' ? value : NULL,
            value_color,
            1,
        };

        return ui_band(panel, &band);
    }
}

static void row_draw(const UiState *state, UiPane pane, const Rect *body,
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

    float row_y = (float)body->y +
                  (float)(index - p->scroll) * (float)LAYOUT_ROW_H;

    int slab = selected && active;
    if (slab) {
        ui_row_select((float)body->x + 1.0f, row_y, (float)body->w - 2.0f,
                      (float)LAYOUT_ROW_H);
    } else if (selected) {
        ui_wash((float)body->x + 1.0f, row_y, (float)body->w - 2.0f,
                (float)LAYOUT_ROW_H, 0.025f);
        draw_rect((float)body->x + LAYOUT_ROW_CURSOR_X, row_y, 2.0f,
                  (float)LAYOUT_ROW_H, C_HAIR);
    }

    FileIcon icon = file_icon_for(row->name, (UiRowType)row->type, row->debris);
    uint32_t icon_color = slab ? C_FIELD
                               : ((row->type == UI_ROW_DIR ||
                                   row->type == UI_ROW_VOLUME ||
                                   row->type == UI_ROW_UP)
                                      ? C_WHITE
                                      : C_DIM);
    file_icon_draw(icon, (float)body->x + LAYOUT_ROW_ICON_X,
                   row_y + LAYOUT_ROW_ICON_Y, icon_color);

    if (marked) {
        if (slab)
            draw_rect((float)body->x + LAYOUT_ROW_MARK_X - 1.0f,
                      row_y + LAYOUT_ROW_MARK_Y - 1.0f, 8.0f, 8.0f, C_FIELD);
        draw_rect((float)body->x + LAYOUT_ROW_MARK_X,
                  row_y + LAYOUT_ROW_MARK_Y, 6.0f, 6.0f, C_YELLOW);
    }
    if (pane_risk(row)) {
        float x = (float)body->x + LAYOUT_ROW_RISK_X;
        float y = row_y + LAYOUT_ROW_RISK_Y;

        if (slab)
            risk_cutout(x, y);
        risk_diamond(x, y, C_RED);
    }

    float value_right = (float)(body->x + body->w) - PANE_INSET;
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

    float name_x = (float)body->x + LAYOUT_ROW_NAME_X;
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

static void rows_draw(const UiState *state, UiPane pane, const Rect *body)
{
    const UiPaneState *p = &state->panes[pane];

    if (p->rows == NULL || p->row_count <= 0)
        return;

    /* R3/R4: the drawn window is UI_ROWS_VISIBLE, the same value the reducer
     * scrolls by, so the last visible row stays clear of the pane floor. */
    int shown = 0;
    for (int i = p->scroll;
         i < p->row_count && shown < UI_ROWS_VISIBLE; ++i, ++shown)
        row_draw(state, pane, body, i);

    if (p->row_count > UI_ROWS_VISIBLE) {
        float track_y = (float)body->y;
        float track_h =
            (float)UI_ROWS_VISIBLE * (float)LAYOUT_ROW_H;
        float thumb = track_h * (float)UI_ROWS_VISIBLE /
                      (float)p->row_count;
        if (thumb < 24.0f)
            thumb = 24.0f;
        float max_scroll = (float)(p->row_count - UI_ROWS_VISIBLE);
        float pos = (track_h - thumb) * (float)p->scroll /
                    (max_scroll > 0.0f ? max_scroll : 1.0f);
        draw_rect((float)(body->x + body->w) - 6.0f, track_y, 2.0f, track_h,
                  C_HAIR);
        draw_rect((float)(body->x + body->w) - 6.0f, track_y + pos, 2.0f,
                  thumb, C_DIM);
    }
}

static void centered_state(const UiState *state, UiPane pane,
                           const LayoutRect *r)
{
    const UiPaneState *p = &state->panes[pane];
    float x = (float)r->x;
    float w = (float)r->w;
    float top = (float)r->y + (float)LAYOUT_BAND_H;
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
    Rect body;

    pane_frame(p, r, active);
    body = band(state, pane, r);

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
        rows_draw(state, pane, &body);
    }
}

static const char *open_verb(const UiState *state)
{
    const UiRow *row = ui_state_selected_row(state, state->active_pane);

    /* R6: the legend names the reducer's Cross action for the cursor row. A
     * mark never changes it; Cross always acts on the row under the cursor. */
    return ui_state_row_is_vpk(row) ? "INSTALL" : "OPEN";
}

static float legend_static_keys(float x)
{
    x = ui_keycap("L/R", "PANE", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("START", "SERVER", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("SELECT", "SITES", x, (float)LAYOUT_LEGEND_Y);
    return x;
}

static void legend_standard(const UiState *state)
{
    float x = (float)LAYOUT_MARGIN;

    x = ui_keycap("X", open_verb(state), x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("O", "UP", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("SQUARE", "MARK", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("TRIANGLE", "ACTIONS", x, (float)LAYOUT_LEGEND_Y);
    (void)legend_static_keys(x);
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

    x = ui_keycap("X", "RECONNECT", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("O", "DISMISS", x, (float)LAYOUT_LEGEND_Y);
    (void)legend_static_keys(x);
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
        legend_standard(state);
}
