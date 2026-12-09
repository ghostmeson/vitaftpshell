/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/dock.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/parts.h"

#define DOCK_X ((float)LAYOUT_MARGIN)
#define DOCK_Y ((float)LAYOUT_DOCK_Y)
#define DOCK_W ((float)(LAYOUT_SCREEN_W - 2 * LAYOUT_MARGIN))
#define DOCK_H ((float)LAYOUT_DOCK_H)
#define DOCK_WORD_X 32.0f
#define DOCK_WORD_Y 450.0f
#define DOCK_RIGHT ((float)LAYOUT_RIGHT)
#define DOCK_LINE3_Y 483.0f
#define DOCK_BAR_Y 473.0f
#define DOCK_BAR_W 896.0f
#define DOCK_BAR_H 4.0f
#define DOCK_BASELINE 464.0f
#define DOCK_LINE3_BASELINE (DOCK_LINE3_Y + font_ascent_role(TEXT_LABEL))
#define DOCK_PATH_GAP 10.0f
#define DOCK_READOUT_GAP 12.0f

static void cut_top_right(Rect r, float c)
{
    draw_tri(r.x + r.w - c, r.y, r.x + r.w, r.y + c, r.x + r.w, r.y, C_FIELD);
}

static void dock_frame(int focused)
{
    Rect r = {DOCK_X, DOCK_Y, DOCK_W, DOCK_H};
    draw_rect(r.x, r.y, r.w, r.h, C_PANEL);
    cut_top_right(r, 14.0f);

    uint32_t outline = draw_dim(C_CYAN, 0.45f);
    draw_line(r.x, r.y, r.x + r.w - 14.0f, r.y, outline);
    draw_line(r.x + r.w - 14.0f, r.y, r.x + r.w, r.y + 14.0f, outline);
    draw_line(r.x + r.w, r.y + 14.0f, r.x + r.w, r.y + r.h, outline);
    draw_line(r.x + r.w, r.y + r.h, r.x, r.y + r.h, outline);
    draw_line(r.x, r.y + r.h, r.x, r.y, outline);

    if (focused)
        draw_line(r.x + 1.0f, r.y + 1.0f, r.x + r.w - 1.0f, r.y + 1.0f,
                  C_WHITE);
}

static void right_parts(const char *a, uint32_t ac, const char *b, uint32_t bc)
{
    float rx = DOCK_RIGHT;
    if (b != NULL && b[0] != '\0') {
        float w = font_width_role(TEXT_LABEL, b, TEXT_TRACK_NONE);
        font_text_role_right(TEXT_LABEL, b, rx, 450.0f, bc,
                             TEXT_TRACK_NONE);
        rx -= w + DOCK_READOUT_GAP;
    }
    if (a != NULL && a[0] != '\0')
        font_text_role_right(TEXT_LABEL, a, rx, 450.0f, ac, TEXT_TRACK_NONE);
}

static float right_parts_width(const char *a, const char *b)
{
    float w = 0.0f;

    if (b != NULL && b[0] != '\0')
        w = font_width_role(TEXT_LABEL, b, TEXT_TRACK_NONE);
    if (a != NULL && a[0] != '\0') {
        if (w > 0.0f)
            w += DOCK_READOUT_GAP;
        w += font_width_role(TEXT_LABEL, a, TEXT_TRACK_NONE);
    }
    return w;
}

static float badge_draw_parts(const char *prefix, const char *name,
                              uint32_t color)
{
    float right = DOCK_RIGHT;
    float width = 0.0f;

    if (name != NULL && name[0] != '\0') {
        float name_w = font_width_role(TEXT_READING, name, TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, name, DOCK_RIGHT - name_w,
                                DOCK_LINE3_BASELINE, color, TEXT_TRACK_NONE);
        right = DOCK_RIGHT - name_w - 8.0f;
        width += name_w;
    }
    if (prefix != NULL && prefix[0] != '\0') {
        float prefix_w = font_width_role(TEXT_LABEL, prefix, TEXT_TRACK_NONE);
        if (width > 0.0f)
            width += 8.0f;
        font_text_role(TEXT_LABEL, prefix, right - prefix_w, DOCK_LINE3_Y,
                       color, TEXT_TRACK_NONE);
        width += prefix_w;
    }
    return width;
}

