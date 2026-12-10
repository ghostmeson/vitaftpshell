/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/uistate.h"
#include <stdio.h>
#include <string.h>

#include "core/archive_plan.h"
#include "core/fmt.h"
#include "core/fileicon.h"
#include "core/listing.h"
#include "core/path.h"

static void open_confirm(UiState *state, UiConfirmKind kind);
static int is_server_direction(int direction);

static char lower_ascii(char c)
{
    if (c >= 'A' && c <= 'Z')
        return (char)(c - 'A' + 'a');
    return c;
}

static int ci_equal(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (lower_ascii(*a) != lower_ascii(*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

/* True when `child` is inside `parent` (case-insensitive, separator-aware). */
static int path_within(const char *parent, const char *child)
{
    size_t n = strlen(parent);
    while (n > 0 && parent[n - 1] == '/')
        n--;
    if (n == 0 || parent == NULL || child == NULL)
        return 0;
    for (size_t i = 0; i < n; ++i) {
        if (child[i] == '\0' || lower_ascii(child[i]) != lower_ascii(parent[i]))
            return 0;
    }
    if (child[n] == '\0')
        return 0;
    return parent[n - 1] == ':' || child[n] == '/';
}

static UiCommand *emit(UiCommand *out, int max, int *count,
                       UiCommandType type)
{
    if (out == NULL || count == NULL || *count >= max)
        return NULL;
    UiCommand *command = &out[*count];
    memset(command, 0, sizeof(*command));
    command->type = type;
    (*count)++;
    return command;
}

UiPane ui_pane_right_view(const UiState *state)
{
    return state != NULL ? state->right_view : UI_PANE_REMOTE;
}

int ui_pane_is_local(UiPane pane)
{
    return pane == UI_PANE_LOCAL || pane == UI_PANE_LOCAL_RIGHT;
}

UiPane ui_pane_remote_view(void)
{
    return UI_PANE_REMOTE;
}

/* U3/R5: L1 names the left slot and R1 the right slot's current view, so the
 * two key handlers cannot drift. */
static UiPane pane_slot_target(const UiState *state, UiKey key)
{
    if (key == UI_KEY_L1)
        return UI_PANE_LOCAL;
    return state != NULL ? state->right_view : UI_PANE_REMOTE;
}

/* Every command in one reducer emission carries the same batch id, so the
 * worker can report one terminal state for the whole set. */
static unsigned begin_batch(UiState *state, int consumes_marks)
{
    state->batch_seq++;
    if (consumes_marks)
        state->marks_batch = state->batch_seq;
    return state->batch_seq;
}

static void stamp_batch(UiState *state, UiCommand *command, int index,
                        int total)
{
    if (state == NULL || command == NULL)
        return;
    command->batch_id = state->batch_seq;
    command->batch_index = index;
    command->batch_total = total;
    command->batch_last = index + 1 >= total;
}

static void begin_remote_connect(UiState *state, int from_sites,
                                 const char *start_path);
static void begin_remote_reconnect(UiState *state, UiCommand *out, int max,
                                   int *count);

static UiFocus focus_for_screen(UiScreen screen)
{
    switch (screen) {
    case UI_SCREEN_SITES:
        return UI_FOCUS_SITES;
    case UI_SCREEN_SITE_EDITOR:
        return UI_FOCUS_EDITOR;
    case UI_SCREEN_SERVER:
        return UI_FOCUS_SERVER;
    case UI_SCREEN_ACTIONS:
        return UI_FOCUS_ACTIONS;
    case UI_SCREEN_CONFIRM:
        return UI_FOCUS_CONFIRM;
    case UI_SCREEN_PASSWORD:
        /* The card has one field and no focus ring; the workspace behind is
         * inert until the card returns to it. */
        return UI_FOCUS_LIST;
    case UI_SCREEN_TEXT_EDITOR:
        return UI_FOCUS_TEXT_EDITOR;
    case UI_SCREEN_WORKSPACE:
    default:
        return UI_FOCUS_LIST;
    }
}

static void set_focus(UiState *state, UiFocus focus)
{
    state->focus = focus;
    state->dock.focused = focus == UI_FOCUS_DOCK;
}

static void set_status(UiState *state, const char *text)
{
    fmt_copy(state->status, sizeof(state->status), text != NULL ? text : "");
}

/* A refused action keeps its rows, so the failure belongs in the pane's inline
 * error line, not only in the small dock status. */
static void set_action_error(UiState *state, UiPaneState *pane,
                             const char *text)
{
    if (text == NULL)
        return;
    set_status(state, text);
    if (pane != NULL)
        fmt_copy(pane->error, sizeof(pane->error), text);
}

/* R3/R24: the cancel copy names what the phase will actually cost. The
 * folder job is the one network transfer with a phase; a local job keeps the
 * removed-partial wording. */
static void apply_phase_cancel_copy(UiState *state)
{
    if (state == NULL || !state->dock.phase_known)
        return;
    const char *text = NULL;
    switch ((XferPhase)state->dock.phase) {
    case XFER_PHASE_SCAN:
        text = "NOTHING HAS BEEN TRANSFERRED OR DELETED.";
        break;
    case XFER_PHASE_VERIFY:
        text = "THE COPIES STAY. NO SOURCE IS DELETED.";
        break;
    case XFER_PHASE_DELETE:
        text = "DELETED SOURCES CANNOT BE RESTORED. THE REMAINING SOURCES STAY.";
        break;
    case XFER_PHASE_COPY:
    case XFER_PHASE_NONE:
    default:
        return;
    }
    snprintf(state->confirm.warning, sizeof(state->confirm.warning), "%s",
             text);
}

/* R10/R21: an archive job keeps what it already wrote. Extraction keeps its
 * completed entries; creation removes only its sidecar temp, never a
 * previously existing ZIP. The transferred-file wording describes neither. */
static void apply_archive_cancel_copy(UiState *state)
{
    if (state == NULL)
        return;
    UiConfirm *c = &state->confirm;
    switch ((XferDirection)state->local_dock.direction) {
    case XFER_DIR_LOCAL_EXTRACT:
        snprintf(c->title, sizeof(c->title), "CANCEL THE EXTRACTION");
        snprintf(c->warning, sizeof(c->warning), "COMPLETED ENTRIES STAY.");
        break;
    case XFER_DIR_LOCAL_COMPRESS:
        snprintf(c->title, sizeof(c->title), "CANCEL THE COMPRESSION");
        snprintf(c->warning, sizeof(c->warning),
                 "ONLY THE PARTIAL ZIP IS REMOVED.");
        break;
    case XFER_DIR_LOCAL_INSTALL:
        snprintf(c->title, sizeof(c->title), "CANCEL THE INSTALL");
        snprintf(c->warning, sizeof(c->warning),
                 "THE PARTIAL PACKAGE IS REMOVED.");
        break;
    default:
        break;
    }
}

/* Clear an action failure on the next key. A failed listing (no rows) and a
 * lost session keep their detail because their centered state reads it. */
static void open_dock_cancel(UiState *state)
{
    int network = state->dock.active;
    int local = state->local_dock.active || state->local_dock.waiting;
    int server = is_server_direction((int)state->dock.direction);

    if (network && local) {
        open_confirm(state, UI_CONFIRM_CANCEL_LANES);
        if (server) {
            /* A server transfer ends through the server-stop confirm. */
            state->confirm.choices[1] = UI_CHOICE_CANCEL_LOCAL;
            state->confirm.choice_count = 2;
        }
        return;
    }
    if (local) {
        /* U6/R17: a promote is the package utility's own asynchronous step
         * and cannot be cancelled. Circle reports that instead of opening a
         * prompt whose answer the worker would ignore. */
        if (state->local_dock.direction == XFER_DIR_LOCAL_INSTALL &&
            state->local_dock.phase == XFER_PHASE_VERIFY) {
            set_status(state, "CANNOT CANCEL");
            return;
        }
        open_confirm(state, UI_CONFIRM_CANCEL_XFER);
        apply_archive_cancel_copy(state);
        return;
    }
    if (network) {
        if (server) {
            set_status(state, "STOP THE SERVER TO CANCEL");
            return;
        }
        open_confirm(state, UI_CONFIRM_CANCEL_XFER);
        apply_phase_cancel_copy(state);
    }
}

static void clear_action_error(UiPaneState *pane)
{
    if (pane != NULL && pane->row_count > 0 && !pane->session_lost)
        pane->error[0] = '\0';
}

static void enter_screen(UiState *state, UiScreen screen)
{
    state->return_screen = state->screen;
    state->screen = screen;
    set_focus(state, focus_for_screen(screen));
}

static void leave_screen(UiState *state)
{
    state->screen = state->return_screen;
    state->return_screen = UI_SCREEN_WORKSPACE;
    set_focus(state, focus_for_screen(state->screen));
}

static void leave_editor(UiState *state)
{
    state->screen = state->editor_return;
    state->editor_return = UI_SCREEN_WORKSPACE;
    set_focus(state, focus_for_screen(state->screen));
    state->editor.dirty = 0;
}

/* A password copy is zeroed through a volatile pointer so a later compiler
 * cannot elide the write it can prove nobody reads. */
static void secret_zero(void *data, size_t len)
{
    volatile unsigned char *p = data;

    while (len > 0) {
        *p++ = 0;
        len--;
    }
}

/* The footer's required/wrong wording is owned by the request, not by the
 * IME result: an IME cancel must not turn a wrong-password retry into a first
 * request. */
static void password_footer(UiState *state)
{
    state->password.error_kind = state->password.wrong
                                     ? UI_PASSWORD_ERROR_WRONG
                                     : UI_PASSWORD_ERROR_REQUIRED;
    fmt_copy(state->password.error, sizeof(state->password.error),
             state->password.wrong ? "WRONG PASSWORD" : "PASSWORD REQUIRED");
}

/* Drop the IME seed copy, which the card fills so a cancelled IME keeps the
 * field. The value never outlives the card. */
static void password_text_clear(UiState *state)
{
    secret_zero(state->text.value, sizeof(state->text.value));
    state->text.open = 0;
    state->text.unavailable = 0;
}

void ui_state_password_clear(UiState *state)
{
    if (state == NULL)
        return;
    if (state->password.ime_open) {
        password_text_clear(state);
    } else if (state->text.field == UI_FIELD_ARCHIVE_PASSWORD &&
               state->screen == UI_SCREEN_PASSWORD) {
        password_text_clear(state);
    }
    secret_zero(state->password.value, sizeof(state->password.value));
    memset(&state->password, 0, sizeof(state->password));
}

void ui_state_password_open(UiState *state, unsigned token,
                            UiPasswordOrigin origin, UiPane pane,
                            const char *archive_path, const char *archive_name,
                            int remote, int wrong)
{
    if (state == NULL)
        return;

    ui_state_password_clear(state);

    UiPassword *password = &state->password;
    password->origin = origin;
    password->pane = pane;
    password->remote = remote != 0;
    password->token = token;
    password->wrong = wrong != 0;
    fmt_copy(password->archive, sizeof(password->archive),
             archive_name != NULL ? archive_name : "");
    fmt_copy(password->path, sizeof(password->path),
             archive_path != NULL ? archive_path : "");
    password_footer(state);

    /* Both origins return to the workspace; the preview card is workspace
     * state and is already behind the prompt, and an extraction has no card. */
    state->screen = UI_SCREEN_PASSWORD;
    state->return_screen = UI_SCREEN_WORKSPACE;
    set_focus(state, UI_FOCUS_LIST);
}

void ui_state_password_close(UiState *state)
{
    if (state == NULL)
        return;
    ui_state_password_clear(state);
    state->screen = UI_SCREEN_WORKSPACE;
    state->return_screen = UI_SCREEN_WORKSPACE;
    set_focus(state, UI_FOCUS_LIST);
}

static int join_path(UiPane pane, const UiPaneState *pane_state,
                     const char *name, char *out, size_t cap)
{
    if (ui_pane_is_local(pane)) {
        if (strchr(name, ':') != NULL) {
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

static void remote_volume(const char *path, char *out, size_t cap)
{
    out[0] = '\0';
    if (path == NULL || path[0] != '/')
        return;
    const char *p = path + 1;
    size_t n = 0;
    while (p[n] != '\0' && p[n] != '/' && n + 1 < cap) {
        out[n] = p[n];
        n++;
    }
    out[n] = '\0';
}

/* A remote path is not a Vita path, so path_parent cannot parse it. */
static int remote_parent_path(const char *path, char *out, size_t cap)
{
    if (path == NULL || path[0] != '/' || cap == 0)
        return 0;
    const char *slash = NULL;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/')
            slash = p;
    }
    if (slash == NULL || slash == path) {
        if (cap < 2)
            return 0;
        out[0] = '/';
        out[1] = '\0';
        return 1;
    }
    size_t len = (size_t)(slash - path);
    if (len + 1 > cap)
        return 0;
    memcpy(out, path, len);
    out[len] = '\0';
    return 1;
}

static int volume_changed(UiPane pane, const char *old_path,
                          const char *new_path)
{
    if (old_path == NULL || new_path == NULL || old_path[0] == '\0' ||
        new_path[0] == '\0')
        return 0;

    if (ui_pane_is_local(pane)) {
        Volume old_volume;
        Volume new_volume;
        if (!path_volume(old_path, &old_volume) ||
            !path_volume(new_path, &new_volume))
            return 0;
        return old_volume != new_volume;
    }

    char old_token[16];
    char new_token[16];
    remote_volume(old_path, old_token, sizeof(old_token));
    remote_volume(new_path, new_token, sizeof(new_token));
    if (old_token[0] == '\0' || new_token[0] == '\0')
        return 0;
    return strcmp(old_token, new_token) != 0;
}

static void recompute_marks(UiPaneState *pane)
{
    pane->marked_bytes = 0;
    pane->marked_bytes_known = 0;
    for (int i = 0; i < pane->mark_count; ++i) {
        if (pane->marks[i].size_known) {
            pane->marked_bytes += pane->marks[i].size;
            pane->marked_bytes_known = 1;
        }
    }
}

static int mark_index(const UiPaneState *pane, const char *path)
{
    for (int i = 0; i < pane->mark_count; ++i) {
        if (strcmp(pane->marks[i].path.text, path) == 0)
            return i;
    }
    return -1;
}

static void clear_marks(UiPaneState *pane)
{
    pane->mark_count = 0;
    pane->marked_bytes = 0;
    pane->marked_bytes_known = 0;
}

static int toggle_mark(UiPaneState *pane, const UiRow *row, const char *path)
{
    int index = mark_index(pane, path);
    if (index >= 0) {
        for (int i = index; i + 1 < pane->mark_count; ++i)
            pane->marks[i] = pane->marks[i + 1];
        pane->mark_count--;
        recompute_marks(pane);
        return 1;
    }

    if (pane->mark_count >= pane->mark_cap)
        return 0;

    UiMark *mark = &pane->marks[pane->mark_count++];
    memset(mark, 0, sizeof(*mark));
    fmt_copy(mark->path.text, sizeof(mark->path.text), path);
    mark->size = row->size;
    mark->size_known = row->size_known;
    mark->type = row->type;
    recompute_marks(pane);
    return 1;
}

static void clamp_pane(UiPaneState *pane)
{
    if (pane->row_count <= 0) {
        pane->row_count = 0;
        pane->selected = 0;
        pane->scroll = 0;
        return;
    }
    if (pane->selected >= pane->row_count)
        pane->selected = pane->row_count - 1;
    if (pane->selected < 0)
        pane->selected = 0;

    int max_scroll = pane->row_count - UI_ROWS_VISIBLE;
    if (max_scroll < 0)
        max_scroll = 0;
    if (pane->scroll > max_scroll)
        pane->scroll = max_scroll;
    if (pane->scroll < 0)
        pane->scroll = 0;
}

static void move_selection(UiPaneState *pane, int delta, int wrap)
{
    if (pane->row_count <= 0)
        return;

    int next;
    if (wrap) {
        next = ((pane->selected + delta) % pane->row_count +
                pane->row_count) % pane->row_count;
    } else {
        next = pane->selected + delta;
        if (next < 0)
            next = 0;
        if (next >= pane->row_count)
            next = pane->row_count - 1;
    }
    pane->selected = next;

    if (pane->selected < pane->scroll)
        pane->scroll = pane->selected;
    if (pane->selected >= pane->scroll + UI_ROWS_VISIBLE)
        pane->scroll = pane->selected - UI_ROWS_VISIBLE + 1;
    clamp_pane(pane);
}

/* The dock entry is available while either lane can still be cancelled: an
 * item running now or one queued behind it (R24, KTD5). */
static int dock_focusable(const UiState *state)
{
    return state->dock.active || state->dock.queued > 0 ||
           state->local_dock.active || state->local_dock.queued > 0;
}

static const UiRow *selected_row(const UiState *state, UiPane pane)
{
    const UiPaneState *p = &state->panes[pane];
    if (p->rows == NULL || p->selected < 0 || p->selected >= p->row_count)
        return NULL;
    return &p->rows[p->selected];
}

static int is_local_direction(int direction)
{
    /* R33: the archive jobs sit at the top of the local range so the dock
     * draws them on the local lane without entering the transfer metric.
     * KTD10: an editor save is local too, but is neither a transfer nor a
     * batch item. */
    return (direction >= XFER_DIR_LOCAL_COPY &&
            direction <= XFER_DIR_LOCAL_INSTALL) ||
           direction == XFER_DIR_LOCAL_SAVE;
}

static int is_server_direction(int direction)
{
    return direction == XFER_DIR_SERVER_DOWNLOAD ||
           direction == XFER_DIR_SERVER_UPLOAD;
}

static UiDock *lane_for(UiState *state, const UiStateEvent *event)
{
    if (event->direction_known && is_local_direction(event->direction)) {
        state->local_shown = 1;
        return &state->local_dock;
    }
    return &state->dock;
}

static void lane_started(UiState *state, UiDock *lane)
{
    if (lane == &state->local_dock) {
        state->local_shown = 1;
        lane->waiting = 0;
        if (!state->dock.active)
            state->dock_primary = UI_DOCK_LANE_LOCAL;
    } else {
        lane->waiting = 0;
        state->dock_primary = UI_DOCK_LANE_NETWORK;
    }
}

static void lane_terminal(UiState *state, UiDock *lane)
{
    if (lane == &state->local_dock) {
        state->local_shown = 1;
        lane->waiting = 0;
        if (!state->dock.active)
            state->dock_primary = UI_DOCK_LANE_LOCAL;
    } else {
        lane->waiting = 0;
        state->dock_primary = (state->local_shown && state->local_dock.active)
                                  ? UI_DOCK_LANE_LOCAL
                                  : UI_DOCK_LANE_NETWORK;
    }
}

static void set_transfer_dock(UiDock *dock, const UiStateEvent *event,
                              UiDockState dock_state)
{
    dock->state = dock_state;
    if (event->text[0] != '\0')
        fmt_copy(dock->message, sizeof(dock->message), event->text);
    dock->done = event->bytes;
    dock->total = event->total;
    dock->total_known = event->total_known;
    dock->updated = event->value ? 1 : 0;
}

/* The worker reports the batch position (item_index of item_total). The items
 * after the active one are the queue the dock can still cancel, so the dock
 * reads the depth from the event instead of keeping a second counter (KTD5).
 * A terminal that arrives after the session died must not re-arm the dock
 * from the dropped queue's last position (session-lost clears it). */
static void set_lane_queue(UiState *state, UiDock *lane,
                           const UiStateEvent *event)
{
    if (lane == &state->dock && !state->panes[ui_pane_remote_view()].connected) {
        lane->queued = 0;
        return;
    }
    int queued = event->item_total - event->item_index;
    lane->queued = queued > 0 ? queued : 0;
}

static void open_confirm(UiState *state, UiConfirmKind kind)
{
    state->confirm_return = state->screen;
    state->screen = UI_SCREEN_CONFIRM;
    set_focus(state, UI_FOCUS_CONFIRM);

    UiConfirm *c = &state->confirm;
    memset(c, 0, sizeof(*c));
    c->kind = kind;
    c->choice_focus = 0;

    switch (kind) {
    case UI_CONFIRM_DELETE:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_DELETE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "DELETE");
        snprintf(c->warning, sizeof(c->warning), "THIS CANNOT BE UNDONE.");
        break;
    case UI_CONFIRM_CONFLICT:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_SKIP;
        c->choices[2] = UI_CHOICE_OVERWRITE;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "DESTINATIONS EXIST");
        snprintf(c->warning, sizeof(c->warning),
                 "THE REPLACED FILES CANNOT BE RESTORED.");
        break;
    case UI_CONFIRM_PATH_BUSY:
        c->choices[0] = UI_CHOICE_WAIT;
        c->choices[1] = UI_CHOICE_SKIP;
        c->choices[2] = UI_CHOICE_CANCEL;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "PATH IN USE");
        snprintf(c->warning, sizeof(c->warning),
                 "WAIT RESUMES WHEN THE OTHER OPERATION RELEASES IT.");
        break;
    case UI_CONFIRM_CANCEL_LANES:
        c->choices[0] = UI_CHOICE_KEEP;
        c->choices[1] = UI_CHOICE_CANCEL_NETWORK;
        c->choices[2] = UI_CHOICE_CANCEL_LOCAL;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "CANCEL WHICH TRANSFER");
        snprintf(c->warning, sizeof(c->warning),
                 "CANCELLED TRANSFERS REMOVE THEIR FILES.");
        break;
    case UI_CONFIRM_CANCEL_XFER:
        c->choices[0] = UI_CHOICE_KEEP;
        c->choices[1] = UI_CHOICE_CANCEL;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "CANCEL THE TRANSFER");
        /* An explicit cancel discards even a download whose bytes all
         * arrived (D89); "transferred" is true for both directions. */
        snprintf(c->warning, sizeof(c->warning),
                 "THE TRANSFERRED FILE IS REMOVED.");
        break;
    case UI_CONFIRM_STOP_SERVER:
        c->choices[0] = UI_CHOICE_KEEP;
        c->choices[1] = UI_CHOICE_STOP;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "STOP THE SERVER");
        snprintf(c->warning, sizeof(c->warning),
                 "THE PARTIAL FILE IS REMOVED.");
        break;
    case UI_CONFIRM_DISCARD:
        c->choices[0] = UI_CHOICE_KEEP;
        c->choices[1] = UI_CHOICE_DISCARD;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "DISCARD CHANGES");
        snprintf(c->warning, sizeof(c->warning), "THE EDITS ARE LOST.");
        break;
    case UI_CONFIRM_DELETE_SITE:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_DELETE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "DELETE SITE");
        snprintf(c->warning, sizeof(c->warning), "THIS CANNOT BE UNDONE.");
        break;
    case UI_CONFIRM_DUPLICATE:
        /* CANCEL is focused first, so a same-folder paste cannot duplicate by
         * accident; SAVE DUPLICATES is the yellow commit (R16). */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_SAVE_DUPLICATE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "ITEMS ALREADY HERE");
        snprintf(c->warning, sizeof(c->warning),
                 "SAVE DUPLICATES KEEPS THE ORIGINAL.");
        break;
    case UI_CONFIRM_MOVE:
        /* R15: the roots and the count are already on the prompt; this is the
         * one warning that must not be missed before a source can vanish. */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_MOVE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "MOVE");
        snprintf(c->warning, sizeof(c->warning),
                 "IF ANY ENTRY IS SKIPPED OR UNVERIFIED, NO SOURCE IS DELETED.");
        break;
    case UI_CONFIRM_PREVIEW_SIZE:
        /* R14/KTD12: CANCEL is focused first; Right then Cross chooses the
         * commit. The caller fills context with the file and its size. */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_PREVIEW;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "PREVIEW THIS FILE");
        snprintf(c->warning, sizeof(c->warning),
                 "LARGE FILES TAKE LONGER TO PREVIEW.");
        break;
    case UI_CONFIRM_INSTALL:
        /* U6/R6: CANCEL is focused first; the committing word is chosen by
         * the reducer from the snapshot (INSTALL, UPDATE, or INSTALL ALL). */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_INSTALL;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "INSTALL PACKAGE");
        break;
    case UI_CONFIRM_INSTALL_REFUSAL:
        /* R9: `.pkg` and a refused preflight have one answer. */
        c->choices[0] = UI_CHOICE_CLOSE;
        c->choice_count = 1;
        snprintf(c->title, sizeof(c->title), "INSTALL UNAVAILABLE");
        break;
    case UI_CONFIRM_ARCHIVE_CONFLICT:
        /* R5/R16: one answer covers every entry the job would replace. The
         * worker fills the replacement list and the wrapper name. */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_SKIP;
        c->choices[2] = UI_CHOICE_OVERWRITE;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "FILES ALREADY EXIST");
        snprintf(c->warning, sizeof(c->warning),
                 "THE REPLACED FILES CANNOT BE RESTORED.");
        break;
    case UI_CONFIRM_ARCHIVE_TARGET:
        /* R16: REPLACE swaps only at commit, so the old archive survives a
         * failed or cancelled job. KEEP BOTH uses the copy-name rule. */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_OVERWRITE;
        c->choices[2] = UI_CHOICE_SAVE_DUPLICATE;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "TARGET EXISTS");
        break;
    case UI_CONFIRM_TEXTEDIT_CLOSE:
        /* R10/AE10: CANCEL is focused first so an accidental Cross keeps the
         * buffer. */
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_SAVE;
        c->choices[2] = UI_CHOICE_DISCARD;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "UNSAVED CHANGES");
        snprintf(c->warning, sizeof(c->warning),
                 "DISCARD LOSES THE EDITS.");
        break;
    case UI_CONFIRM_TEXTEDIT_REVERT:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_REVERT;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "REVERT");
        snprintf(c->warning, sizeof(c->warning),
                 "EDITS SINCE THE LAST SAVE ARE LOST.");
        break;
    case UI_CONFIRM_TEXTEDIT_SIZE:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_EDIT;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "SIZE UNKNOWN");
        snprintf(c->warning, sizeof(c->warning),
                 "READING STOPS AT 5 MB.");
        break;
    case UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_OVERWRITE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "REMOTE CHANGED");
        snprintf(c->warning, sizeof(c->warning),
                 "OVERWRITE REPLACES THE REMOTE FILE.");
        break;
    case UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_OVERWRITE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "REMOTE STATUS UNKNOWN");
        snprintf(c->warning, sizeof(c->warning),
                 "OVERWRITE WRITES WITHOUT A CHECK.");
        break;
    case UI_CONFIRM_TEXTEDIT_FILE_CHANGED:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_OVERWRITE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "FILE CHANGED");
        snprintf(c->warning, sizeof(c->warning),
                 "OVERWRITE REPLACES THE FILE.");
        break;
    case UI_CONFIRM_TEXTEDIT_BACKUP_FAILED:
        c->choices[0] = UI_CHOICE_CLOSE;
        c->choice_count = 1;
        snprintf(c->title, sizeof(c->title), "BACKUP FAILED");
        break;
    case UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED:
        c->choices[0] = UI_CHOICE_CLOSE;
        c->choice_count = 1;
        snprintf(c->title, sizeof(c->title), "SAVE UNCONFIRMED");
        snprintf(c->warning, sizeof(c->warning),
                 "THE EDITOR STAYS DIRTY.");
        break;
    case UI_CONFIRM_TEXTEDIT_PATH_BUSY:
        c->choices[0] = UI_CHOICE_CLOSE;
        c->choice_count = 1;
        snprintf(c->title, sizeof(c->title), "PATH IN USE");
        break;
    case UI_CONFIRM_TEXTEDIT_RECONNECT:
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_RECONNECT;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "SESSION LOST");
        snprintf(c->warning, sizeof(c->warning),
                 "RECONNECT USES THE CAPTURED SITE.");
        break;
    case UI_CONFIRM_TEXTEDIT_FIND:
        c->choices[0] = UI_CHOICE_FIND;
        c->choices[1] = UI_CHOICE_CANCEL;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "FIND");
        break;
    case UI_CONFIRM_TEXTEDIT_REPLACE:
        c->choices[0] = UI_CHOICE_REPLACE;
        c->choices[1] = UI_CHOICE_REPLACE_ALL;
        c->choices[2] = UI_CHOICE_CANCEL;
        c->choice_count = 3;
        snprintf(c->title, sizeof(c->title), "REPLACE");
        break;
    case UI_CONFIRM_NONE:
    default:
        break;
    }
}

