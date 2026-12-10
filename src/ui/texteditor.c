/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/texteditor.h"

#include <stdio.h>
#include <string.h>

#include "gfx/draw.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/dock.h"
#include "ui/parts.h"

/*
 * U6/KTD7: the TEXT EDITOR screen. The settled geometry gives a 700 px line
 * list and a 212 px rail with the shared dock and legend. A line never wraps:
 * the window carries a byte slice, a tab is four display columns, and the
 * renderer measures the prefix before it draws so no glyph leaves the body.
 *
 * U8/R34: the screen header is the line list's heading, so the list draws no
 * band and starts at the region top with fifteen rows at the 22 px pitch. The
 * rail takes the shared compact band, its rows start at the returned body top,
 * and the header sits on the two-line grid at the 928 right edge.
 */

#define EDITOR_PITCH 22.0f
#define EDITOR_ROWS UI_TEXTEDITOR_LINES
#define EDITOR_SLAB_X 62.0f
#define EDITOR_SLAB_W 656.0f
#define EDITOR_TEXT_X 70.0f
#define EDITOR_TEXT_MAX_W 640.0f
#define EDITOR_OVERLONG_X 700.0f
#define EDITOR_NUMBER_RIGHT 60.0f
#define EDITOR_ROW_BASELINE 18.0f
#define EDITOR_RAIL_PITCH 30.0f
#define EDITOR_RAIL_HINT_GAP 16.0f
#define EDITOR_HEADER_PATH_Y 22.0f
#define EDITOR_HEADER_LINE_Y 46.0f

static const char *const rail_labels[UI_TEXTEDITOR_ROW_COUNT] = {
    "FIND", "REPLACE", "SAVE", "REVERT", "INSERT", "DELETE",
};


/* A tab expands to four display columns; every other byte is copied as-is so
 * the PVF face sees whole UTF-8 codepoints. `disp_of` maps an original byte
 * offset to its display byte offset for the match spans. */
static size_t expand_line(const UiTextEditorLine *line, char *out, size_t cap,
                          size_t *disp_of)
{
    uint32_t len = line->len;
    size_t used = 0;
    size_t src = 0;

    if (cap == 0)
        return 0;
    if (len > UI_TEXTEDITOR_LINE_MAX)
        len = UI_TEXTEDITOR_LINE_MAX;
    for (src = 0; src <= len; ++src) {
        if (disp_of != NULL)
            disp_of[src] = used;
        if (src == len)
            break;
        if (line->text[src] == '\t') {
            if (used + 4 >= cap)
                break;
            out[used++] = ' ';
            out[used++] = ' ';
            out[used++] = ' ';
            out[used++] = ' ';
        } else {
            if (used + 1 >= cap)
                break;
            out[used++] = line->text[src];
        }
    }
    out[used] = '\0';
    if (disp_of != NULL)
        disp_of[src < len ? src : len] = used;
    return used;
}

static void header_draw(const UiState *state, const LayoutRect *r)
{
    const UiTextEditor *editor = &state->texteditor;
    const UiTextEditorView *view = &editor->view;
    const char *path = view->path[0] != '\0' ? view->path : editor->path;
    /* R12: an untitled buffer has no path until its first save. */
    const char *shown = path[0] != '\0' ? path : "UNTITLED";
    char fitted[PATH_MAX_LEN + 4];
    char line[32];

    float path_max =
        (float)LAYOUT_RIGHT - ((float)r->x + (float)LAYOUT_MARGIN) -
        font_width_role(TEXT_TITLE, "UNSAVED", TEXT_TRACK_TITLE) - 12.0f;
    font_fit_role(TEXT_READING, shown, path_max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, fitted, (float)r->x + (float)LAYOUT_MARGIN,
                   EDITOR_HEADER_PATH_Y, C_CYAN, TEXT_TRACK_NONE);

    snprintf(line, sizeof(line), "LINE %u OF %u",
             view->line_count > 0 ? view->cursor_line + 1u : 0u,
             view->line_count);
    font_text_role(TEXT_LABEL, line, (float)r->x + (float)LAYOUT_MARGIN,
                   EDITOR_HEADER_LINE_Y, C_DIM, TEXT_TRACK_NONE);

    font_text_role_right(TEXT_TITLE, "UNSAVED", (float)LAYOUT_RIGHT,
                         EDITOR_HEADER_PATH_Y,
                         view->dirty ? C_WHITE : C_DIM, TEXT_TRACK_NONE);

    if (view->state == UI_TEXTEDITOR_SESSION_LOST)
        font_text_role_right(TEXT_TITLE, "SESSION LOST", (float)LAYOUT_RIGHT,
                             EDITOR_HEADER_LINE_Y, C_RED, TEXT_TRACK_NONE);
}