void dock_panel_draw(const DockPanel *p)
{
    if (p == NULL)
        return;

    dock_frame(p->focused);

    font_text_role(TEXT_TITLE, p->word != NULL ? p->word : "", DOCK_WORD_X,
                   DOCK_WORD_Y, p->word_color, TEXT_TRACK_TITLE);

    float word_w = font_width_role(TEXT_TITLE,
                                   p->word != NULL ? p->word : "",
                                   TEXT_TRACK_TITLE);
    float x = DOCK_WORD_X + word_w + 16.0f;

    float limit = DOCK_RIGHT;
    float readouts = right_parts_width(p->right_a, p->right_b);
    if (readouts > 0.0f)
        limit -= readouts + DOCK_READOUT_GAP;

    if (p->subject != NULL && p->subject[0] != '\0') {
        char fitted[PATH_NAME_MAX + 4];
        float max = limit - x;

        if (max < 0.0f)
            max = 0.0f;

        if (p->subject_is_name) {
            font_fit_role(TEXT_READING, p->subject, max, fitted, sizeof(fitted),
                          TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, x, DOCK_BASELINE,
                                    C_WHITE, TEXT_TRACK_NONE);
            x += font_width_role(TEXT_READING, fitted, TEXT_TRACK_NONE);
        } else {
            font_fit_role(TEXT_TITLE, p->subject, max, fitted, sizeof(fitted),
                          TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_TITLE, fitted, x, DOCK_BASELINE,
                                    C_WHITE, TEXT_TRACK_NONE);
            x += font_width_role(TEXT_TITLE, fitted, TEXT_TRACK_NONE);
        }

        if (p->path != NULL && p->path[0] != '\0') {
            char path[PATH_MAX_LEN + 4];
            float path_x = x + DOCK_PATH_GAP;
            float path_max = limit - path_x;

            if (path_max < 0.0f)
                path_max = 0.0f;

            font_fit_role(TEXT_READING, p->path, path_max, path,
                          sizeof(path), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, path, path_x, DOCK_BASELINE,
                                    C_CYAN, TEXT_TRACK_NONE);
        }
    }

    right_parts(p->right_a, p->right_a_color, p->right_b, p->right_b_color);

    if (p->progress_valid) {
        draw_rect(DOCK_WORD_X, DOCK_BAR_Y, DOCK_BAR_W, DOCK_BAR_H, C_HAIR);
        float fill = p->progress;
        if (fill < 0.0f)
            fill = 0.0f;
        if (fill > 1.0f)
            fill = 1.0f;
        draw_rect(DOCK_WORD_X, DOCK_BAR_Y, DOCK_BAR_W * fill, DOCK_BAR_H,
                  p->bar_color);
    }

    if (p->left != NULL && p->left[0] != '\0') {
        font_text_runtime(TEXT_LABEL, p->left, DOCK_WORD_X,
                          DOCK_LINE3_BASELINE, p->left_color, TEXT_TRACK_NONE);
        if (p->left2 != NULL && p->left2[0] != '\0') {
            float lx = DOCK_WORD_X +
                       font_width_runtime(TEXT_LABEL, p->left,
                                          TEXT_TRACK_NONE) +
                       24.0f;
            font_text_role(TEXT_LABEL, p->left2, lx, DOCK_LINE3_Y, C_WHITE,
                           TEXT_TRACK_NONE);
        }
    }
    float right = DOCK_RIGHT;
    if (p->badge != NULL && p->badge[0] != '\0') {
        float bw = badge_draw_parts(p->badge, p->badge_name, p->badge_color);
        right -= bw + 16.0f;
    }
    if (p->right_text != NULL && p->right_text[0] != '\0')
        font_text_role_right(TEXT_LABEL, p->right_text, right, DOCK_LINE3_Y,
                             p->right_text_color, TEXT_TRACK_NONE);
}