static void close_confirm(UiState *state, int return_to_editor)
{
    UiConfirmKind kind = state->confirm.kind;
    state->confirm.kind = UI_CONFIRM_NONE;
    if (state->confirm_return == UI_SCREEN_CONFIRM)
        state->confirm_return = UI_SCREEN_WORKSPACE;

    if (kind == UI_CONFIRM_DISCARD && return_to_editor) {
        state->screen = UI_SCREEN_SITE_EDITOR;
        set_focus(state, UI_FOCUS_EDITOR);
        return;
    }
    if (kind == UI_CONFIRM_DISCARD) {
        leave_editor(state);
        return;
    }
    state->screen = state->confirm_return;
    set_focus(state, focus_for_screen(state->screen));
    if (state->screen == UI_SCREEN_WORKSPACE)
        set_focus(state, UI_FOCUS_LIST);
}

/* The package's last extension decides whether its card can list (R10). */
static int name_extension_is(const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');
    return dot != NULL && dot[1] != '\0' && ci_equal(dot + 1, ext);
}

static UiPreviewState preview_state_for(const UiRow *row)
{
    if (row->type == UI_ROW_UP)
        return UI_PREVIEW_UP;
    if (row->type == UI_ROW_DIR)
        return UI_PREVIEW_FOLDER;
    if (file_icon_for(row->name, (UiRowType)row->type, row->debris) ==
        FILE_ICON_PACKAGE) {
        /* R10: a VPK is a ZIP and lists; a PKG cannot be listed. */
        return name_extension_is(row->name, "pkg")
                   ? UI_PREVIEW_PACKAGE_UNLISTABLE
                   : UI_PREVIEW_PACKAGE;
    }
    return UI_PREVIEW_DECODING;
}

/* R1: EXTRACT is offered for a row the reader treats as an archive. A VPK is
 * a ZIP; a PKG is not an archive and never extracts (R12), and a disc image
 * is one because the card lists its ISO tree (M55). The worker still opens
 * the file, so a mislabeled name is refused there. */
static int row_is_archive(const UiRow *row)
{
    if (row == NULL || row->type != UI_ROW_FILE)
        return 0;
    FileIcon icon = file_icon_for(row->name, UI_ROW_FILE, row->debris);
    if (icon == FILE_ICON_ARCHIVE || icon == FILE_ICON_DISC)
        return 1;
    return icon == FILE_ICON_PACKAGE && !name_extension_is(row->name, "pkg");
}

/* R13: a COMPRESS mark must be a direct child of the current folder. A mark
 * kept from another folder names a path the job refuses with SAME FOLDER
 * ONLY, so the row is dim before the command exists. */
static int mark_in_folder(const UiPaneState *pane, const UiMark *mark)
{
    Path parent;
    return path_parent(mark->path.text, &parent) == PATH_OK &&
           ci_equal(parent.text, pane->path);
}

/* R2: the card's third key is present only where it can name an entry to
 * unpack. The empty archive, a folder peek, a refusal, a failure, and an
 * unsafe row all keep the two-key legend. */
static int preview_can_extract(const UiPreview *preview)
{
    switch (preview->state) {
    case UI_PREVIEW_ARCHIVE_ROOT:
    case UI_PREVIEW_ARCHIVE_SUB:
    case UI_PREVIEW_ARCHIVE_ENTRY:
    case UI_PREVIEW_PACKAGE:
        return 1;
    default:
        return 0;
    }
}

static void preview_clear(UiState *state)
{
    memset(&state->preview, 0, sizeof(state->preview));
    state->preview.state = UI_PREVIEW_CLOSED;
}

static void preview_cancel(UiState *state, UiCommand *out, int max, int *count)
{
    UiCommand *c = emit(out, max, count, UI_CMD_PREVIEW_CANCEL);
    if (c == NULL)
        return;
    c->pane = state->preview.pane;
    fmt_copy(c->path, sizeof(c->path), state->preview.path);
}

static void preview_close(UiState *state, UiCommand *out, int max, int *count)
{
    if (state->preview.state == UI_PREVIEW_CLOSED)
        return;
    /* R16: closing the card cancels the preview first. */
    preview_cancel(state, out, max, count);
    preview_clear(state);
}

/* KTD3: the card captures its subject once. A rebind cancels the old preview
 * before the new facts are copied, so no reader ever pairs one row's name with
 * another row's content. */
static void preview_bind(UiState *state, UiPane pane, const UiRow *row,
                         const char *path, UiCommand *out, int max, int *count)
{
    UiPreview *preview = &state->preview;
    memset(preview, 0, sizeof(*preview));
    preview->state = preview_state_for(row);
    preview->pane = pane;
    fmt_copy(preview->name, sizeof(preview->name), row->name);
    fmt_copy(preview->path, sizeof(preview->path), path);
    fmt_copy(preview->folder, sizeof(preview->folder), state->panes[pane].path);
    preview->type = row->type;
    preview->size = row->size;
    preview->size_known = row->size_known;

    if (row->unsafe && row->type == UI_ROW_FILE) {
        /* R1: the card reads the name and never builds a local path from it.
         * There is no path to fetch, so the card states the refusal. */
        preview->state = UI_PREVIEW_FAILURE;
        snprintf(preview->reason, sizeof(preview->reason), "UNSAFE NAME");
        return;
    }
    if (preview->state == UI_PREVIEW_PACKAGE_UNLISTABLE)
        return; /* R10: a PKG has no listing to read. */

    /* R6/R13: every bind starts its own read; a rebind cancels the old one
     * before this command. A folder or `..` lists, a file classifies and
     * decodes, and a VPK lists its archive. */
    UiCommand *c = emit(out, max, count, UI_CMD_PREVIEW_BEGIN);
    if (c != NULL) {
        c->pane = pane;
        c->source_type = row->type;
        c->total = row->size;
        c->total_known = row->size_known;
        fmt_copy(c->path, sizeof(c->path), path);
    }
}

/* The card never draws over the ALL DRIVES root and a volume row has no card
 * state (R23). */
static int preview_bind_cursor(UiState *state, UiPane pane, UiCommand *out,
                               int max, int *count)
{
    if (pane < 0 || pane >= UI_PANE_COUNT)
        return 0;
    UiPaneState *pane_state = &state->panes[pane];
    if (pane_state->loading)
        return 0;
    if (ui_pane_is_local(pane) && strcmp(pane_state->path, "*") == 0)
        return 0;
    const UiRow *row = selected_row(state, pane);
    if (row == NULL || row->type == UI_ROW_VOLUME)
        return 0;
    char full[PATH_MAX_LEN];
    if (!join_path(pane, pane_state, row->name, full, sizeof(full)))
        return 0;
    preview_bind(state, pane, row, full, out, max, count);
    return 1;
}

/* A cursor move and L/R both tear the old binding down first (R16). */
static void preview_rebind(UiState *state, UiPane pane, UiCommand *out, int max,
                           int *count)
{
    preview_cancel(state, out, max, count);
    if (!preview_bind_cursor(state, pane, out, max, count))
        preview_clear(state);
}

/* R24: Cross on a package is the one install surface. Nothing reads or
 * copies; the reducer resolves the single CLOSE (KTD12). */
static void preview_install_refusal(UiState *state, const char *path)
{
    open_confirm(state, UI_CONFIRM_INSTALL_REFUSAL);
    snprintf(state->confirm.title, sizeof(state->confirm.title),
             "PKG INSTALL NOT SUPPORTED");
    fmt_copy(state->confirm.context, sizeof(state->confirm.context), path);
}

static int preview_row_is_package(const UiRow *row)
{
    return row != NULL && row->type == UI_ROW_FILE &&
           file_icon_for(row->name, (UiRowType)row->type, row->debris) ==
               FILE_ICON_PACKAGE;
}

/* U10/R13: each write row checks the bit it needs. Unknown permissions never
 * deny; only an observed absence does. */
static int perm_denied(const UiPaneState *pane, int mask)
{
    return pane != NULL && pane->perm_known &&
           (pane->perm_mask & mask) == 0;
}

int ui_state_pane_read_only(const UiPaneState *pane)
{
    return perm_denied(pane, LISTING_PERM_WRITES);
}

/*
 * U6/R3/R31-R32: the one path gate for both EDIT entry points. The caller has
 * already settled the row-level absence rules (folder, `..`, volume, package,
 * archive); this names the refusal the ledger draws. A remote path is not a
 * Vita path, so only the session and the folder's write capability apply.
 */
static int textedit_path_allowed(const UiState *state, UiPane pane,
                                 const char *path, const char **reason)
{
    if (reason != NULL)
        *reason = NULL;
    if (state == NULL || path == NULL || path[0] == '\0' ||
        pane < 0 || pane >= UI_PANE_COUNT)
        return 0;

    if (ui_pane_is_local(pane)) {
        if (strcmp(state->panes[pane].path, "*") == 0)
            return 0;
        if (path_sidecar_kind(path) == PATH_SIDECAR_BKP) {
            if (reason != NULL)
                *reason = "RECOVERY COPY";
            return 0;
        }
        PathResult check = path_check_write(path, 0, NULL);
        if (check != PATH_OK) {
            if (reason != NULL)
                *reason = path_result_reason(check, path);
            return 0;
        }
        return 1;
    }

    {
        const UiPaneState *remote = &state->panes[pane];
        if (!remote->connected) {
            if (reason != NULL)
                *reason = "NOT CONNECTED";
            return 0;
        }
        if (perm_denied(remote, LISTING_PERM_WRITE | LISTING_PERM_CREATE)) {
            if (reason != NULL)
                *reason = "READ ONLY";
            return 0;
        }
    }
    return 1;
}

int ui_preview_can_edit(const UiState *state)
{
    const UiPreview *preview;

    if (state == NULL)
        return 0;
    preview = &state->preview;
    /* R2: only a rendered text file carries the key; an archive entry, a
     * fetching body, and a hex render do not. An empty file is still text. */
    if (preview->state != UI_PREVIEW_TEXT &&
        preview->state != UI_PREVIEW_EMPTY)
        return 0;
    if (preview->type != UI_ROW_FILE)
        return 0;
    if (preview->pane < 0 || preview->pane >= UI_PANE_COUNT)
        return 0;
    if (strcmp(state->panes[preview->pane].path, "*") == 0)
        return 0;
    return textedit_path_allowed(state, preview->pane, preview->path, NULL);
}

/* KTD3: a reload that keeps the name rebinds; one that loses it closes. */
static const UiRow *row_by_name(const UiRow *rows, int count, const char *name)
{
    if (rows == NULL || name == NULL)
        return NULL;
    for (int i = 0; i < count; ++i) {
        if (strcmp(rows[i].name, name) == 0)
            return &rows[i];
    }
    return NULL;
}

/* U3/R6: the per-folder cursor memory. Paths compare like the pane's own
 * names (local volumes are case-insensitive), and the MRU order is the
 * eviction order once the eight slots are full. */
static int cursor_mem_find(const UiPaneState *pane, int local,
                           const char *path)
{
    for (int i = 0; i < pane->cursor_mem_count; ++i) {
        int same = local ? ci_equal(pane->cursor_mem[i].path, path)
                         : strcmp(pane->cursor_mem[i].path, path) == 0;
        if (same)
            return i;
    }
    return -1;
}

static const char *cursor_mem_get(const UiPaneState *pane, int local,
                                  const char *path)
{
    int i = cursor_mem_find(pane, local, path);
    return i >= 0 ? pane->cursor_mem[i].name : NULL;
}

static void cursor_mem_store(UiPaneState *pane, int local, const char *path,
                             const char *name)
{
    if (pane == NULL || path == NULL || path[0] == '\0' || name == NULL ||
        name[0] == '\0')
        return;
    int i = cursor_mem_find(pane, local, path);
    int count = pane->cursor_mem_count;
    if (i < 0) {
        if (count < UI_CURSOR_MEMORY)
            count++;
        i = count - 1;
    }
    for (int j = i; j > 0; --j)
        pane->cursor_mem[j] = pane->cursor_mem[j - 1];
    fmt_copy(pane->cursor_mem[0].path, sizeof(pane->cursor_mem[0].path),
             path);
    fmt_copy(pane->cursor_mem[0].name, sizeof(pane->cursor_mem[0].name),
             name);
    pane->cursor_mem_count = count;
}

static void cursor_mem_clear(UiPaneState *pane)
{
    if (pane != NULL)
        pane->cursor_mem_count = 0;
}

/* U6/R22: the ledger order is explicit, never the enum order. Rows sort by
 * operation class: transfer out, create, package, inspect, destructive,
 * session, then view. While a set is armed the first four come from
 * ARMED_ORDER (D111). EDIT sits immediately after PREVIEW and the switch stays
 * last; only the right local view draws a switch. */
static const UiAction LOCAL_ORDER[] = {
    UI_ACTION_COPY,       UI_ACTION_MOVE,       UI_ACTION_UPLOAD,
    UI_ACTION_NEW_FOLDER, UI_ACTION_NEW_TEXT,   UI_ACTION_RENAME,
    UI_ACTION_COMPRESS,   UI_ACTION_INSTALL,    UI_ACTION_INSTALL_ALL,
    UI_ACTION_PREVIEW,    UI_ACTION_EDIT_TEXT,  UI_ACTION_EXTRACT,
    UI_ACTION_DELETE,     UI_ACTION_SWITCH_REMOTE,
};

static const UiAction REMOTE_ORDER[] = {
    UI_ACTION_DOWNLOAD,   UI_ACTION_COPY,       UI_ACTION_MOVE,
    UI_ACTION_NEW_FOLDER, UI_ACTION_NEW_TEXT,   UI_ACTION_RENAME,
    UI_ACTION_INSTALL,    UI_ACTION_PREVIEW,    UI_ACTION_EDIT_TEXT,
    UI_ACTION_DELETE,     UI_ACTION_REFRESH,    UI_ACTION_DISCONNECT,
    UI_ACTION_SWITCH_LOCAL,
};

/* D111: the four rows that lead an armed ledger, in order. One table drives
 * both the prelude and the base-list skip, so the set has one home. */
static const UiAction ARMED_ORDER[] = {
    UI_ACTION_PASTE, UI_ACTION_COPY, UI_ACTION_MOVE,
    UI_ACTION_CLEAR_CLIPBOARD,
};

static int action_is_armed(UiAction action)
{
    for (size_t i = 0; i < sizeof(ARMED_ORDER) / sizeof(ARMED_ORDER[0]); ++i) {
        if (ARMED_ORDER[i] == action)
            return 1;
    }
    return 0;
}

static int action_is_write(UiAction action)
{
    switch (action) {
    case UI_ACTION_MOVE:
    case UI_ACTION_PASTE:
    case UI_ACTION_UPLOAD:
    case UI_ACTION_DOWNLOAD:
    case UI_ACTION_NEW_FOLDER:
    case UI_ACTION_NEW_TEXT:
    case UI_ACTION_RENAME:
    case UI_ACTION_DELETE:
    case UI_ACTION_EXTRACT:
    case UI_ACTION_COMPRESS:
    case UI_ACTION_EDIT_TEXT:
        return 1;
    default:
        return 0;
    }
}

static int action_for_pane(UiPane pane, UiAction action, UiClipMode clip)
{
    /* The switch belongs to the right slot only: the left pane never shows
     * one, the remote view offers SWITCH TO LOCAL, the local right view offers
     * SWITCH TO REMOTE (KTD3). */
    if (action == UI_ACTION_SWITCH_LOCAL)
        return pane == UI_PANE_REMOTE;
    if (action == UI_ACTION_SWITCH_REMOTE)
        return pane == UI_PANE_LOCAL_RIGHT;
    if (action == UI_ACTION_RECONNECT)
        return pane == UI_PANE_REMOTE;

    if (action == UI_ACTION_PASTE ||
        action == UI_ACTION_CLEAR_CLIPBOARD)
        return clip != UI_CLIP_NONE;

    if (ui_pane_is_local(pane)) {
        if (action == UI_ACTION_DOWNLOAD || action == UI_ACTION_REFRESH ||
            action == UI_ACTION_DISCONNECT)
            return 0;
        return 1;
    }
    if (action == UI_ACTION_DOWNLOAD)
        return clip == UI_CLIP_NONE;
    return action == UI_ACTION_COPY || action == UI_ACTION_MOVE ||
           action == UI_ACTION_NEW_FOLDER || action == UI_ACTION_NEW_TEXT ||
           action == UI_ACTION_RENAME || action == UI_ACTION_DELETE ||
           action == UI_ACTION_REFRESH || action == UI_ACTION_DISCONNECT ||
           action == UI_ACTION_INSTALL || action == UI_ACTION_PREVIEW ||
           action == UI_ACTION_EDIT_TEXT;
}

static void append_action(UiActions *actions, UiAction action, UiPane pane,
                          UiClipMode clip)
{
    if (actions->visible_count >= UI_ACTION_COUNT)
        return;
    if (action_for_pane(pane, action, clip))
        actions->visible[actions->visible_count++] = (int)action;
}

/* U6/R3: a row that does not apply at all is absent, not dim. The remove keeps
 * the window and selection pointers on the row that still exists. */
static void remove_visible(UiActions *actions, UiAction action)
{
    int out = 0;
    int removed = 0;

    for (int i = 0; i < actions->visible_count; ++i) {
        if (actions->visible[i] == (int)action) {
            removed = 1;
            continue;
        }
        actions->visible[out++] = actions->visible[i];
    }
    if (!removed)
        return;
    actions->visible_count = out;
    if (actions->selected == (int)action) {
        if (out > 0)
            actions->selected = actions->visible[out > 1 ? 1 : 0];
        else
            actions->selected = 0;
    }
    actions->enabled[action] = 0;
    actions->reason[action][0] = '\0';
}

static void prepare_visible(UiActions *actions, UiPane pane, UiClipMode clip,
                            int install_all, int lost)
{
    actions->pane = (int)pane;
    actions->visible_count = 0;
    actions->first = 0;
    if (lost) {
        /* U2/R4: the dead session offers recovery and the other view, and no
         * row that would read its old listing. */
        append_action(actions, UI_ACTION_RECONNECT, pane, clip);
        append_action(actions, UI_ACTION_SWITCH_LOCAL, pane, clip);
        if (actions->visible_count > 0)
            actions->selected = actions->visible[0];
        return;
    }
    int armed = clip != UI_CLIP_NONE;
    if (armed) {
        for (size_t i = 0; i < sizeof(ARMED_ORDER) / sizeof(ARMED_ORDER[0]);
             ++i)
            append_action(actions, ARMED_ORDER[i], pane, clip);
    }
    int local = ui_pane_is_local(pane);
    const UiAction *order = local ? LOCAL_ORDER : REMOTE_ORDER;
    size_t count = local ? sizeof(LOCAL_ORDER) / sizeof(LOCAL_ORDER[0])
                         : sizeof(REMOTE_ORDER) / sizeof(REMOTE_ORDER[0]);
    for (size_t i = 0; i < count; ++i) {
        UiAction action = order[i];
        if (action == UI_ACTION_INSTALL_ALL && !install_all)
            continue;
        if (armed && action_is_armed(action))
            continue;
        append_action(actions, action, pane, clip);
    }
    if (actions->visible_count == 0)
        return;
    actions->selected = actions->visible[0];
}

/* True when every clipboard source is already in `folder`. */
static int clip_all_in_folder(const UiState *state, const char *folder)
{
    if (state->clip_count <= 0)
        return 0;
    for (int i = 0; i < state->clip_count; ++i) {
        Path parent;
        if (path_parent(state->clip_paths[i].text, &parent) != PATH_OK ||
            !ci_equal(parent.text, folder))
            return 0;
    }
    return 1;
}

static void disable(UiActions *actions, UiAction action, const char *reason)
{
    actions->enabled[action] = 0;
    fmt_copy(actions->reason[action], sizeof(actions->reason[action]), reason);
}

/* R18: only a folder whose perm facts were reported and grant none of write,
 * create, delete, or mkdir is read-only. An unknown folder stays enabled. */
/* U6/R1: only a `.vpk` file row is a package action. The suffix is folded so
 * `.VPK` and `.Vpk` behave the same on the console's case-insensitive volume. */
static int name_is_vpk(const char *name)
{
    return name_extension_is(name, "vpk");
}

int ui_state_row_is_vpk(const UiRow *row)
{
    return row != NULL && row->type == UI_ROW_FILE && name_is_vpk(row->name);
}

static int install_mark_count(const UiPaneState *pane)
{
    if (pane == NULL)
        return 0;
    int count = 0;
    int marks = pane->mark_count < pane->mark_cap ? pane->mark_count
                                                  : pane->mark_cap;
    for (int i = 0; i < marks; ++i) {
        const char *name = pane->marks[i].path.text;
        const char *slash = strrchr(name, '/');
        if (name_is_vpk(slash != NULL ? slash + 1 : name))
            count++;
    }
    return count;
}

static int install_busy(const UiState *state)
{
    return state->local_dock.active &&
           state->local_dock.direction == XFER_DIR_LOCAL_INSTALL;
}

/* R3: a folder job owns the network lane from its scan to its terminal. The
 * dock carries the phase; a terminal keeps it for its own word, so `active`
 * is what separates a running job from a finished one. */
static int folder_job_busy(const UiState *state)
{
    return state->dock.active && state->dock.phase_known &&
           state->dock.phase != XFER_PHASE_NONE;
}