static void match_draw(const char *display, const char *fitted,
                       const size_t *disp_of, const UiTextEditorLine *line,
                       int has_current, uint32_t current_start, float y)
{
    size_t fitted_len = strlen(fitted);
    int cut = fitted_len >= 2 && fitted[fitted_len - 1] == '.' &&
              fitted[fitted_len - 2] == '.';

    if (cut)
        fitted_len -= 2;
    if (cut && line->len > 0) {
        /* The fitted string may have replaced a codepoint with "..", so the
         * kept display length is the measured prefix, not the byte count. */
        size_t keep = fitted_len;
        while (keep > 0 && (display[keep - 1] & 0xC0) == 0x80)
            keep--;
        fitted_len = keep;
    }
    if (line->match_count == 0 || fitted_len == 0)
        return;

    for (int m = 0; m < line->match_count; ++m) {
        size_t start = line->matches[m].start;
        size_t end = line->matches[m].end;
        size_t show_start;
        size_t show_end;
        char prefix[UI_TEXTEDITOR_LINE_MAX * 4 + 1];
        char span[UI_TEXTEDITOR_LINE_MAX * 4 + 1];
        size_t prefix_len;
        size_t span_len;
        float x;
        float w;
        int current;

        if (start > line->len)
            start = line->len;
        if (end > line->len)
            end = line->len;
        show_start = disp_of[start];
        show_end = disp_of[end];
        if (show_start >= fitted_len)
            continue;
        if (show_end > fitted_len)
            show_end = fitted_len;
        if (show_end <= show_start)
            continue;
        prefix_len = show_start;
        if (prefix_len >= sizeof(prefix))
            prefix_len = sizeof(prefix) - 1;
        memcpy(prefix, display, prefix_len);
        prefix[prefix_len] = '\0';
        span_len = show_end - show_start;
        if (span_len >= sizeof(span))
            span_len = sizeof(span) - 1;
        memcpy(span, display + show_start, span_len);
        span[span_len] = '\0';
        x = EDITOR_TEXT_X + font_width_role(TEXT_READING, prefix,
                                            TEXT_TRACK_NONE);
        w = font_width_role(TEXT_READING, span, TEXT_TRACK_NONE);
        current = has_current && (uint32_t)start >= current_start;
        /* R13: a span is a yellow underline; the current match on the cursor
         * line also carries a wash so it reads as a slab. */
        if (current)
            ui_wash(x, y + 3.0f, w, 16.0f, 0.30f);
        draw_rect(x, y + EDITOR_ROW_BASELINE - 1.0f, w, 2.0f, C_YELLOW);
    }
}