static const char *direction_word(XferDirection direction)
{
    switch (direction) {
    case XFER_DIR_UPLOAD:
        return "UPLOAD";
    case XFER_DIR_DOWNLOAD:
        return "DOWNLOAD";
    case XFER_DIR_LOCAL_COPY:
        return "COPY";
    case XFER_DIR_LOCAL_MOVE:
        return "MOVE";
    case XFER_DIR_LOCAL_DELETE:
        return "DELETE";
    case XFER_DIR_LOCAL_RENAME:
        return "RENAME";
    case XFER_DIR_LOCAL_MKDIR:
        return "NEW FOLDER";
    case XFER_DIR_LOCAL_EXTRACT:
        return "EXTRACT";
    case XFER_DIR_LOCAL_COMPRESS:
        return "COMPRESS";
    case XFER_DIR_LOCAL_INSTALL:
        return "INSTALL";
    /* U7/KTD10: the two editor save directions read SAVING on the dock; the
     * local one keeps the local lane, the remote one borrows the network
     * lane. Neither enters the batch counters or the 95% metric. */
    case XFER_DIR_LOCAL_SAVE:
    case XFER_DIR_EDITOR:
        return "SAVING";
    case XFER_DIR_SERVER_DOWNLOAD:
        return "DOWNLOAD";
    case XFER_DIR_SERVER_UPLOAD:
        return "UPLOAD";
    case XFER_DIR_PREVIEW:
        return "PREVIEW";
    default:
        return "TRANSFER";
    }
}

static const char *direction_done_word(XferDirection direction, int updated)
{
    switch (direction) {
    case XFER_DIR_UPLOAD:
    case XFER_DIR_SERVER_UPLOAD:
        return "UPLOADED";
    case XFER_DIR_DOWNLOAD:
    case XFER_DIR_SERVER_DOWNLOAD:
        return "DOWNLOADED";
    case XFER_DIR_LOCAL_COPY:
        return "COPIED";
    case XFER_DIR_LOCAL_MOVE:
        return "MOVED";
    case XFER_DIR_LOCAL_DELETE:
        return "DELETED";
    case XFER_DIR_LOCAL_RENAME:
        return "RENAMED";
    case XFER_DIR_LOCAL_MKDIR:
        return "FOLDER CREATED";
    case XFER_DIR_LOCAL_EXTRACT:
        return "EXTRACTED";
    case XFER_DIR_LOCAL_COMPRESS:
        return "COMPRESSED";
    case XFER_DIR_LOCAL_INSTALL:
        return updated ? "UPDATED" : "INSTALLED";
    case XFER_DIR_LOCAL_SAVE:
    case XFER_DIR_EDITOR:
        return "SAVED";
    case XFER_DIR_PREVIEW:
        return "PREVIEWED";
    default:
        return "DONE";
    }
}

static const char *phase_word(const UiDock *dock)
{
    if (!dock->phase_known)
        return direction_word(dock->direction);
    if (dock->direction == XFER_DIR_LOCAL_INSTALL &&
        (XferPhase)dock->phase == XFER_PHASE_VERIFY)
        return "PROMOTING";
    switch ((XferPhase)dock->phase) {
    case XFER_PHASE_SCAN:
        return "SCANNING";
    case XFER_PHASE_VERIFY:
        return "VERIFYING";
    case XFER_PHASE_DELETE:
        return "DELETING";
    case XFER_PHASE_COPY:
    case XFER_PHASE_NONE:
    default:
        return direction_word(dock->direction);
    }
}

static const char *pane_name(UiPane pane)
{
    return ui_pane_is_local(pane) ? "LOCAL" : "REMOTE";
}

