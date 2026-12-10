/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/actions.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"

static const char *action_label(UiAction action)
{
    switch (action) {
    case UI_ACTION_COPY:
        return "COPY";
    case UI_ACTION_MOVE:
        return "MOVE";
    case UI_ACTION_PASTE:
        return "PASTE";
    case UI_ACTION_CLEAR_CLIPBOARD:
        return "CLEAR";
    case UI_ACTION_UPLOAD:
        return "UPLOAD";
    case UI_ACTION_DOWNLOAD:
        return "DOWNLOAD";
    case UI_ACTION_NEW_FOLDER:
        return "NEW FOLDER";
    case UI_ACTION_NEW_TEXT:
        return "NEW TEXT FILE";
    case UI_ACTION_RENAME:
        return "RENAME";
    case UI_ACTION_DELETE:
        return "DELETE";
    case UI_ACTION_REFRESH:
        return "REFRESH";
    case UI_ACTION_DISCONNECT:
        return "DISCONNECT";
    case UI_ACTION_SWITCH_LOCAL:
        return "SWITCH TO LOCAL";
    case UI_ACTION_SWITCH_REMOTE:
        return "SWITCH TO REMOTE";
    case UI_ACTION_PREVIEW:
        return "PREVIEW";
    case UI_ACTION_EDIT_TEXT:
        return "EDIT";
    case UI_ACTION_EXTRACT:
        return "EXTRACT";
    case UI_ACTION_COMPRESS:
        return "COMPRESS TO ZIP";
    case UI_ACTION_INSTALL:
        return "INSTALL";
    case UI_ACTION_INSTALL_ALL:
        return "INSTALL ALL";
    case UI_ACTION_RECONNECT:
        return "RECONNECT";
    default:
        return "";
    }
}

static const char *action_desc(const UiState *state, UiAction action,
                               int local)
{
    UiClipMode clip = state->clip_mode;
    int remote_clip = ui_state_clip_is_remote(state);
    switch (action) {
    case UI_ACTION_COPY:
        return "TO CLIPBOARD";
    case UI_ACTION_MOVE:
        return local ? "TO CLIPBOARD" : "TO LOCAL PANE";
    case UI_ACTION_PASTE:
        if (remote_clip)
            return "DOWNLOAD HERE";
        return clip == UI_CLIP_MOVE ? "MOVE HERE" : "COPY HERE";
    case UI_ACTION_CLEAR_CLIPBOARD:
        return "DISCARD THE CLIPBOARD";
    case UI_ACTION_UPLOAD:
        return "TO REMOTE PANE";
    case UI_ACTION_DOWNLOAD:
        return "TO LOCAL PANE";
    case UI_ACTION_NEW_FOLDER:
        return "CREATE HERE";
    case UI_ACTION_RENAME:
        return "CHANGE THE NAME";
    case UI_ACTION_DELETE:
        return "CANNOT BE UNDONE";
    case UI_ACTION_REFRESH:
        return "READ THE FOLDER AGAIN";
    case UI_ACTION_DISCONNECT:
        return "CLOSE THE SESSION";
    case UI_ACTION_SWITCH_LOCAL:
    case UI_ACTION_SWITCH_REMOTE:
        return "THE RIGHT PANE";
    case UI_ACTION_PREVIEW: {
        /* R2: the row follows the cursor, so its detail names that row. */
        const UiRow *row = ui_state_selected_row(state, (UiPane)state->actions.pane);
        if (row != NULL && row->type != UI_ROW_VOLUME)
            return row->name;
        return "PREVIEW THIS FILE";
    }
    case UI_ACTION_EDIT_TEXT: {
        const UiRow *row = ui_state_selected_row(state, (UiPane)state->actions.pane);
        if (row != NULL && row->type == UI_ROW_FILE)
            return row->name;
        return "EDIT THIS FILE";
    }
    case UI_ACTION_EXTRACT:
        /* R1: the row follows the cursor archive, never the marks. */
        return "INTO A FOLDER BESIDE IT";
    case UI_ACTION_COMPRESS:
        return "TO A NEW ZIP";
    case UI_ACTION_INSTALL:
        return "THIS PACKAGE";
    case UI_ACTION_INSTALL_ALL:
        return "THE MARKED PACKAGES";
    case UI_ACTION_RECONNECT:
        return "TO THE LAST FOLDER";
    case UI_ACTION_NEW_TEXT:
        return "OPENS AN EMPTY EDITOR";
    default:
        return "";
    }
}