static void rows_draw(const UiState *state, const LayoutRect *r)
{
    const UiTextEditor *editor = &state->texteditor;
    const UiTextEditorView *view = &editor->view;
    int focused = !editor->rail_focus;
    uint32_t first = view->first_line;

    /* R1/R34: no band here; the screen header above is the heading, so row
     * one starts at the region top. */
    for (int i = 0; i < EDITOR_ROWS; ++i) {
        uint32_t index = first + (uint32_t)i;
        const UiTextEditorLine *line;
        char number[16];
        char display[UI_TEXTEDITOR_LINE_MAX * 4 + 1];
        char fitted[UI_TEXTEDITOR_LINE_MAX * 4 + 1];
        size_t disp_of[UI_TEXTEDITOR_LINE_MAX + 1];
        float y = (float)r->y + (float)i * EDITOR_PITCH;
        int cursor;
        uint32_t color;

        if (index >= view->line_count)
            break;
        line = &view->lines[i];
        cursor = index == view->cursor_line;

        if (cursor) {
            if (focused) {
                ui_row_select(EDITOR_SLAB_X, y, EDITOR_SLAB_W, EDITOR_PITCH);
            } else {
                ui_wash(EDITOR_SLAB_X, y, EDITOR_SLAB_W, EDITOR_PITCH, 0.03f);
                draw_rect(EDITOR_SLAB_X, y, 2.0f, EDITOR_PITCH, C_CYAN);
            }
        }

        snprintf(number, sizeof(number), "%u", index + 1u);
        font_text_role_right(TEXT_LABEL, number, EDITOR_NUMBER_RIGHT,
                             y + 6.0f, cursor ? C_WHITE : C_DIM,
                             TEXT_TRACK_NONE);

        expand_line(line, display, sizeof(display), disp_of);
        font_fit_role(TEXT_READING, display,
                      cursor && view->overlong ? EDITOR_TEXT_MAX_W - 20.0f
                                               : EDITOR_TEXT_MAX_W,
                      fitted, sizeof(fitted), TEXT_TRACK_NONE);
        {
            int has_current = cursor && view->cursor_column >= view->horizontal;
            uint32_t current_start =
                has_current ? view->cursor_column - view->horizontal : 0;
            match_draw(display, fitted, disp_of, line, has_current,
                       current_start, y);
        }

        color = cursor && focused ? C_FIELD : C_WHITE;
        font_text_role_baseline(TEXT_READING, fitted, EDITOR_TEXT_X,
                                y + EDITOR_ROW_BASELINE, color,
                                TEXT_TRACK_NONE);

        /* DESIGN's overlong mark is a red `!`; the 5x7 stencil has no
         * exclamation mark, so the settled face draws the next-best "more to
         * the right" arrow instead of inventing a glyph. */
        if (cursor && view->overlong)
            font_text_role(TEXT_TITLE, ">", EDITOR_OVERLONG_X, y + 6.0f,
                           C_RED, TEXT_TRACK_NONE);
    }

    /* The cursor may be outside the drawn window after a page; the marker
     * names the direction it left in. */
    if (view->line_count > 0 && view->cursor_line < first)
        draw_tri((float)r->x + 350.0f, (float)r->y + 2.0f,
                 (float)r->x + 342.0f, (float)r->y + 10.0f,
                 (float)r->x + 358.0f, (float)r->y + 10.0f, C_CYAN);
    else if (view->line_count > 0 &&
             view->cursor_line >= first + EDITOR_ROWS)
        draw_tri((float)r->x + 350.0f, (float)r->y + (float)r->h - 2.0f,
                 (float)r->x + 342.0f, (float)r->y + (float)r->h - 10.0f,
                 (float)r->x + 358.0f, (float)r->y + (float)r->h - 10.0f,
                 C_CYAN);
}