void ui_actions_prepare(UiState *state)
{
    if (state == NULL)
        return;

    UiActions *actions = &state->actions;
    UiPane pane_index = state->active_pane;
    int local_pane = ui_pane_is_local(pane_index);
    UiPane remote_view = ui_pane_remote_view();
    UiPaneState *pane = &state->panes[pane_index];
    /* Never read the row arena while a listing is being written. */
    const UiRow *row = pane->loading ? NULL : selected_row(state, pane_index);
    int job_busy = folder_job_busy(state);

    for (int i = 0; i < UI_ACTION_COUNT; ++i) {
        actions->enabled[i] = 1;
        actions->reason[i][0] = '\0';
    }
    actions->protected_root = 0;
    prepare_visible(actions, pane_index, state->clip_mode,
                    local_pane && install_mark_count(pane) > 1,
                    pane->session_lost);

    /*
     * A selection is a row that is not "..", or any mark. The cursor sitting
     * on ".." means the folder itself, and no file action may target it from
     * inside it. NEW FOLDER is the one action that still uses the folder.
     */
    int has_selection = pane->mark_count > 0 ||
                        (row != NULL && row->type != UI_ROW_UP);
    actions->has_selection = has_selection;

    char source[PATH_MAX_LEN];
    source[0] = '\0';
    if (pane->mark_count > 0)
        fmt_copy(source, sizeof(source), pane->marks[0].path.text);
    else if (has_selection)
        join_path(pane_index, pane, row->name, source, sizeof(source));
    else
        fmt_copy(source, sizeof(source), pane->path);

    actions->marked = pane->mark_count;
    fmt_copy(actions->path, sizeof(actions->path), source);
    /* The facts belong to the same source the path names: the first mark wins,
     * then the cursor row, then the file fallback (D106). */
    actions->source_type = UI_ROW_FILE;
    actions->source_size = 0;
    actions->source_size_known = 0;
    if (pane->mark_count > 0) {
        actions->source_type = pane->marks[0].type;
        actions->source_size = pane->marks[0].size;
        actions->source_size_known = pane->marks[0].size_known;
    } else if (has_selection && row != NULL) {
        actions->source_type = row->type;
        actions->source_size = row->size;
        actions->source_size_known = row->size_known;
    }
    fmt_copy(actions->dest, sizeof(actions->dest), pane->path);
    /* A local upload targets the remote view only while it is shown; a
     * download always lands in the left local view (KTD1). */
    if (local_pane) {
        if (state->right_view == remote_view)
            fmt_copy(actions->other, sizeof(actions->other),
                     state->panes[remote_view].path);
        else
            actions->other[0] = '\0';
    } else {
        fmt_copy(actions->other, sizeof(actions->other),
                 state->panes[UI_PANE_LOCAL].path);
    }

    /*
     * The lock belongs to the selected item, not to the folder the cursor is
     * in. A file inside ux0: is not the volume root; treating it as one made
     * every action unavailable while browsing a volume root.
     */
    int virtual_root = local_pane &&
                       strcmp(pane->path, "*") == 0;
    int source_is_root =
        has_selection &&
        (local_pane
             ? (strcmp(source, "*") == 0 || path_is_volume_root(source))
             : strcmp(source, "/") == 0);
    int protected_source = 0;
    int read_only_source = 0;
    PathRisk risk = PATH_RISK_NORMAL;
    if (has_selection && local_pane && source[0] != '\0') {
        PathResult check = path_check_delete(source, 0, &risk);
        if (check == PATH_PROTECTED || check == PATH_DENIED)
            protected_source = 1;
        if (check == PATH_READ_ONLY)
            read_only_source = 1;
    }
    int unsafe_source = has_selection && row != NULL && row->unsafe != 0;
    int source_is_dir = 0;
    if (pane->mark_count > 0) {
        for (int i = 0; i < pane->mark_count; ++i) {
            if (pane->marks[i].type == UI_ROW_DIR)
                source_is_dir = 1;
        }
    } else if (row != NULL && row->type == UI_ROW_DIR) {
        source_is_dir = 1;
    }

    /*
     * R1/R13: the archive rows have their own selection. EXTRACT reads the
     * cursor even while marks are armed; COMPRESS reads the marks in this
     * folder, then the cursor. Resolving both here keeps the target panel and
     * the apply path on one source.
     */
    actions->extract_path[0] = '\0';
    actions->extract_type = UI_ROW_FILE;
    actions->extract_size = 0;
    actions->extract_size_known = 0;
    actions->compress_path[0] = '\0';
    actions->compress_name[0] = '\0';
    actions->compress_count = 0;
    actions->compress_bytes = 0;
    actions->compress_bytes_known = 0;
    if (local_pane && row != NULL && row->type != UI_ROW_UP &&
        row->type != UI_ROW_VOLUME) {
        char full[PATH_MAX_LEN];
        if (join_path(pane_index, pane, row->name, full, sizeof(full))) {
            fmt_copy(actions->extract_path, sizeof(actions->extract_path),
                     full);
            actions->extract_type = row->type;
            actions->extract_size = row->size;
            actions->extract_size_known = row->size_known;
        }
    }
    if (local_pane) {
        ArchiveSelectionItem items[UI_CLIP_MAX];
        int item_count = 0;
        if (pane->mark_count > 0) {
            actions->compress_count = pane->mark_count;
            actions->compress_bytes = pane->marked_bytes;
            actions->compress_bytes_known = pane->marked_bytes_known;
            fmt_copy(actions->compress_path, sizeof(actions->compress_path),
                     pane->marks[0].path.text);
            for (int i = 0; i < pane->mark_count && i < UI_CLIP_MAX; ++i) {
                items[item_count].source = pane->marks[i].path.text;
                items[item_count].is_dir = pane->marks[i].type == UI_ROW_DIR;
                item_count++;
            }
        } else if (row != NULL && actions->extract_path[0] != '\0' &&
                   (row->type == UI_ROW_FILE || row->type == UI_ROW_DIR)) {
            actions->compress_count = 1;
            actions->compress_bytes = row->size;
            actions->compress_bytes_known = row->size_known;
            fmt_copy(actions->compress_path, sizeof(actions->compress_path),
                     actions->extract_path);
            items[0].source = actions->compress_path;
            items[0].is_dir = row->type == UI_ROW_DIR;
            item_count = 1;
        }
        if (item_count > 0)
            (void)archive_creation_name(pane->path, items, item_count,
                                        actions->compress_name,
                                        sizeof(actions->compress_name));
    }

    /*
     * R2: PREVIEW follows the cursor row, never the marks, and only a file or
     * a package row has a card. The reason order names the strongest fact:
     * a running listing, an empty root, the virtual root, then the row type.
     */
    if (pane->loading) {
        disable(actions, UI_ACTION_PREVIEW, "READING");
    } else if (row == NULL) {
        disable(actions, UI_ACTION_PREVIEW, "NO SELECTION");
    } else if (local_pane && strcmp(pane->path, "*") == 0) {
        disable(actions, UI_ACTION_PREVIEW, "ROOT");
    } else if (row->type == UI_ROW_UP) {
        disable(actions, UI_ACTION_PREVIEW, "NO SELECTION");
    } else if (row->type != UI_ROW_FILE) {
        disable(actions, UI_ACTION_PREVIEW, "FOLDER");
    }

    /*
     * U6/R3: EDIT follows PREVIEW and the cursor row. It is absent, not dim,
     * on the rows that can never be edited: a folder, `..`, a volume row, the
     * ALL DRIVES root, a package, and an archive. Every other file row is
     * drawn; the path check names the refusal.
     */
    {
        char edit_path[PATH_MAX_LEN];
        int edit_absent = 0;
        const char *edit_reason = NULL;

        edit_path[0] = '\0';
        if (pane->loading) {
            disable(actions, UI_ACTION_EDIT_TEXT, "READING");
        } else if (row == NULL) {
            edit_absent = 1;
        } else if (row->type != UI_ROW_FILE) {
            edit_absent = 1;
        } else if (local_pane && virtual_root) {
            edit_absent = 1;
        } else if (preview_row_is_package(row) || row_is_archive(row)) {
            edit_absent = 1;
        } else if (join_path(pane_index, pane, row->name, edit_path,
                             sizeof(edit_path))) {
            if (local_pane) {
                if (!textedit_path_allowed(state, pane_index, edit_path,
                                           &edit_reason))
                    disable(actions, UI_ACTION_EDIT_TEXT,
                            edit_reason != NULL ? edit_reason
                                                : "PROTECTED PATH");
            } else if (row->unsafe) {
                disable(actions, UI_ACTION_EDIT_TEXT, "UNSAFE NAME");
            } else if (!textedit_path_allowed(state, pane_index, edit_path,
                                              &edit_reason)) {
                disable(actions, UI_ACTION_EDIT_TEXT,
                        edit_reason != NULL ? edit_reason : "NOT CONNECTED");
            }
        } else {
            disable(actions, UI_ACTION_EDIT_TEXT, "PATH TOO LONG");
        }
        if (edit_absent)
            remove_visible(actions, UI_ACTION_EDIT_TEXT);
    }

    /*
     * R1: EXTRACT unpacks the cursor archive, whole. The UI names the row's
     * refusal; the worker still opens the file for the authoritative check.
     */
    if (local_pane) {
        if (pane->loading) {
            disable(actions, UI_ACTION_EXTRACT, "READING");
        } else if (virtual_root) {
            disable(actions, UI_ACTION_EXTRACT, "ROOT");
        } else if (row == NULL) {
            disable(actions, UI_ACTION_EXTRACT, "NO SELECTION");
        } else if (row->type == UI_ROW_VOLUME) {
            disable(actions, UI_ACTION_EXTRACT, "VOLUME ROOT");
        } else if (row->type == UI_ROW_UP) {
            disable(actions, UI_ACTION_EXTRACT, "NO SELECTION");
        } else if (row->type != UI_ROW_FILE) {
            disable(actions, UI_ACTION_EXTRACT, "FOLDER");
        } else if (actions->extract_path[0] == '\0') {
            disable(actions, UI_ACTION_EXTRACT, "NO SELECTION");
        } else {
            PathResult check =
                path_check_delete(actions->extract_path, 0, NULL);
            if (check == PATH_READ_ONLY) {
                disable(actions, UI_ACTION_EXTRACT, "READ-ONLY MOUNT");
            } else if (check == PATH_DENIED) {
                disable(actions, UI_ACTION_EXTRACT, "BOOT CONFIG DENIED");
            } else if (check == PATH_PROTECTED) {
                disable(actions, UI_ACTION_EXTRACT, "PROTECTED PATH");
            } else if (!row_is_archive(row)) {
                disable(actions, UI_ACTION_EXTRACT, "NOT AN ARCHIVE");
            }
        }
    }

    /*
     * R13: COMPRESS takes the marks in this folder, then the cursor file or
     * folder. A mark kept from another folder disables the row; the volume
     * row, the ALL DRIVES root, `..`, and a read-only volume refuse it.
     */
    if (local_pane) {
        int all_marks_here = 1;
        for (int i = 0; i < pane->mark_count; ++i) {
            if (!mark_in_folder(pane, &pane->marks[i])) {
                all_marks_here = 0;
                break;
            }
        }
        if (pane->loading) {
            disable(actions, UI_ACTION_COMPRESS, "READING");
        } else if (virtual_root) {
            disable(actions, UI_ACTION_COMPRESS, "ROOT");
        } else if (row == NULL) {
            disable(actions, UI_ACTION_COMPRESS, "NO SELECTION");
        } else if (row->type == UI_ROW_VOLUME) {
            disable(actions, UI_ACTION_COMPRESS, "VOLUME ROOT");
        } else if (pane->mark_count == 0 && row->type == UI_ROW_UP) {
            disable(actions, UI_ACTION_COMPRESS, "NO SELECTION");
        } else if (pane->mark_count == 0 && row->type != UI_ROW_FILE &&
                   row->type != UI_ROW_DIR) {
            disable(actions, UI_ACTION_COMPRESS, "NO SELECTION");
        } else {
            Volume dest_volume;
            int pane_read_only =
                path_volume(pane->path, &dest_volume) &&
                path_volume_is_read_only(dest_volume);
            if (pane_read_only) {
                disable(actions, UI_ACTION_COMPRESS, "READ-ONLY MOUNT");
            } else if (!all_marks_here) {
                disable(actions, UI_ACTION_COMPRESS, "SAME FOLDER ONLY");
            }
        }
    }

    /* U6/R1-R2: INSTALL follows the cursor's `.vpk`; the remote row also
     * needs a writable local destination for its download. INSTALL ALL is
     * the local marked set and stays off while another install runs. */
    if (local_pane) {
        if (pane->loading) {
            disable(actions, UI_ACTION_INSTALL, "READING");
        } else if (virtual_root) {
            disable(actions, UI_ACTION_INSTALL, "ROOT");
        } else if (row == NULL || row->type == UI_ROW_UP) {
            disable(actions, UI_ACTION_INSTALL, "NO SELECTION");
        } else if (row->type != UI_ROW_FILE || !name_is_vpk(row->name)) {
            disable(actions, UI_ACTION_INSTALL, "NOT A VPK");
        } else if (install_busy(state)) {
            disable(actions, UI_ACTION_INSTALL, "INSTALL IN PROGRESS");
        }
        if (install_busy(state))
            disable(actions, UI_ACTION_INSTALL_ALL, "INSTALL IN PROGRESS");
        else if (install_mark_count(pane) > INSTALL_BATCH_MAX)
            disable(actions, UI_ACTION_INSTALL_ALL, "MAX 32 PER BATCH");
    } else {
        if (pane->loading) {
            disable(actions, UI_ACTION_INSTALL, "READING");
        } else if (row == NULL || row->type == UI_ROW_UP) {
            disable(actions, UI_ACTION_INSTALL, "NO SELECTION");
        } else if (row->type != UI_ROW_FILE || !name_is_vpk(row->name)) {
            disable(actions, UI_ACTION_INSTALL, "NOT A VPK");
        } else if (install_busy(state)) {
            disable(actions, UI_ACTION_INSTALL, "INSTALL IN PROGRESS");
        } else {
            Volume dest_volume;
            if (path_volume(actions->other, &dest_volume) &&
                path_volume_is_read_only(dest_volume))
                disable(actions, UI_ACTION_INSTALL, "READ-ONLY MOUNT");
        }
    }

    if (local_pane) {
        if (!has_selection) {
            disable(actions, UI_ACTION_COPY, "NO SELECTION");
            disable(actions, UI_ACTION_MOVE, "NO SELECTION");
            disable(actions, UI_ACTION_UPLOAD, "NO SELECTION");
            disable(actions, UI_ACTION_RENAME, "NO SELECTION");
            disable(actions, UI_ACTION_DELETE, "NO SELECTION");
        } else if (source_is_root || protected_source) {
            actions->protected_root = 1;
            const char *why = strcmp(source, "*") == 0
                                  ? "ROOT"
                                  : (source_is_root ? "VOLUME ROOT"
                                                    : "PROTECTED PATH");
            disable(actions, UI_ACTION_COPY, why);
            disable(actions, UI_ACTION_MOVE, why);
            disable(actions, UI_ACTION_RENAME, why);
            disable(actions, UI_ACTION_DELETE, why);
        }
        if (has_selection && read_only_source) {
            disable(actions, UI_ACTION_MOVE, "READ-ONLY MOUNT");
            disable(actions, UI_ACTION_RENAME, "READ-ONLY MOUNT");
            disable(actions, UI_ACTION_DELETE, "READ-ONLY MOUNT");
        }
        Volume dest_volume;
        int dest_read_only =
            path_volume(pane->path, &dest_volume) &&
            path_volume_is_read_only(dest_volume);
        if (dest_read_only) {
            disable(actions, UI_ACTION_PASTE, "READ-ONLY MOUNT");
            disable(actions, UI_ACTION_NEW_FOLDER, "READ-ONLY MOUNT");
            disable(actions, UI_ACTION_NEW_TEXT, "READ-ONLY MOUNT");
        }
        if (virtual_root) {
            disable(actions, UI_ACTION_NEW_FOLDER, "ROOT");
            /* R12: a new text file has no destination at the drive list. */
            remove_visible(actions, UI_ACTION_NEW_TEXT);
        }
        if (pane->mark_count > 1)
            disable(actions, UI_ACTION_RENAME, "ONE ITEM ONLY");
        if (state->clip_mode != UI_CLIP_NONE) {
            if (state->clip_count <= 0)
                disable(actions, UI_ACTION_PASTE, "EMPTY CLIPBOARD");
            /* D108: a remote set pastes as a download, so the session and the
             * network lane gate it even from a local pane. The destination's
             * own refusals below are applied last and win. */
            if (ui_state_clip_is_remote(state)) {
                const UiPaneState *session = &state->panes[remote_view];
                if (!session->connected)
                    disable(actions, UI_ACTION_PASTE, "NOT CONNECTED");
                else if (session->loading)
                    disable(actions, UI_ACTION_PASTE, "REMOTE READING");
                else if (job_busy)
                    disable(actions, UI_ACTION_PASTE, "TRANSFER IN PROGRESS");
            }
            if (virtual_root)
                disable(actions, UI_ACTION_PASTE, "ROOT");
            if (state->clip_mode == UI_CLIP_MOVE &&
                clip_all_in_folder(state, pane->path))
                disable(actions, UI_ACTION_PASTE, "ALREADY HERE");
        }
    } else {
        if (!pane->connected) {
            disable(actions, UI_ACTION_DOWNLOAD, "NOT CONNECTED");
            disable(actions, UI_ACTION_COPY, "NOT CONNECTED");
            disable(actions, UI_ACTION_MOVE, "NOT CONNECTED");
            disable(actions, UI_ACTION_PASTE, "NOT CONNECTED");
            disable(actions, UI_ACTION_NEW_FOLDER, "NOT CONNECTED");
            disable(actions, UI_ACTION_NEW_TEXT, "NOT CONNECTED");
            disable(actions, UI_ACTION_RENAME, "NOT CONNECTED");
            disable(actions, UI_ACTION_DELETE, "NOT CONNECTED");
            disable(actions, UI_ACTION_REFRESH, "NOT CONNECTED");
            disable(actions, UI_ACTION_DISCONNECT, "NOT CONNECTED");
        } else if (pane->loading) {
            /* The rows on screen belong to the previous folder until the
             * listing ends. Only DISCONNECT is safe to run while READING. */
            disable(actions, UI_ACTION_DOWNLOAD, "READING");
            disable(actions, UI_ACTION_COPY, "READING");
            disable(actions, UI_ACTION_MOVE, "READING");
            disable(actions, UI_ACTION_PASTE, "READING");
            disable(actions, UI_ACTION_NEW_FOLDER, "READING");
            disable(actions, UI_ACTION_NEW_TEXT, "READING");
            disable(actions, UI_ACTION_RENAME, "READING");
            disable(actions, UI_ACTION_DELETE, "READING");
            disable(actions, UI_ACTION_REFRESH, "READING");
        } else if (!has_selection) {
            disable(actions, UI_ACTION_DOWNLOAD, "NO SELECTION");
            disable(actions, UI_ACTION_COPY, "NO SELECTION");
            disable(actions, UI_ACTION_MOVE, "NO SELECTION");
            disable(actions, UI_ACTION_RENAME, "NO SELECTION");
            disable(actions, UI_ACTION_DELETE, "NO SELECTION");
            /* NEW FOLDER and PASTE are the actions that use the folder. */
        } else if (unsafe_source) {
            disable(actions, UI_ACTION_DOWNLOAD, "UNSAFE NAME");
            disable(actions, UI_ACTION_COPY, "UNSAFE NAME");
            disable(actions, UI_ACTION_MOVE, "UNSAFE NAME");
            disable(actions, UI_ACTION_RENAME, "UNSAFE NAME");
            disable(actions, UI_ACTION_DELETE, "UNSAFE NAME");
        } else if (source_is_root) {
            disable(actions, UI_ACTION_COPY, "REMOTE ROOT");
            disable(actions, UI_ACTION_RENAME, "REMOTE ROOT");
            disable(actions, UI_ACTION_DELETE, "REMOTE ROOT");
        }
        if (pane->mark_count > 1)
            disable(actions, UI_ACTION_RENAME, "ONE ITEM ONLY");
        Volume download_volume;
        if (path_volume(actions->other, &download_volume) &&
            path_volume_is_read_only(download_volume)) {
            /* R12: both remote-to-local rows land on that volume. */
            disable(actions, UI_ACTION_DOWNLOAD, "READ-ONLY MOUNT");
            disable(actions, UI_ACTION_MOVE, "READ-ONLY MOUNT");
        }
        if (state->dock.active &&
            (state->dock.direction == XFER_DIR_DOWNLOAD ||
             state->dock.direction == XFER_DIR_UPLOAD))
            disable(actions, UI_ACTION_DISCONNECT, "TRANSFER IN PROGRESS");
        /* R19: the write rows dim for the folder, not for the selection.
         * DOWNLOAD and REFRESH stay live while the clipboard is empty; PASTE
         * takes DOWNLOAD's row when a local clipboard is armed (U5). */
        {
            const UiPaneState *remote = &state->panes[remote_view];
            int file_write =
                LISTING_PERM_WRITE | LISTING_PERM_CREATE;
            if (perm_denied(remote, file_write)) {
                disable(actions, UI_ACTION_UPLOAD, "READ ONLY");
                disable(actions, UI_ACTION_PASTE, "READ ONLY");
                disable(actions, UI_ACTION_MOVE, "READ ONLY");
                disable(actions, UI_ACTION_NEW_TEXT, "READ ONLY");
            }
            if (perm_denied(remote, LISTING_PERM_MKDIR))
                disable(actions, UI_ACTION_NEW_FOLDER, "READ ONLY");
            if (perm_denied(remote, LISTING_PERM_WRITE))
                disable(actions, UI_ACTION_RENAME, "READ ONLY");
            if (perm_denied(remote, LISTING_PERM_DELETE))
                disable(actions, UI_ACTION_DELETE, "READ ONLY");
        }
        /* R3: a folder job owns the network lane. The cursor, the marks, and
         * the view switch stay live; a folder download and a second folder
         * transfer do not. A file download queues behind the job. */
        if (job_busy) {
            if (source_is_dir)
                disable(actions, UI_ACTION_DOWNLOAD, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_MOVE, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_PASTE, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_NEW_FOLDER, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_NEW_TEXT, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_RENAME, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_DELETE, "TRANSFER IN PROGRESS");
            disable(actions, UI_ACTION_REFRESH, "TRANSFER IN PROGRESS");
        }
        if (ui_state_clip_is_remote(state))
            disable(actions, UI_ACTION_PASTE, "SAME SERVER");
    }

    if (local_pane) {
        /* UPLOAD exists as a row in both-local mode but has no target, so it
         * is dim even with no selection (AE8). The reason is applied last so
         * NO SELECTION cannot mask it. */
        if (state->right_view != remote_view)
            disable(actions, UI_ACTION_UPLOAD, "NO REMOTE VIEW");
        else if (perm_denied(&state->panes[remote_view],
                             LISTING_PERM_WRITE | LISTING_PERM_CREATE))
            disable(actions, UI_ACTION_UPLOAD, "READ ONLY");
        else if (has_selection && !state->panes[remote_view].connected)
            disable(actions, UI_ACTION_UPLOAD, "NOT CONNECTED");
        else if (has_selection && state->panes[remote_view].loading)
            disable(actions, UI_ACTION_UPLOAD, "REMOTE READING");
        else if (job_busy && has_selection && source_is_dir)
            /* R3: a folder upload is the second folder transfer; a file
             * upload queues behind the running job. */
            disable(actions, UI_ACTION_UPLOAD, "TRANSFER IN PROGRESS");
    }

    if (!ui_state_writes_allowed(state)) {
        for (int a = 0; a < UI_ACTION_COUNT; ++a) {
            if (action_is_write((UiAction)a))
                disable(actions, (UiAction)a, "FONT UNAVAILABLE");
        }
    }
}

/* KTD8/R11: Square on the card sends the archive path and the focused row's
 * flat archive index. The card closes in the same emission, before the job;
 * the worker reopens the archive, so no drawn (possibly truncated) name travels
 * with the command. A remote card names the refusal and stays open. */
static void preview_extract_card(UiState *state, UiCommand *out, int max,
                                 int *count)
{
    UiPreview *preview = &state->preview;
    if (!preview_can_extract(preview))
        return;
    if (!ui_pane_is_local(preview->pane)) {
        set_status(state, "DOWNLOAD FIRST");
        return;
    }
    if (preview->payload.entries == NULL || preview->entry_count <= 0 ||
        preview->entry_selected < 0 ||
        preview->entry_selected >= preview->entry_count)
        return;

    const UiPreviewEntry *entry =
        &preview->payload.entries[preview->entry_selected];
    char archive[PATH_MAX_LEN];
    fmt_copy(archive, sizeof(archive), preview->path);
    int row_index = entry->flat_index;
    int depth = preview->archive_depth;
    UiPane pane = preview->pane;

    preview_close(state, out, max, count);
    UiCommand *c = emit(out, max, count, UI_CMD_ARCHIVE_EXTRACT);
    if (c == NULL)
        return;
    c->pane = pane;
    c->index = row_index;
    c->value = depth;
    fmt_copy(c->path, sizeof(c->path), archive);
}

/* --- U6: the text editor's reducer --------------------------------------- */

static void texteditor_message(UiTextEditor *editor, const char *text)
{
    fmt_copy(editor->message, sizeof(editor->message),
             text != NULL ? text : "");
}

static int texteditor_save_running(const UiTextEditor *editor)
{
    if (editor == NULL)
        return 0;
    return editor->view.state == UI_TEXTEDITOR_SAVING &&
           editor->view.save == UI_TEXTEDITOR_SAVE_RUNNING;
}

static int texteditor_save_queued(const UiTextEditor *editor)
{
    if (editor == NULL)
        return 0;
    return editor->queued_save ||
           editor->view.save == UI_TEXTEDITOR_SAVE_QUEUED;
}

/* The origin card a queued remote open covered is restored when the open is
 * cancelled or refused, so the user returns to the text they were reading. */
static void texteditor_restore_origin(UiState *state)
{
    UiTextEditor *editor = &state->texteditor;

    if (editor->origin_preview_valid &&
        state->preview.state == UI_PREVIEW_QUEUED)
        state->preview.state = editor->origin_preview_state;
    editor->origin_preview_valid = 0;
}

/* Clear the editor's reducer facts. The worker's job owns the document; the
 * view is dropped with the lane. */
static void texteditor_reset(UiTextEditor *editor)
{
    memset(editor, 0, sizeof(*editor));
    editor->state = UI_TEXTEDITOR_CLOSED;
}

/*
 * R2/R3: one open path for the preview key and the ACTIONS row. The caller has
 * already checked the path; the reducer moves to OPENING and leaves the origin
 * in place until the worker publishes OPEN or reports a refusal.
 */
static void texteditor_begin_open(UiState *state, UiPane pane,
                                  const char *path, int from_actions,
                                  UiCommand *out, int max, int *count)
{
    UiTextEditor *editor = &state->texteditor;
    UiCommand *c;

    texteditor_reset(editor);
    editor->state = UI_TEXTEDITOR_OPENING;
    editor->pane = pane;
    editor->origin_screen = from_actions ? UI_SCREEN_WORKSPACE
                                         : state->screen;
    fmt_copy(editor->path, sizeof(editor->path), path);
    editor->rail_index = UI_TEXTEDITOR_ROW_FIND;
    editor->match_case = 0;
    editor->cursor_line = 0;
    editor->cursor_column = 0;
    editor->first_line = 0;
    editor->horizontal = 0;

    if (!ui_pane_is_local(pane) && state->preview.state != UI_PREVIEW_CLOSED) {
        editor->origin_preview_valid = 1;
        editor->origin_preview_state = state->preview.state;
    }

    c = emit(out, max, count, UI_CMD_TEXTEDIT_OPEN);
    if (c != NULL) {
        c->pane = pane;
        fmt_copy(c->path, sizeof(c->path), path);
    }
    if (!ui_pane_is_local(pane))
        set_status(state, "WAITING FOR NETWORK LANE");
}

/*
 * R12/KTD9: the new-file entry opens an empty buffer with no path. Nothing is
 * written and nothing is stat'd; the worker publishes OPEN at once, and the
 * name arrives only when the first save needs a target.
 */
static void texteditor_begin_new(UiState *state, UiPane pane, UiCommand *out,
                                 int max, int *count)
{
    UiTextEditor *editor = &state->texteditor;
    UiCommand *c;

    texteditor_reset(editor);
    editor->state = UI_TEXTEDITOR_OPENING;
    editor->pane = pane;
    editor->origin_screen = UI_SCREEN_WORKSPACE;
    editor->new_file = 1;
    editor->rail_index = UI_TEXTEDITOR_ROW_FIND;
    editor->match_case = 0;
    editor->cursor_line = 0;
    editor->cursor_column = 0;
    editor->first_line = 0;
    editor->horizontal = 0;

    c = emit(out, max, count, UI_CMD_TEXTEDIT_NEW);
    if (c != NULL)
        c->pane = pane;
}

/* R12: the untitled buffer has no path until its first save. */
static int texteditor_needs_name(const UiTextEditor *editor)
{
    return editor->new_file && editor->path[0] == '\0';
}

/*
 * R12: the system dialog collects the file name. A failed first save keeps the
 * last name so the prompt seeds it; `close_after` is set only by the
 * Back-with-edits SAVE answer.
 */
static void texteditor_ask_name(UiState *state, UiCommand *out, int max,
                                int *count, int close_after)
{
    UiTextEditor *editor = &state->texteditor;
    UiCommand *c = emit(out, max, count, UI_CMD_OPEN_IME);

    if (c == NULL)
        return;
    c->field = UI_FIELD_NAME;
    c->value = PATH_NAME_MAX - 1;
    c->index = 0;
    fmt_copy(c->title, sizeof(c->title), "FILE NAME");
    fmt_copy(c->text, sizeof(c->text), editor->new_name);

    state->text.open = 1;
    state->text.field = UI_FIELD_NAME;
    state->text.masked = 0;
    state->text.max = PATH_NAME_MAX - 1;
    fmt_copy(state->text.title, sizeof(state->text.title), "FILE NAME");
    fmt_copy(state->text.value, sizeof(state->text.value), editor->new_name);

    editor->name_prompt = 1;
    editor->name_prompt_close = close_after;
}

/* R1/R4: the window follows the cursor in whole rows. */
static void texteditor_reveal(UiTextEditor *editor)
{
    uint32_t count = editor->view_valid ? editor->view.line_count : 0;

    if (count == 0) {
        editor->first_line = 0;
        return;
    }
    if (editor->cursor_line < editor->first_line)
        editor->first_line = editor->cursor_line;
    if (editor->cursor_line >= editor->first_line + UI_TEXTEDITOR_LINES)
        editor->first_line = editor->cursor_line - UI_TEXTEDITOR_LINES + 1;
    if (count <= UI_TEXTEDITOR_LINES) {
        editor->first_line = 0;
    } else if (editor->first_line > count - UI_TEXTEDITOR_LINES) {
        editor->first_line = count - UI_TEXTEDITOR_LINES;
    }
}

static void texteditor_emit_cursor(UiState *state, UiCommand *out, int max,
                                   int *count)
{
    UiTextEditor *editor = &state->texteditor;
    UiCommand *c = emit(out, max, count, UI_CMD_TEXTEDIT_CURSOR);

    if (c != NULL) {
        c->index = (int)editor->cursor_line;
        c->value = (int)editor->cursor_column;
    }
}

static void texteditor_emit_pan(UiState *state, UiCommand *out, int max,
                                int *count, int columns_delta)
{
    UiTextEditor *editor = &state->texteditor;
    UiCommand *c = emit(out, max, count, UI_CMD_TEXTEDIT_PAN);

    if (c != NULL) {
        c->index = (int)editor->first_line;
        c->value = columns_delta;
    }
}

/* R4/KTD7: a horizontal pan in display columns. The worker owns the byte
 * offset and clamps it to the longest line; the reducer only sends the
 * direction and mirrors it until the next window adoption. */
static void texteditor_pan(UiState *state, UiCommand *out, int max, int *count,
                           int direction, uint32_t columns)
{
    UiTextEditor *editor = &state->texteditor;

    if (columns == 0)
        return;
    if (direction < 0) {
        editor->horizontal = editor->horizontal > columns
                                 ? editor->horizontal - columns
                                 : 0;
    } else {
        editor->horizontal += columns;
    }
    texteditor_emit_pan(state, out, max, count,
                        direction < 0 ? -(int)columns : (int)columns);
}

/* R13: FIND with the held term and a direction steps the match instead of
 * searching again. */
static void texteditor_find_step(UiState *state, UiCommand *out, int max,
                                 int *count, int direction)
{
    UiTextEditor *editor = &state->texteditor;

    if (editor->find_term[0] == '\0')
        return;
    UiCommand *c = emit(out, max, count, UI_CMD_TEXTEDIT_FIND);
    if (c == NULL)
        return;
    fmt_copy(c->text, sizeof(c->text), editor->find_term);
    c->value = editor->match_case ? 1 : 0;
    c->index = direction > 0 ? 1 : -1;
}

static void texteditor_card_open(UiState *state, UiConfirmKind kind)
{
    UiTextEditor *editor = &state->texteditor;
    UiConfirm *c;

    open_confirm(state, kind);
    c = &state->confirm;
    /* The field owns the emphasis until Left/Right moves to the slabs. */
    c->choice_focus = -1;
    editor->find_focus = 0;
    editor->find_slab = 0;
}

/* R14/R15: the empty term changes nothing; the card says so and stays open. */
static int texteditor_term_present(UiState *state)
{
    UiConfirm *c = &state->confirm;

    if (state->texteditor.find_term[0] != '\0')
        return 1;
    snprintf(c->warning, sizeof(c->warning), "TYPE A TERM FIRST.");
    return 0;
}

static void texteditor_run_rail(UiState *state, UiCommand *out, int max,
                                int *count)
{
    UiTextEditor *editor = &state->texteditor;

    switch ((UiTextEditorRow)editor->rail_index) {
    case UI_TEXTEDITOR_ROW_FIND:
        texteditor_card_open(state, UI_CONFIRM_TEXTEDIT_FIND);
        return;
    case UI_TEXTEDITOR_ROW_REPLACE:
        texteditor_card_open(state, UI_CONFIRM_TEXTEDIT_REPLACE);
        return;
    case UI_TEXTEDITOR_ROW_SAVE:
        if (texteditor_save_running(editor) ||
            texteditor_save_queued(editor)) {
            texteditor_message(editor, "SAVE IN PROGRESS");
            return;
        }
        if (!editor->dirty) {
            texteditor_message(editor, "NO CHANGES");
            return;
        }
        if (texteditor_needs_name(editor)) {
            texteditor_ask_name(state, out, max, count, 0);
            return;
        }
        {
            UiCommand *c = emit(out, max, count, UI_CMD_TEXTEDIT_SAVE);
            if (c != NULL)
                c->value = 0;
        }
        return;
    case UI_TEXTEDITOR_ROW_REVERT:
        if (texteditor_save_running(editor)) {
            texteditor_message(editor, "SAVE IN PROGRESS");
            return;
        }
        if (!editor->dirty) {
            texteditor_message(editor, "NO CHANGES");
            return;
        }
        open_confirm(state, UI_CONFIRM_TEXTEDIT_REVERT);
        return;
    case UI_TEXTEDITOR_ROW_INSERT: {
        UiCommand *c;
        if (texteditor_save_running(editor)) {
            texteditor_message(editor, "SAVE IN PROGRESS");
            return;
        }
        c = emit(out, max, count, UI_CMD_TEXTEDIT_INSERT);
        if (c != NULL)
            c->index = (int)editor->cursor_line + 1;
        editor->find_active = 0;
        editor->dirty = 1;
        return;
    }
    case UI_TEXTEDITOR_ROW_DELETE: {
        UiCommand *c;
        if (texteditor_save_running(editor)) {
            texteditor_message(editor, "SAVE IN PROGRESS");
            return;
        }
        c = emit(out, max, count, UI_CMD_TEXTEDIT_DELETE);
        if (c != NULL)
            c->index = (int)editor->cursor_line;
        editor->find_active = 0;
        editor->dirty = 1;
        return;
    }
    default:
        return;
    }
}