static void idle_dock(const UiState *state, DockPanel *p)
{
    const UiPaneState *pane = &state->panes[state->active_pane];
    UiPane remote_view = ui_pane_remote_view();
    int both_local = state->right_view != remote_view;
    int no_session = !state->panes[remote_view].connected;

    p->word = "IDLE";
    p->word_color = C_DIM;
    /* With both panes local the dock names the active local pane; REMOTE would
     * name a view that is not on screen (R15). */
    p->subject =
        (both_local || !no_session) ? pane_name(state->active_pane) : "REMOTE";
    p->path = pane->path;
    p->progress_valid = 0;
    p->left_color = C_DIM;

    static char marks[32];
    static char size[32];
    if (pane->mark_count > 0) {
        fmt_count(marks, sizeof(marks), (unsigned)pane->mark_count, "MARKED",
                  "MARKED");
        p->right_a = marks;
        p->right_a_color = C_YELLOW;
        fmt_size(size, sizeof(size), pane->marked_bytes,
                 pane->marked_bytes_known);
        p->right_b = size;
        p->right_b_color = C_WHITE;
    } else {
        p->right_a = "NO MARKS";
        p->right_a_color = C_DIM;
        p->right_b = NULL;
    }

    static char left[64];
    if (state->status[0] != '\0') {
        p->left = state->status;
        p->left_color = C_YELLOW;
    } else if (state->clip_mode != UI_CLIP_NONE) {
        const char *verb = state->clip_mode == UI_CLIP_MOVE ? "MOVE" : "COPY";
        if (ui_state_clip_is_remote(state) &&
            state->active_pane == ui_pane_remote_view()) {
            snprintf(left, sizeof(left), "%s %d - PASTE IN A LOCAL PANE", verb,
                     state->clip_count);
        } else {
            snprintf(left, sizeof(left), "%s %d - TRIANGLE TO PASTE", verb,
                     state->clip_count);
        }
        p->left = left;
        p->left_color = C_CYAN;
    } else if (both_local) {
        /* A file or marked set has no remote destination, so the hint names
         * the reason instead of promising an upload (R12). A folder or volume
         * still opens with Cross. */
        const UiRow *row = ui_state_selected_row(state, state->active_pane);
        if (pane->mark_count > 0 ||
            (row != NULL && row->type == UI_ROW_FILE)) {
            p->left = "NO REMOTE VIEW";
            p->left_color = C_YELLOW;
        } else {
            p->left = "X TO OPEN";
        }
    } else if (no_session) {
        p->left = "NO SELECTION";
    } else if (pane->mark_count > 0) {
        snprintf(left, sizeof(left), "X TO SEND %d ITEM%s",
                 pane->mark_count, pane->mark_count == 1 ? "" : "S");
        p->left = left;
    } else {
        const UiRow *row = ui_state_selected_row(state, state->active_pane);
        if (row != NULL && row->type == UI_ROW_FILE) {
            snprintf(left, sizeof(left), "X TO SEND");
        } else {
            snprintf(left, sizeof(left), "X TO OPEN");
        }
        p->left = left;
    }
}

static void waiting_dock(const char *subject, DockPanel *p)
{
    p->word = "WAITING";
    p->word_color = C_YELLOW;
    p->subject = subject;
    p->progress_valid = 0;
    p->left = "WAITING FOR A HELD PATH";
    p->left_color = C_YELLOW;
}