static const char *action_consequence(const UiState *state, UiAction action,
                                      int local)
{
    UiClipMode clip = state->clip_mode;
    int remote_clip = ui_state_clip_is_remote(state);
    switch (action) {
    case UI_ACTION_COPY:
        return local ? "COPIES THE MARKS OR THIS ITEM TO THE CLIPBOARD. THEN PASTE."
                     : "ARMS THE SET. PASTE IN A LOCAL PANE.";
    case UI_ACTION_MOVE:
        return local ? "MOVES THE MARKS OR THIS ITEM TO THE CLIPBOARD. THEN PASTE."
                     : "DELETES THE SOURCE AFTER THE COPY VERIFIES.";
    case UI_ACTION_PASTE:
        if (remote_clip)
            return "RECEIVES THE SERVER ITEMS HERE.";
        return clip == UI_CLIP_MOVE
                   ? "MOVES THE CLIPBOARD INTO THIS FOLDER."
                   : "COPIES THE CLIPBOARD INTO THIS FOLDER.";
    case UI_ACTION_CLEAR_CLIPBOARD:
        return "DISCARDS THE COPIED ITEMS.";
    case UI_ACTION_UPLOAD:
        return "SENDS THE SELECTION TO THE REMOTE PANE.";
    case UI_ACTION_DOWNLOAD:
        return "RECEIVES THE ITEM INTO THE LOCAL PANE.";
    case UI_ACTION_NEW_FOLDER:
        return "CREATES A FOLDER IN THIS FOLDER.";
    case UI_ACTION_RENAME:
        return "RENAMES THE SELECTED ITEM.";
    case UI_ACTION_DELETE:
        return "DELETES PERMANENTLY. CANNOT BE UNDONE.";
    case UI_ACTION_REFRESH:
        return "UPDATES THE REMOTE LISTING.";
    case UI_ACTION_DISCONNECT:
        return "ENDS THE FTP SESSION AND CLEARS THE REMOTE PANE.";
    case UI_ACTION_SWITCH_LOCAL:
    case UI_ACTION_SWITCH_REMOTE:
        return "THE OTHER VIEW KEEPS ITS PLACE.";
    case UI_ACTION_PREVIEW:
        return "READS THE FILE WITHOUT CHANGING IT.";
    case UI_ACTION_EDIT_TEXT:
        return "OPENS THE FULL-SCREEN EDITOR.";
    case UI_ACTION_EXTRACT:
        return "UNPACKS THE WHOLE ARCHIVE.";
    case UI_ACTION_COMPRESS:
        return "WRITES ONE NEW ZIP.";
    case UI_ACTION_INSTALL:
        return "VALIDATES, EXTRACTS, AND PROMOTES.";
    case UI_ACTION_INSTALL_ALL:
        return "INSTALLS EACH MARKED VPK IN TURN.";
    case UI_ACTION_NEW_TEXT:
        return "STARTS AN UNTITLED BUFFER. SAVES AS .TXT.";
    case UI_ACTION_RECONNECT:
        return "RETURNS TO THE LAST FOLDER.";
    default:
        return "";
    }
}

static const char *last_segment(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == ':')
            name = p + 1;
    }
    return name;
}