/* R7: Cross on the line list opens the system dialog with the current line.
 * An overlong line is visible and pannable but refuses its IME edit (R35). */
static void texteditor_edit_line(UiState *state, UiCommand *out, int max,
                                 int *count)
{
    UiTextEditor *editor = &state->texteditor;
    UiCommand *c;

    if (texteditor_save_running(editor)) {
        texteditor_message(editor, "SAVE IN PROGRESS");
        return;
    }
    if (editor->overlong) {
        texteditor_message(editor, "LINE TOO LONG");
        return;
    }
    c = emit(out, max, count, UI_CMD_OPEN_IME);
    if (c == NULL)
        return;
    c->field = UI_FIELD_TEXTEDIT_LINE;
    c->value = (int)TEXTBUF_MAX_LINE_UNITS;
    c->index = 0;
    fmt_copy(c->title, sizeof(c->title), "EDIT LINE");
    fmt_copy(c->text, sizeof(c->text), editor->view.current_line);
    editor->ime_line = editor->cursor_line;

    state->text.open = 1;
    state->text.field = UI_FIELD_TEXTEDIT_LINE;
    state->text.masked = 0;
    state->text.max = (int)TEXTBUF_MAX_LINE_UNITS;
    fmt_copy(state->text.title, sizeof(state->text.title), "EDIT LINE");
    fmt_copy(state->text.value, sizeof(state->text.value),
             editor->view.current_line);
}

/* R10: a clean editor closes at once; a dirty one asks SAVE/DISCARD/CANCEL
 * with CANCEL first. */
static void texteditor_close_path(UiState *state, UiCommand *out, int max,
                                  int *count)
{
    UiTextEditor *editor = &state->texteditor;

    if (editor->dirty) {
        open_confirm(state, UI_CONFIRM_TEXTEDIT_CLOSE);
        return;
    }
    {
        UiCommand *c = emit(out, max, count, UI_CMD_TEXTEDIT_CLOSE);
        if (c != NULL)
            c->value = 0;
    }
}

static void texteditor_circle(UiState *state, UiCommand *out, int max,
                              int *count)
{
    UiTextEditor *editor = &state->texteditor;

    if (texteditor_save_running(editor)) {
        texteditor_message(editor, "SAVE IN PROGRESS");
        return;
    }
    if (texteditor_save_queued(editor)) {
        UiCommand *c = emit(out, max, count, UI_CMD_TEXTEDIT_CANCEL_SAVE);
        (void)c;
        editor->queued_save = 0;
        texteditor_message(editor, "SAVE CANCELLED");
        return;
    }
    /* AE17: a Circle that clears the find does not close the editor. */
    if (editor->find_active) {
        editor->find_active = 0;
        return;
    }
    if (editor->rail_focus) {
        editor->rail_focus = 0;
        return;
    }
    texteditor_close_path(state, out, max, count);
}

static void handle_texteditor_key(UiState *state, const UiStateEvent *event,
                                  UiCommand *out, int max, int *count)
{
    UiTextEditor *editor = &state->texteditor;

    /* A message is the reaction to the previous key, never this one. */
    editor->message[0] = '\0';

    switch (event->key) {
    case UI_KEY_TRIANGLE:
        editor->rail_focus = editor->rail_focus ? 0 : 1;
        return;
    case UI_KEY_UP:
    case UI_KEY_DOWN: {
        int delta = event->key == UI_KEY_UP ? -1 : 1;
        if (editor->rail_focus) {
            int row = editor->rail_index + delta;
            if (row < 0)
                row = 0;
            if (row >= UI_TEXTEDITOR_ROW_COUNT)
                row = UI_TEXTEDITOR_ROW_COUNT - 1;
            editor->rail_index = row;
            return;
        }
        {
            uint32_t count_lines = editor->view.line_count;
            uint32_t line = editor->cursor_line;
            if (count_lines == 0)
                return;
            if (delta < 0) {
                if (line > 0)
                    line--;
            } else if (line + 1 < count_lines) {
                line++;
            }
            editor->cursor_line = line;
            editor->cursor_column = 0;
            texteditor_reveal(editor);
            texteditor_emit_cursor(state, out, max, count);
            texteditor_emit_pan(state, out, max, count, 0);
        }
        return;
    }
    case UI_KEY_CROSS:
        if (editor->rail_focus)
            texteditor_run_rail(state, out, max, count);
        else
            texteditor_edit_line(state, out, max, count);
        return;
    case UI_KEY_CIRCLE:
        texteditor_circle(state, out, max, count);
        return;
    case UI_KEY_LEFT:
        if (!editor->rail_focus)
            texteditor_pan(state, out, max, count, -1, 4);
        return;
    case UI_KEY_RIGHT:
        if (!editor->rail_focus)
            texteditor_pan(state, out, max, count, 1, 4);
        return;
    case UI_KEY_L1:
    case UI_KEY_R1: {
        int direction = event->key == UI_KEY_L1 ? -1 : 1;
        if (editor->find_active) {
            texteditor_find_step(state, out, max, count, direction);
            return;
        }
        {
            uint32_t count_lines = editor->view.line_count;
            uint32_t max_first =
                count_lines > UI_TEXTEDITOR_LINES
                    ? count_lines - UI_TEXTEDITOR_LINES
                    : 0;
            uint32_t first = editor->first_line;
            if (direction < 0) {
                first = first > UI_TEXTEDITOR_LINES
                            ? first - UI_TEXTEDITOR_LINES
                            : 0;
            } else {
                first += UI_TEXTEDITOR_LINES;
                if (first > max_first)
                    first = max_first;
            }
            if (first == editor->first_line)
                return;
            editor->first_line = first;
            texteditor_emit_pan(state, out, max, count, 0);
        }
        return;
    }
    case UI_KEY_START:
    case UI_KEY_SELECT:
    default:
        /* AE14: Start and Select cannot abandon the buffer. */
        return;
    }
}

/* R4/KTD8: either stick pans the window on both axes without moving the line
 * cursor; the input port already chose the deflected stick. */
static void texteditor_stick(UiState *state, const UiStateEvent *event,
                             UiCommand *out, int max, int *count)
{
    UiTextEditor *editor = &state->texteditor;
    uint32_t count_lines = editor->view.line_count;
    uint32_t max_first =
        count_lines > UI_TEXTEDITOR_LINES ? count_lines - UI_TEXTEDITOR_LINES
                                          : 0;
    int row = (int)editor->first_line + event->stick_y;
    int changed = 0;
    int pan_columns = 0;

    if (event->stick_y != 0) {
        if (row < 0)
            row = 0;
        if ((uint32_t)row > max_first)
            row = (int)max_first;
        if ((uint32_t)row != editor->first_line) {
            editor->first_line = (uint32_t)row;
            changed = 1;
        }
    }
    if (event->stick_x != 0) {
        uint32_t columns =
            (uint32_t)(event->stick_x < 0 ? -event->stick_x : event->stick_x);
        if (event->stick_x < 0)
            editor->horizontal = editor->horizontal > columns
                                     ? editor->horizontal - columns
                                     : 0;
        else
            editor->horizontal += columns;
        pan_columns = event->stick_x;
        changed = 1;
    }
    if (changed)
        texteditor_emit_pan(state, out, max, count, pan_columns);
}

/* The FIND/REPLACE field-focus keys (KTD9). Up/Down moves the fields,
 * Left/Right moves to and among the slabs, Square toggles MATCH CASE, Cross
 * edits a field or runs the focused slab, and Circle cancels. */
static void handle_texteditor_card_key(UiState *state,
                                       const UiStateEvent *event,
                                       UiCommand *out, int max, int *count)
{
    UiTextEditor *editor = &state->texteditor;
    UiConfirm *c = &state->confirm;
    int fields = c->kind == UI_CONFIRM_TEXTEDIT_REPLACE ? 2 : 1;

    switch (event->key) {
    case UI_KEY_UP:
        if (editor->find_slab) {
            editor->find_slab = 0;
            editor->find_focus = 0;
            c->choice_focus = -1;
        } else if (editor->find_focus > 0) {
            editor->find_focus--;
        }
        return;
    case UI_KEY_DOWN:
        if (editor->find_slab) {
            editor->find_slab = 0;
            editor->find_focus = 0;
            c->choice_focus = -1;
        } else if (editor->find_focus + 1 < fields) {
            editor->find_focus++;
        }
        return;
    case UI_KEY_LEFT:
        if (!editor->find_slab) {
            editor->find_slab = 1;
            c->choice_focus = 0;
        } else if (c->choice_focus > 0) {
            c->choice_focus--;
        }
        return;
    case UI_KEY_RIGHT:
        if (!editor->find_slab) {
            editor->find_slab = 1;
            c->choice_focus = 0;
        } else if (c->choice_focus + 1 < c->choice_count) {
            c->choice_focus++;
        }
        return;
    case UI_KEY_SQUARE:
        editor->match_case = editor->match_case ? 0 : 1;
        return;
    case UI_KEY_CROSS:
        if (!editor->find_slab) {
            UiCommand *cmd = emit(out, max, count, UI_CMD_OPEN_IME);
            const char *seed;
            if (cmd == NULL)
                return;
            if (editor->find_focus == 0) {
                cmd->field = UI_FIELD_TEXTEDIT_TERM;
                seed = editor->find_term;
                fmt_copy(cmd->title, sizeof(cmd->title), "FIND TERM");
            } else {
                cmd->field = UI_FIELD_TEXTEDIT_REPLACEMENT;
                seed = editor->replace_text;
                fmt_copy(cmd->title, sizeof(cmd->title), "REPLACE WITH");
            }
            cmd->value = (int)TEXTBUF_MAX_LINE_UNITS;
            fmt_copy(cmd->text, sizeof(cmd->text), seed);

            state->text.open = 1;
            state->text.field = cmd->field;
            state->text.masked = 0;
            state->text.max = (int)TEXTBUF_MAX_LINE_UNITS;
            fmt_copy(state->text.title, sizeof(state->text.title),
                     cmd->title);
            fmt_copy(state->text.value, sizeof(state->text.value), seed);
            return;
        }
        switch (c->choices[c->choice_focus]) {
        case UI_CHOICE_FIND:
            if (!texteditor_term_present(state))
                return;
            {
                UiCommand *cmd =
                    emit(out, max, count, UI_CMD_TEXTEDIT_FIND);
                if (cmd != NULL) {
                    fmt_copy(cmd->text, sizeof(cmd->text),
                             editor->find_term);
                    cmd->value = editor->match_case ? 1 : 0;
                    cmd->index = 0;
                }
            }
            editor->find_active = 1;
            close_confirm(state, 0);
            return;
        case UI_CHOICE_REPLACE:
        case UI_CHOICE_REPLACE_ALL:
            if (!texteditor_term_present(state))
                return;
            {
                UiCommand *find =
                    emit(out, max, count, UI_CMD_TEXTEDIT_FIND);
                UiCommand *replace = emit(
                    out, max, count,
                    c->choices[c->choice_focus] == UI_CHOICE_REPLACE
                        ? UI_CMD_TEXTEDIT_REPLACE
                        : UI_CMD_TEXTEDIT_REPLACE_ALL);
                if (find != NULL) {
                    fmt_copy(find->text, sizeof(find->text),
                             editor->find_term);
                    find->value = editor->match_case ? 1 : 0;
                    find->index = 0;
                }
                if (replace != NULL)
                    fmt_copy(replace->text, sizeof(replace->text),
                             editor->replace_text);
            }
            editor->find_active = 1;
            editor->dirty = 1;
            close_confirm(state, 0);
            return;
        case UI_CHOICE_CANCEL:
        default:
            close_confirm(state, 0);
            return;
        }
    case UI_KEY_CIRCLE:
        close_confirm(state, 0);
        return;
    default:
        return;
    }
}

/* One answer handler for every editor card, worker prompt or reducer-local. */
static void texteditor_confirm_choice(UiState *state, UiConfirmKind kind,
                                      UiChoice choice, UiCommand *out, int max,
                                      int *count)
{
    UiTextEditor *editor = &state->texteditor;
    UiConfirm *c = &state->confirm;

    switch (kind) {
    case UI_CONFIRM_TEXTEDIT_CLOSE:
        if (choice == UI_CHOICE_CANCEL || choice == UI_CHOICE_KEEP) {
            close_confirm(state, 0);
            return;
        }
        if (choice == UI_CHOICE_SAVE) {
            UiCommand *cmd;
            if (texteditor_save_running(editor)) {
                snprintf(c->warning, sizeof(c->warning),
                         "SAVE IN PROGRESS.");
                return;
            }
            if (texteditor_needs_name(editor)) {
                /* R12: Back-with-edits SAVE asks the name; the answer saves
                 * and then closes. */
                close_confirm(state, 0);
                texteditor_ask_name(state, out, max, count, 1);
                return;
            }
            cmd = emit(out, max, count, UI_CMD_TEXTEDIT_CLOSE);
            if (cmd != NULL)
                cmd->value = 1;
            if (texteditor_save_queued(editor)) {
                /* U7: a queued save hides the screen but keeps the job, the
                 * buffer, and the claim until its terminal. */
                editor->hidden = 1;
                state->confirm.kind = UI_CONFIRM_NONE;
                state->screen = editor->origin_screen;
                set_focus(state, focus_for_screen(state->screen));
            } else {
                close_confirm(state, 0);
            }
            return;
        }
        if (choice == UI_CHOICE_DISCARD) {
            if (texteditor_save_running(editor) ||
                texteditor_save_queued(editor)) {
                /* DISCARD never cancels a save. */
                snprintf(c->warning, sizeof(c->warning),
                         "SAVE IN PROGRESS.");
                return;
            }
            {
                UiCommand *cmd =
                    emit(out, max, count, UI_CMD_TEXTEDIT_CLOSE);
                if (cmd != NULL)
                    cmd->value = 0;
            }
            close_confirm(state, 0);
            return;
        }
        close_confirm(state, 0);
        return;
    case UI_CONFIRM_TEXTEDIT_REVERT:
        if (choice == UI_CHOICE_CANCEL || choice == UI_CHOICE_KEEP) {
            close_confirm(state, 0);
            return;
        }
        if (choice == UI_CHOICE_REVERT) {
            UiCommand *cmd = emit(out, max, count, UI_CMD_TEXTEDIT_REVERT);
            (void)cmd;
            editor->find_active = 0;
            editor->dirty = 0;
        }
        close_confirm(state, 0);
        return;
    case UI_CONFIRM_TEXTEDIT_SIZE:
        {
            UiCommand *cmd = emit(out, max, count, UI_CMD_TEXTEDIT_OPEN);
            int edit = choice == UI_CHOICE_EDIT || choice == UI_CHOICE_SAVE;
            if (cmd != NULL) {
                cmd->value = edit ? 1 : 0;
                cmd->pane = editor->pane;
                fmt_copy(cmd->path, sizeof(cmd->path), editor->path);
            }
            if (!edit) {
                texteditor_restore_origin(state);
                texteditor_reset(editor);
            }
        }
        close_confirm(state, 0);
        return;
    case UI_CONFIRM_TEXTEDIT_FILE_CHANGED:
    case UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED:
    case UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN:
        {
            UiCommand *cmd = emit(out, max, count, UI_CMD_TEXTEDIT_SAVE);
            int overwrite = choice == UI_CHOICE_OVERWRITE ||
                            choice == UI_CHOICE_SAVE;
            if (cmd != NULL)
                cmd->value = overwrite ? 1 : 0;
            close_confirm(state, 0);
        }
        return;
    case UI_CONFIRM_TEXTEDIT_RECONNECT:
        if (choice == UI_CHOICE_RECONNECT) {
            UiCommand *cmd =
                emit(out, max, count, UI_CMD_TEXTEDIT_RECONNECT);
            (void)cmd;
        }
        close_confirm(state, 0);
        return;
    case UI_CONFIRM_TEXTEDIT_BACKUP_FAILED:
    case UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED:
    case UI_CONFIRM_TEXTEDIT_PATH_BUSY:
        close_confirm(state, 0);
        return;
    default:
        close_confirm(state, 0);
        return;
    }
}

/* The Circle answer for a card that has no destructive commit. */
static UiChoice texteditor_card_cancel(UiConfirmKind kind)
{
    switch (kind) {
    case UI_CONFIRM_TEXTEDIT_BACKUP_FAILED:
    case UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED:
    case UI_CONFIRM_TEXTEDIT_PATH_BUSY:
        return UI_CHOICE_CLOSE;
    default:
        return UI_CHOICE_CANCEL;
    }
}

static int texteditor_confirm_kind(UiConfirmKind kind)
{
    return kind >= UI_CONFIRM_TEXTEDIT_CLOSE &&
           kind <= UI_CONFIRM_TEXTEDIT_REPLACE;
}

/* KTD1/R4: while the card is open it owns the d-pad, the stick, Cross, and
 * Circle. It returns 0 only for the keys that must fall through after the card
 * closes (Triangle, Start, Select). Square is the card's own extraction key
 * now, so it never reaches the pane's marking rule (R2). Every other key is
 * consumed here. */
static int handle_preview_key(UiState *state, const UiStateEvent *event,
                              UiCommand *out, int max, int *count)
{
    UiPreview *preview = &state->preview;
    UiPane pane_index = state->active_pane;
    UiPaneState *pane = &state->panes[pane_index];
    int local_pane = ui_pane_is_local(pane_index);

    switch (event->key) {
    case UI_KEY_SQUARE:
        /* R2: Square stops marking while the card is open. A text preview's
         * `[□] EDIT` leaves it for the editor; every other state keeps the
         * extraction key. */
        if (ui_preview_can_edit(state)) {
            char path[PATH_MAX_LEN];
            UiPane edit_pane = preview->pane;
            fmt_copy(path, sizeof(path), preview->path);
            texteditor_begin_open(state, edit_pane, path, 0, out, max, count);
            return 1;
        }
        preview_extract_card(state, out, max, count);
        return 1;
    case UI_KEY_TRIANGLE:
    case UI_KEY_START:
    case UI_KEY_SELECT:
        /* R4: close first, then the workspace's screen key opens its screen. */
        preview_close(state, out, max, count);
        return 0;
    case UI_KEY_L1:
    case UI_KEY_R1: {
        /* U3/R5: the keys name a side here too. A repeat leaves the card
         * bound where it is; a real switch cancels the fetch and re-attaches
         * to the new view's cursor. */
        UiPane target = pane_slot_target(state, event->key);
        if (state->active_pane == target)
            return 1;
        preview_cancel(state, out, max, count);
        state->active_pane = target;
        set_focus(state, UI_FOCUS_LIST);
        if (!preview_bind_cursor(state, state->active_pane, out, max, count))
            preview_clear(state);
        return 1;
    }
    case UI_KEY_LEFT:
    case UI_KEY_RIGHT:
        /* The d-pad has no horizontal meaning in the card; consume it so it
         * cannot reach a pane rule. */
        return 1;
    case UI_KEY_UP:
    case UI_KEY_DOWN:
        /* R6/R21: an archive listing moves its own entry cursor; any other
         * card moves the pane selection and rebinds (R6). */
        if (preview->state == UI_PREVIEW_ARCHIVE_ROOT ||
            preview->state == UI_PREVIEW_ARCHIVE_SUB ||
            preview->state == UI_PREVIEW_PACKAGE) {
            if (preview->entry_count <= 0)
                return 1;
            if (event->key == UI_KEY_UP) {
                if (preview->entry_selected > 0)
                    preview->entry_selected--;
            } else if (preview->entry_selected + 1 < preview->entry_count) {
                preview->entry_selected++;
            }
            return 1;
        }
        if (event->key == UI_KEY_DOWN && pane->row_count == 0) {
            /* A listing that emptied under a card still offers the dock, as
             * the workspace does. */
            if (dock_focusable(state)) {
                preview_close(state, out, max, count);
                set_focus(state, UI_FOCUS_DOCK);
            }
            return 1;
        }
        if (event->key == UI_KEY_DOWN && pane->row_count > 0 &&
            pane->selected >= pane->row_count - 1 && dock_focusable(state)) {
            /* R4: Down on the last row leaves the list for the dock; input
             * cannot stay on the card and on the dock at once. */
            preview_close(state, out, max, count);
            set_focus(state, UI_FOCUS_DOCK);
            return 1;
        }
        {
            int before = pane->selected;
            move_selection(pane, event->key == UI_KEY_UP ? -1 : 1, 1);
            if (pane->selected == before)
                return 1;
            preview_rebind(state, pane_index, out, max, count);
        }
        return 1;
    case UI_KEY_CROSS:
        switch (preview->state) {
        case UI_PREVIEW_FOLDER:
        case UI_PREVIEW_EMPTY_FOLDER:
        case UI_PREVIEW_REFUSED: {
            /* R20: Cross opens a folder peek and closes the card. */
            if (!local_pane && !pane->connected) {
                set_status(state, "NOT CONNECTED");
                return 1;
            }
            if (!local_pane && pane->loading) {
                set_status(state, "READING");
                return 1;
            }
            if (!local_pane && folder_job_busy(state)) {
                set_status(state, "TRANSFER IN PROGRESS");
                return 1;
            }
            char target[PATH_MAX_LEN];
            fmt_copy(target, sizeof(target), preview->path);
            preview_cancel(state, out, max, count);
            preview_clear(state);
            fmt_copy(pane->pending_path, sizeof(pane->pending_path), target);
            pane->loading = 1;
            UiCommand *c = emit(out, max, count, UI_CMD_OPEN_PATH);
            if (c != NULL) {
                c->pane = pane_index;
                fmt_copy(c->path, sizeof(c->path), target);
            }
            return 1;
        }
        case UI_PREVIEW_UP: {
            /* R20: Cross on a ".." peek goes to the parent and closes. */
            preview_cancel(state, out, max, count);
            preview_clear(state);
            UiCommand *c = emit(out, max, count, UI_CMD_GO_PARENT);
            if (c != NULL)
                c->pane = pane_index;
            return 1;
        }
        case UI_PREVIEW_ARCHIVE_ROOT:
        case UI_PREVIEW_ARCHIVE_SUB:
        case UI_PREVIEW_PACKAGE: {
            /* R10: descend into a folder entry or render a file entry; the
             * reader owns which of the two the selected entry needs. */
            if (preview->entry_count <= 0)
                return 1;
            UiCommand *c = emit(out, max, count, UI_CMD_PREVIEW_ENTRY);
            if (c != NULL) {
                c->pane = pane_index;
                c->value = preview->entry_selected;
                fmt_copy(c->path, sizeof(c->path), preview->path);
            }
            return 1;
        }
        case UI_PREVIEW_ARCHIVE_ENTRY:
            return 1;
        case UI_PREVIEW_PACKAGE_UNLISTABLE:
            return 1;
        default:
            /* No Cross in the other legends (R21). */
            return 1;
        }
    case UI_KEY_CIRCLE:
        if (preview->state == UI_PREVIEW_ARCHIVE_SUB) {
            /* R10: ascend one level, never close a live archive. The reader
             * re-lists the parent; the reducer clears the old rows now. */
            UiCommand *back = emit(out, max, count, UI_CMD_PREVIEW_BACK);
            if (back != NULL) {
                back->pane = pane_index;
                back->value = preview->archive_depth;
                fmt_copy(back->path, sizeof(back->path), preview->path);
            }
            if (preview->archive_depth > 0)
                preview->archive_depth--;
            preview->entry_selected = 0;
            preview->entry_count = 0;
            preview->scroll = 0;
            preview->scroll_max = 0;
            preview->state = preview->archive_depth > 0
                                 ? UI_PREVIEW_ARCHIVE_SUB
                                 : UI_PREVIEW_ARCHIVE_ROOT;
            return 1;
        }
        if (preview->state == UI_PREVIEW_ARCHIVE_ENTRY) {
            preview->state = preview->archive_depth > 0
                                 ? UI_PREVIEW_ARCHIVE_SUB
                                 : UI_PREVIEW_ARCHIVE_ROOT;
            return 1;
        }
        /* R4/R16: Circle cancels an in-flight preview and closes. */
        preview_close(state, out, max, count);
        return 1;
    default:
        return 1;
    }
}

/* U3/R6: leaving a folder stores its cursor, and the parent's cursor becomes
 * the folder row the user is leaving. */
static void go_parent(UiState *state, UiPaneState *pane, int local_pane,
                      UiCommand *out, int max, int *count)
{
    if (local_pane && strcmp(pane->path, "*") == 0) {
        set_status(state, "AT ROOT");
        return;
    }
    if (!local_pane && !pane->connected) {
        set_status(state, "NOT CONNECTED");
        return;
    }
    if (!local_pane && pane->loading) {
        set_status(state, "READING");
        return;
    }
    if (!local_pane && strcmp(pane->path, "/") == 0) {
        set_status(state, "AT ROOT");
        return;
    }
    if (local_pane && path_is_volume_root(pane->path)) {
        cursor_mem_store(pane, local_pane, "*", pane->path);
    } else {
        const char *child = path_leaf(pane->path);
        Path parent;
        if (child[0] != '\0' && path_parent(pane->path, &parent) == PATH_OK)
            cursor_mem_store(pane, local_pane, parent.text, child);
    }
    UiCommand *c = emit(out, max, count, UI_CMD_GO_PARENT);
    if (c != NULL)
        c->pane = state->active_pane;
}

/* U3/R5: one folder open for Cross and the d-pad's Right. */
static void open_row_folder(UiState *state, UiPaneState *pane, int local_pane,
                            const UiRow *row, UiCommand *out, int max,
                            int *count)
{
    char full[PATH_MAX_LEN];
    if (row->type == UI_ROW_VOLUME) {
        fmt_copy(full, sizeof(full), row->name);
    } else if (!join_path(state->active_pane, pane, row->name, full,
                          sizeof(full))) {
        set_status(state, "PATH TOO LONG");
        return;
    }
    if (!local_pane && !pane->connected) {
        set_status(state, "NOT CONNECTED");
        return;
    }
    if (!local_pane && pane->loading) {
        set_status(state, "READING");
        return;
    }
    if (!local_pane && folder_job_busy(state)) {
        set_action_error(state, pane, "TRANSFER IN PROGRESS");
        return;
    }
    fmt_copy(pane->pending_path, sizeof(pane->pending_path), full);
    pane->loading = 1;
    UiCommand *c = emit(out, max, count, UI_CMD_OPEN_PATH);
    if (c != NULL) {
        c->pane = state->active_pane;
        fmt_copy(c->path, sizeof(c->path), full);
    }
}