static void active_dock(const UiDock *d, DockPanel *p)
{
    static char total_text[96];
    static char percent[16];
    static char rate[32];
    static char index[32];

    p->word = phase_word(d);
    p->word_color = C_YELLOW;
    p->subject = d->name;
    p->subject_is_name = 1;
    p->path = NULL;

    /* U7/R17: the promoter has no byte denominator. The word and the subject
     * are the whole readout; the bar, bytes, percent, and rate are hidden. */
    if (d->direction == XFER_DIR_LOCAL_INSTALL && d->phase_known &&
        (XferPhase)d->phase == XFER_PHASE_VERIFY) {
        p->progress_valid = 0;
        p->left = NULL;
        p->left2 = NULL;
        p->right_text = NULL;
        p->right_a = NULL;
        p->right_b = NULL;
        return;
    }
    /* KTD5: the bar hides during a phase; the phase word is the progress. */
    p->progress_valid = d->total_known && d->total > 0 &&
                        (!d->phase_known ||
                         (XferPhase)d->phase == XFER_PHASE_COPY ||
                         (XferPhase)d->phase == XFER_PHASE_NONE);
    p->progress = p->progress_valid ? (float)((double)d->done / (double)d->total)
                                    : 0.0f;
    p->bar_color = C_YELLOW;

    /* DESIGN: SCANNING and DELETING report a count, never a byte figure. */
    if (d->phase_known && d->phase_count_known &&
        ((XferPhase)d->phase == XFER_PHASE_SCAN ||
         (XferPhase)d->phase == XFER_PHASE_DELETE)) {
        snprintf(index, sizeof(index), "%d %s", d->phase_count,
                 (XferPhase)d->phase == XFER_PHASE_SCAN ? "FOLDERS"
                                                        : "SOURCES");
        p->left = index;
        p->left_color = C_WHITE;
        p->left2 = NULL;
        p->right_text = "--";
        p->right_text_color = C_DIM;
        return;
    }

    if (d->item_index > 0 && d->item_total > 0) {
        snprintf(index, sizeof(index), "%d OF %d", d->item_index,
                 d->item_total);
        p->right_a = index;
        p->right_a_color = C_DIM;
    }

    char done[32];
    char total[32];
    fmt_size(done, sizeof(done), d->done, 1);
    fmt_size(total, sizeof(total), d->total, d->total_known);
    snprintf(total_text, sizeof(total_text), "%s OF %s", done, total);
    fmt_percent(percent, sizeof(percent), d->done, d->total, d->total_known);
    fmt_rate(rate, sizeof(rate), d->rate, d->rate_known);

    p->left = total_text;
    p->left_color = C_WHITE;
    p->left2 = percent;
    p->right_text = rate;
    p->right_text_color = C_WHITE;
}