static void ledger_draw(const UiState *state, const LayoutRect *r)
{
    const UiActions *actions = &state->actions;
    UiPane pane = (UiPane)actions->pane;
    int local = ui_pane_is_local(pane);

    Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(panel, 0, C_CYAN);

    char fitted_path[PATH_MAX_LEN + 4];
    font_fit_role(TEXT_READING, actions->path,
                  (float)(r->w - 2 * LAYOUT_INSET), fitted_path,
                  sizeof(fitted_path), TEXT_TRACK_NONE);

    char metric[40];
    uint32_t metric_color = C_DIM;
    if (state->clip_mode != UI_CLIP_NONE) {
        snprintf(metric, sizeof(metric), "%s %d",
                 state->clip_mode == UI_CLIP_MOVE ? "MOVE" : "COPY",
                 state->clip_count);
        metric_color = C_YELLOW;
    } else if (actions->marked > 0) {
        snprintf(metric, sizeof(metric), "%d MARKED", actions->marked);
        metric_color = C_YELLOW;
    } else if ((actions->reason[UI_ACTION_DOWNLOAD][0] != '\0' &&
                strcmp(actions->reason[UI_ACTION_DOWNLOAD], "UNSAFE NAME") ==
                    0) ||
               (actions->reason[UI_ACTION_DELETE][0] != '\0' &&
                strcmp(actions->reason[UI_ACTION_DELETE], "UNSAFE NAME") == 0)) {
        snprintf(metric, sizeof(metric), "UNSAFE NAME");
        metric_color = C_YELLOW;
    } else if (!actions->has_selection) {
        snprintf(metric, sizeof(metric), "NO SELECTION");
        metric_color = C_DIM;
    } else if (actions->reason[UI_ACTION_DELETE][0] != '\0' &&
               actions->protected_root) {
        snprintf(metric, sizeof(metric), "%s",
                 actions->reason[UI_ACTION_DELETE]);
        metric_color = C_YELLOW;
    } else {
        snprintf(metric, sizeof(metric), "1 ITEM");
    }

    UiBand title_band = {
        local ? "LOCAL ACTIONS" : "REMOTE ACTIONS",
        C_DIM,
        metric,
        metric_color,
        fitted_path,
        C_CYAN,
        NULL,
        0,
        1,
    };
    Rect body = ui_band(panel, &title_band);

    int count = actions->visible_count;
    if (count <= 0 || count > UI_ACTION_COUNT) {
        count = UI_ACTION_COUNT;
    }

    const float row_top = body.y;
    const float row_pitch = (float)LAYOUT_ACTIONS_ROW_H;
    const float label_x = 50.0f;
    const float value_right = (float)(r->x + r->w) - LAYOUT_INSET;
    int fit = UI_ACTIONS_VISIBLE;
    int first = actions->first;
    if (first < 0)
        first = 0;
    if (first >= count)
        first = count > 0 ? count - 1 : 0;
    int shown = count - first;
    if (shown > fit)
        shown = fit;

    for (int row = 0; row < shown; ++row) {
        int i = first + row;
        UiAction action =
            (UiAction)(actions->visible_count > 0 ? actions->visible[i] : i);
        float y = row_top + (float)row * row_pitch;
        int selected = action == (UiAction)actions->selected;
        int enabled = actions->enabled[action];

        if (selected)
            ui_row_select((float)r->x + 1.0f, y, (float)r->w - 2.0f,
                          row_pitch);

        const char *label = action_label(action);
        font_text_role_baseline(TEXT_TITLE, label, label_x, y + 22.0f,
                                selected ? C_FIELD
                                         : (enabled ? C_WHITE : C_DIM),
                                TEXT_TRACK_NONE);

        const char *desc =
            enabled ? action_desc(state, action, local)
                    : actions->reason[action];
        uint32_t desc_color =
            selected ? C_FIELD
                     : (enabled
                            ? (action == UI_ACTION_DELETE ? C_YELLOW : C_DIM)
                            : C_DIM);
        /* R24: the description is the row's value, right-aligned. */
        float desc_max = value_right - (label_x +
                                        font_width_role(TEXT_TITLE, label,
                                                        TEXT_TRACK_NONE) +
                                        12.0f);
        if (desc_max < 24.0f)
            desc_max = 24.0f;
        char fitted_desc[PATH_NAME_MAX + 4];
        font_fit_role(TEXT_READING, desc, desc_max, fitted_desc,
                      sizeof(fitted_desc), TEXT_TRACK_NONE);
        float desc_x = value_right -
                       font_width_role(TEXT_READING, fitted_desc,
                                       TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, fitted_desc, desc_x, y + 22.0f,
                                desc_color, TEXT_TRACK_NONE);
    }

    if (count > fit) {
        float track_y = row_top;
        float track_h = (float)fit * row_pitch;
        float thumb = track_h * (float)fit / (float)count;
        if (thumb < 24.0f)
            thumb = 24.0f;
        float max_first = (float)(count - fit);
        float pos = (track_h - thumb) * (float)first /
                    (max_first > 0.0f ? max_first : 1.0f);
        float x = (float)(r->x + r->w) - 6.0f;
        draw_rect(x, track_y, 2.0f, track_h, C_HAIR);
        draw_rect(x, track_y + pos, 2.0f, thumb, C_DIM);
    }
}