static void handle_workspace_key(UiState *state, const UiStateEvent *event,
                                 UiCommand *out, int max, int *count)
{
    UiPaneState *pane = &state->panes[state->active_pane];
    int local_pane = ui_pane_is_local(state->active_pane);
    UiKey key = event->key;

    /* U6/R4/AE18: while a remote open waits for the network lane, Circle
     * cancels it before any transfer and returns to the origin card. */
    if ((state->texteditor.state == UI_TEXTEDITOR_OPENING ||
         state->texteditor.state == UI_TEXTEDITOR_QUEUED) &&
        key == UI_KEY_CIRCLE) {
        UiCommand *cancel =
            emit(out, max, count, UI_CMD_TEXTEDIT_CANCEL_OPEN);
        (void)cancel;
        texteditor_restore_origin(state);
        texteditor_reset(&state->texteditor);
        set_status(state, "OPEN CANCELLED");
        return;
    }

    /* The card is checked before the slot keys, the session-lost prompt, and
     * the dock, because it owns those keys while it is open (KTD1, R4). */
    if (state->preview.state != UI_PREVIEW_CLOSED) {
        clear_action_error(pane);
        if (handle_preview_key(state, event, out, max, count))
            return;
    }

    if (key == UI_KEY_L1 || key == UI_KEY_R1) {
        /* U3/R5: the keys name a side, never a toggle: L1 is always the left
         * slot and R1 is always the right slot's current view. A repeat is a
         * no-op. */
        UiPane target = pane_slot_target(state, key);
        if (state->active_pane == target)
            return;
        state->active_pane = target;
        set_focus(state, UI_FOCUS_LIST);
        return;
    }

    /* The screen keys stay live on a lost view: ACTIONS (and its switch row)
     * is the way to the local pane, and SERVER and SITES remain reachable
     * (KTD4, R7). Intercepting the lost state first swallowed all three. */
    switch (key) {
    case UI_KEY_TRIANGLE:
        enter_screen(state, UI_SCREEN_ACTIONS);
        ui_actions_prepare(state);
        /* U10/R13: the ledger's write rows need the folder's facts. The
         * probe is lazy: it starts only when the user opens ACTIONS on a
         * remote folder whose permissions are still unknown. */
        if (state->active_pane == ui_pane_remote_view() &&
            state->panes[state->active_pane].connected &&
            !state->panes[state->active_pane].loading &&
            !state->panes[state->active_pane].perm_known) {
            UiCommand *c = emit(out, max, count, UI_CMD_PROBE_WRITE);
            if (c != NULL)
                c->pane = state->active_pane;
        }
        return;
    case UI_KEY_START:
        enter_screen(state, UI_SCREEN_SERVER);
        return;
    case UI_KEY_SELECT:
        enter_screen(state, UI_SCREEN_SITES);
        return;
    default:
        break;
    }

    if (pane->session_lost) {
        if (key == UI_KEY_CROSS) {
            begin_remote_reconnect(state, out, max, count);
        } else if (key == UI_KEY_CIRCLE) {
            pane->session_lost = 0;
            set_status(state, "");
        }
        return;
    }

    if (state->dock.focused) {
        if (key == UI_KEY_UP || key == UI_KEY_CIRCLE) {
            set_focus(state, UI_FOCUS_LIST);
            if (pane->row_count > 0)
                pane->selected = pane->row_count - 1;
            clamp_pane(pane);
        } else if (key == UI_KEY_CROSS) {
            open_dock_cancel(state);
        }
        return;
    }

    clear_action_error(pane);

    if (pane->loading &&
        (key == UI_KEY_CROSS || key == UI_KEY_SQUARE)) {
        if (!local_pane)
            set_status(state, "READING");
        return;
    }

    switch (key) {
    case UI_KEY_UP:
        move_selection(pane, -1, 1);
        return;
    case UI_KEY_DOWN:
        if (pane->row_count == 0) {
            if (dock_focusable(state))
                set_focus(state, UI_FOCUS_DOCK);
            return;
        }
        if (pane->selected >= pane->row_count - 1 && dock_focusable(state)) {
            set_focus(state, UI_FOCUS_DOCK);
            return;
        }
        move_selection(pane, 1, 1);
        return;
    case UI_KEY_CROSS: {
        const UiRow *row = selected_row(state, state->active_pane);
        if (row == NULL)
            return;
        int is_dir = row->type == UI_ROW_DIR || row->type == UI_ROW_VOLUME;

        if (row->type == UI_ROW_UP) {
            UiCommand *c = emit(out, max, count, UI_CMD_GO_PARENT);
            if (c != NULL)
                c->pane = state->active_pane;
            return;
        }

        char full[PATH_MAX_LEN];
        if (row->type == UI_ROW_VOLUME) {
            fmt_copy(full, sizeof(full), row->name);
        } else if (!join_path(state->active_pane, pane, row->name, full,
                              sizeof(full))) {
            set_status(state, "PATH TOO LONG");
            return;
        }

        /* R1: Cross on a local `.vpk` asks the worker for the package
         * snapshot; the card opens when it lands. `.pkg` keeps the narrower
         * refusal and no read starts. */
        if (!local_pane && row->type == UI_ROW_FILE &&
            name_is_vpk(row->name)) {
            /* U8/R10: Cross is the second remote install entry. It downloads
             * to the default local folder, then the worker preflights the
             * completed file and asks for the card. */
            if (install_busy(state)) {
                set_status(state, "INSTALL IN PROGRESS");
                return;
            }
            state->batch_seq++;
            UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
            if (c != NULL) {
                stamp_batch(state, c, 0, 1);
                c->action = UI_ACTION_DOWNLOAD;
                c->install_intent = 1;
                c->pane = state->active_pane;
                c->source_type = UI_ROW_FILE;
                c->total = row->size;
                c->total_known = row->size_known;
                fmt_copy(c->path, sizeof(c->path), full);
                const char *dest = state->panes[UI_PANE_LOCAL].path;
                if (dest[0] != '\0' && strcmp(dest, "*") != 0)
                    fmt_copy(c->path2, sizeof(c->path2), dest);
            }
            return;
        }
        if (local_pane && row->type == UI_ROW_FILE &&
            name_is_vpk(row->name)) {
            if (install_busy(state)) {
                set_status(state, "INSTALL IN PROGRESS");
                return;
            }
            state->batch_seq++;
            UiCommand *c = emit(out, max, count, UI_CMD_INSTALL_PREFLIGHT);
            if (c != NULL) {
                stamp_batch(state, c, 0, 1);
                c->pane = state->active_pane;
                fmt_copy(c->path, sizeof(c->path), full);
            }
            return;
        }
        if (preview_row_is_package(row)) {
            preview_install_refusal(state, full);
            return;
        }

        if (is_dir) {
            /* The unsafe-name rule protects the local path a transfer builds.
             * It must not block navigation: the Vita server's own volume roots
             * are named `UX0:`, `UR0:`, and `UMA0:` (D65). */
            open_row_folder(state, pane, local_pane, row, out, max, count);
            return;
        }

        /*
         * K2/K3: Cross on a file is OPEN. It never sends, and an unsafe remote
         * name still opens because the card reads the name without building a
         * local path (R1). The transfer rows live only in ACTIONS.
         */
        preview_bind(state, state->active_pane, row, full, out, max, count);
        return;
    }
    case UI_KEY_CIRCLE:
        go_parent(state, pane, local_pane, out, max, count);
        return;
    case UI_KEY_LEFT:
        /* U3/R5: Left is the parent, the same trip as Circle on "..". */
        go_parent(state, pane, local_pane, out, max, count);
        return;
    case UI_KEY_RIGHT: {
        /* U3/R5: Right enters the selected folder; a file has no right. */
        const UiRow *row = selected_row(state, state->active_pane);
        if (row == NULL ||
            (row->type != UI_ROW_DIR && row->type != UI_ROW_VOLUME))
            return;
        open_row_folder(state, pane, local_pane, row, out, max, count);
        return;
    }
    case UI_KEY_SQUARE: {
        const UiRow *row = selected_row(state, state->active_pane);
        if (row == NULL || row->type == UI_ROW_UP ||
            row->type == UI_ROW_VOLUME)
            return;
        if (row->unsafe) {
            set_status(state, "UNSAFE NAME");
            return;
        }
        char full[PATH_MAX_LEN];
        if (!join_path(state->active_pane, pane, row->name, full,
                       sizeof(full))) {
            set_status(state, "PATH TOO LONG");
            return;
        }
        if (!toggle_mark(pane, row, full))
            set_status(state, "MARK LIMIT");
        return;
    }
    default:
        return;
    }
}

/* One normal form for an empty clipboard: no mode, no count, and the local
 * origin, so no stale tag can answer a later question (D106, D110). */
static void clip_clear(UiState *state)
{
    state->clip_mode = UI_CLIP_NONE;
    state->clip_origin = UI_CLIP_ORIGIN_LOCAL;
    state->clip_count = 0;
    state->clip_from_marks = 0;
    /* U1/KTD1: a newer clipboard invalidates a running paste's right to clear
     * it at its terminal. */
    state->clip_gen++;
}

/* U1/KTD1: a terminal ends only the operation it belongs to. Marks clear when
 * the terminal's batch is the one that consumed them; the clipboard clears
 * when the paste's generation is still the current one. */
static void clear_at_terminal(UiState *state, const UiStateEvent *event)
{
    unsigned id = event->batch_id;
    if (id == 0)
        return;
    int terminal = 0;
    switch (event->kind) {
    case UI_EVT_BATCH_DONE:
    case UI_EVT_TRANSFER_CANCELLED:
        terminal = 1;
        break;
    case UI_EVT_TRANSFER_DONE:
    case UI_EVT_TRANSFER_FAILED:
        terminal = event->item_total <= 0 ||
                   event->item_index >= event->item_total;
        break;
    default:
        break;
    }
    if (!terminal)
        return;
    if (state->marks_batch == id) {
        for (int i = 0; i < UI_PANE_COUNT; ++i)
            clear_marks(&state->panes[i]);
        state->marks_batch = 0;
    }
    if (state->clip_batch == id) {
        if (state->clip_gen == state->clip_paste_gen)
            clip_clear(state);
        state->clip_batch = 0;
    }
}

static void clear_remote_session(UiState *state)
{
    UiPaneState *remote = &state->panes[ui_pane_remote_view()];

    remote->connected = 0;
    remote->session_lost = 0;
    remote->loading = 0;
    remote->empty = 0;
    remote->rows = NULL;
    remote->row_count = 0;
    remote->selected = 0;
    remote->scroll = 0;
    remote->truncated = 0;
    remote->pending_path[0] = '\0';
    remote->error[0] = '\0';
    remote->site[0] = '\0';
    snprintf(remote->path, sizeof(remote->path), "/");
    clear_marks(remote);

    state->site_name[0] = '\0';
    state->site_host[0] = '\0';
    state->site_port = 21;
    state->site_known = 0;
    state->sites.connecting = 0;
    state->sites.connect_from_sites = 0;
    state->sites.login_failed = 0;
    state->sites.reply[0] = '\0';

    if (state->clip_origin == UI_CLIP_ORIGIN_REMOTE)
        clip_clear(state);
}

static void begin_remote_connect(UiState *state, int from_sites,
                                 const char *start_path)
{
    /* A connect attempt replaces the current session before it dials: the
     * pane drops its rows and identity now, so a failure cannot leave the old
     * session looking live (KTD4, R13). */
    clear_remote_session(state);
    if (start_path != NULL && start_path[0] != '\0')
        fmt_copy(state->panes[ui_pane_remote_view()].path,
                 sizeof(state->panes[ui_pane_remote_view()].path), start_path);
    state->panes[ui_pane_remote_view()].loading = 1;
    state->sites.connecting = 1;
    state->sites.connect_from_sites = from_sites;
}

/* U2/R4: a reconnect keeps the dead session's last path so the worker can
 * return to it; a fresh connect still starts at the root. */
static void begin_remote_reconnect(UiState *state, UiCommand *out, int max,
                                   int *count)
{
    char last[PATH_MAX_LEN];
    UiPane view = ui_pane_remote_view();
    fmt_copy(last, sizeof(last), state->panes[view].path);
    begin_remote_connect(state, 0, last);
    UiCommand *c = emit(out, max, count, UI_CMD_RECONNECT);
    if (c != NULL) {
        c->pane = state->active_pane;
        fmt_copy(c->path, sizeof(c->path), last);
    }
}

/* One connect failure, recorded where the site card reads it. The card keeps
 * the reason whether or not SITES is still in front (R22). */
static void set_site_failure(UiState *state, const char *text)
{
    state->sites.connecting = 0;
    state->sites.connect_from_sites = 0;
    state->sites.login_failed = 1;
    fmt_copy(state->sites.reply, sizeof(state->sites.reply),
             text != NULL && text[0] != '\0' ? text : "NO REPLY");
}

/* The site book is a wrapping list too. A wrap starts a fresh window instead
 * of leaving the old offset behind: down shows the top, up shows the last
 * window (R24, AE11). */
static void move_site_selection(UiState *state, int delta, int wrap)
{
    UiSiteList *sites = &state->sites;
    if (sites->count <= 0)
        return;

    int raw = sites->selected + delta;
    int next;
    int wrapped = 0;
    if (wrap) {
        next = ((raw % sites->count) + sites->count) % sites->count;
        wrapped = raw < 0 || raw >= sites->count;
    } else {
        next = raw < 0 ? 0 : raw >= sites->count ? sites->count - 1 : raw;
    }
    sites->selected = next;

    if (wrapped) {
        sites->first = delta > 0 ? 0 : sites->count - UI_SITES_VISIBLE;
        if (sites->first < 0)
            sites->first = 0;
    }
    if (sites->selected < sites->first)
        sites->first = sites->selected;
    if (sites->selected >= sites->first + UI_SITES_VISIBLE)
        sites->first = sites->selected - UI_SITES_VISIBLE + 1;
}

static void handle_sites_key(UiState *state, const UiStateEvent *event,
                             UiCommand *out, int max, int *count)
{
    switch (event->key) {
    case UI_KEY_UP:
        move_site_selection(state, -1, 1);
        return;
    case UI_KEY_DOWN:
        move_site_selection(state, 1, 1);
        return;
    case UI_KEY_CROSS: {
        if (state->sites.count <= 0) {
            set_status(state, "NO SITES");
            return;
        }
        if (state->dock.active &&
            (state->dock.direction == XFER_DIR_DOWNLOAD ||
             state->dock.direction == XFER_DIR_UPLOAD)) {
            set_status(state, "TRANSFER IN PROGRESS");
            return;
        }
        begin_remote_connect(state, 1, NULL);
        UiCommand *c = emit(out, max, count, UI_CMD_CONNECT_SITE);
        if (c != NULL)
            c->index = state->sites.selected;
        return;
    }
    case UI_KEY_SQUARE: {
        UiCommand *c = emit(out, max, count, UI_CMD_EDIT_SITE);
        if (c != NULL)
            c->index = state->sites.selected;
        state->editor_return = UI_SCREEN_SITES;
        state->editor.dirty = 0;
        state->editor.new_site = 0;
        state->editor.error[0] = '\0';
        enter_screen(state, UI_SCREEN_SITE_EDITOR);
        return;
    }
    case UI_KEY_TRIANGLE: {
        UiCommand *c = emit(out, max, count, UI_CMD_NEW_SITE);
        (void)c;
        state->editor_return = UI_SCREEN_SITES;
        memset(&state->editor, 0, sizeof(state->editor));
        state->editor.port = 21;
        state->editor.anonymous = 1;
        state->editor.field = UI_FIELD_NAME;
        state->editor.dirty = 0;
        state->editor.new_site = 1;
        state->editor.password_set = 0;
        enter_screen(state, UI_SCREEN_SITE_EDITOR);
        return;
    }
    case UI_KEY_SELECT:
        if (!ui_state_writes_allowed(state)) {
            set_status(state, "FONT UNAVAILABLE");
            return;
        }
        open_confirm(state, UI_CONFIRM_DELETE_SITE);
        if (state->sites.selected < state->sites.count)
            fmt_copy(state->confirm.context, sizeof(state->confirm.context),
                     state->sites.rows[state->sites.selected].name);
        return;
    case UI_KEY_CIRCLE:
        leave_screen(state);
        return;
    default:
        return;
    }
}

static UiField next_field(UiField field, int direction, int anonymous)
{
    for (int step = 1; step <= UI_FIELD_COUNT; ++step) {
        int index = ((int)field + direction * step) % UI_FIELD_COUNT;
        if (index < 0)
            index += UI_FIELD_COUNT;
        if (anonymous &&
            (index == UI_FIELD_USERNAME || index == UI_FIELD_PASSWORD))
            continue;
        return (UiField)index;
    }
    return field;
}

static void editor_value(const UiEditor *editor, UiField field, char *out,
                         size_t cap)
{
    out[0] = '\0';
    switch (field) {
    case UI_FIELD_NAME:
        snprintf(out, cap, "%s", editor->name);
        break;
    case UI_FIELD_HOST:
        snprintf(out, cap, "%s", editor->host);
        break;
    case UI_FIELD_PORT:
        snprintf(out, cap, "%d", editor->port);
        break;
    case UI_FIELD_USERNAME:
        snprintf(out, cap, "%s", editor->username);
        break;
    case UI_FIELD_PASSWORD:
        snprintf(out, cap, "%s", editor->password);
        break;
    case UI_FIELD_ANONYMOUS:
    case UI_FIELD_COUNT:
    default:
        break;
    }
}

static const char *field_title(UiField field)
{
    switch (field) {
    case UI_FIELD_NAME:
        return "SITE NAME";
    case UI_FIELD_HOST:
        return "HOST";
    case UI_FIELD_PORT:
        return "PORT";
    case UI_FIELD_USERNAME:
        return "USERNAME";
    case UI_FIELD_PASSWORD:
        return "PASSWORD";
    default:
        return "";
    }
}

static int field_max(UiField field)
{
    switch (field) {
    case UI_FIELD_NAME:
    case UI_FIELD_USERNAME:
        return 64;
    case UI_FIELD_HOST:
        return 255;
    case UI_FIELD_PORT:
        return 5;
    case UI_FIELD_PASSWORD:
        return 128;
    default:
        return 0;
    }
}

static void handle_editor_key(UiState *state, const UiStateEvent *event,
                              UiCommand *out, int max, int *count)
{
    UiEditor *editor = &state->editor;

    switch (event->key) {
    case UI_KEY_UP:
        editor->field = next_field((UiField)editor->field, -1,
                                   editor->anonymous);
        return;
    case UI_KEY_DOWN:
        editor->field = next_field((UiField)editor->field, 1,
                                   editor->anonymous);
        return;
    case UI_KEY_CROSS:
        if (editor->field == UI_FIELD_ANONYMOUS) {
            editor->anonymous = !editor->anonymous;
            editor->dirty = 1;
            return;
        }
        {
            char value[256];
            editor_value(editor, (UiField)editor->field, value, sizeof(value));
            UiCommand *c = emit(out, max, count, UI_CMD_OPEN_IME);
            if (c != NULL) {
                c->field = (UiField)editor->field;
                c->index = editor->field == UI_FIELD_PASSWORD;
                c->value = field_max((UiField)editor->field);
                fmt_copy(c->title, sizeof(c->title), field_title((UiField)editor->field));
                fmt_copy(c->text, sizeof(c->text), value);
            }
            state->text.open = 1;
            state->text.field = (UiField)editor->field;
            state->text.masked = editor->field == UI_FIELD_PASSWORD;
            state->text.max = field_max((UiField)editor->field);
            fmt_copy(state->text.title, sizeof(state->text.title), field_title((UiField)editor->field));
            fmt_copy(state->text.value, sizeof(state->text.value), value);
        }
        return;
    case UI_KEY_SQUARE:
        if (!ui_state_writes_allowed(state)) {
            snprintf(editor->error, sizeof(editor->error), "FONT UNAVAILABLE");
            return;
        }
        if (editor->name[0] == '\0') {
            snprintf(editor->error, sizeof(editor->error), "NAME IS REQUIRED");
            editor->field = UI_FIELD_NAME;
            return;
        }
        if (editor->host[0] == '\0') {
            snprintf(editor->error, sizeof(editor->error), "HOST IS REQUIRED");
            editor->field = UI_FIELD_HOST;
            return;
        }
        if (editor->port < 1 || editor->port > 65535) {
            snprintf(editor->error, sizeof(editor->error),
                     "PORT MUST BE 1-65535");
            editor->field = UI_FIELD_PORT;
            return;
        }
        editor->error[0] = '\0';
        {
            UiCommand *c = emit(out, max, count, UI_CMD_SAVE_SITE);
            if (c != NULL) {
                c->index = editor->new_site ? -1 : state->sites.selected;
                fmt_copy(c->site.name, sizeof(c->site.name), editor->name);
                fmt_copy(c->site.host, sizeof(c->site.host), editor->host);
                c->site.port = (uint16_t)editor->port;
                c->site.anonymous = editor->anonymous;
                fmt_copy(c->site.username, sizeof(c->site.username), editor->username);
                fmt_copy(c->site.password, sizeof(c->site.password), editor->password);
            }
        }
        return;
    case UI_KEY_CIRCLE:
        if (editor->dirty)
            open_confirm(state, UI_CONFIRM_DISCARD);
        else
            leave_editor(state);
        return;
    default:
        return;
    }
}

static void handle_server_key(UiState *state, const UiStateEvent *event,
                              UiCommand *out, int max, int *count)
{
    switch (event->key) {
    case UI_KEY_UP:
    case UI_KEY_DOWN:
        state->server.focus_start = !state->server.focus_start;
        return;
    case UI_KEY_CROSS:
        if (!state->server.focus_start) {
            if (!ui_state_writes_allowed(state)) {
                set_status(state, "FONT UNAVAILABLE");
                return;
            }
            /* The port is text, so Cross opens the IME seeded with the live
             * value and the answer comes back as an edit command. Emitting
             * EDIT_PORT with the current value here made the field a no-op. */
            char value[8];
            snprintf(value, sizeof(value), "%u", (unsigned)state->server.port);
            UiCommand *c = emit(out, max, count, UI_CMD_OPEN_IME);
            if (c != NULL) {
                c->field = UI_FIELD_PORT;
                c->index = 0;
                c->value = 5;
                fmt_copy(c->title, sizeof(c->title), "SERVER PORT");
                fmt_copy(c->text, sizeof(c->text), value);
            }
            state->text.open = 1;
            state->text.field = UI_FIELD_PORT;
            state->text.masked = 0;
            state->text.max = 5;
            fmt_copy(state->text.title, sizeof(state->text.title),
                     "SERVER PORT");
            fmt_copy(state->text.value, sizeof(state->text.value), value);
            return;
        }
        if (state->server.run == UI_SERVER_OFF) {
            if (!ui_state_writes_allowed(state)) {
                set_status(state, "FONT UNAVAILABLE");
                return;
            }
            emit(out, max, count, UI_CMD_START_SERVER);
        } else if (state->dock.active &&
                   (state->dock.direction == XFER_DIR_SERVER_UPLOAD ||
                    state->dock.direction == XFER_DIR_SERVER_DOWNLOAD)) {
            open_confirm(state, UI_CONFIRM_STOP_SERVER);
            fmt_copy(state->confirm.context_label,
                     sizeof(state->confirm.context_label),
                     state->dock.direction == XFER_DIR_SERVER_UPLOAD
                         ? "UPLOAD"
                         : "DOWNLOAD");
            fmt_copy(state->confirm.context,
                     sizeof(state->confirm.context), state->dock.name);
        } else {
            emit(out, max, count, UI_CMD_STOP_SERVER);
        }
        return;
    case UI_KEY_CIRCLE:
        leave_screen(state);
        return;
    default:
        return;
    }
}

static const char *protection_reason(PathResult result, const char *path)
{
    if (result == PATH_PROTECTED)
        return path_is_volume_root(path) ? "VOLUME ROOT" : "PROTECTED PATH";
    if (result == PATH_DENIED)
        return "BOOT CONFIG DENIED";
    if (result == PATH_READ_ONLY)
        return "READ-ONLY MOUNT";
    return "INVALID PATH";
}

static const char *last_segment(const char *path)
{
    return path_leaf(path);
}