static void done_dock(const UiDock *d, DockPanel *p)
{
    static char subject[64];
    static char line[192];
    static char rate[40];
    static char skipped_text[32];
    static char index_text[32];

    int archive = d->direction == XFER_DIR_LOCAL_EXTRACT ||
                  d->direction == XFER_DIR_LOCAL_COMPRESS;
    int install = d->direction == XFER_DIR_LOCAL_INSTALL;
    int batch = d->item_total > 1;
    int done = d->item_index;
    int failed = d->failed;
    int skipped = d->skipped;
    int cancelled = d->cancelled;

    if (skipped > 0 && done == 0 && failed == 0 && cancelled == 0) {
        p->word = "SKIPPED";
        p->word_color = C_DIM;
    } else if (cancelled > 0) {
        p->word = "CANCELLED";
        p->word_color = C_WHITE;
    } else if (done == 0 && failed > 0) {
        /* Nothing succeeded: the past-tense operation word would claim it did,
         * and "COPIED" in red next to a failure reads as a contradiction. */
        p->word = "FAILED";
        p->word_color = C_RED;
    } else if (d->move) {
        /* KTD5: one flag turns the copy's done word into the move's word. */
        p->word = "MOVED";
        if (failed > 0 || skipped > 0)
            p->word_color = C_YELLOW;
        else
            p->word_color = C_GREEN;
    } else {
        p->word = direction_done_word(d->direction, d->updated);
        if (failed > 0 || skipped > 0)
            p->word_color = C_YELLOW;
        else
            p->word_color = C_GREEN;
    }
    /* R24: a partial keeps the verb in yellow even when nothing failed. */
    if (skipped > 0 && done > 0 && cancelled == 0)
        p->word_color = C_YELLOW;

    if (batch) {
        if (cancelled > 0 || failed > 0)
            snprintf(subject, sizeof(subject), "%d OF %d ITEMS", done,
                     d->item_total);
        else
            snprintf(subject, sizeof(subject), "%d ITEMS", d->item_total);
        p->subject = subject;
    } else {
        p->subject = d->name;
        p->subject_is_name = 1;
    }

    p->progress_valid = 1;
    p->progress = 1.0f;
    p->bar_color = C_YELLOW;

    /* R10/R21: an archive job always reports n OF m, even for one entry. A
     * skipped count keeps its own slot so it cannot hide the count. */
    if ((batch || archive) && d->item_index > 0 && d->item_total > 0) {
        snprintf(index_text, sizeof(index_text), "%d OF %d", d->item_index,
                 d->item_total);
        p->right_a = index_text;
        p->right_a_color = C_DIM;
    }
    if (skipped > 0) {
        snprintf(skipped_text, sizeof(skipped_text), "%d SKIPPED", skipped);
        if (batch || archive) {
            p->right_b = skipped_text;
            p->right_b_color = C_YELLOW;
        } else {
            p->right_a = skipped_text;
            p->right_a_color = C_YELLOW;
        }
    }

    char size[32];
    fmt_size(size, sizeof(size), d->total_known ? d->total : d->done, 1);
    if (install && d->notice) {
        /* R28/R42: the one restart notice follows a self-update batch. */
        snprintf(line, sizeof(line), "RESTART THE APP");
    } else if (install && batch && d->message[0] != '\0') {
        /* R40/R43: the counts are the terminal's subject. */
        snprintf(line, sizeof(line), "%s", d->message);
    } else if ((failed > 0 || d->notice) && d->message[0] != '\0') {
        snprintf(line, sizeof(line), "%s", d->message);
    } else if (d->elapsed_known) {
        unsigned seconds = (unsigned)(d->elapsed_ms / 1000u);
        char hms[16];
        theme_fmt_hms(hms, sizeof(hms), (int)seconds);
        snprintf(line, sizeof(line), "%s IN %s", size, hms);
    } else {
        snprintf(line, sizeof(line), "%s", size);
    }
    p->left = line;
    p->left_color = d->notice ? C_YELLOW : C_WHITE;

    if (d->rate_known) {
        fmt_rate(rate, sizeof(rate), d->rate, 1);
        static char avg[48];
        snprintf(avg, sizeof(avg), "%s AVG", rate);
        p->right_text = avg;
        p->right_text_color = C_WHITE;
    }
}

static void failed_dock(const UiDock *d, DockPanel *p)
{
    static char line[192];
    static char index[32];

    /* A download can lose its final reply after every byte arrived. The file
     * stays, so the dock keeps the operation word in yellow and puts the
     * reason on line three instead of claiming nothing was kept (D89). A
     * folder job that copied some entries before failing keeps them too, so a
     * partial folder terminal is never `FAILED` / `NO PARTIAL KEPT`. An
     * extraction keeps every completed entry, so its failure with a completed
     * count is partial too (R6). */
    int folder_partial = d->phase_known && d->item_index > 0;
    int extract_partial = d->direction == XFER_DIR_LOCAL_EXTRACT &&
                          d->item_index > 0;
    int kept = folder_partial || extract_partial ||
               (d->file_kept && (d->direction == XFER_DIR_DOWNLOAD ||
                                 d->direction == XFER_DIR_SERVER_DOWNLOAD));
    p->word = kept
                   ? (d->move ? "MOVED"
                              : direction_done_word(d->direction, d->updated))
                   : "FAILED";
    p->word_color = kept ? C_YELLOW : C_RED;
    p->subject = d->name;
    p->subject_is_name = 1;
    p->progress_valid = d->total_known && d->total > 0;
    p->progress = p->progress_valid ? (float)((double)d->done / (double)d->total)
                                    : 0.0f;
    p->bar_color = kept ? C_YELLOW : C_DIM;

    if (d->item_index > 0 && d->item_total > 0) {
        snprintf(index, sizeof(index), "%d OF %d", d->item_index,
                 d->item_total);
        p->right_a = index;
        p->right_a_color = C_DIM;
    }

    snprintf(line, sizeof(line), "%s",
             d->message[0] != '\0' ? d->message : "TRANSFER STOPPED");
    p->left = line;
    p->left_color = C_WHITE;
    if (!kept) {
        p->right_text = "NO PARTIAL KEPT";
        p->right_text_color = C_DIM;
    }
}