static void rail_draw(const UiState *state, const LayoutRect *r)
{
    const UiTextEditor *editor = &state->texteditor;
    Rect panel = {(float)r->x, (float)r->y, (float)r->w, (float)r->h};
    /* R1/R34: the rail takes the shared compact band, so its title and rows
     * share the 14 px inset and the rows start at the returned body top. */
    UiBand title_band = {NULL, 0, NULL, 0, NULL, 0, NULL, 0, 0};
    Rect body = ui_band(panel, &title_band);
    float left = (float)r->x + (float)LAYOUT_INSET;

    /* R9/KTD5: the bare white triangle is the rail's Triangle target, drawn
     * with the keycap glyph's geometry and no plate. */
    draw_tri(left + 6.0f, (float)r->y + 4.0f, left + 12.0f,
             (float)r->y + 13.0f, left, (float)r->y + 13.0f, C_WHITE);
    font_text_role(TEXT_TITLE, "COMMANDS", left + EDITOR_RAIL_HINT_GAP,
                   (float)r->y + 4.0f, C_CYAN, TEXT_TRACK_TITLE);

    for (int i = 0; i < UI_TEXTEDITOR_ROW_COUNT; ++i) {
        float y = body.y + (float)i * EDITOR_RAIL_PITCH;
        int focused = editor->rail_focus && editor->rail_index == i;

        if (focused)
            ui_row_select((float)r->x + 1.0f, y, (float)r->w - 2.0f,
                          EDITOR_RAIL_PITCH);
        font_text_role(TEXT_TITLE, rail_labels[i],
                       (float)r->x + (float)LAYOUT_INSET, y + 6.0f,
                       focused ? C_FIELD : C_WHITE, TEXT_TRACK_NONE);
    }
}

static const UiDock *save_lane(const UiState *state, XferDirection direction)
{
    if (state->local_dock.direction == direction)
        return &state->local_dock;
    if (state->dock.direction == direction)
        return &state->dock;
    return NULL;
}

static void editor_dock_draw(const UiState *state)
{
    const UiTextEditor *editor = &state->texteditor;
    const UiTextEditorView *view = &editor->view;
    const UiDock *local = save_lane(state, XFER_DIR_LOCAL_SAVE);
    const UiDock *remote = save_lane(state, XFER_DIR_EDITOR);
    const UiDock *lane = NULL;
    DockPanel p;
    char message[128];
    uint32_t message_color = C_WHITE;
    char right[32];

    memset(&p, 0, sizeof(p));

    if (local != NULL && (local->active || local->waiting))
        lane = local;
    else if (remote != NULL && (remote->active || remote->waiting))
        lane = remote;
    else if (local != NULL && local->state != UI_DOCK_IDLE)
        lane = local;
    else if (remote != NULL && remote->state != UI_DOCK_IDLE)
        lane = remote;

    int queued = editor->queued_save || view->queued_save ||
                 view->save == UI_TEXTEDITOR_SAVE_QUEUED;

    if (lane != NULL && (lane->active || lane->waiting)) {
        p.word = "SAVING";
        p.word_color = C_YELLOW;
    } else if (queued) {
        /* R30: the save waits before its first network command. */
        p.word = "WAITING";
        p.word_color = C_YELLOW;
    } else if (view->state == UI_TEXTEDITOR_SESSION_LOST) {
        p.word = "SESSION LOST";
        p.word_color = C_RED;
    } else if (view->save == UI_TEXTEDITOR_SAVE_SAVED) {
        p.word = "SAVED";
        p.word_color = C_GREEN;
    } else {
        p.word = "EDITING";
        p.word_color = C_YELLOW;
    }

    p.subject = path_leaf(view->path[0] != '\0' ? view->path : editor->path);
    p.subject_is_name = p.subject[0] != '\0';

    message[0] = '\0';
    if (editor->message[0] != '\0') {
        snprintf(message, sizeof(message), "%s", editor->message);
        message_color = C_YELLOW;
    } else if (queued) {
        snprintf(message, sizeof(message), "WAITING FOR NETWORK LANE");
        message_color = C_YELLOW;
    } else if (view->message[0] != '\0') {
        snprintf(message, sizeof(message), "%s", view->message);
        if (view->save == UI_TEXTEDITOR_SAVE_FAILED ||
            view->state == UI_TEXTEDITOR_SESSION_LOST)
            message_color = C_RED;
        else if (view->save == UI_TEXTEDITOR_SAVE_UNCONFIRMED)
            message_color = C_YELLOW;
        else if (view->save == UI_TEXTEDITOR_SAVE_SAVED)
            message_color = C_GREEN;
    } else if (lane != NULL && lane->waiting) {
        snprintf(message, sizeof(message), "WAITING FOR NETWORK LANE");
        message_color = C_YELLOW;
    } else if (editor->rail_focus) {
        snprintf(message, sizeof(message), "X TO RUN");
    } else {
        snprintf(message, sizeof(message), "X TO EDIT");
    }
    p.left = message;
    p.left_color = message_color;

    if (lane != NULL && lane->active && lane->total_known && lane->total > 0) {
        p.progress_valid = 1;
        p.progress = (float)((double)lane->done / (double)lane->total);
        if (p.progress > 1.0f)
            p.progress = 1.0f;
        p.bar_color = C_YELLOW;
    }

    snprintf(right, sizeof(right), "%s",
             view->dirty ? "UNSAVED" : "NO CHANGES");
    p.right_a = right;
    p.right_a_color = view->dirty ? C_WHITE : C_DIM;

    dock_panel_draw(&p);
    /* Another local job keeps its badge; the editor's own save is the full
     * dock above, never a badge of itself. */
    if (local == NULL || local->direction != XFER_DIR_LOCAL_SAVE)
        dock_badge_draw(state);
}