/* KTD6: the window follows the selection in whole rows. */
static void actions_reveal(UiActions *actions)
{
    int index = -1;
    for (int i = 0; i < actions->visible_count; ++i) {
        if (actions->visible[i] == actions->selected) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    if (index < actions->first)
        actions->first = index;
    if (index >= actions->first + UI_ACTIONS_VISIBLE)
        actions->first = index - UI_ACTIONS_VISIBLE + 1;
    int max_first = actions->visible_count - UI_ACTIONS_VISIBLE;
    if (max_first < 0)
        max_first = 0;
    if (actions->first < 0)
        actions->first = 0;
    if (actions->first > max_first)
        actions->first = max_first;
}

static void handle_actions_key(UiState *state, const UiStateEvent *event,
                               UiCommand *out, int max, int *count)
{
    switch (event->key) {
    case UI_KEY_UP: {
        for (int i = 0; i < state->actions.visible_count; ++i) {
            if (state->actions.visible[i] == state->actions.selected) {
                if (i > 0)
                    state->actions.selected = state->actions.visible[i - 1];
                actions_reveal(&state->actions);
                return;
            }
        }
        return;
    }
    case UI_KEY_DOWN: {
        for (int i = 0; i < state->actions.visible_count; ++i) {
            if (state->actions.visible[i] == state->actions.selected) {
                if (i + 1 < state->actions.visible_count)
                    state->actions.selected = state->actions.visible[i + 1];
                actions_reveal(&state->actions);
                return;
            }
        }
        return;
    }
    case UI_KEY_CROSS: {
        UiAction action = (UiAction)state->actions.selected;
        if (!state->actions.enabled[action]) {
            set_status(state, "ACTION UNAVAILABLE");
            return;
        }

        const UiPaneState *pane = &state->panes[state->active_pane];
        int local_pane = ui_pane_is_local(state->active_pane);
        /* A remote MOVE is the cross-pane move: its target is the left local
         * view, not a clipboard (R12). */
        const char *destination =
            (action == UI_ACTION_UPLOAD || action == UI_ACTION_DOWNLOAD ||
             action == UI_ACTION_MOVE)
                ? state->actions.other
                : state->actions.dest;

        /* The right-pane switch is reducer-only: no worker command exists for
         * it. Flipping the view preserves the session and both views' state
         * (R8, KTD3). It stays reachable when the remote view is lost or
         * disconnected because nothing here reads the session. */
        if (action == UI_ACTION_RECONNECT) {
            if (state->panes[ui_pane_remote_view()].session_lost) {
                begin_remote_reconnect(state, out, max, count);
                leave_screen(state);
            } else {
                set_status(state, "NOT CONNECTED");
            }
            return;
        }

        if (action == UI_ACTION_SWITCH_LOCAL ||
            action == UI_ACTION_SWITCH_REMOTE) {
            UiPane view = action == UI_ACTION_SWITCH_LOCAL
                              ? UI_PANE_LOCAL_RIGHT
                              : ui_pane_remote_view();
            state->right_view = view;
            state->active_pane = view;
            cursor_mem_clear(&state->panes[view]);
            leave_screen(state);
            set_status(state, action == UI_ACTION_SWITCH_LOCAL
                                  ? "SWITCHED TO LOCAL"
                                  : "SWITCHED TO REMOTE");
            return;
        }

        /* U6/R1-R2: INSTALL preflights the cursor VPK; INSTALL ALL stamps
         * one preflight per marked VPK and never includes the cursor. */
        if (action == UI_ACTION_INSTALL) {
            const UiRow *row = selected_row(state, state->active_pane);
            if (!local_pane) {
                /* U8/R10: the remote row downloads to the active local
                 * destination and only then asks for the install card. */
                if (row == NULL || row->type != UI_ROW_FILE ||
                    !name_is_vpk(row->name)) {
                    set_status(state, "NOT A VPK");
                    return;
                }
                state->batch_seq++;
                UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
                if (c != NULL) {
                    stamp_batch(state, c, 0, 1);
                    c->action = UI_ACTION_DOWNLOAD;
                    c->install_intent = 1;
                    c->pane = state->active_pane;
                    c->source_type = UI_ROW_FILE;
                    c->total = row->size;
                    c->total_known = row->size_known;
                    fmt_copy(c->path, sizeof(c->path), state->actions.path);
                    fmt_copy(c->path2, sizeof(c->path2),
                             state->actions.other);
                }
                leave_screen(state);
                return;
            }
            if (row == NULL || row->type != UI_ROW_FILE ||
                !name_is_vpk(row->name)) {
                set_status(state, "NOT A VPK");
                return;
            }
            char full[PATH_MAX_LEN];
            if (!join_path(state->active_pane, pane, row->name, full,
                           sizeof(full))) {
                set_status(state, "PATH TOO LONG");
                return;
            }
            state->batch_seq++;
            UiCommand *c = emit(out, max, count, UI_CMD_INSTALL_PREFLIGHT);
            if (c != NULL) {
                stamp_batch(state, c, 0, 1);
                c->pane = state->active_pane;
                fmt_copy(c->path, sizeof(c->path), full);
            }
            leave_screen(state);
            return;
        }
        if (action == UI_ACTION_INSTALL_ALL) {
            int total = local_pane ? install_mark_count(pane) : 0;
            if (total < 2) {
                set_status(state, "NO MARKED VPKs");
                return;
            }
            if (total > INSTALL_BATCH_MAX) {
                set_status(state, "MAX 32 PER BATCH");
                return;
            }
            begin_batch(state, 1);
            int index = 0;
            for (int i = 0; i < pane->mark_count && index < total; ++i) {
                const char *name = pane->marks[i].path.text;
                const char *slash = strrchr(name, '/');
                if (!name_is_vpk(slash != NULL ? slash + 1 : name))
                    continue;
                UiCommand *c =
                    emit(out, max, count, UI_CMD_INSTALL_PREFLIGHT);
                if (c == NULL)
                    break;
                stamp_batch(state, c, index, total);
                c->pane = state->active_pane;
                fmt_copy(c->path, sizeof(c->path), name);
                index++;
            }
            leave_screen(state);
            return;
        }

        /* R2: PREVIEW opens the cursor row's card, never a marked set. */
        if (action == UI_ACTION_PREVIEW) {
            leave_screen(state);
            if (!preview_bind_cursor(state, state->active_pane, out, max,
                                     count)) {
                set_status(state, "NO SELECTION");
                return;
            }
            return;
        }

        /* U6/R3: EDIT opens the full-screen editor for the cursor file. The
         * reducer has already dimmed the refused paths; this repeat keeps a
         * stale ledger from starting one. */
        if (action == UI_ACTION_EDIT_TEXT) {
            const UiRow *row = selected_row(state, state->active_pane);
            char full[PATH_MAX_LEN];
            const char *reason = NULL;
            if (row == NULL || row->type != UI_ROW_FILE ||
                !join_path(state->active_pane, pane, row->name, full,
                           sizeof(full))) {
                set_status(state, "NO SELECTION");
                return;
            }
            if (!textedit_path_allowed(state, state->active_pane, full,
                                       &reason)) {
                set_status(state, reason != NULL ? reason : "PROTECTED PATH");
                return;
            }
            leave_screen(state);
            texteditor_begin_open(state, state->active_pane, full, 1, out,
                                  max, count);
            return;
        }

        /* U9/R12: NEW TEXT FILE opens the untitled editor. The reducer has
         * already removed the row where it cannot apply; a stale ledger that
         * still names it must not create anything. */
        if (action == UI_ACTION_NEW_TEXT) {
            if (!ui_state_writes_allowed(state)) {
                set_status(state, "FONT UNAVAILABLE");
                return;
            }
            leave_screen(state);
            texteditor_begin_new(state, state->active_pane, out, max, count);
            return;
        }

        /* R1/R10: EXTRACT is the cursor archive, whole. It never reads the
         * marks; the worker reopens the file and owns the authoritative
         * non-archive and read-only refusals. */
        if (action == UI_ACTION_EXTRACT) {
            if (!ui_state_writes_allowed(state)) {
                set_status(state, "FONT UNAVAILABLE");
                return;
            }
            const UiRow *row = selected_row(state, state->active_pane);
            if (row == NULL || row->type != UI_ROW_FILE) {
                set_status(state, "NO SELECTION");
                return;
            }
            char full[PATH_MAX_LEN];
            if (!join_path(state->active_pane, pane, row->name, full,
                           sizeof(full))) {
                set_status(state, "PATH TOO LONG");
                return;
            }
            state->batch_seq++;
            UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
            if (c != NULL) {
                stamp_batch(state, c, 0, 1);
                c->action = action;
                c->pane = state->active_pane;
                c->source_type = UI_ROW_FILE;
                c->total = row->size;
                c->total_known = row->size_known;
                fmt_copy(c->path, sizeof(c->path), full);
            }
            leave_screen(state);
            return;
        }

        /* R13/R21: COMPRESS carries one command per source in one batch, like
         * a transfer set; the worker gathers the batch into U9's one
         * selection. Marks win, but only the ones in this folder. */
        if (action == UI_ACTION_COMPRESS) {
            if (!ui_state_writes_allowed(state)) {
                set_status(state, "FONT UNAVAILABLE");
                return;
            }
            const char *sources[UI_CLIP_MAX];
            int types[UI_CLIP_MAX];
            uint64_t sizes[UI_CLIP_MAX];
            int known[UI_CLIP_MAX];
            int source_count = 0;
            char cursor_path[PATH_MAX_LEN];

            if (pane->mark_count > 0) {
                if (pane->mark_count > UI_CLIP_MAX) {
                    set_status(state, "TOO MANY ITEMS");
                    return;
                }
                for (int i = 0; i < pane->mark_count; ++i) {
                    if (!mark_in_folder(pane, &pane->marks[i])) {
                        set_status(state, "SAME FOLDER ONLY");
                        return;
                    }
                    sources[source_count] = pane->marks[i].path.text;
                    types[source_count] = pane->marks[i].type;
                    sizes[source_count] = pane->marks[i].size;
                    known[source_count] = pane->marks[i].size_known;
                    source_count++;
                }
            } else {
                const UiRow *row = selected_row(state, state->active_pane);
                if (row == NULL ||
                    (row->type != UI_ROW_FILE && row->type != UI_ROW_DIR)) {
                    set_status(state, "NO SELECTION");
                    return;
                }
                if (!join_path(state->active_pane, pane, row->name,
                               cursor_path, sizeof(cursor_path))) {
                    set_status(state, "PATH TOO LONG");
                    return;
                }
                sources[0] = cursor_path;
                types[0] = row->type;
                sizes[0] = row->size;
                known[0] = row->size_known;
                source_count = 1;
            }

            begin_batch(state, pane->mark_count > 0);
            for (int i = 0; i < source_count; ++i) {
                UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
                if (c == NULL) {
                    set_status(state, "COMMAND LIMIT");
                    break;
                }
                stamp_batch(state, c, i, source_count);
                c->action = action;
                c->pane = state->active_pane;
                c->source_type = types[i];
                c->total = sizes[i];
                c->total_known = known[i];
                fmt_copy(c->path, sizeof(c->path), sources[i]);
                fmt_copy(c->path2, sizeof(c->path2), pane->path);
            }
            leave_screen(state);
            return;
        }

        /* D106/D107: COPY arms from either pane; MOVE arms only from a local
         * pane. Nothing is touched until PASTE, after the user has navigated
         * to the destination folder. The marked set wins; with no marks the
         * row under the cursor is the source. MOVE on the remote pane is not
         * here: it is the cross-pane move, emitted below as a verified
         * download (R12). */
        if (action == UI_ACTION_COPY ||
            (action == UI_ACTION_MOVE && local_pane)) {
            UiClipOrigin origin =
                local_pane ? UI_CLIP_ORIGIN_LOCAL : UI_CLIP_ORIGIN_REMOTE;
            int count = pane->mark_count;
            if (count <= 0) {
                if (!state->actions.has_selection ||
                    state->actions.path[0] == '\0') {
                    set_status(state, "NO SELECTION");
                    return;
                }
                state->clip_mode =
                    action == UI_ACTION_COPY ? UI_CLIP_COPY : UI_CLIP_MOVE;
                state->clip_origin = origin;
                state->clip_count = 1;
                fmt_copy(state->clip_paths[0].text,
                         sizeof(state->clip_paths[0].text),
                         state->actions.path);
                state->clip_types[0] =
                    (uint8_t)state->actions.source_type;
                state->clip_sizes[0] = state->actions.source_size;
                state->clip_size_known[0] =
                    (uint8_t)state->actions.source_size_known;
                state->clip_from_marks = 0;
                state->clip_gen++;
                leave_screen(state);
                return;
            }
            if (count > UI_CLIP_MAX) {
                set_status(state, "TOO MANY ITEMS");
                return;
            }
            state->clip_mode =
                action == UI_ACTION_COPY ? UI_CLIP_COPY : UI_CLIP_MOVE;
            state->clip_origin = origin;
            state->clip_count = count;
            for (int i = 0; i < state->clip_count; ++i) {
                state->clip_paths[i] = pane->marks[i].path;
                state->clip_types[i] = pane->marks[i].type;
                state->clip_sizes[i] = pane->marks[i].size;
                state->clip_size_known[i] = (uint8_t)pane->marks[i].size_known;
            }
            state->clip_from_marks = 1;
            state->clip_gen++;
            leave_screen(state);
            return;
        }

        if (action == UI_ACTION_CLEAR_CLIPBOARD) {
            clip_clear(state);
            leave_screen(state);
            return;
        }

        if (action == UI_ACTION_PASTE) {
            if (state->clip_mode == UI_CLIP_NONE || state->clip_count <= 0) {
                set_status(state, "EMPTY CLIPBOARD");
                return;
            }
            int remote_origin = ui_state_clip_is_remote(state);

            /* Two sources with one basename resolve to one destination: refuse
             * before any command. A move source inside another is already
             * carried by the outer one, so it is skipped (D73). */
            int keep[UI_CLIP_MAX];
            int kept = 0;
            /* The last segment of each frozen path, resolved once: the pair
             * check below would otherwise walk both paths per comparison. */
            const char *base[UI_CLIP_MAX];
            for (int i = 0; i < state->clip_count; ++i) {
                keep[i] = 1;
                base[i] = last_segment(state->clip_paths[i].text);
            }
            for (int i = 0; i < state->clip_count; ++i) {
                for (int j = i + 1; j < state->clip_count; ++j) {
                    if (ci_equal(base[i], base[j])) {
                        set_status(state, "SAME DESTINATION");
                        return;
                    }
                }
            }
            if (state->clip_mode == UI_CLIP_MOVE) {
                for (int i = 0; i < state->clip_count; ++i) {
                    for (int j = 0; j < state->clip_count; ++j) {
                        if (i != j &&
                            path_within(state->clip_paths[j].text,
                                        state->clip_paths[i].text)) {
                            keep[i] = 0;
                            break;
                        }
                    }
                }
            }
            for (int i = 0; i < state->clip_count; ++i)
                kept += keep[i];
            if (kept == 0) {
                set_status(state, "NOTHING TO PASTE");
                return;
            }

            int first = -1;
            for (int i = 0; i < state->clip_count; ++i) {
                if (!keep[i])
                    continue;
                if (first < 0)
                    first = i;
                /* A local destination is checked against the protection
                 * table before anything is emitted. A remote destination is
                 * not a Vita path: the worker normalizes it, and R19 already
                 * dimmed PASTE when the folder is read-only. */
                if (local_pane) {
                    Path target;
                    if (path_join(destination,
                                  last_segment(state->clip_paths[i].text),
                                  &target) != PATH_OK) {
                        set_status(state, "PATH TOO LONG");
                        return;
                    }
                    PathResult result = path_check_write(target.text, 0, NULL);
                    if (result != PATH_OK) {
                        set_status(state,
                                   protection_reason(result, target.text));
                        return;
                    }
                }
            }

            state->pending_action = action;
            state->pending_action_valid = 0;
            state->pending_pane = state->active_pane;
            fmt_copy(state->pending_path.text, sizeof(state->pending_path.text),
                     state->clip_paths[first].text);
            fmt_copy(state->pending_dest.text, sizeof(state->pending_dest.text),
                     destination);
            state->confirm_from_worker = 0;

            /* U1/KTD1/AE1: a paste of a marked set consumes those marks too;
             * the terminal clears them with the clipboard. */
            state->clip_batch = begin_batch(state, state->clip_from_marks);
            state->clip_paste_gen = state->clip_gen;
            int index = 0;
            for (int i = 0; i < state->clip_count; ++i) {
                if (!keep[i])
                    continue;
                UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
                if (c == NULL) {
                    set_status(state, "COMMAND LIMIT");
                    break;
                }
                stamp_batch(state, c, index, kept);
                index++;
                c->action = remote_origin
                                ? UI_ACTION_DOWNLOAD
                                : (state->clip_mode == UI_CLIP_MOVE
                                       ? UI_ACTION_MOVE
                                       : UI_ACTION_COPY);
                c->pane = state->active_pane;
                c->source_type = state->clip_types[i];
                /* KTD5: a remote entry's size is frozen with it, so the
                 * download preflight and the progress total have a number
                 * even though no local stat can re-read it. */
                if (remote_origin) {
                    c->total = state->clip_sizes[i];
                    c->total_known = state->clip_size_known[i];
                }
                fmt_copy(c->path, sizeof(c->path),
                         state->clip_paths[i].text);
                fmt_copy(c->path2, sizeof(c->path2), destination);
            }
            leave_screen(state);
            return;
        }

        if (action == UI_ACTION_DISCONNECT) {
            int had_remote_clip = ui_state_clip_is_remote(state);
            clear_remote_session(state);
            UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
            if (c != NULL) {
                c->action = action;
                c->pane = ui_pane_remote_view();
            }
            leave_screen(state);
            set_status(state, had_remote_clip
                                  ? "DISCONNECTED - CLIPBOARD CLEARED"
                                  : "DISCONNECTED");
            return;
        }

        if (action == UI_ACTION_REFRESH) {
            UiCommand *c = emit(out, max, count, UI_CMD_REFRESH);
            if (c != NULL)
                c->pane = ui_pane_remote_view();
            leave_screen(state);
            return;
        }

        if (action_is_write(action) && !ui_state_writes_allowed(state)) {
            set_status(state, "FONT UNAVAILABLE");
            return;
        }

        if (!state->actions.has_selection && action != UI_ACTION_NEW_FOLDER &&
            action != UI_ACTION_NEW_TEXT) {
            set_status(state, "NO SELECTION");
            return;
        }

        const char *sources[UI_CONFIRM_MAX];
        int source_types[UI_CONFIRM_MAX];
        uint64_t source_sizes[UI_CONFIRM_MAX];
        int source_known[UI_CONFIRM_MAX];
        int source_count = 0;
        int remote_move = action == UI_ACTION_MOVE && !local_pane;
        int use_marks = pane->mark_count > 0 &&
                        (action == UI_ACTION_DELETE ||
                         action == UI_ACTION_DOWNLOAD ||
                         action == UI_ACTION_UPLOAD || remote_move);
        if (use_marks) {
            for (int i = 0; i < pane->mark_count && i < UI_CONFIRM_MAX; ++i) {
                sources[source_count] = pane->marks[i].path.text;
                source_types[source_count] = pane->marks[i].type;
                source_sizes[source_count] = pane->marks[i].size;
                source_known[source_count] = pane->marks[i].size_known;
                source_count++;
            }
        } else {
            sources[0] = state->actions.path;
            source_types[0] = state->actions.source_type;
            source_sizes[0] = state->actions.source_size;
            source_known[0] = state->actions.source_size_known;
            source_count = 1;
        }

        int source_type = source_types[0];

        /* A remote path is not a Vita path: the local protection table would
         * reject every remote delete as INVALID PATH. Remote deletes are
         * confirmed here and executed by the FTP client. */
        if (action == UI_ACTION_DELETE &&
            ui_pane_is_local(state->active_pane)) {
            for (int i = 0; i < source_count; ++i) {
                PathResult result = path_check_delete(sources[i], 0, NULL);
                if (result != PATH_OK) {
                    set_status(state, protection_reason(result, sources[i]));
                    return;
                }
            }
        } else if ((action == UI_ACTION_DOWNLOAD || remote_move) &&
                   destination[0] != '\0' && strcmp(destination, "*") != 0) {
            for (int i = 0; i < source_count; ++i) {
                Path target;
                if (path_join(destination, last_segment(sources[i]),
                              &target) != PATH_OK) {
                    set_status(state, "PATH TOO LONG");
                    return;
                }
                PathResult result = path_check_write(target.text, 0, NULL);
                if (result != PATH_OK) {
                    set_status(state, protection_reason(result, target.text));
                    return;
                }
            }
        }

        state->pending_action = action;
        state->pending_action_valid = 0;
        state->pending_pane = state->active_pane;
        state->pending_source_type = source_type;
        fmt_copy(state->pending_path.text, sizeof(state->pending_path.text),
                 sources[0]);
        fmt_copy(state->pending_dest.text, sizeof(state->pending_dest.text),
                 destination);
        state->confirm_from_worker = 0;

        if (action == UI_ACTION_NEW_FOLDER || action == UI_ACTION_RENAME) {
            state->pending_action_valid = 1;
            state->text.open = 1;
            UiCommand *c = emit(out, max, count, UI_CMD_OPEN_IME);
            if (c != NULL) {
                c->field = UI_FIELD_NAME;
                c->value = 255;
                c->index = 0;
                fmt_copy(c->title, sizeof(c->title),
                         action == UI_ACTION_RENAME ? "RENAME"
                                                    : "NEW FOLDER NAME");
                if (action == UI_ACTION_RENAME)
                    fmt_copy(c->text, sizeof(c->text),
                             last_segment(state->actions.path));
            }
            return;
        }

        if (action == UI_ACTION_DELETE) {
            open_confirm(state, UI_CONFIRM_DELETE);
            state->confirm_return = UI_SCREEN_WORKSPACE;
            UiConfirm *confirm = &state->confirm;
            confirm->items = confirm->local_items;
            confirm->item_count = source_count;
            snprintf(confirm->title, sizeof(confirm->title), "DELETE %d ITEM%s",
                     source_count, source_count == 1 ? "" : "S");
            fmt_copy(confirm->context, sizeof(confirm->context), destination);
            for (int i = 0; i < source_count; ++i) {
                /* Destructive confirmations name the full path. A mark can
                 * outlive a folder change, so a bare name is ambiguous. */
                fmt_copy(confirm->local_paths[i],
                         sizeof(confirm->local_paths[i]), sources[i]);
                confirm->local_items[i].name = confirm->local_paths[i];
                confirm->local_items[i].size = 0;
                confirm->local_items[i].size_known = 0;
                if (pane->mark_count > 0 && i < pane->mark_count) {
                    confirm->local_items[i].size = pane->marks[i].size;
                    confirm->local_items[i].size_known =
                        pane->marks[i].size_known;
                } else {
                    const UiRow *row = selected_row(state,
                                                    state->active_pane);
                    if (row != NULL) {
                        confirm->local_items[i].size = row->size;
                        confirm->local_items[i].size_known = row->size_known;
                    }
                }
            }
            return;
        }

        if (action == UI_ACTION_UPLOAD || action == UI_ACTION_DOWNLOAD ||
            remote_move) {
            begin_batch(state, use_marks);
            for (int i = 0; i < source_count; ++i) {
                UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
                if (c == NULL) {
                    set_status(state, "COMMAND LIMIT");
                    break;
                }
                stamp_batch(state, c, i, source_count);
                /* A remote MOVE is a DOWNLOAD with the verified-delete flag:
                 * one worker path, two ledger rows (R12). */
                c->action = remote_move ? UI_ACTION_DOWNLOAD : action;
                c->move = remote_move;
                c->pane = state->active_pane;
                c->source_type = source_types[i];
                c->total = source_sizes[i];
                c->total_known = source_known[i];
                fmt_copy(c->path, sizeof(c->path), sources[i]);
                fmt_copy(c->path2, sizeof(c->path2), destination);
            }
            leave_screen(state);
            return;
        }

        state->batch_seq++;
        UiCommand *c = emit(out, max, count, UI_CMD_RUN_ACTION);
        if (c != NULL) {
            stamp_batch(state, c, 0, 1);
            c->action = action;
            c->pane = state->active_pane;
            c->source_type = source_type;
            c->total = source_sizes[0];
            c->total_known = source_known[0];
            fmt_copy(c->path, sizeof(c->path), sources[0]);
            fmt_copy(c->path2, sizeof(c->path2), destination);
        }
        return;
    }
    case UI_KEY_CIRCLE:
        leave_screen(state);
        return;
    default:
        return;
    }
}

/* The Cross and Circle answers share one resolver. It returns 0 when the
 * answer only closes the dialog (the two-lane KEEP). */
static int resolve_confirm_answer(UiState *state, const UiConfirm *c,
                                  UiChoice choice, UiCommandType *type)
{
    *type = UI_CMD_CONFIRM;
    if (c->kind == UI_CONFIRM_CANCEL_XFER && choice == UI_CHOICE_CANCEL) {
        *type = UI_CMD_CANCEL_TRANSFER;
    } else if (c->kind == UI_CONFIRM_CANCEL_LANES) {
        if (choice == UI_CHOICE_KEEP)
            return 0;
        *type = choice == UI_CHOICE_CANCEL_NETWORK ? UI_CMD_CANCEL_NETWORK
                                                   : UI_CMD_CANCEL_LOCAL;
    }
    if (c->kind == UI_CONFIRM_PATH_BUSY && choice == UI_CHOICE_WAIT) {
        if (c->pane == (int)ui_pane_remote_view()) {
            state->dock.waiting = 1;
            state->dock_primary = UI_DOCK_LANE_NETWORK;
        } else {
            state->local_shown = 1;
            state->local_dock.waiting = 1;
            if (!state->dock.active)
                state->dock_primary = UI_DOCK_LANE_LOCAL;
        }
    }
    return 1;
}

static void handle_confirm_key(UiState *state, const UiStateEvent *event,
                               UiCommand *out, int max, int *count)
{
    UiConfirm *c = &state->confirm;

    /* U6/KTD9: the find and replace stages own their own field, slab, and
     * d-pad keys; they never fall through to the choice shell's rule. */
    if (c->kind == UI_CONFIRM_TEXTEDIT_FIND ||
        c->kind == UI_CONFIRM_TEXTEDIT_REPLACE) {
        handle_texteditor_card_key(state, event, out, max, count);
        return;
    }

    switch (event->key) {
    case UI_KEY_UP:
        if (c->item_scroll > 0)
            c->item_scroll--;
        return;
    case UI_KEY_DOWN: {
        int max_scroll = c->item_count - UI_CONFIRM_VIEW;
        if (max_scroll < 0)
            max_scroll = 0;
        if (c->item_scroll < max_scroll)
            c->item_scroll++;
        return;
    }
    case UI_KEY_LEFT:
        if (c->choice_focus > 0)
            c->choice_focus--;
        return;
    case UI_KEY_RIGHT:
        if (c->choice_focus + 1 < c->choice_count)
            c->choice_focus++;
        return;
    case UI_KEY_CROSS: {
        UiChoice choice = c->choices[c->choice_focus];
        int from_worker = state->confirm_from_worker;
        /* U6/R10: the editor's own cards answer directly, before the generic
         * worker-confirm path can turn them into UI_CMD_CONFIRM. */
        if (texteditor_confirm_kind(c->kind)) {
            texteditor_confirm_choice(state, c->kind, choice, out, max,
                                      count);
            return;
        }
        /* U6/R6: the install card is UI-local for CANCEL and emits one
         * install command per package for the committing answer. A refused
         * preflight has only CLOSE. */
        if (c->kind == UI_CONFIRM_INSTALL_REFUSAL) {
            close_confirm(state, 0);
            return;
        }
        if (c->kind == UI_CONFIRM_INSTALL) {
            if (choice == UI_CHOICE_CANCEL)
                (void)emit(out, max, count, UI_CMD_INSTALL_CANCEL);
            if (choice != UI_CHOICE_CANCEL && state->install.valid &&
                state->install.count > 0) {
                state->batch_seq++;
                for (int i = 0; i < state->install.count; ++i) {
                    UiCommand *run = emit(out, max, count, UI_CMD_INSTALL);
                    if (run == NULL)
                        break;
                    stamp_batch(state, run, i, state->install.count);
                    run->pane = UI_PANE_LOCAL;
                    fmt_copy(run->path, sizeof(run->path),
                             state->install.items[i].source);
                }
            }
            close_confirm(state, 0);
            return;
        }
        if (c->kind == UI_CONFIRM_PREVIEW_SIZE) {
            if (state->preview.state != UI_PREVIEW_CLOSED) {
                if (choice == UI_CHOICE_PREVIEW) {
                    uint64_t size = state->preview.size;
                    int known = state->preview.size_known;
                    if (c->items != NULL && c->item_count > 0 &&
                        c->items[0].size_known) {
                        size = c->items[0].size;
                        known = 1;
                    }
                    UiCommand *fetch =
                        emit(out, max, count, UI_CMD_PREVIEW_FETCH);
                    if (fetch != NULL) {
                        fetch->pane = state->preview.pane;
                        fetch->total = size;
                        fetch->total_known = known;
                        fmt_copy(fetch->path, sizeof(fetch->path),
                                 state->preview.path);
                    }
                } else {
                    preview_cancel(state, out, max, count);
                }
            }
            close_confirm(state, 0);
            return;
        }
        if (!from_worker && c->kind == UI_CONFIRM_DELETE) {
            int approved = choice == UI_CHOICE_DELETE;
            int approved_value = 0;
            if (approved) {
                UiPaneState *pending =
                    &state->panes[state->pending_pane];
                if ((state->pending_action == UI_ACTION_DELETE ||
                     state->pending_action == UI_ACTION_COPY ||
                     state->pending_action == UI_ACTION_MOVE ||
                     state->pending_action == UI_ACTION_UPLOAD ||
                     state->pending_action == UI_ACTION_DOWNLOAD) &&
                    pending->mark_count > 0) {
                    begin_batch(state, 1);
                    for (int i = 0; i < pending->mark_count; ++i) {
                        UiCommand *run = emit(out, max, count,
                                              UI_CMD_RUN_ACTION);
                        if (run == NULL)
                            break;
                        stamp_batch(state, run, i, pending->mark_count);
                        run->action = state->pending_action;
                        run->pane = state->pending_pane;
                        run->source_type = pending->marks[i].type;
                        run->value = approved_value;
                        fmt_copy(run->path, sizeof(run->path), pending->marks[i].path.text);
                        fmt_copy(run->path2, sizeof(run->path2), state->pending_dest.text);
                    }
                } else {
                    state->batch_seq++;
                    UiCommand *run = emit(out, max, count,
                                          UI_CMD_RUN_ACTION);
                    if (run != NULL) {
                        stamp_batch(state, run, 0, 1);
                        run->action = state->pending_action;
                        run->pane = state->pending_pane;
                        run->source_type = state->pending_source_type;
                        run->value = approved_value;
                        fmt_copy(run->path, sizeof(run->path), state->pending_path.text);
                        fmt_copy(run->path2, sizeof(run->path2), state->pending_dest.text);
                    }
                }
            }
            close_confirm(state, 0);
            return;
        }
        if (c->kind == UI_CONFIRM_DELETE_SITE &&
            choice == UI_CHOICE_DELETE && !ui_state_writes_allowed(state)) {
            set_status(state, "FONT UNAVAILABLE");
            close_confirm(state, 0);
            return;
        }
        UiCommandType type;
        if (!resolve_confirm_answer(state, c, choice, &type)) {
            close_confirm(state, 0);
            return;
        }
        UiCommand *command = emit(out, max, count, type);
        if (command != NULL && type == UI_CMD_CONFIRM) {
            command->confirm = c->kind;
            command->choice = choice;
            command->prompt_id = c->prompt_id;
            command->index = state->sites.selected;
        }
        if (c->kind == UI_CONFIRM_DISCARD) {
            if (choice == UI_CHOICE_DISCARD)
                close_confirm(state, 0);
            else
                close_confirm(state, 1);
            return;
        }
        close_confirm(state, 0);
        return;
    }
    case UI_KEY_CIRCLE: {
        if (texteditor_confirm_kind(c->kind)) {
            texteditor_confirm_choice(state, c->kind,
                                      texteditor_card_cancel(c->kind), out,
                                      max, count);
            return;
        }
        if (c->kind == UI_CONFIRM_INSTALL) {
            (void)emit(out, max, count, UI_CMD_INSTALL_CANCEL);
            close_confirm(state, 0);
            return;
        }
        if (c->kind == UI_CONFIRM_INSTALL_REFUSAL) {
            close_confirm(state, 0);
            return;
        }
        if (c->kind == UI_CONFIRM_PREVIEW_SIZE) {
            if (state->preview.state != UI_PREVIEW_CLOSED)
                preview_cancel(state, out, max, count);
            close_confirm(state, 0);
            return;
        }
        if (c->kind == UI_CONFIRM_DELETE && !state->confirm_from_worker) {
            close_confirm(state, 0);
            return;
        }
        UiChoice choice = UI_CHOICE_CANCEL;
        if (c->kind == UI_CONFIRM_DISCARD ||
            c->kind == UI_CONFIRM_CANCEL_XFER ||
            c->kind == UI_CONFIRM_CANCEL_LANES ||
            c->kind == UI_CONFIRM_STOP_SERVER)
            choice = UI_CHOICE_KEEP;
        UiCommandType type;
        if (!resolve_confirm_answer(state, c, choice, &type)) {
            close_confirm(state, 0);
            return;
        }
        UiCommand *command = emit(out, max, count, type);
        if (command != NULL && type == UI_CMD_CONFIRM) {
            command->confirm = c->kind;
            command->choice = choice;
            command->prompt_id = c->prompt_id;
            command->index = state->sites.selected;
        }
        if (c->kind == UI_CONFIRM_DISCARD)
            close_confirm(state, 1);
        else
            close_confirm(state, 0);
        return;
    }
    default:
        return;
    }
}

static void handle_password_key(UiState *state, const UiStateEvent *event,
                                UiCommand *out, int max, int *count)
{
    UiPassword *password = &state->password;

    switch (event->key) {
    case UI_KEY_CROSS: {
        /* One field: Cross is the only way into the value and there is no
         * second field for the d-pad to reach. */
        if (password->ime_open)
            return;
        if (state->text.unavailable) {
            state->text.unavailable = 0;
            password_footer(state);
        }
        UiCommand *c = emit(out, max, count, UI_CMD_OPEN_IME);
        if (c != NULL) {
            c->field = UI_FIELD_ARCHIVE_PASSWORD;
            c->index = 1; /* masked */
            c->value = UI_PASSWORD_MAX;
            fmt_copy(c->title, sizeof(c->title), "ARCHIVE PASSWORD");
            fmt_copy(c->text, sizeof(c->text), password->value);
        }
        state->text.open = 1;
        state->text.field = UI_FIELD_ARCHIVE_PASSWORD;
        state->text.masked = 1;
        state->text.max = UI_PASSWORD_MAX;
        fmt_copy(state->text.title, sizeof(state->text.title),
                 "ARCHIVE PASSWORD");
        fmt_copy(state->text.value, sizeof(state->text.value),
                 password->value);
        password->ime_open = 1;
        return;
    }
    case UI_KEY_CIRCLE: {
        /* R25: Circle cancels the read. The worker ends the paused job with
         * no wrapper; the footer and the dock keep the required word. */
        UiCommand *c = emit(out, max, count, UI_CMD_PASSWORD_CANCEL);
        if (c != NULL) {
            c->prompt_id = password->token;
            c->value = (int)password->origin;
            c->pane = password->pane;
            fmt_copy(c->path, sizeof(c->path), password->path);
        }
        ui_state_password_close(state);
        set_status(state, "PASSWORD REQUIRED");
        return;
    }
    default:
        /* No d-pad, no Square, no Start: nothing else starts a read. */
        return;
    }
}

static void handle_key(UiState *state, const UiStateEvent *event,
                       UiCommand *out, int max, int *count)
{
    if (state->text.unavailable && event->key == UI_KEY_CIRCLE) {
        if (state->screen != UI_SCREEN_PASSWORD) {
            state->text.unavailable = 0;
            return;
        }
        /* The password card's own Circle remains the cancel: clear the
         * notice here and let the screen handler emit the command. */
        state->text.unavailable = 0;
        password_footer(state);
    }
    switch (state->screen) {
    case UI_SCREEN_WORKSPACE:
        handle_workspace_key(state, event, out, max, count);
        return;
    case UI_SCREEN_SITES:
        handle_sites_key(state, event, out, max, count);
        return;
    case UI_SCREEN_SITE_EDITOR:
        handle_editor_key(state, event, out, max, count);
        return;
    case UI_SCREEN_SERVER:
        handle_server_key(state, event, out, max, count);
        return;
    case UI_SCREEN_ACTIONS:
        handle_actions_key(state, event, out, max, count);
        return;
    case UI_SCREEN_CONFIRM:
        handle_confirm_key(state, event, out, max, count);
        return;
    case UI_SCREEN_PASSWORD:
        handle_password_key(state, event, out, max, count);
        return;
    case UI_SCREEN_TEXT_EDITOR:
        handle_texteditor_key(state, event, out, max, count);
        return;
    default:
        return;
    }
}

void ui_state_init(UiState *state, UiMark *marks[UI_PANE_COUNT],
                   const int caps[UI_PANE_COUNT])
{
    if (state == NULL)
        return;
    memset(state, 0, sizeof(*state));

    state->screen = UI_SCREEN_WORKSPACE;
    state->return_screen = UI_SCREEN_WORKSPACE;
    state->confirm_return = UI_SCREEN_WORKSPACE;
    state->editor_return = UI_SCREEN_WORKSPACE;
    state->active_pane = UI_PANE_LOCAL;
    state->right_view = ui_pane_remote_view();
    state->focus = UI_FOCUS_LIST;

    for (int pane = 0; pane < UI_PANE_COUNT; ++pane) {
        UiPaneState *view = &state->panes[pane];
        if (ui_pane_is_local((UiPane)pane)) {
            /* Both local views open at the virtual ALL DRIVES root. */
            snprintf(view->path, sizeof(view->path), "*");
            view->connected = 1;
        } else {
            snprintf(view->path, sizeof(view->path), "/");
            view->connected = 0;
        }
        view->marks = marks != NULL ? marks[pane] : NULL;
        view->mark_cap = caps != NULL ? caps[pane] : 0;
    }

    state->dock.state = UI_DOCK_IDLE;
    state->sites.count = 0;
    state->sites.selected = 0;
    state->editor.port = 21;
    state->editor.anonymous = 1;
    state->editor.field = UI_FIELD_NAME;
    state->server.run = UI_SERVER_OFF;
    state->server.port = 1337;
    state->server.focus_start = 1;
    state->server.address[0] = '\0';
    state->site_port = 21;
    state->font_ready = 1;
    state->actions.selected = 0;
    state->actions.visible_count = 0;
    clip_clear(state);
    for (int i = 0; i < UI_ACTION_COUNT; ++i)
        state->actions.enabled[i] = 1;
}

int ui_state_writes_allowed(const UiState *state)
{
    return state != NULL && state->font_ready != 0;
}

/* A mark in the folder being listed must match a row, or a deleted file would
 * stay marked and reappear in the next DELETE confirmation. Marks outside the
 * listed folder are the navigation clear's job (R15); this pass leaves them
 * untouched. */
static void prune_marks(UiPaneState *pane, int remote)
{
    int keep = 0;
    for (int i = 0; i < pane->mark_count; ++i) {
        UiMark *mark = &pane->marks[i];
        Path local_parent;
        char remote_parent[PATH_MAX_LEN];
        int in_folder;
        if (remote) {
            in_folder =
                remote_parent_path(mark->path.text, remote_parent,
                                   sizeof(remote_parent)) &&
                strcmp(remote_parent, pane->path) == 0;
        } else {
            in_folder = path_parent(mark->path.text, &local_parent) == PATH_OK &&
                        ci_equal(local_parent.text, pane->path);
        }
        int found = 1;
        if (in_folder) {
            const char *name = last_segment(mark->path.text);
            found = 0;
            for (int r = 0; r < pane->row_count; ++r) {
                if (pane->rows[r].type == UI_ROW_UP)
                    continue;
                int same = remote ? strcmp(pane->rows[r].name, name) == 0
                                  : ci_equal(pane->rows[r].name, name);
                if (same) {
                    found = 1;
                    break;
                }
            }
        }
        if (found) {
            if (keep != i)
                pane->marks[keep] = *mark;
            keep++;
        }
    }
    pane->mark_count = keep;
    recompute_marks(pane);
}

/*
 * R13: the local root listing is the one place the UI sees the live mount set.
 * Capture it when that listing lands so the SERVER idle panel can omit an
 * absent mount. A folder listing never qualifies: the root is the only local
 * view whose rows are all volume rows.
 */
static void capture_mounts(UiState *state, UiPane pane, const UiRow *rows,
                           int count, int truncated)
{
    if (!ui_pane_is_local(pane) || count <= 0 || rows == NULL || truncated)
        return;
    if (strcmp(state->panes[pane].path, "*") != 0)
        return;

    uint32_t mounts = 0;
    for (int i = 0; i < count; ++i) {
        Volume volume;
        if (rows[i].type != UI_ROW_VOLUME)
            return;
        if (path_volume(rows[i].name, &volume))
            mounts |= 1u << (unsigned)volume;
    }
    state->mounts = mounts;
    state->mounts_known = 1;
}

void ui_state_set_rows(UiState *state, UiPane pane, const UiRow *rows,
                       int count, int truncated)
{
    if (state == NULL || pane >= UI_PANE_COUNT)
        return;
    capture_mounts(state, pane, rows, count, truncated);
    UiPaneState *p = &state->panes[pane];
    int restored = -1;
    int local = ui_pane_is_local(pane);
    const char *remembered = cursor_mem_get(p, local, p->path);
    if (remembered != NULL) {
        /* U3/R6: put the cursor back on the row this folder remembered; a
         * name that is gone keeps the old index and lets clamp_pane settle
         * it. The entry stays, so a later visit restores it again. */
        for (int r = 0; r < count; ++r) {
            int same = local ? ci_equal(rows[r].name, remembered)
                             : strcmp(rows[r].name, remembered) == 0;
            if (same) {
                restored = r;
                break;
            }
        }
        if (restored >= 0)
            p->selected = restored;
    }
    p->rows = rows;
    p->row_count = count;
    p->truncated = truncated;
    p->loading = 0;
    p->empty = count == 0;
    prune_marks(p, !ui_pane_is_local(pane));
    clamp_pane(p);
    if (restored >= 0) {
        /* Keep the restored row visible without moving it further. */
        if (p->selected < p->scroll)
            p->scroll = p->selected;
        else if (p->selected >= p->scroll + UI_ROWS_VISIBLE)
            p->scroll = p->selected - UI_ROWS_VISIBLE + 1;
        clamp_pane(p);
    }
}

void ui_state_set_preview_payload(UiState *state,
                                  const UiPreviewPayload *payload)
{
    if (state == NULL)
        return;
    if (payload == NULL) {
        memset(&state->preview.payload, 0, sizeof(state->preview.payload));
        return;
    }
    state->preview.payload = *payload;
}

/*
 * U6/KTD1: adopt the worker's bounded window. The first OPEN, SAVING, or
 * SESSION_LOST record moves the screen from the origin to the editor; CLOSED
 * returns it. The reducer's cursor, pan, and rail facts survive a re-adopted
 * record, so a key is never overwritten by a frame's stale copy.
 */
void ui_state_set_texteditor_view(UiState *state, const UiTextEditorView *view)
{
    UiTextEditor *editor;

    if (state == NULL)
        return;
    editor = &state->texteditor;
    if (view == NULL) {
        memset(&editor->view, 0, sizeof(editor->view));
        editor->view_valid = 0;
        return;
    }

    int newer = !editor->view_valid ||
                view->generation != editor->view.generation;
    int entering = state->screen != UI_SCREEN_TEXT_EDITOR &&
                   state->screen != UI_SCREEN_CONFIRM;

    editor->view = *view;
    editor->view_valid = 1;
    editor->dirty = view->dirty;
    editor->overlong = view->overlong;
    editor->queued_save = view->queued_save;
    editor->state = view->state;

    if (view->state == UI_TEXTEDITOR_CLOSED) {
        if (state->screen == UI_SCREEN_TEXT_EDITOR) {
            state->screen = editor->origin_screen == UI_SCREEN_CONFIRM
                                ? UI_SCREEN_WORKSPACE
                                : editor->origin_screen;
            set_focus(state, focus_for_screen(state->screen));
        }
        texteditor_reset(editor);
        return;
    }

    if (view->state == UI_TEXTEDITOR_REFUSED) {
        if (state->screen == UI_SCREEN_TEXT_EDITOR) {
            state->screen = editor->origin_screen;
            set_focus(state, focus_for_screen(state->screen));
        }
        texteditor_restore_origin(state);
        set_status(state, view->message[0] != '\0' ? view->message
                                                   : "EDIT REFUSED");
        texteditor_reset(editor);
        return;
    }

    if (view->state == UI_TEXTEDITOR_OPENING ||
        view->state == UI_TEXTEDITOR_QUEUED) {
        /* The origin stays; a remote queued open says so on its card. */
        if (!ui_pane_is_local(editor->pane) &&
            state->preview.state != UI_PREVIEW_CLOSED) {
            if (!editor->origin_preview_valid) {
                editor->origin_preview_valid = 1;
                editor->origin_preview_state = state->preview.state;
            }
            state->preview.state = UI_PREVIEW_QUEUED;
        }
        set_status(state, "WAITING FOR NETWORK LANE");
        return;
    }

    /* OPEN, SAVING, SESSION_LOST: the editor is live. A hidden close that
     * has not failed stays hidden until its terminal. */
    if (editor->hidden && !view->dirty && state->screen != UI_SCREEN_TEXT_EDITOR) {
        return;
    }

    if (state->screen == UI_SCREEN_CONFIRM) {
        /* A prompt card owns the screen; the window still updates. */
    } else if (state->screen != UI_SCREEN_TEXT_EDITOR) {
        if (entering && state->preview.state != UI_PREVIEW_CLOSED)
            preview_clear(state);
        editor->hidden = 0;
        state->screen = UI_SCREEN_TEXT_EDITOR;
        set_focus(state, UI_FOCUS_TEXT_EDITOR);
        if (entering) {
            editor->rail_focus = 0;
            editor->rail_index = UI_TEXTEDITOR_ROW_FIND;
            editor->message[0] = '\0';
        }
    }

    if (newer) {
        editor->cursor_line = view->cursor_line;
        editor->cursor_column = view->cursor_column;
        editor->first_line = view->first_line;
        editor->horizontal = view->horizontal;
        /* R12: the first save publishes its new path; from then on the buffer
         * is an ordinary file and Save no longer asks for a name. */
        if (view->path[0] != '\0') {
            fmt_copy(editor->path, sizeof(editor->path), view->path);
            editor->new_file = 0;
        }
        /* R13: a find that found nothing is not an active find. */
        if (strcmp(view->message, "NOT FOUND") == 0)
            editor->find_active = 0;
        if (view->state == UI_TEXTEDITOR_OPEN &&
            strcmp(view->message, "REVERTED") == 0)
            editor->find_active = 0;
    }
}

int ui_state_mark_count(const UiState *state, UiPane pane)
{
    if (state == NULL || pane >= UI_PANE_COUNT)
        return 0;
    return state->panes[pane].mark_count;
}

int ui_state_is_marked(const UiState *state, UiPane pane, const char *path)
{
    if (state == NULL || pane >= UI_PANE_COUNT || path == NULL)
        return 0;
    return mark_index(&state->panes[pane], path) >= 0;
}

int ui_state_clip_is_remote(const UiState *state)
{
    return state != NULL && state->clip_mode != UI_CLIP_NONE &&
           state->clip_origin == UI_CLIP_ORIGIN_REMOTE;
}

const UiRow *ui_state_selected_row(const UiState *state, UiPane pane)
{
    if (state == NULL || pane >= UI_PANE_COUNT)
        return NULL;
    /* While a listing is being written the row arena may be reused by the
     * worker; no caller may read a row until the new generation is applied. */
    if (state->panes[pane].loading)
        return NULL;
    return selected_row(state, pane);
}

/* U6: the card is opened only from the workspace; a snapshot that lands
 * behind SERVER or SITES waits, so no card covers those screens (R10). */
static void install_open_card(UiState *state)
{
    if (state == NULL || !state->install.valid || state->install.count < 1 ||
        state->screen == UI_SCREEN_CONFIRM)
        return;

    open_confirm(state, UI_CONFIRM_INSTALL);
    UiConfirm *c = &state->confirm;
    c->choices[0] = UI_CHOICE_CANCEL;
    c->choice_focus = 0;
    c->install_items = state->install.items;
    c->install_count = state->install.count;
    if (state->install.batch || state->install.count > 1) {
        c->choices[1] = UI_CHOICE_INSTALL_ALL;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "INSTALL %d PACKAGES",
                 state->install.count);
        snprintf(c->context, sizeof(c->context), "%d MARKED PACKAGES",
                 state->install.count);
        /* R38: the card lists up to sixteen names and marks each FULL
         * package in the value column; the true count stays in item_total. */
        int shown = state->install.count > 16 ? 16 : state->install.count;
        int full = 0;
        for (int i = 0; i < state->install.count; ++i) {
            if (state->install.items[i].permission == INSTALL_PERM_FULL)
                full++;
        }
        for (int i = 0; i < shown; ++i) {
            fmt_copy(c->local_names[i], sizeof(c->local_names[i]),
                     state->install.items[i].title);
            c->local_items[i].name = c->local_names[i];
            c->local_items[i].full =
                state->install.items[i].permission == INSTALL_PERM_FULL;
            c->local_items[i].size_known = 0;
        }
        c->items = c->local_items;
        c->item_count = shown;
        c->item_total = state->install.count;
        c->install_full_count = full;
    } else if (state->install.items[0].state == INSTALL_STATE_UPDATE) {
        c->choices[1] = UI_CHOICE_UPDATE;
        c->choice_count = 2;
        snprintf(c->title, sizeof(c->title), "UPDATE PACKAGE");
        fmt_copy(c->context, sizeof(c->context),
                 state->install.items[0].title);
    } else {
        /* The kind's defaults already read INSTALL PACKAGE with CANCEL
         * focused first; only the package title is card-specific. */
        fmt_copy(c->context, sizeof(c->context),
                 state->install.items[0].title);
    }
    int restart = 0;
    for (int i = 0; i < state->install.count; ++i)
        restart |= state->install.items[i].restart_required;
    if (restart)
        snprintf(c->warning, sizeof(c->warning),
                 "RESTART THE APP AFTER INSTALL.");
}