static int local_terminal_visible(const UiDock *d)
{
    return d->active || d->waiting || d->state == UI_DOCK_DONE ||
           d->state == UI_DOCK_FAILED;
}

static void badge_fill(const UiDock *d, int both_active, char *prefix,
                       size_t prefix_cap, char *name, size_t name_cap)
{
    prefix[0] = '\0';
    if (name != NULL && name_cap > 0)
        name[0] = '\0';
    if (d->waiting) {
        snprintf(prefix, prefix_cap, "LOCAL WAITING");
        return;
    }
    if (d->cancelled) {
        snprintf(prefix, prefix_cap,
                 d->active ? "LOCAL CANCELLING" : "LOCAL CANCELLED");
        return;
    }
    if (!d->active && d->state == UI_DOCK_FAILED) {
        snprintf(prefix, prefix_cap, "LOCAL FAILED");
        return;
    }
    if (!d->active) {
        snprintf(prefix, prefix_cap, "LOCAL DONE");
        return;
    }
    if (d->item_total > 0)
        snprintf(prefix, prefix_cap, "LOCAL %d/%d", d->item_index,
                 d->item_total);
    else
        snprintf(prefix, prefix_cap, "LOCAL");
    /* R21: with both lanes active the network lane owns the subject, so the
     * badge keeps its count and drops the local filename. */
    if (!both_active && name != NULL && name_cap > 0)
        font_fit_role(TEXT_READING, d->name, 160.0f, name, name_cap,
                      TEXT_TRACK_NONE);
}

static uint32_t badge_color(const UiDock *d)
{
    if (d->waiting)
        return C_YELLOW;
    if (d->cancelled)
        return C_WHITE;
    if (!d->active && d->state == UI_DOCK_FAILED)
        return C_RED;
    if (d->active)
        return C_CYAN;
    return C_DIM;
}

void dock_draw(const UiState *state)
{
    if (state == NULL)
        return;

    const UiDock *full = &state->dock;
    if (state->dock_primary == UI_DOCK_LANE_LOCAL && state->local_shown)
        full = &state->local_dock;

    DockPanel p;
    memset(&p, 0, sizeof(p));
    p.focused = state->dock.focused;

    if (full->waiting)
        waiting_dock(full == &state->dock ? "NETWORK" : "LOCAL", &p);
    else if (full->state == UI_DOCK_ACTIVE && full->active)
        active_dock(full, &p);
    else if (full->state == UI_DOCK_DONE)
        done_dock(full, &p);
    else if (full->state == UI_DOCK_FAILED)
        failed_dock(full, &p);
    else
        idle_dock(state, &p);

    static char badge[256];
    static char badge_name[128];
    int local_full = state->dock_primary == UI_DOCK_LANE_LOCAL &&
                     local_terminal_visible(&state->local_dock);
    if (state->local_shown && !local_full &&
        local_terminal_visible(&state->local_dock)) {
        /* R21: both lanes running means the badge gives up its filename. */
        int both_active = state->dock.active && state->local_dock.active;
        badge_fill(&state->local_dock, both_active, badge, sizeof(badge),
                   badge_name, sizeof(badge_name));
        p.badge = badge;
        p.badge_name = badge_name;
        p.badge_color = badge_color(&state->local_dock);
    }

    dock_panel_draw(&p);
}

void dock_badge_draw(const UiState *state)
{
    if (state == NULL || !state->local_shown)
        return;

    const UiDock *d = &state->local_dock;
    int running = d->active || d->waiting || d->state == UI_DOCK_DONE ||
                  d->state == UI_DOCK_FAILED;
    if (!running)
        return;

    static char badge[256];
    static char badge_name[128];
    int both_active = state->dock.active && d->active;
    badge_fill(d, both_active, badge, sizeof(badge), badge_name,
               sizeof(badge_name));
    badge_draw_parts(badge, badge_name, badge_color(d));
}