static void hero_count(const char *count, const char *label)
{
    float w = font_width_role(TEXT_HERO, count, TEXT_TRACK_NONE);

    font_text_role(TEXT_HERO, count, 596.0f, 148.0f, C_WHITE,
                   TEXT_TRACK_NONE);
    if (label != NULL && label[0] != '\0')
        font_text_role(TEXT_LABEL, label, 596.0f + w + 14.0f, 169.0f, C_DIM,
                       TEXT_TRACK_NONE);
}

static int target_size(const UiState *state, const UiActions *actions,
                       UiAction selected, uint64_t *bytes, int *known)
{
    if (selected == UI_ACTION_EXTRACT) {
        *bytes = actions->extract_size;
        *known = actions->extract_size_known;
        return actions->extract_path[0] != '\0';
    }
    if (selected == UI_ACTION_COMPRESS) {
        *bytes = actions->compress_bytes;
        *known = actions->compress_bytes_known;
        return actions->compress_count > 0;
    }

    if (actions->marked > 0) {
        const UiPaneState *pane = &state->panes[state->active_pane];
        *bytes = pane->marked_bytes;
        *known = pane->marked_bytes_known;
        return 1;
    }

    const UiRow *row = ui_state_selected_row(state, state->active_pane);
    if (row == NULL) {
        *bytes = 0;
        *known = 0;
        return 0;
    }
    *bytes = row->size;
    *known = row->size_known;
    return 1;
}