int ui_state_handle(UiState *state, const UiStateEvent *event, UiCommand *out,
                    int max)
{
    if (state == NULL || event == NULL)
        return 0;

    int count = 0;
    switch (event->kind) {
    case UI_EVT_KEY:
        /* A status is a reaction to the previous action. Clear it here so a
         * stale reason cannot masquerade as the result of this key. */
        state->status[0] = '\0';
        handle_key(state, event, out, max, &count);
        break;
    case UI_EVT_STICK:
        /* U6/KTD8: the editor pans both axes; every other list keeps the
         * vertical row step. */
        if (state->screen == UI_SCREEN_TEXT_EDITOR) {
            texteditor_stick(state, event, out, max, &count);
            break;
        }
        if (event->stick_y == 0)
            break;
        /* R7: the card's stick scrolls its body and is inert when the body
         * fits; it never moves the pane selection. */
        if (state->screen == UI_SCREEN_WORKSPACE &&
            state->preview.state != UI_PREVIEW_CLOSED) {
            if (state->preview.scroll_max > 0) {
                int scroll = state->preview.scroll + event->stick_y;
                if (scroll < 0)
                    scroll = 0;
                if (scroll > state->preview.scroll_max)
                    scroll = state->preview.scroll_max;
                state->preview.scroll = scroll;
            }
            break;
        }
        if (state->screen == UI_SCREEN_WORKSPACE &&
            state->focus == UI_FOCUS_LIST) {
            /* U4/KTD3: one row per tilt on the lists, clamped at the ends;
             * the deflection's magnitude belongs to the editor and the card
             * scroll. */
            move_selection(&state->panes[state->active_pane],
                           event->stick_y > 0 ? 1 : -1, 0);
        } else if (state->screen == UI_SCREEN_SITES &&
                   state->focus == UI_FOCUS_SITES) {
            move_site_selection(state, event->stick_y > 0 ? 1 : -1, 0);
        }
        break;
    case UI_EVT_LISTING_BEGIN: {
        if (event->pane < 0 || event->pane >= UI_PANE_COUNT)
            break;
        UiPaneState *pane = &state->panes[event->pane];
        const char *next = event->path[0] != '\0'
                               ? event->path
                               : (pane->pending_path[0] != '\0'
                                      ? pane->pending_path
                                      : pane->path);
        /* R23/KTD3: a new folder makes the frozen subject unreachable. The
         * cancel precedes the clear so the worker stops reading the old row. */
        if (state->preview.state != UI_PREVIEW_CLOSED &&
            state->preview.pane == (UiPane)event->pane &&
            strcmp(state->preview.folder, next) != 0)
            preview_close(state, out, max, &count);
        if (volume_changed(event->pane, pane->path, next))
            cursor_mem_clear(pane);
        int path_changed = strcmp(pane->path, next) != 0;
        int new_session = !pane->connected || pane->session_lost;
        /* U3/R6: remember the folder's cursor before it leaves the screen. A
         * reload stores the row it is about to re-find; a folder open stores
         * the row the user is leaving behind. */
        if (!new_session && pane->rows != NULL && pane->selected >= 0 &&
            pane->selected < pane->row_count)
            cursor_mem_store(pane, ui_pane_is_local((UiPane)event->pane),
                             pane->path, pane->rows[pane->selected].name);
        fmt_copy(pane->path, sizeof(pane->path), next);
        pane->pending_path[0] = '\0';
        pane->loading = 1;
        pane->empty = 0;
        pane->session_lost = 0;
        pane->error[0] = '\0';
        if (new_session) {
            /* The first listing of a session: no row or mark from the old
             * server may survive a reconnect to the same-looking root. The
             * write capability is a session fact too (R18). */
            pane->rows = NULL;
            pane->row_count = 0;
            pane->selected = 0;
            pane->scroll = 0;
            pane->truncated = 0;
            pane->perm_known = 0;
            pane->perm_mask = 0;
            clear_marks(pane);
        }
        if (path_changed) {
            /* R15/D166: a marked set belongs to the folder it was made in.
             * Moving to another folder drops it at the listing begin, the
             * way a desktop selection clears when the folder changes; a
             * reload of the same folder keeps it. */
            clear_marks(pane);
            pane->rows = NULL;
            pane->row_count = 0;
            pane->selected = 0;
            pane->scroll = 0;
            pane->truncated = 0;
        }
        break;
    }
    case UI_EVT_SET_ROWS:
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            /* KTD3: the card's frozen subject must still exist. A kept name
             * rebinds silently; a lost one closes as a selection change. */
            if (state->preview.state != UI_PREVIEW_CLOSED &&
                state->preview.pane == (UiPane)event->pane) {
                const UiRow *row =
                    row_by_name(event->rows, event->row_count,
                                state->preview.name);
                if (row == NULL || row->type == UI_ROW_VOLUME) {
                    preview_close(state, out, max, &count);
                } else {
                    uint8_t old_type = state->preview.type;
                    state->preview.type = row->type;
                    state->preview.size = row->size;
                    state->preview.size_known = row->size_known;
                    if (row->type != old_type)
                        state->preview.state = preview_state_for(row);
                }
            }
            ui_state_set_rows(state, (UiPane)event->pane, event->rows,
                              event->row_count, event->truncated);
        }
        break;
    case UI_EVT_LISTING_END:
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            UiPaneState *pane = &state->panes[event->pane];
            pane->loading = 0;
            pane->empty = pane->row_count == 0;
            if (!event->ok) {
                pane->rows = NULL;
                pane->row_count = 0;
                pane->selected = 0;
                pane->scroll = 0;
                pane->empty = 1;
                fmt_copy(pane->error, sizeof(pane->error), event->text);
            } else {
                pane->error[0] = '\0';
            }
        }
        break;
    case UI_EVT_SESSION_LOST: {
        int held_remote_clip = ui_state_clip_is_remote(state);
        /* U11/R25: a remote preview's passphrase dies with its session; a
         * local extraction keeps its prompt and waits for the next key. */
        if (state->screen == UI_SCREEN_PASSWORD && state->password.remote) {
            ui_state_password_close(state);
            set_status(state, "CONNECTION LOST");
        }
        /* R19: a lost session closes the card so the pane's own
         * X RECONNECT stays reachable. The session is gone, so no cancel is
         * sent; the worker dropped the transfer with the connection. */
        preview_clear(state);
        if (state->screen == UI_SCREEN_CONFIRM &&
            state->confirm.kind == UI_CONFIRM_PREVIEW_SIZE)
            close_confirm(state, 0);
        /* Only a connect that started on SITES blames the site card; a session
         * that drops while browsing reports on its pane and dock instead. */
        int from_sites = state->sites.connect_from_sites &&
                         event->pane == (int)ui_pane_remote_view();
        state->sites.connecting = 0;
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            UiPaneState *pane = &state->panes[event->pane];
            pane->connected = 0;
            pane->session_lost = 1;
            pane->loading = 0;
            pane->pending_path[0] = '\0';
            /* U2/R4: no stale file survives the session; the dim band keeps
             * the last path for the reconnect. */
            pane->rows = NULL;
            pane->row_count = 0;
            pane->selected = 0;
            pane->scroll = 0;
            cursor_mem_clear(pane);
            pane->empty = 1;
            pane->perm_known = 0;
            pane->perm_mask = 0;
            /* Do not keep showing the dead site as if it were still current. */
            pane->site[0] = '\0';
            if (event->pane == UI_PANE_REMOTE) {
                state->site_name[0] = '\0';
                state->site_host[0] = '\0';
                state->site_port = 21;
                state->site_known = 0;
            }
            fmt_copy(pane->error, sizeof(pane->error), event->text);
            clear_marks(pane);
        }
        if (from_sites) {
            /* The reason stays on the card, and on the dock's message line for
             * a user who already left SITES (R22). */
            set_site_failure(state, event->text);
            set_status(state, event->text);
        } else {
            state->sites.connect_from_sites = 0;
        }
        /* The session's queued batch dies with it, so a dead queue must not
         * keep the dock entry alive. */
        state->dock.queued = 0;
        if (held_remote_clip)
            clip_clear(state);
        if (state->screen == UI_SCREEN_ACTIONS &&
            (state->active_pane == ui_pane_remote_view() ||
             held_remote_clip)) {
            /* The ledger's enabled flags describe the dead session. Return to
             * the workspace and its SESSION LOST prompt. */
            state->screen = UI_SCREEN_WORKSPACE;
            set_focus(state, UI_FOCUS_LIST);
        }
        break;
    }
    case UI_EVT_SESSION_OK: {
        int from_sites = state->sites.connect_from_sites;
        state->sites.connecting = 0;
        state->sites.connect_from_sites = 0;
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            UiPaneState *pane = &state->panes[event->pane];
            pane->connected = 1;
            pane->session_lost = 0;
            pane->error[0] = '\0';
        }
        if (event->site[0] != '\0' || event->host[0] != '\0') {
            fmt_copy(state->site_name, sizeof(state->site_name), event->site);
            fmt_copy(state->site_host, sizeof(state->site_host), event->host);
            state->site_port = event->port > 0 ? event->port : 21;
            state->site_known = 1;
            state->sites.login_failed = 0;
            state->sites.reply[0] = '\0';
            snprintf(state->panes[ui_pane_remote_view()].site,
                     sizeof(state->panes[ui_pane_remote_view()].site), "%s",
                     event->site);
        }
        /* The connection exists, so the remote view is the one to show
         * (R13). List focus follows the drawn view: a reconnect can finish
         * while the right pane shows the local view, and leaving
         * active_pane on the replaced view would point every list key at a
         * pane the user cannot see (KTD1). */
        state->right_view = ui_pane_remote_view();
        if (state->active_pane == UI_PANE_LOCAL_RIGHT)
            state->active_pane = ui_pane_remote_view();
        if (from_sites && state->screen == UI_SCREEN_SITES) {
            /* SITES was the connect surface: it closes and the workspace
             * returns with the remote view active and its listing requested
             * (R21). A user who left SITES keeps the screen and focus they
             * chose; only the right view switches. */
            leave_screen(state);
            state->active_pane = ui_pane_remote_view();
        }
        break;
    }
    case UI_EVT_ERROR: {
        int from_sites = 0;
        /* U6/R3: a refused open stays on its origin. The worker emits the
         * error and publishes no window, so the reducer clears its OPENING
         * latch here and restores the covered preview card. */
        if ((state->texteditor.state == UI_TEXTEDITOR_OPENING ||
             state->texteditor.state == UI_TEXTEDITOR_QUEUED) &&
            (event->pane < 0 ||
             event->pane == state->texteditor.pane)) {
            texteditor_restore_origin(state);
            texteditor_reset(&state->texteditor);
        }
        if (event->pane == (int)ui_pane_remote_view()) {
            /* A connect can fail before any session event exists: a bad host,
             * no network, or a refused attempt. Only the pending SITES
             * attempt owns the error; an unrelated remote error must not
             * consume its reason (R22). */
            from_sites = state->sites.connect_from_sites;
            state->sites.connecting = 0;
            /* A command can fail before any LISTING_END exists (busy client,
             * refused CWD, not connected). Clear the eager READING state here
             * or the pane stays on READING forever. */
            UiPaneState *remote = &state->panes[ui_pane_remote_view()];
            remote->loading = 0;
            remote->pending_path[0] = '\0';
        } else if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            /* A local OPEN that never started a listing leaves the same
             * READING latch; only clear it when an eager open is pending, so
             * an unrelated action error cannot expose a half-written arena. */
            UiPaneState *local = &state->panes[event->pane];
            if (local->pending_path[0] != '\0') {
                local->loading = 0;
                local->pending_path[0] = '\0';
            }
        }
        set_status(state, event->text);
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT)
            fmt_copy(state->panes[event->pane].error,
                     sizeof(state->panes[event->pane].error), event->text);
        if (from_sites)
            set_site_failure(state, event->text);
        break;
    }
    case UI_EVT_TRANSFER_STARTED: {
        UiDock *lane = lane_for(state, event);
        lane->active = 1;
        if (lane == &state->dock && lane->focused)
            set_focus(state, UI_FOCUS_LIST);
        if (event->direction_known)
            lane->direction = (XferDirection)event->direction;
        else
            lane->direction = ui_pane_is_local((UiPane)event->pane)
                                  ? XFER_DIR_UPLOAD
                                  : XFER_DIR_DOWNLOAD;
        fmt_copy(lane->name, sizeof(lane->name), event->text);
        lane->skipped = 0;
        lane->failed = 0;
        lane->cancelled = 0;
        lane->notice = 0;
        lane->phase = event->phase;
        lane->phase_known = event->phase_known;
        lane->phase_count = event->phase_count;
        lane->phase_count_known = event->phase_count_known;
        lane->move = event->move;
        set_transfer_dock(lane, event, UI_DOCK_ACTIVE);
        lane->done = 0;
        lane->item_index = event->item_index;
        lane->item_total = event->item_total;
        set_lane_queue(state, lane, event);
        lane->elapsed_ms = 0;
        lane->elapsed_known = 0;
        lane->rate_known = 0;
        lane_started(state, lane);
        break;
    }
    case UI_EVT_TRANSFER_PROGRESS: {
        UiDock *lane = event->direction_known ? lane_for(state, event)
                                              : &state->dock;
        if (!lane->active &&
            (lane->state == UI_DOCK_DONE || lane->state == UI_DOCK_FAILED))
            break;
        lane->active = 1;
        set_transfer_dock(lane, event, UI_DOCK_ACTIVE);
        lane->phase = event->phase;
        lane->phase_known = event->phase_known;
        lane->phase_count = event->phase_count;
        lane->phase_count_known = event->phase_count_known;
        lane->move = event->move;
        lane->rate = event->rate;
        lane->rate_known = event->rate_known;
        lane->elapsed_ms = event->elapsed_ms;
        lane->elapsed_known = event->elapsed_known;
        if (event->item_index > 0)
            lane->item_index = event->item_index;
        if (event->item_total > 0)
            lane->item_total = event->item_total;
        break;
    }
    case UI_EVT_TRANSFER_DONE: {
        clear_at_terminal(state, event);
        UiDock *lane = lane_for(state, event);
        lane->active = 0;
        if (lane == &state->dock && lane->focused)
            set_focus(state, UI_FOCUS_LIST);
        set_transfer_dock(lane, event, UI_DOCK_DONE);
        lane->file_kept = 0;
        lane->notice = event->notice;
        lane->skipped = event->batch_skipped;
        lane->failed = event->batch_failed;
        lane->cancelled = 0;
        lane->phase = event->phase;
        lane->phase_known = event->phase_known;
        lane->phase_count = event->phase_count;
        lane->phase_count_known = event->phase_count_known;
        lane->move = event->move;
        lane->rate = event->rate;
        lane->rate_known = event->rate_known;
        lane->elapsed_ms = event->elapsed_ms;
        lane->elapsed_known = event->elapsed_known;
        set_lane_queue(state, lane, event);
        /* R10/R21: the terminal carries the attempted count; the done dock
         * reports it even when the last progress event was a step behind. */
        if (event->item_index > 0)
            lane->item_index = event->item_index;
        if (event->item_total > 0)
            lane->item_total = event->item_total;
        lane_terminal(state, lane);
        break;
    }
    case UI_EVT_TRANSFER_CANCELLED: {
        clear_at_terminal(state, event);
        UiDock *lane = event->direction_known ? lane_for(state, event)
                                              : &state->dock;
        lane->active = 0;
        lane->waiting = 0;
        /* The queue died with the cancel; a stale depth would keep the dock
         * entry alive for work that no longer exists (R24). */
        lane->queued = 0;
        /* R24: `CANCELLED n OF m` in white with the kept copies named. The
         * terminal stays visible instead of clearing to IDLE. */
        lane->state = UI_DOCK_DONE;
        lane->cancelled = 1;
        lane->failed = 0;
        lane->skipped = 0;
        lane->notice = 0;
        if (event->item_index > 0)
            lane->item_index = event->item_index;
        if (event->item_total > 0)
            lane->item_total = event->item_total;
        if (event->text[0] != '\0') {
            fmt_copy(lane->message, sizeof(lane->message), event->text);
            lane->notice = 1;
        } else {
            lane->message[0] = '\0';
        }
        lane->phase = event->phase;
        lane->phase_known = event->phase_known;
        lane->phase_count = event->phase_count;
        lane->phase_count_known = event->phase_count_known;
        lane->move = event->move;
        if (lane == &state->dock && lane->focused)
            set_focus(state, UI_FOCUS_LIST);
        set_status(state, lane == &state->dock ? "NETWORK CANCELLED"
                                               : "LOCAL CANCELLED");
        break;
    }
    case UI_EVT_TRANSFER_FAILED: {
        clear_at_terminal(state, event);
        UiDock *lane = lane_for(state, event);
        lane->active = 0;
        if (lane == &state->dock && lane->focused)
            set_focus(state, UI_FOCUS_LIST);
        set_transfer_dock(lane, event, UI_DOCK_FAILED);
        lane->notice = event->notice;
        lane->file_kept = event->file_kept;
        lane->skipped = event->batch_skipped;
        lane->failed = event->batch_failed;
        lane->cancelled = 0;
        lane->phase = event->phase;
        lane->phase_known = event->phase_known;
        lane->phase_count = event->phase_count;
        lane->phase_count_known = event->phase_count_known;
        lane->move = event->move;
        if (event->item_index > 0)
            lane->item_index = event->item_index;
        if (event->item_total > 0)
            lane->item_total = event->item_total;
        set_lane_queue(state, lane, event);
        lane_terminal(state, lane);
        break;
    }
    case UI_EVT_BATCH_DONE: {
        clear_at_terminal(state, event);
        UiDock *lane = &state->local_dock;
        lane->active = 0;
        lane->queued = 0;
        state->local_shown = 1;
        if (event->direction_known)
            lane->direction = (XferDirection)event->direction;
        lane->state = UI_DOCK_DONE;
        lane->done = event->bytes;
        lane->total = event->total;
        lane->total_known = event->total_known;
        lane->item_index = event->item_index;
        lane->item_total = event->item_total;
        lane->skipped = event->batch_skipped;
        lane->failed = event->batch_failed;
        lane->cancelled = event->batch_cancelled;
        /* The last item's done event owns the notice flag; a batch started
         * later clears it. */
        lane->rate = event->rate;
        lane->rate_known = event->rate_known;
        lane->elapsed_ms = event->elapsed_ms;
        lane->elapsed_known = event->elapsed_known;
        if (event->text[0] != '\0')
            fmt_copy(lane->message, sizeof(lane->message), event->text);
        lane_terminal(state, lane);
        break;
    }
    case UI_EVT_SERVER_STATE:
        state->server.run = (UiServerRun)event->value;
        state->server.clients = event->clients;
        if (event->port > 0) {
            if (state->server.port != event->port)
                state->server.error[0] = '\0';
            state->server.port = event->port;
        }
        /* U11/R14: a bind failure keeps its reason on the screen and points
         * at the port row; a successful start clears it. */
        if (event->text[0] != '\0')
            fmt_copy(state->server.error, sizeof(state->server.error),
                     event->text);
        if (event->focus == UI_SERVER_FOCUS_PORT)
            state->server.focus_start = 0;
        else if (event->focus == UI_SERVER_FOCUS_START)
            state->server.focus_start = 1;
        if (state->server.run == UI_SERVER_ON)
            state->server.error[0] = '\0';
        if (event->address_known) {
            fmt_copy(state->server.address, sizeof(state->server.address), event->address);
            state->server.address_known = 1;
        } else if (event->address[0] == '\0') {
            state->server.address_known = 0;
            state->server.address[0] = '\0';
        }
        if (state->server.run == UI_SERVER_OFF)
            state->server.client_active = 0;
        break;
    case UI_EVT_SERVER_CLIENT:
        state->server.client_active = event->ok;
        state->server.clients = event->clients;
        snprintf(state->server.client_addr,
                 sizeof(state->server.client_addr), "%s", event->address);
        fmt_copy(state->server.client_op, sizeof(state->server.client_op), event->op);
        snprintf(state->server.client_path,
                 sizeof(state->server.client_path), "%s", event->path);
        state->server.client_bytes = event->bytes;
        state->server.client_total = event->total;
        state->server.client_total_known = event->total_known;
        break;
    case UI_EVT_INSTALL_INFO:
        if (!event->install_ok) {
            state->install.valid = 0;
            if (state->screen == UI_SCREEN_CONFIRM) {
                state->install.pending = 0;
                fmt_copy(state->install.error, sizeof(state->install.error),
                         event->text);
                state->install.error_pending = 1;
                break;
            }
            state->install.pending = 0;
            open_confirm(state, UI_CONFIRM_INSTALL_REFUSAL);
            fmt_copy(state->confirm.context,
                     sizeof(state->confirm.context), event->text);
            break;
        }
        if (event->install_items == NULL || event->install_count <= 0)
            break;
        state->install.valid = 1;
        state->install.batch = event->install_batch ? 1 : 0;
        state->install.count = event->install_count;
        if (state->install.count > INSTALL_BATCH_MAX)
            state->install.count = INSTALL_BATCH_MAX;
        memcpy(state->install.items, event->install_items,
               (size_t)state->install.count *
                   sizeof(state->install.items[0]));
        if (state->screen == UI_SCREEN_WORKSPACE)
            install_open_card(state);
        else
            state->install.pending = 1;
        break;
    case UI_EVT_CONFIRM_REQUEST:
        if (state->screen == UI_SCREEN_CONFIRM) {
            set_status(state, "CONFIRM BUSY");
            break;
        }
        state->confirm_from_worker = 1;
        open_confirm(state, event->confirm);
        state->confirm.pane = event->pane;
        state->confirm.prompt_id = event->prompt_id;
        state->confirm.items = event->items;
        state->confirm.item_count = event->item_count;
        /* A request that names every item leaves the true total zero; the
         * archive conflict is the one kind whose list can be capped. */
        state->confirm.item_total = event->item_total > event->item_count
                                        ? event->item_total
                                        : event->item_count;
        state->confirm.existing_count = event->existing_count;
        /* The request's own context line, e.g. the folder a duplicate paste
         * would fill (R16). A kind without one keeps the empty fallback. */
        if (event->text[0] != '\0')
            fmt_copy(state->confirm.context, sizeof(state->confirm.context),
                     event->text);
        break;
    case UI_EVT_PASSWORD_REQUIRED:
        /* U11/R25: the worker is paused; the card owns the next answer. A
         * zero token is malformed and cannot be matched by any submit. */
        if (event->prompt_id == 0)
            break;
        ui_state_password_open(
            state, event->prompt_id,
            event->value == UI_PASSWORD_ORIGIN_PREVIEW
                ? UI_PASSWORD_ORIGIN_PREVIEW
                : UI_PASSWORD_ORIGIN_EXTRACT,
            event->pane >= 0 && event->pane < UI_PANE_COUNT
                ? (UiPane)event->pane
                : UI_PANE_LOCAL,
            event->path, event->text, event->remote, !event->ok);
        set_status(state, event->ok ? "PASSWORD REQUIRED" : "WRONG PASSWORD");
        break;
    case UI_EVT_TEXTEDIT: {
        UiTextEditorPrompt prompt = (UiTextEditorPrompt)event->value;
        UiConfirmKind kind = UI_CONFIRM_NONE;

        if (prompt == UI_TEXTEDITOR_PROMPT_NONE)
            break;
        switch (prompt) {
        case UI_TEXTEDITOR_PROMPT_EDIT:
            kind = UI_CONFIRM_TEXTEDIT_SIZE;
            break;
        case UI_TEXTEDITOR_PROMPT_FILE_CHANGED:
            kind = UI_CONFIRM_TEXTEDIT_FILE_CHANGED;
            break;
        case UI_TEXTEDITOR_PROMPT_BACKUP_FAILED:
            kind = UI_CONFIRM_TEXTEDIT_BACKUP_FAILED;
            break;
        case UI_TEXTEDITOR_PROMPT_SAVE_UNCONFIRMED:
            kind = UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED;
            break;
        case UI_TEXTEDITOR_PROMPT_PATH_BUSY:
            kind = UI_CONFIRM_TEXTEDIT_PATH_BUSY;
            break;
        case UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED:
            kind = UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED;
            break;
        case UI_TEXTEDITOR_PROMPT_STATUS_UNKNOWN:
            kind = UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN;
            break;
        case UI_TEXTEDITOR_PROMPT_RECONNECT:
            kind = UI_CONFIRM_TEXTEDIT_RECONNECT;
            break;
        default:
            break;
        }
        if (kind == UI_CONFIRM_NONE)
            break;
        /* A save prompt from a hidden close returns the editor to the screen
         * so the card's answer has a visible origin. */
        if (prompt != UI_TEXTEDITOR_PROMPT_EDIT &&
            state->screen != UI_SCREEN_TEXT_EDITOR &&
            state->screen != UI_SCREEN_CONFIRM) {
            state->screen = UI_SCREEN_TEXT_EDITOR;
            set_focus(state, UI_FOCUS_TEXT_EDITOR);
            state->texteditor.hidden = 0;
        }
        if (state->screen == UI_SCREEN_CONFIRM) {
            set_status(state, "CONFIRM BUSY");
            break;
        }
        open_confirm(state, kind);
        if (event->text[0] != '\0') {
            fmt_copy(state->confirm.context, sizeof(state->confirm.context),
                     event->text);
            fmt_copy(state->texteditor.message,
                     sizeof(state->texteditor.message), event->text);
        }
        break;
    }
    case UI_EVT_IME_RESULT:
        /* A late archive-password result whose card is gone is discarded:
         * the site editor's field switch must never see field id 100. */
        if (state->text.field == UI_FIELD_ARCHIVE_PASSWORD &&
            state->screen != UI_SCREEN_PASSWORD) {
            state->text.open = 0;
            break;
        }
        /* The password card routes by screen and by its own field id before
         * any other IME field can claim the result. A stray site-editor result
         * that lands while the card is open matches neither and is ignored. */
        if (state->screen == UI_SCREEN_PASSWORD) {
            UiPassword *password = &state->password;
            if (state->text.field != UI_FIELD_ARCHIVE_PASSWORD) {
                /* A stray result for another surface cannot write an editor
                 * field behind the card. */
                state->text.open = 0;
                break;
            }
            state->text.open = 0;
            password->ime_open = 0;
            if (!event->ok) {
                /* R25: an IME cancel keeps the field and the card. */
                password_footer(state);
                secret_zero(state->text.value, sizeof(state->text.value));
                break;
            }
            size_t len = strlen(event->text);
            if (len > UI_PASSWORD_MAX) {
                password->error_kind = UI_PASSWORD_ERROR_TOO_LONG;
                fmt_copy(password->error, sizeof(password->error),
                         "PASSWORD TOO LONG");
                secret_zero(state->text.value, sizeof(state->text.value));
                break;
            }
            if (len == 0) {
                /* An empty value is never handed to libarchive; it means the
                 * user cleared the field, not that there is no password. */
                password->wrong = 0;
                password_footer(state);
                secret_zero(state->text.value, sizeof(state->text.value));
                break;
            }
            fmt_copy(password->value, sizeof(password->value), event->text);
            password->len = len;
            UiCommand *submit =
                emit(out, max, &count, UI_CMD_PASSWORD_SUBMIT);
            if (submit != NULL) {
                submit->prompt_id = password->token;
                submit->value = (int)password->origin;
                submit->pane = password->pane;
                fmt_copy(submit->path, sizeof(submit->path), password->path);
                fmt_copy(submit->text, sizeof(submit->text), password->value);
                /* The title is chrome; the value never enters it. */
                submit->title[0] = '\0';
            }
            /* The card closes to its origin while the worker validates; a
             * wrong value reopens it with WRONG PASSWORD. */
            secret_zero(state->text.value, sizeof(state->text.value));
            ui_state_password_close(state);
            break;
        }
        /* R12: the untitled buffer's name prompt answers the editor, not the
         * site book. The typed name travels raw; the worker normalizes the
         * `.txt` suffix and checks the target. */
        if (state->texteditor.name_prompt &&
            state->text.field == UI_FIELD_NAME &&
            state->screen == UI_SCREEN_TEXT_EDITOR) {
            UiTextEditor *editor = &state->texteditor;
            int close_after = editor->name_prompt_close;
            const char *text =
                event->ime_text != NULL ? event->ime_text : event->text;
            size_t len = event->ime_text != NULL ? event->ime_len
                                                 : strlen(event->text);

            state->text.open = 0;
            editor->name_prompt = 0;
            editor->name_prompt_close = 0;
            if (!event->ok)
                break;
            if (event->truncated) {
                texteditor_message(editor, "NAME TRUNCATED");
                break;
            }
            if (len == 0) {
                texteditor_message(editor, "NAME REQUIRED");
                break;
            }
            if (len > PATH_NAME_MAX - 1u)
                len = PATH_NAME_MAX - 1u;
            memcpy(editor->new_name, text, len);
            editor->new_name[len] = '\0';
            {
                UiCommand *cmd = emit(out, max, &count, UI_CMD_TEXTEDIT_SAVE);
                if (cmd != NULL) {
                    fmt_copy(cmd->text, sizeof(cmd->text), editor->new_name);
                    cmd->value = close_after ? 1 : 0;
                }
            }
            break;
        }
        /* U6/R7: the editor's three field ids copy the transient result into
         * the worker command (line) or the card's own field (term and
         * replacement). A truncated result is refused and the line stays. */
        if (state->text.field == UI_FIELD_TEXTEDIT_LINE ||
            state->text.field == UI_FIELD_TEXTEDIT_TERM ||
            state->text.field == UI_FIELD_TEXTEDIT_REPLACEMENT) {
            UiField field = state->text.field;
            int card_open = state->screen == UI_SCREEN_CONFIRM &&
                            (state->confirm.kind == UI_CONFIRM_TEXTEDIT_FIND ||
                             state->confirm.kind ==
                                 UI_CONFIRM_TEXTEDIT_REPLACE);
            int line_open = state->screen == UI_SCREEN_TEXT_EDITOR;
            const char *text =
                event->ime_text != NULL ? event->ime_text : event->text;
            size_t len = event->ime_text != NULL
                             ? event->ime_len
                             : strlen(event->text);
            state->text.open = 0;
            if ((field == UI_FIELD_TEXTEDIT_LINE && !line_open) ||
                (field != UI_FIELD_TEXTEDIT_LINE && !card_open))
                break;
            if (!event->ok)
                break;
            if (event->truncated) {
                texteditor_message(&state->texteditor,
                                   "TEXT ENTRY TRUNCATED");
                break;
            }
            if (len > TEXTBUF_IME_MAX - 1u)
                len = TEXTBUF_IME_MAX - 1u;
            if (field == UI_FIELD_TEXTEDIT_LINE) {
                UiCommand *c =
                    emit(out, max, &count, UI_CMD_TEXTEDIT_EDIT);
                if (c != NULL) {
                    c->index = (int)state->texteditor.ime_line;
                    memcpy(c->text, text, len);
                    c->text[len] = '\0';
                }
                state->texteditor.find_active = 0;
                state->texteditor.dirty = 1;
                break;
            }
            {
                char *target = field == UI_FIELD_TEXTEDIT_TERM
                                   ? state->texteditor.find_term
                                   : state->texteditor.replace_text;
                memcpy(target, text, len);
                target[len] = '\0';
            }
            break;
        }
        if (state->pending_action_valid) {
            state->pending_action_valid = 0;
            if (event->ok) {
                state->batch_seq++;
                UiCommand *c = emit(out, max, &count, UI_CMD_RUN_ACTION);
                if (c != NULL) {
                    stamp_batch(state, c, 0, 1);
                    c->action = state->pending_action;
                    c->pane = state->pending_pane;
                    c->source_type = state->pending_source_type;
                    fmt_copy(c->path, sizeof(c->path),
                             state->pending_path.text);
                    fmt_copy(c->path2, sizeof(c->path2),
                             state->pending_dest.text);
                    fmt_copy(c->text, sizeof(c->text), event->text);
                }
                state->screen = UI_SCREEN_WORKSPACE;
                set_focus(state, UI_FOCUS_LIST);
            }
            state->text.open = 0;
            break;
        }
        if (!state->text.open)
            break;
        state->text.open = 0;
        if (event->ok && state->screen == UI_SCREEN_SERVER &&
            state->text.field == UI_FIELD_PORT) {
            int port = 0;
            if (!ui_state_writes_allowed(state)) {
                set_status(state, "FONT UNAVAILABLE");
                break;
            }
            if (sscanf(event->text, "%d", &port) == 1) {
                UiCommand *c = emit(out, max, &count, UI_CMD_EDIT_PORT);
                if (c != NULL)
                    c->value = port;
            }
            break;
        }
        if (event->ok) {
            UiEditor *editor = &state->editor;
            const char *value = event->text;
            switch (state->text.field) {
            case UI_FIELD_NAME:
                fmt_copy(editor->name, sizeof(editor->name), value);
                break;
            case UI_FIELD_HOST:
                fmt_copy(editor->host, sizeof(editor->host), value);
                break;
            case UI_FIELD_PORT: {
                int port = 0;
                if (sscanf(value, "%d", &port) == 1)
                    editor->port = port;
                break;
            }
            case UI_FIELD_USERNAME:
                fmt_copy(editor->username, sizeof(editor->username), value);
                break;
            case UI_FIELD_PASSWORD:
                fmt_copy(editor->password, sizeof(editor->password), value);
                editor->password_set = value[0] != '\0';
                break;
            default:
                break;
            }
            editor->dirty = 1;
            editor->field = state->text.field;
        }
        break;
    case UI_EVT_PANE_INFO:
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            UiPaneState *pane = &state->panes[event->pane];
            pane->free_known = event->total_known;
            fmt_size(pane->free_text, sizeof(pane->free_text), event->bytes,
                     event->total_known);
        }
        break;
    case UI_EVT_REMOTE_PERM:
        if (event->pane >= 0 && event->pane < UI_PANE_COUNT) {
            UiPaneState *pane = &state->panes[event->pane];
            pane->perm_known = event->perm_known;
            pane->perm_mask = event->perm_mask;
            if (state->screen == UI_SCREEN_ACTIONS &&
                state->active_pane == (UiPane)event->pane) {
                /* U10/R13: the answer re-gates the open ledger but must not
                 * move the user's cursor off the row they chose. */
                UiAction keep = (UiAction)state->actions.selected;
                int had = state->actions.visible_count > 0;
                ui_actions_prepare(state);
                if (had && keep < UI_ACTION_COUNT &&
                    state->actions.enabled[keep]) {
                    state->actions.selected = (int)keep;
                    actions_reveal(&state->actions);
                }
            }
        }
        break;
    case UI_EVT_EDIT_SITE:
        snprintf(state->editor.name, sizeof(state->editor.name), "%s",
                 event->edit_site.name);
        snprintf(state->editor.host, sizeof(state->editor.host), "%s",
                 event->edit_site.host);
        state->editor.port = event->edit_site.port;
        state->editor.anonymous = event->edit_site.anonymous;
        snprintf(state->editor.username, sizeof(state->editor.username), "%s",
                 event->edit_site.username);
        snprintf(state->editor.password, sizeof(state->editor.password), "%s",
                 event->edit_site.password);
        state->editor.password_set = event->edit_site.password[0] != '\0';
        state->editor.new_site = 0;
        state->editor.dirty = 0;
        state->editor.error[0] = '\0';
        state->editor.field = UI_FIELD_NAME;
        break;
    case UI_EVT_IME_UNAVAILABLE:
        if (state->text.field == UI_FIELD_ARCHIVE_PASSWORD &&
            state->screen != UI_SCREEN_PASSWORD) {
            state->text.open = 0;
            break;
        }
        if (state->text.field == UI_FIELD_TEXTEDIT_LINE ||
            state->text.field == UI_FIELD_TEXTEDIT_TERM ||
            state->text.field == UI_FIELD_TEXTEDIT_REPLACEMENT) {
            /* R7/R35: the line or field stays unchanged and the dock names
             * the missing system surface. The find card carries its own
             * footer because the shared notice is not drawn over a card. */
            state->text.open = 0;
            state->text.unavailable = 1;
            state->texteditor.message[0] = '\0';
            texteditor_message(&state->texteditor,
                               "TEXT ENTRY UNAVAILABLE");
            if (state->screen == UI_SCREEN_CONFIRM)
                snprintf(state->confirm.warning,
                         sizeof(state->confirm.warning),
                         "TEXT ENTRY UNAVAILABLE");
            break;
        }
        if (state->screen == UI_SCREEN_PASSWORD &&
            state->text.field == UI_FIELD_ARCHIVE_PASSWORD) {
            /* R25: the read stays paused and no extraction starts; the card
             * footer names the missing system surface. */
            state->text.open = 0;
            state->text.unavailable = 1;
            state->password.ime_open = 0;
            state->password.error_kind = UI_PASSWORD_ERROR_IME_UNAVAILABLE;
            fmt_copy(state->password.error, sizeof(state->password.error),
                     "TEXT ENTRY UNAVAILABLE");
            break;
        }
        state->text.open = 0;
        state->text.unavailable = 1;
        state->pending_action_valid = 0;
        break;
    case UI_EVT_SITE_SAVED:
        if (event->ok) {
            state->editor.dirty = 0;
            state->editor.error[0] = '\0';
        } else {
            fmt_copy(state->editor.error, sizeof(state->editor.error), event->text);
        }
        break;
    case UI_EVT_SITES:
        state->sites.save_unavailable = event->save_unavailable;
        if (event->ok) {
            state->sites.login_failed = 0;
        } else {
            state->sites.connecting = 0;
            state->sites.connect_from_sites = 0;
            state->sites.login_failed = 1;
            fmt_copy(state->sites.reply, sizeof(state->sites.reply), event->text);
        }
        if (event->site_rows != NULL) {
            int count = event->site_count;
            if (count < 0)
                count = 0;
            if (count > UI_SITES_MAX)
                count = UI_SITES_MAX;
            state->sites.count = count;
            for (int i = 0; i < count; ++i)
                state->sites.rows[i] = event->site_rows[i];
        } else if (event->value > 0) {
            state->sites.count = event->value;
        }
        if (state->sites.selected >= state->sites.count)
            state->sites.selected = state->sites.count > 0
                                        ? state->sites.count - 1
                                        : 0;
        if (state->sites.first > state->sites.selected)
            state->sites.first = state->sites.selected;
        if (state->sites.count > UI_SITES_VISIBLE &&
            state->sites.selected >=
                state->sites.first + UI_SITES_VISIBLE)
            state->sites.first =
                state->sites.selected - UI_SITES_VISIBLE + 1;
        break;
    default:
        break;
    }

    /* U6/R10: a post-download snapshot waits for the workspace. */
    if (state->install.pending && state->install.valid &&
        state->screen == UI_SCREEN_WORKSPACE) {
        state->install.pending = 0;
        install_open_card(state);
    }
    if (state->install.error_pending && state->screen == UI_SCREEN_WORKSPACE) {
        state->install.error_pending = 0;
        open_confirm(state, UI_CONFIRM_INSTALL_REFUSAL);
        fmt_copy(state->confirm.context, sizeof(state->confirm.context),
                 state->install.error);
    }

    /* U7/R12: the editor holds the console while it is dirty or the system
     * dialog is open. One latch command per transition; the worker folds it
     * into its one power predicate (D126-D128). The same helper runs when the
     * app adopts a window outside a feed, so a worker-driven dirty state
     * takes the hold without waiting for a key. */
    {
        UiCommand hold;
        int hold_before = state->texteditor.hold;
        if (ui_state_texteditor_hold(state, &hold)) {
            if (count < max)
                out[count++] = hold;
            else
                state->texteditor.hold = hold_before;
        }
    }

    return count;
}

int ui_state_texteditor_hold(UiState *state, UiCommand *out)
{
    int editor_live;
    int want;

    if (state == NULL || out == NULL)
        return 0;
    editor_live = state->texteditor.state == UI_TEXTEDITOR_OPEN ||
                  state->texteditor.state == UI_TEXTEDITOR_SAVING ||
                  state->texteditor.state == UI_TEXTEDITOR_SESSION_LOST;
    want = editor_live && (state->texteditor.dirty || state->text.open);
    if (want == state->texteditor.hold)
        return 0;
    state->texteditor.hold = want;
    memset(out, 0, sizeof(*out));
    out->type = UI_CMD_TEXTEDIT_HOLD;
    out->value = want;
    return 1;
}