static void legend_draw(const UiState *state)
{
    const UiTextEditor *editor = &state->texteditor;
    float x = (float)LAYOUT_MARGIN;

    if (editor->rail_focus) {
        x = ui_keycap("X", "RUN", x, (float)LAYOUT_LEGEND_Y);
        x = ui_keycap("TRIANGLE", "LINES", x, (float)LAYOUT_LEGEND_Y);
        (void)ui_keycap("O", "BACK", x, (float)LAYOUT_LEGEND_Y);
        return;
    }

    x = ui_keycap("X", "EDIT", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("TRIANGLE", "RAIL", x, (float)LAYOUT_LEGEND_Y);
    x = ui_keycap("O", "CLOSE", x, (float)LAYOUT_LEGEND_Y);
    /* R20/R34: every key is a keycap plate, so the shoulders and the stick
     * read in the same language as X, Triangle, and Circle. */
    x = ui_keycap("L/R", editor->find_active ? "MATCH" : "PAGE", x,
                  (float)LAYOUT_LEGEND_Y);
    (void)ui_keycap("STICK", "PAN", x, (float)LAYOUT_LEGEND_Y);
}

void texteditor_draw(const UiState *state)
{
    const UiTextEditor *editor;
    unsigned count = 0;
    const LayoutRect *r;

    if (state == NULL)
        return;

    editor = &state->texteditor;
    r = layout_regions(LAYOUT_TEXT_EDITOR, &count);
    if (r == NULL || count < 5)
        return;

    header_draw(state, &r[0]);

    /* R36/KTD12: the active-pane fade is reused above the focused panel only,
     * so focus reads as lit on the line list and on the command rail alike. */
    {
        const LayoutRect *focused = editor->rail_focus ? &r[2] : &r[1];

        ui_focus_bloom((float)focused->x, (float)focused->y,
                       (float)focused->w, C_CYAN);
    }

    {
        Rect panel = {(float)r[1].x, (float)r[1].y, (float)r[1].w,
                      (float)r[1].h};
        ui_panel_frame(panel, 0, C_CYAN);
    }
    rows_draw(state, &r[1]);

    {
        Rect panel = {(float)r[2].x, (float)r[2].y, (float)r[2].w,
                      (float)r[2].h};
        ui_panel_frame(panel, 0, C_CYAN);
    }
    rail_draw(state, &r[2]);

    editor_dock_draw(state);
    legend_draw(state);
}