static void target_draw(const UiState *state, const LayoutRect *r)
{
    const UiActions *actions = &state->actions;
    UiPane pane = (UiPane)actions->pane;
    int local = ui_pane_is_local(pane);
    UiAction selected = (UiAction)actions->selected;
    int switches = selected == UI_ACTION_SWITCH_LOCAL ||
                   selected == UI_ACTION_SWITCH_REMOTE;
    int clipboard_row = selected == UI_ACTION_COPY ||
                        (selected == UI_ACTION_MOVE && local);

    Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    ui_panel_frame(panel, 0, C_CYAN);

    char fitted_dest[PATH_MAX_LEN + 4];
    font_fit_role(TEXT_READING, switches ? "--" : actions->dest,
                  (float)(r->w - 2 * LAYOUT_INSET), fitted_dest,
                  sizeof(fitted_dest), TEXT_TRACK_NONE);

    /* R26: the pane word is already in the ledger title, so the target band
     * carries no third LOCAL/REMOTE. The summary below still names a pane for
     * the switch. */
    UiBand title_band = {
        "TARGET",
        C_DIM,
        NULL,
        0,
        fitted_dest,
        C_CYAN,
        NULL,
        0,
        1,
    };
    (void)ui_band(panel, &title_band);

    int protected_root = actions->protected_root;

    uint64_t bytes = 0;
    int known = 0;
    int have_size = target_size(state, actions, selected, &bytes, &known);

    if (switches) {
        font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "PANE", 596.0f, 178.0f, C_DIM, TEXT_TRACK_NONE);
    } else if (selected == UI_ACTION_PASTE && state->clip_mode != UI_CLIP_NONE) {
        char count[32];
        snprintf(count, sizeof(count), "%d", state->clip_count);
        hero_count(count, "CLIPBOARD");
    } else if (selected == UI_ACTION_REFRESH) {
        font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "FOLDER", 596.0f, 178.0f, C_DIM, TEXT_TRACK_NONE);
    } else if (selected == UI_ACTION_DISCONNECT) {
        font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SESSION", 596.0f, 178.0f, C_DIM, TEXT_TRACK_NONE);
    } else if (selected == UI_ACTION_EXTRACT) {
        /* R1: the cursor archive, even while a marked set is armed. */
        if (actions->extract_path[0] == '\0') {
            font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
            font_text_role(TEXT_TITLE, "NO SELECTION", 596.0f, 178.0f, C_DIM, TEXT_TRACK_NONE);
        } else {
            const char *name = last_segment(actions->extract_path);
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, name, 332.0f, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role(TEXT_READING, fitted, 596.0f, 148.0f, C_WHITE, TEXT_TRACK_NONE);
            char size[32];
            fmt_size(size, sizeof(size), bytes, known);
            font_text_role(TEXT_TITLE, size, 596.0f, 178.0f, known ? C_WHITE : C_DIM, TEXT_TRACK_NONE);
        }
    } else if (selected == UI_ACTION_COMPRESS) {
        /* R13: the marks in this folder, or the cursor row. */
        if (actions->compress_count <= 0) {
            font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
            font_text_role(TEXT_TITLE, "NO SELECTION", 596.0f, 178.0f, C_DIM, TEXT_TRACK_NONE);
        } else if (actions->compress_count > 1) {
            char count[32];
            snprintf(count, sizeof(count), "%d", actions->compress_count);
            hero_count(count, "MARKED");
            char total[32];
            fmt_size(total, sizeof(total), bytes, known);
            font_text_role_right(TEXT_LABEL, total, (float)LAYOUT_RIGHT,
                                 169.0f, C_WHITE, TEXT_TRACK_NONE);
        } else {
            const char *name = last_segment(actions->compress_path);
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, name, 332.0f, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role(TEXT_READING, fitted, 596.0f, 148.0f, C_WHITE, TEXT_TRACK_NONE);
            char size[32];
            fmt_size(size, sizeof(size), bytes, known);
            font_text_role(TEXT_TITLE, size, 596.0f, 178.0f, known ? C_WHITE : C_DIM, TEXT_TRACK_NONE);
        }
    } else if (!actions->has_selection && actions->marked == 0) {
        font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "NO SELECTION", 596.0f, 178.0f, C_DIM, TEXT_TRACK_NONE);
    } else if (protected_root) {
        font_text_role(TEXT_EMPHASIS, "--", 596.0f, 148.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, actions->reason[UI_ACTION_DELETE], 596.0f, 178.0f, C_YELLOW, TEXT_TRACK_NONE);
    } else if (actions->marked > 0) {
        char count[32];
        snprintf(count, sizeof(count), "%d", actions->marked);
        hero_count(count, "MARKED");
        char total[32];
        fmt_size(total, sizeof(total), bytes, known);
        font_text_role_right(TEXT_LABEL, total, (float)LAYOUT_RIGHT, 169.0f,
                             C_WHITE, TEXT_TRACK_NONE);
    } else {
        const char *name = last_segment(actions->path);
        char fitted[PATH_NAME_MAX + 4];
        font_fit_role(TEXT_READING, name, 332.0f, fitted, sizeof(fitted), TEXT_TRACK_NONE);
        font_text_role(TEXT_READING, fitted, 596.0f, 148.0f, C_WHITE, TEXT_TRACK_NONE);
        char size[32];
        fmt_size(size, sizeof(size), bytes, known && have_size);
        font_text_role(TEXT_TITLE, size, 596.0f, 178.0f, known ? C_WHITE : C_DIM, TEXT_TRACK_NONE);
    }

    ui_hair(596.0f, 210.0f, 332.0f);

    font_text_role(TEXT_LABEL, "DESTINATION", 596.0f, 224.0f, C_DIM, TEXT_TRACK_NONE);
    int targets_other =
        selected == UI_ACTION_UPLOAD ||
        (!local && (selected == UI_ACTION_DOWNLOAD ||
                    selected == UI_ACTION_MOVE));
    const char *destination =
        selected == UI_ACTION_DISCONNECT || switches
            ? "--"
            : ((selected == UI_ACTION_COMPRESS &&
                actions->compress_name[0] != '\0')
                   ? actions->compress_name
                   : (clipboard_row ? "CLIPBOARD"
                                    : (targets_other ? actions->other
                                                     : actions->dest)));
    float dest_x = 596.0f + font_width_role(TEXT_LABEL, "DESTINATION", TEXT_TRACK_NONE) + 8.0f;
    char fitted_destination[PATH_MAX_LEN + 4];
    font_fit_role(TEXT_READING, destination, (float)LAYOUT_RIGHT - dest_x,
                  fitted_destination, sizeof(fitted_destination),
                  TEXT_TRACK_NONE);
    font_text_role_right(TEXT_READING, fitted_destination,
                         (float)LAYOUT_RIGHT, 224.0f, C_CYAN, TEXT_TRACK_NONE);

    /* R14: the action name, its consequence, and its note are one block on the
     * same 18 px line stride. The consequence wraps at a space rather than
     * being fitted, so it never ends mid-word. */
    font_text_role(TEXT_TITLE, action_label(selected), 596.0f, 300.0f, C_WHITE, TEXT_TRACK_NONE);
    char line1[128];
    char line2[128];
    int lines = font_wrap_role(TEXT_LABEL,
                               action_consequence(state, selected, local),
                               332.0f, line1, sizeof(line1), line2,
                               sizeof(line2), TEXT_TRACK_NONE);
    font_text_role(TEXT_LABEL, line1, 596.0f, 318.0f, C_DIM,
                   TEXT_TRACK_NONE);
    if (lines > 1)
        font_text_role(TEXT_LABEL, line2, 596.0f, 336.0f, C_DIM,
                       TEXT_TRACK_NONE);

    if (actions->marked > 1)
        font_text_role(TEXT_LABEL, "MARKS STAY AFTER THE OPERATION", 596.0f,
                       318.0f + 18.0f * (float)(lines > 0 ? lines : 1),
                       C_DIM, TEXT_TRACK_NONE);
}

static void dock_actions(const UiState *state)
{
    const UiActions *actions = &state->actions;
    DockPanel p;
    memset(&p, 0, sizeof(p));

    p.word = "READY";
    p.word_color = C_DIM;
    UiAction dock_selected = (UiAction)actions->selected;
    int dock_switch = dock_selected == UI_ACTION_SWITCH_LOCAL ||
                      dock_selected == UI_ACTION_SWITCH_REMOTE;
    p.subject = action_label(dock_selected);
    p.path = dock_selected == UI_ACTION_DISCONNECT || dock_switch
                 ? "--"
                 : (dock_selected == UI_ACTION_EXTRACT
                        ? (actions->extract_path[0] != '\0'
                               ? actions->extract_path
                               : "--")
                        : (dock_selected == UI_ACTION_COMPRESS
                               ? (actions->compress_name[0] != '\0'
                                      ? actions->compress_name
                                      : actions->dest)
                               : ((dock_selected == UI_ACTION_COPY ||
                                   dock_selected == UI_ACTION_MOVE)
                                      ? "CLIPBOARD"
                                      : ((dock_selected == UI_ACTION_PREVIEW ||
                                          dock_selected ==
                                              UI_ACTION_EDIT_TEXT)
                                             ? actions->path
                                             : actions->dest))));
    if (state->clip_mode != UI_CLIP_NONE) {
        p.right_a = "CLIPBOARD";
        p.right_a_color = C_YELLOW;
    } else if (actions->marked > 0) {
        p.right_a = "MARKED";
        p.right_a_color = C_YELLOW;
    } else if (!actions->has_selection) {
        p.right_a = "NO SELECTION";
        p.right_a_color = C_DIM;
    } else {
        p.right_a = "1 ITEM";
        p.right_a_color = C_DIM;
    }

    UiAction selected = (UiAction)actions->selected;
    if (state->status[0] != '\0') {
        p.left = state->status;
        p.left_color = C_YELLOW;
    } else if (!actions->enabled[selected] &&
               actions->reason[selected][0] != '\0') {
        p.left = actions->reason[selected];
        p.left_color = C_YELLOW;
    } else if (state->clip_mode != UI_CLIP_NONE &&
               selected == UI_ACTION_PASTE) {
        p.left = "X TO PASTE";
        p.left_color = C_WHITE;
    } else {
        p.left = "X TO RUN";
        p.left_color = C_WHITE;
    }

    dock_panel_draw(&p);
    dock_badge_draw(state);
}

static void legend_draw(void)
{
    float x = (float)LAYOUT_MARGIN;
    x = ui_keycap("X", "RUN", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("O", "CLOSE", x, (float)LAYOUT_LEGEND_Y);
    (void)ui_keycap("UP/DOWN", "ACTION", x, (float)LAYOUT_LEGEND_Y);
}

void actions_draw(const UiState *state)
{
    if (state == NULL)
        return;

    unsigned count = 0;
    const LayoutRect *r = layout_regions(LAYOUT_ACTIONS, &count);
    if (count < 5)
        return;

    ledger_draw(state, &r[1]);
    target_draw(state, &r[2]);
    dock_actions(state);
    legend_draw();
}
