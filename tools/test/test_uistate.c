/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"
#include "core/listing.h"
#include "core/uistate.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static UiState s_state;
static UiMark s_local_marks[16];
static UiMark s_remote_marks[16];
static UiMark s_local_right_marks[16];
static UiCommand s_commands[8];
static int s_command_count;

static UiRow s_local_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "folder", .type = UI_ROW_DIR},
    {.name = "A.TXT", .type = UI_ROW_FILE, .size = 10, .size_known = 1},
};

static UiRow s_local_right_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "RIGHTDIR", .type = UI_ROW_DIR},
    {.name = "C.TXT", .type = UI_ROW_FILE, .size = 7, .size_known = 1},
};

static UiRow s_remote_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "REMOTE", .type = UI_ROW_DIR},
    {.name = "B.BIN", .type = UI_ROW_FILE, .size = 5, .size_known = 1},
};

static UiRow s_volume_rows[] = {
    {.name = "ux0:", .type = UI_ROW_VOLUME},
    {.name = "ur0:", .type = UI_ROW_VOLUME},
};

static UiRow s_empty_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
};

static UiRow s_readonly_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "EBOOT.BIN", .type = UI_ROW_FILE, .size = 10, .size_known = 1},
};

static UiRow s_remote_unsafe_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "UX0:", .type = UI_ROW_DIR, .unsafe = 1},
};

static UiRow s_unsafe_file_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "A/B", .type = UI_ROW_FILE, .size = 1, .size_known = 1,
     .unsafe = 1},
    {.name = "NEXT.TXT", .type = UI_ROW_FILE, .size = 2, .size_known = 1},
};

static UiRow s_package_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "GAME.VPK", .type = UI_ROW_FILE, .size = 1000, .size_known = 1},
    {.name = "GAME.PKG", .type = UI_ROW_FILE, .size = 2000, .size_known = 1},
};

/* U10: the archive rows. GAME.ZIP is the cursor archive in these tests; A.TXT
 * is the non-archive beside it, and FOLDER is a directory source. */
static UiRow s_archive_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "A.TXT", .type = UI_ROW_FILE, .size = 10, .size_known = 1},
    {.name = "GAME.ZIP", .type = UI_ROW_FILE, .size = 303202, .size_known = 1},
    {.name = "PACKAGE.VPK", .type = UI_ROW_FILE, .size = 1000,
     .size_known = 1},
    {.name = "FOLDER", .type = UI_ROW_DIR},
};

/* M55/R1: a disc image is a listable archive; the .pkg beside it is not. */
static UiRow s_disc_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "DISC.ISO", .type = UI_ROW_FILE, .size = 700, .size_known = 1},
    {.name = "GAME.PKG", .type = UI_ROW_FILE, .size = 2000, .size_known = 1},
};

static UiRow s_many_rows[15];
static UiRow s_forty_rows[40];

static UiPreviewEntry s_preview_entries[4];

static UiConfirmItem s_confirm_items[12];

static void reset(void)
{
    memset(&s_state, 0, sizeof(s_state));
    memset(s_local_marks, 0, sizeof(s_local_marks));
    memset(s_remote_marks, 0, sizeof(s_remote_marks));
    memset(s_local_right_marks, 0, sizeof(s_local_right_marks));
    memset(s_commands, 0, sizeof(s_commands));
    s_command_count = 0;

    UiMark *marks[UI_PANE_COUNT] = {s_local_marks, s_remote_marks,
                                    s_local_right_marks};
    int caps[UI_PANE_COUNT] = {16, 16, 16};
    ui_state_init(&s_state, marks, caps);
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data");
    snprintf(s_state.panes[UI_PANE_LOCAL_RIGHT].path,
             sizeof(s_state.panes[UI_PANE_LOCAL_RIGHT].path), "ur0:data");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_local_rows, 3, 0);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_remote_rows, 3, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_local_right_rows, 3,
                      0);
    s_state.panes[UI_PANE_REMOTE].connected = 1;
}

static void set_focus_for_test(UiState *state, UiFocus focus)
{
    state->focus = focus;
    state->dock.focused = focus == UI_FOCUS_DOCK;
}

static int send_key(UiKey key)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_KEY;
    event.key = key;
    s_command_count = ui_state_handle(&s_state, &event, s_commands, 8);
    return s_command_count;
}

static int send_event(UiStateEvent *event)
{
    s_command_count = ui_state_handle(&s_state, event, s_commands, 8);
    return s_command_count;
}

static int send_stick(int step)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_STICK;
    event.stick_y = step;
    return send_event(&event);
}

static UiCommand *command(UiCommandType type)
{
    for (int i = 0; i < s_command_count; ++i) {
        if (s_commands[i].type == type)
            return &s_commands[i];
    }
    return NULL;
}

static int mark_count(UiPane pane)
{
    return ui_state_mark_count(&s_state, pane);
}

static int visible_has(UiAction action)
{
    for (int i = 0; i < s_state.actions.visible_count; ++i) {
        if (s_state.actions.visible[i] == (int)action)
            return 1;
    }
    return 0;
}

static void set_archive_rows(const char *path)
{
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "%s", path);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_archive_rows,
                      (int)(sizeof(s_archive_rows) / sizeof(s_archive_rows[0])),
                      0);
}

/* One in-folder marked set, as Square leaves it: the facts are frozen with the
 * path and the pane total is recomputed the way the reducer does. */
static void set_local_marks(const char *first, uint8_t first_type,
                            uint64_t first_size, const char *second,
                            uint8_t second_type, uint64_t second_size)
{
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    pane->mark_count = 2;
    memset(s_local_marks, 0, sizeof(s_local_marks));
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "%s", first);
    s_local_marks[0].type = first_type;
    s_local_marks[0].size = first_size;
    s_local_marks[0].size_known = 1;
    snprintf(s_local_marks[1].path.text, sizeof(s_local_marks[1].path.text),
             "%s", second);
    s_local_marks[1].type = second_type;
    s_local_marks[1].size = second_size;
    s_local_marks[1].size_known = 1;
    pane->marked_bytes = first_size + second_size;
    pane->marked_bytes_known = 1;
}

static void set_preview_entries(const int *flat_index, int count)
{
    UiPreviewPayload payload;
    memset(s_preview_entries, 0, sizeof(s_preview_entries));
    for (int i = 0; i < count && i < 4; ++i) {
        snprintf(s_preview_entries[i].name, sizeof(s_preview_entries[i].name),
                 "DOCS/ENTRY%d.TXT", i);
        s_preview_entries[i].size = 100;
        s_preview_entries[i].size_known = 1;
        s_preview_entries[i].flat_index = flat_index[i];
    }
    memset(&payload, 0, sizeof(payload));
    payload.entries = s_preview_entries;
    payload.entry_count = count;
    payload.entry_total = count;
    ui_state_set_preview_payload(&s_state, &payload);
    s_state.preview.entry_count = count;
}

static void test_workspace_nav(void)
{
    reset();
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);

    send_key(UI_KEY_DOWN);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 1);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);
    /* No transfer: the last row wraps instead of entering the dock. */
    send_key(UI_KEY_DOWN);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);
    CHECK(s_state.dock.focused == 0);

    s_state.dock.active = 1;
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.dock.focused == 1);
    CHECK(s_state.focus == UI_FOCUS_DOCK);
    send_key(UI_KEY_UP);
    CHECK(s_state.dock.focused == 0);
    CHECK(s_state.focus == UI_FOCUS_LIST);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);

    s_state.dock.focused = 1;
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.dock.focused == 0);
    CHECK(s_state.focus == UI_FOCUS_LIST);

    s_state.dock.active = 1;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.dock.focused == 1);
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(s_state.dock.focused == 0);
    CHECK(s_state.focus == UI_FOCUS_LIST);
    send_key(UI_KEY_L1);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
}

static void test_stick_selection(void)
{
    reset();
    for (int i = 0; i < 15; ++i)
        snprintf(s_many_rows[i].name, sizeof(s_many_rows[i].name), "F%02d", i);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_many_rows, 15, 0);

    /* U4/R7: one row per tilt, whatever the deflection. */
    send_stick(1);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 1);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 0);

    send_stick(5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 0);

    send_stick(5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 3);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 0);

    send_stick(-5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 0);
}

static void test_stick_clamp(void)
{
    reset();
    for (int i = 0; i < 40; ++i)
        snprintf(s_forty_rows[i].name, sizeof(s_forty_rows[i].name), "F%02d",
                 i);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_forty_rows, 40, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 38;
    s_state.panes[UI_PANE_LOCAL].scroll = 29;

    /* The list clamps at the ends; only the d-pad wraps. */
    send_stick(5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 39);
    send_stick(5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 39);

    send_stick(-5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 38);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    s_state.panes[UI_PANE_LOCAL].scroll = 0;
    send_stick(-5);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);

    /* Up on the first row wraps to the last; Down on the last wraps back. */
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    s_state.panes[UI_PANE_LOCAL].scroll = 0;
    send_key(UI_KEY_UP);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 39);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 31);

    send_key(UI_KEY_DOWN);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 0);
}

static void test_dock_entry(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;

    /* With no transfer, Down on the last row wraps and never enters the
     * dock. */
    send_key(UI_KEY_DOWN);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);
    CHECK(s_state.focus == UI_FOCUS_LIST);
    CHECK(s_state.dock.focused == 0);

    /* A network transfer reserves the dock entry. */
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.dock.active = 1;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_DOCK);
    CHECK(s_state.dock.focused == 1);
    send_key(UI_KEY_UP);
    CHECK(s_state.focus == UI_FOCUS_LIST);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);

    /* A local job does too, while the network lane is idle. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.local_dock.active = 1;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_DOCK);

    /* A queued item in either lane keeps the dock focusable. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.dock.queued = 1;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_DOCK);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.local_dock.queued = 2;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_DOCK);

    /* The worker's batch position is the queue depth the dock reads: a
     * three-item batch starts with two items still queued. */
    reset();
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.direction = XFER_DIR_DOWNLOAD;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 3;
    snprintf(event.text, sizeof(event.text), "ONE.BIN");
    send_event(&event);
    CHECK(s_state.dock.active == 1);
    CHECK(s_state.dock.queued == 2);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.item_index = 3;
    event.item_total = 3;
    send_event(&event);
    CHECK(s_state.dock.active == 0);
    CHECK(s_state.dock.queued == 0);

    /* A cancel kills the queue with the item, so the dock stops taking the
     * Down entry (R24). */
    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.direction = XFER_DIR_DOWNLOAD;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 3;
    snprintf(event.text, sizeof(event.text), "ONE.BIN");
    send_event(&event);
    CHECK(s_state.dock.queued == 2);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_CANCELLED;
    event.direction = XFER_DIR_DOWNLOAD;
    event.direction_known = 1;
    send_event(&event);
    CHECK(s_state.dock.active == 0);
    CHECK(s_state.dock.queued == 0);
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_LIST);

    /* A terminal that arrives after the session died must not re-arm the
     * dock from the dropped queue's last position. */
    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.direction = XFER_DIR_DOWNLOAD;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 3;
    snprintf(event.text, sizeof(event.text), "ONE.BIN");
    send_event(&event);
    CHECK(s_state.dock.queued == 2);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONNECTION LOST");
    send_event(&event);
    CHECK(s_state.dock.queued == 0);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_FAILED;
    event.item_index = 1;
    event.item_total = 3;
    snprintf(event.text, sizeof(event.text), "CONNECTION LOST");
    send_event(&event);
    CHECK(s_state.dock.active == 0);
    CHECK(s_state.dock.queued == 0);
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_LIST);

    /* A finished local item with another behind it is queued, not active:
     * the dock still takes the Down entry. */
    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.direction = XFER_DIR_LOCAL_COPY;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 2;
    snprintf(event.text, sizeof(event.text), "ONE.TXT");
    send_event(&event);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.direction = XFER_DIR_LOCAL_COPY;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 2;
    send_event(&event);
    CHECK(s_state.local_dock.active == 0);
    CHECK(s_state.local_dock.queued == 1);
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.focus == UI_FOCUS_DOCK);
}

static void test_marks(void)
{
    reset();
    send_key(UI_KEY_DOWN); /* folder */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    CHECK(ui_state_is_marked(&s_state, UI_PANE_LOCAL, "ux0:data/folder"));

    send_key(UI_KEY_DOWN); /* file */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL].marked_bytes == 10);
    CHECK(s_state.panes[UI_PANE_LOCAL].marked_bytes_known == 1);

    /* K3: a marked set is sent from the ACTIONS ledger, never by Cross. One
     * command per mark, stamped as one batch so the worker can build one plan
     * (R1, U5). */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 1);
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_RUN_ACTION);
    CHECK(s_commands[0].action == UI_ACTION_UPLOAD);
    CHECK(strcmp(s_commands[0].path, "ux0:data/folder") == 0);
    CHECK(s_commands[0].source_type == UI_ROW_DIR);
    CHECK(s_commands[0].batch_total == 2 && s_commands[0].batch_last == 0);
    CHECK(s_commands[1].batch_total == 2 && s_commands[1].batch_last == 1);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* Cross is OPEN now: the cursor's file gets a card and no command. */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(command(UI_CMD_TRANSFER) == NULL);
    send_key(UI_KEY_CIRCLE);

    /* Drop the folder mark and upload the file alone. */
    send_key(UI_KEY_UP);
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 1);
    CHECK(s_commands[0].type == UI_CMD_RUN_ACTION);
    CHECK(s_commands[0].action == UI_ACTION_UPLOAD);
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(s_commands[0].batch_total == 1);
    CHECK(s_commands[0].total == 10 && s_commands[0].total_known == 1);
    CHECK(strcmp(s_commands[0].path2, "/") == 0);

    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
    send_key(UI_KEY_L1);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    /* R15/D166: a reload of the same folder keeps the set; a move to another
     * folder drops it the moment the new listing begins. */
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data");
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/sub");
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ur0:");
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_local_rows, 3, 0);
    /* The cleared set no longer arms the ledger: with the cursor on "..",
     * DELETE reads NO SELECTION. */
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "NO SELECTION") == 0);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_BATCH_DONE;
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    send_key(UI_KEY_R1);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
    CHECK(ui_state_is_marked(&s_state, UI_PANE_REMOTE, "/B.BIN"));

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL LOST");
    send_event(&event);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);

    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RECONNECT) != NULL);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 0);
}

/* U1/R1-R3: a batch terminal clears the marks of the operation that used
 * them and the clipboard set a paste consumed, and nothing else. The
 * terminal carries its batch id, so a newer batch on the same lane is
 * untouched. */
static void test_clear_at_terminal(void)
{
    UiStateEvent event;

    /* A marked upload clears both panes' marks only on the last item. */
    reset();
    send_key(UI_KEY_DOWN); /* folder */
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_DOWN); /* A.TXT */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 2);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    unsigned upload_id = s_commands[0].batch_id;
    CHECK(upload_id != 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.batch_id = upload_id;
    event.item_index = 1;
    event.item_total = 2;
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 2);

    event.item_index = 2;
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);

    /* A local batch terminal is the other lane's spelling of the same
     * clear. */
    reset();
    set_local_marks("ux0:data/A.TXT", UI_ROW_FILE, 10, "ux0:data/folder",
                    UI_ROW_DIR, 0);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COMPRESS;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    unsigned compress_id = s_commands[0].batch_id;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_BATCH_DONE;
    event.batch_id = compress_id;
    event.item_index = 2;
    event.item_total = 2;
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);

    /* A single-row upload never used the marked set on the other pane. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
    send_key(UI_KEY_L1);
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 1);
    unsigned single_id = s_commands[0].batch_id;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.batch_id = single_id;
    event.item_index = 1;
    event.item_total = 1;
    send_event(&event);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    /* A paste clears its own set at the terminal, not at the emit. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_PASTE;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 1);
    unsigned paste_id = s_commands[0].batch_id;
    CHECK(paste_id != 0);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.batch_id = paste_id;
    event.item_index = 1;
    event.item_total = 1;
    send_event(&event);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);
    CHECK(s_state.clip_count == 0);

    /* A cancelled paste clears too. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_PASTE;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 1);
    unsigned cancel_id = s_commands[0].batch_id;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_CANCELLED;
    event.batch_id = cancel_id;
    send_event(&event);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);

    /* AE1: a paste of a marked set clears those marks at its terminal. */
    reset();
    send_key(UI_KEY_DOWN); /* folder */
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_DOWN); /* A.TXT */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 2);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_PASTE;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    unsigned marked_paste = s_commands[0].batch_id;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.batch_id = marked_paste;
    event.item_index = 1;
    event.item_total = 2;
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 2);
    event.item_index = 2;
    send_event(&event);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);

    /* A COPY armed while the paste runs is a newer generation and stays. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_PASTE;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 1);
    unsigned running_id = s_commands[0].batch_id;
    send_key(UI_KEY_L1);
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(strcmp(s_state.clip_paths[0].text, "ux0:data/folder") == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.batch_id = running_id;
    event.item_index = 1;
    event.item_total = 1;
    send_event(&event);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 1);
    CHECK(strcmp(s_state.clip_paths[0].text, "ux0:data/folder") == 0);
}

/* U2/R4: a lost session leaves no stale row or selection, keeps the dim last
 * path, and offers RECONNECT plus the switch; both reconnect entries carry
 * the path back to the worker. */
static void test_session_lost_reconnect(void)
{
    UiStateEvent event;
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.panes[UI_PANE_REMOTE].scroll = 1;
    snprintf(s_state.panes[UI_PANE_REMOTE].path,
             sizeof(s_state.panes[UI_PANE_REMOTE].path), "/DOCS");

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL LOST");
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].selected == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].scroll == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);
    CHECK(strcmp(s_state.panes[UI_PANE_REMOTE].path, "/DOCS") == 0);

    /* The ledger is exactly the recovery pair. */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 2);
    CHECK(s_state.actions.visible[0] == UI_ACTION_RECONNECT);
    CHECK(s_state.actions.visible[1] == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.selected == UI_ACTION_RECONNECT);
    send_key(UI_KEY_CROSS);
    UiCommand *reconnect = command(UI_CMD_RECONNECT);
    CHECK(reconnect != NULL);
    CHECK(reconnect != NULL && strcmp(reconnect->path, "/DOCS") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 0);
    CHECK(strcmp(s_state.panes[UI_PANE_REMOTE].path, "/DOCS") == 0);

    /* The workspace's own Cross on the lost prompt is the same recovery. */
    reset();
    send_key(UI_KEY_R1);
    snprintf(s_state.panes[UI_PANE_REMOTE].path,
             sizeof(s_state.panes[UI_PANE_REMOTE].path), "/MEDIA");
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL LOST");
    send_event(&event);
    send_key(UI_KEY_CROSS);
    reconnect = command(UI_CMD_RECONNECT);
    CHECK(reconnect != NULL);
    CHECK(reconnect != NULL && strcmp(reconnect->path, "/MEDIA") == 0);
}

/* U3/R5-R6: L1/R1 name a side, the d-pad enters and leaves folders, and each
 * folder restores its own cursor. */
static void test_pane_keys_and_cursor_memory(void)
{
    UiStateEvent event;
    UiRow child_rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "ROW", .type = UI_ROW_FILE, .size = 4, .size_known = 1},
        {.name = "TAIL.TXT", .type = UI_ROW_FILE, .size = 5, .size_known = 1},
    };

    /* Absolute pane keys; a repeat is a no-op. */
    reset();
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
    send_key(UI_KEY_L1);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    send_key(UI_KEY_L1);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
    CHECK(s_command_count == 0);

    /* Right enters a folder; a file has no right. Left is the parent. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder */
    send_key(UI_KEY_RIGHT);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL &&
          strcmp(command(UI_CMD_OPEN_PATH)->path, "ux0:data/folder") == 0);
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_RIGHT);
    CHECK(s_command_count == 0);
    reset();
    send_key(UI_KEY_LEFT);
    CHECK(command(UI_CMD_GO_PARENT) != NULL);

    /* Enter the folder, move to ROW, leave: the parent lands on the folder
     * row, and the child restores ROW on the next entry. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder */
    send_key(UI_KEY_RIGHT);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/folder");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, child_rows, 3, 0);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_END;
    event.pane = UI_PANE_LOCAL;
    event.ok = 1;
    send_event(&event);
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* ROW */
    send_key(UI_KEY_LEFT);
    CHECK(command(UI_CMD_GO_PARENT) != NULL);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_local_rows, 3, 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 1); /* the folder row */

    send_key(UI_KEY_RIGHT);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/folder");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, child_rows, 3, 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 1); /* ROW restored */

    /* Nine folders fill the eight slots and evict the oldest. */
    reset();
    for (int i = 0; i < 9; ++i) {
        char path[32];
        snprintf(path, sizeof(path), "ux0:data/F%d", i);
        snprintf(s_state.panes[UI_PANE_LOCAL].path,
                 sizeof(s_state.panes[UI_PANE_LOCAL].path), "%s", path);
        s_state.panes[UI_PANE_LOCAL].rows = child_rows;
        s_state.panes[UI_PANE_LOCAL].row_count = 3;
        s_state.panes[UI_PANE_LOCAL].selected = 1;
        send_key(UI_KEY_LEFT);
        memset(&event, 0, sizeof(event));
        event.kind = UI_EVT_LISTING_BEGIN;
        event.pane = UI_PANE_LOCAL;
        snprintf(event.path, sizeof(event.path), "ux0:data");
        send_event(&event);
        ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_local_rows, 3, 0);
    }
    /* F0 is gone; F8, the most recent, restores. */
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data");
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/F0");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, child_rows, 3, 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data");
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/F8");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, child_rows, 3, 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 1);
}

/* U10/R13: ACTIONS opens the lazy probe only on a connected remote folder
 * whose permissions are unknown, and the answer re-prepares the open ledger. */
static void test_probe_on_actions(void)
{
    UiStateEvent event;

    reset();
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(command(UI_CMD_PROBE_WRITE) != NULL);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = LISTING_PERM_WRITES;
    send_key(UI_KEY_TRIANGLE);
    CHECK(command(UI_CMD_PROBE_WRITE) == NULL);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(command(UI_CMD_PROBE_WRITE) == NULL);

    /* The answer lands while ACTIONS is open and re-gates the rows. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_REMOTE_PERM;
    event.pane = UI_PANE_REMOTE;
    event.perm_known = 1;
    event.perm_mask = LISTING_PERM_MKDIR;
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "READ ONLY") == 0);

    /* The answer must not move the cursor off the row the user chose. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    send_key(UI_KEY_TRIANGLE);
    for (int i = 0;
         i < 12 && s_state.actions.selected != UI_ACTION_NEW_FOLDER; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_NEW_FOLDER);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_REMOTE_PERM;
    event.pane = UI_PANE_REMOTE;
    event.perm_known = 1;
    event.perm_mask = LISTING_PERM_MKDIR;
    send_event(&event);
    CHECK(s_state.actions.selected == UI_ACTION_NEW_FOLDER);
}

/* U11/R14: a bind failure keeps its reason and focuses the port; a
 * successful start or a port change clears the line. */
static void test_server_bind_failure(void)
{
    UiStateEvent event;
    reset();
    s_state.server.focus_start = 1;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SERVER_STATE;
    event.value = UI_SERVER_OFF;
    event.port = 1337;
    event.focus = UI_SERVER_FOCUS_PORT;
    snprintf(event.text, sizeof(event.text),
             "PORT 1337 BUSY - ANOTHER SERVER MAY USE IT");
    send_event(&event);
    CHECK(s_state.server.run == UI_SERVER_OFF);
    CHECK(strstr(s_state.server.error, "BUSY") != NULL);
    CHECK(s_state.server.focus_start == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SERVER_STATE;
    event.value = UI_SERVER_ON;
    event.port = 1337;
    send_event(&event);
    CHECK(s_state.server.run == UI_SERVER_ON);
    CHECK(s_state.server.error[0] == '\0');

    /* A no-network failure moves START back into focus, even after a bind
     * failure left the port focused. */
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SERVER_STATE;
    event.value = UI_SERVER_OFF;
    event.port = 1337;
    event.focus = UI_SERVER_FOCUS_PORT;
    snprintf(event.text, sizeof(event.text),
             "PORT 1337 BUSY - ANOTHER SERVER MAY USE IT");
    send_event(&event);
    CHECK(s_state.server.focus_start == 0);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SERVER_STATE;
    event.value = UI_SERVER_OFF;
    event.port = 1337;
    event.focus = UI_SERVER_FOCUS_START;
    snprintf(event.text, sizeof(event.text),
             "NO NETWORK - CONNECT TO WI-FI");
    send_event(&event);
    CHECK(strstr(s_state.server.error, "NO NETWORK") != NULL);
    CHECK(s_state.server.focus_start == 1);

    /* A port change clears the old reason. */
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SERVER_STATE;
    event.value = UI_SERVER_OFF;
    event.port = 1338;
    send_event(&event);
    CHECK(s_state.server.error[0] == '\0');
}

static void test_open_and_parent(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_CROSS);
    UiCommand *open = command(UI_CMD_OPEN_PATH);
    CHECK(open != NULL);
    CHECK(strcmp(open->path, "ux0:data/folder") == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].loading == 1);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL].pending_path,
                 "ux0:data/folder") == 0);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(strcmp(s_state.preview.name, "A.TXT") == 0);
    CHECK(strcmp(s_state.preview.path, "ux0:data/A.TXT") == 0);
    CHECK(command(UI_CMD_TRANSFER) == NULL);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    send_key(UI_KEY_CIRCLE);

    /* The ACTIONS UPLOAD row carries the transfer Cross used to start. */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    UiCommand *transfer = command(UI_CMD_RUN_ACTION);
    CHECK(transfer != NULL);
    if (transfer != NULL) {
        CHECK(transfer->action == UI_ACTION_UPLOAD);
        CHECK(transfer->total == 10 && transfer->total_known == 1);
        CHECK(strcmp(transfer->path, "ux0:data/A.TXT") == 0);
        CHECK(strcmp(transfer->path2, "/") == 0);
    }

    reset();
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_GO_PARENT) != NULL);

    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:");
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_GO_PARENT) != NULL);

    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_GO_PARENT) == NULL);
    CHECK(strcmp(s_state.status, "AT ROOT") == 0);

    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_GO_PARENT) == NULL);
    CHECK(strcmp(s_state.status, "AT ROOT") == 0);

    reset();
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_TRANSFER) == NULL);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD], "NOT CONNECTED") ==
          0);
    send_key(UI_KEY_CIRCLE);

    reset();
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_TRANSFER) == NULL);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "NOT CONNECTED") == 0);
}

/* R1/K2/K3: Cross on a file opens the card and never sends; Cross on a
 * directory still opens it and leaves no card (AE5). Circle returns input to
 * the pane without changing its path, cursor, or marks. */
static void test_preview_open_and_close(void)
{
    reset();
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 2; /* A.TXT */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(s_state.preview.pane == UI_PANE_LOCAL);
    CHECK(strcmp(s_state.preview.name, "A.TXT") == 0);
    CHECK(strcmp(s_state.preview.path, "ux0:data/A.TXT") == 0);
    CHECK(strcmp(s_state.preview.folder, "ux0:data") == 0);
    CHECK(s_state.preview.type == UI_ROW_FILE);
    CHECK(s_state.preview.size == 10 && s_state.preview.size_known == 1);
    CHECK(s_command_count == 1);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(s_state.status[0] == '\0');

    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);
    CHECK(strcmp(command(UI_CMD_PREVIEW_CANCEL)->path, "ux0:data/A.TXT") == 0);
    CHECK(pane->selected == 2);
    CHECK(strcmp(pane->path, "ux0:data") == 0);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    /* AE5: a directory opens and the card stays closed. */
    pane->selected = 1;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL);
    CHECK(pane->loading == 1);
}

/* R24/AE7: a package row's Cross is the install refusal, never a read. PREVIEW
 * is the supported way into its card. */
/* R14/KTD12: CANCEL is first; PREVIEW releases the fetch and Circle cancels
 * the pending preview without closing the card. */
static void test_preview_size_confirm(void)
{
    UiStateEvent event;

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_CROSS);

    memset(s_confirm_items, 0, sizeof(s_confirm_items));
    s_confirm_items[0].name = "A.TXT";
    s_confirm_items[0].size = 6u * 1024u * 1024u;
    s_confirm_items[0].size_known = 1;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_PREVIEW_SIZE;
    event.pane = UI_PANE_LOCAL;
    event.items = s_confirm_items;
    event.item_count = 1;
    send_event(&event);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_PREVIEW_SIZE);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_PREVIEW);
    CHECK(s_state.confirm.choice_focus == 0);

    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_PREVIEW_FETCH) != NULL);
    CHECK(command(UI_CMD_PREVIEW_FETCH)->total == 6u * 1024u * 1024u);
    CHECK(command(UI_CMD_PREVIEW_FETCH)->total_known == 1);
    CHECK(strcmp(command(UI_CMD_PREVIEW_FETCH)->path, "ux0:data/A.TXT") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_PREVIEW_SIZE;
    event.pane = UI_PANE_LOCAL;
    event.items = s_confirm_items;
    event.item_count = 1;
    send_event(&event);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
}

static void test_install_cross(void)
{
    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_package_rows, 3, 0);
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];

    /* R1: Cross on a local .vpk asks for the snapshot and opens no card. */
    pane->selected = 1; /* GAME.VPK */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.confirm.kind == UI_CONFIRM_NONE);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    UiCommand *preflight = command(UI_CMD_INSTALL_PREFLIGHT);
    CHECK(preflight != NULL);
    if (preflight != NULL) {
        CHECK(strcmp(preflight->path, "ux0:data/GAME.VPK") == 0);
        CHECK(preflight->batch_total == 1);
        CHECK(preflight->batch_last == 1);
    }

    /* R9: .pkg keeps the one-CLOSE refusal and starts nothing. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_package_rows, 3, 0);
    pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 2; /* GAME.PKG */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_INSTALL_REFUSAL);
    CHECK(s_state.confirm.choice_count == 1);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CLOSE);
    CHECK(strcmp(s_state.confirm.context, "ux0:data/GAME.PKG") == 0);
    CHECK(command(UI_CMD_INSTALL_PREFLIGHT) == NULL);

    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.confirm.kind == UI_CONFIRM_NONE);
    CHECK(s_command_count == 0);
}

static UiRow s_install_rows[] = {
    {.name = "..", .type = UI_ROW_UP},
    {.name = "GAME.VPK", .type = UI_ROW_FILE, .size = 1000,
     .size_known = 1},
    {.name = "OTHER.VPK", .type = UI_ROW_FILE, .size = 2000,
     .size_known = 1},
    {.name = "A.TXT", .type = UI_ROW_FILE, .size = 10, .size_known = 1},
};

static void mark_vpk(int index, const char *path)
{
    snprintf(s_local_marks[index].path.text,
             sizeof(s_local_marks[index].path.text), "%s", path);
    s_local_marks[index].type = UI_ROW_FILE;
    s_local_marks[index].size = 1000;
    s_local_marks[index].size_known = 1;
}

static void test_remote_install_intent(void)
{
    /* R10: Cross on a remote VPK is a download with the install flag. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_package_rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* GAME.VPK */
    send_key(UI_KEY_CROSS);
    UiCommand *run = command(UI_CMD_RUN_ACTION);
    CHECK(run != NULL);
    if (run != NULL) {
        CHECK(run->action == UI_ACTION_DOWNLOAD);
        CHECK(run->install_intent == 1);
        CHECK(strcmp(run->path, "/GAME.VPK") == 0);
    }

    /* The ACTIONS INSTALL row carries the same intent. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_package_rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_INSTALL;
    send_key(UI_KEY_CROSS);
    run = command(UI_CMD_RUN_ACTION);
    CHECK(run != NULL);
    if (run != NULL) {
        CHECK(run->action == UI_ACTION_DOWNLOAD);
        CHECK(run->install_intent == 1);
    }

    /* A plain DOWNLOAD sets no intent. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_package_rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DOWNLOAD;
    send_key(UI_KEY_CROSS);
    run = command(UI_CMD_RUN_ACTION);
    CHECK(run != NULL);
    if (run != NULL) {
        CHECK(run->action == UI_ACTION_DOWNLOAD);
        CHECK(run->install_intent == 0);
    }

    /* A marked remote set never offers INSTALL ALL (R44). */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_package_rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].mark_count = 2;
    s_state.panes[UI_PANE_REMOTE].marks[0].type = UI_ROW_FILE;
    snprintf(s_state.panes[UI_PANE_REMOTE].marks[0].path.text,
             sizeof(s_state.panes[UI_PANE_REMOTE].marks[0].path.text),
             "/GAME.VPK");
    s_state.panes[UI_PANE_REMOTE].marks[1].type = UI_ROW_FILE;
    snprintf(s_state.panes[UI_PANE_REMOTE].marks[1].path.text,
             sizeof(s_state.panes[UI_PANE_REMOTE].marks[1].path.text),
             "/OTHER.VPK");
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_INSTALL_ALL));

    /* Circle on the card cancels the pending snapshot. */
    reset();
    InstallInfo item;
    memset(&item, 0, sizeof(item));
    snprintf(item.source, sizeof(item.source), "ux0:data/GAME.VPK");
    item.state = INSTALL_STATE_NEW;
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 1;
    event.install_count = 1;
    event.install_items = &item;
    send_event(&event);
    CHECK(s_state.confirm.kind == UI_CONFIRM_INSTALL);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_INSTALL_CANCEL) != NULL);
}

static void test_package_preview(void)
{
    /* R9: the .pkg contents card stays reachable from ACTIONS PREVIEW even
     * though Cross on the row is the narrower install refusal. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_package_rows, 3, 0);
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 2; /* GAME.PKG */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_PREVIEW;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_PACKAGE_UNLISTABLE);
    CHECK(command(UI_CMD_PREVIEW_BEGIN) == NULL);

    /* A .vpk preview still reads its archive listing. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_package_rows, 3, 0);
    pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 1; /* GAME.VPK */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_PREVIEW;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_PREVIEW_BEGIN) != NULL);
}

static void test_install_action_rows(void)
{
    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_install_rows, 4, 0);
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 1; /* GAME.VPK */
    ui_actions_prepare(&s_state);
    CHECK(visible_has(UI_ACTION_INSTALL));
    CHECK(s_state.actions.enabled[UI_ACTION_INSTALL] == 1);
    CHECK(!visible_has(UI_ACTION_INSTALL_ALL));

    pane->selected = 3; /* A.TXT */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_INSTALL] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_INSTALL], "NOT A VPK") == 0);

    /* R37: INSTALL ALL appears only with more than one marked VPK. */
    pane->mark_count = 2;
    mark_vpk(0, "ux0:data/GAME.VPK");
    mark_vpk(1, "ux0:data/OTHER.VPK");
    ui_actions_prepare(&s_state);
    CHECK(visible_has(UI_ACTION_INSTALL_ALL));
    CHECK(s_state.actions.enabled[UI_ACTION_INSTALL_ALL] == 1);
    /* The cursor is not part of the set. */
    CHECK(s_state.actions.enabled[UI_ACTION_INSTALL] == 0);

    pane->mark_count = 1;
    ui_actions_prepare(&s_state);
    CHECK(!visible_has(UI_ACTION_INSTALL_ALL));

    /* R37: a non-VPK mark does not count toward the set. */
    pane->mark_count = 2;
    snprintf(s_local_marks[1].path.text,
             sizeof(s_local_marks[1].path.text), "ux0:data/A.TXT");
    s_local_marks[1].type = UI_ROW_FILE;
    ui_actions_prepare(&s_state);
    CHECK(!visible_has(UI_ACTION_INSTALL_ALL));

    /* R38: more than 32 marked VPKs is refused, not silently dropped. */
    static UiMark many[33];
    memset(many, 0, sizeof(many));
    pane->marks = many;
    pane->mark_cap = 33;
    pane->mark_count = 33;
    for (int i = 0; i < 33; ++i) {
        snprintf(many[i].path.text, sizeof(many[i].path.text),
                 "ux0:data/V%d.VPK", i);
        many[i].type = UI_ROW_FILE;
    }
    ui_actions_prepare(&s_state);
    CHECK(visible_has(UI_ACTION_INSTALL_ALL));
    CHECK(s_state.actions.enabled[UI_ACTION_INSTALL_ALL] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_INSTALL_ALL],
                 "MAX 32 PER BATCH") == 0);
}

static void test_install_card(void)
{
    reset();
    InstallInfo item;
    memset(&item, 0, sizeof(item));
    snprintf(item.title, sizeof(item.title), "Homebrew");
    snprintf(item.title_id, sizeof(item.title_id), "HOMEBREW1");
    snprintf(item.version, sizeof(item.version), "01.00");
    snprintf(item.source, sizeof(item.source), "ux0:data/GAME.VPK");
    item.state = INSTALL_STATE_NEW;
    item.unpacked_size = 4096;
    item.unpacked_known = 1;

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 1;
    event.install_count = 1;
    event.install_items = &item;
    send_event(&event);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_INSTALL);
    CHECK(s_state.confirm.choice_count == 2);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_INSTALL);
    CHECK(s_state.confirm.choice_focus == 0);
    CHECK(strcmp(s_state.confirm.title, "INSTALL PACKAGE") == 0);

    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    UiCommand *install = command(UI_CMD_INSTALL);
    CHECK(install != NULL);
    if (install != NULL)
        CHECK(strcmp(install->path, "ux0:data/GAME.VPK") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* An update chooses UPDATE, and two packages choose INSTALL ALL. */
    reset();
    item.state = INSTALL_STATE_UPDATE;
    snprintf(item.installed_version, sizeof(item.installed_version), "00.90");
    item.installed_version_known = 1;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 1;
    event.install_count = 1;
    event.install_items = &item;
    send_event(&event);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_UPDATE);
    CHECK(strcmp(s_state.confirm.title, "UPDATE PACKAGE") == 0);

    reset();
    InstallInfo batch[2] = {item, item};
    snprintf(batch[1].title, sizeof(batch[1].title), "Second");
    snprintf(batch[1].source, sizeof(batch[1].source), "ux0:data/OTHER.VPK");
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 1;
    event.install_batch = 1;
    event.install_count = 2;
    event.install_items = batch;
    send_event(&event);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_INSTALL_ALL);
    CHECK(strcmp(s_state.confirm.title, "INSTALL 2 PACKAGES") == 0);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_INSTALL) != NULL);
    CHECK(command(UI_CMD_INSTALL)->batch_total == 2);

    /* R9: a refused preflight is the one-CLOSE card. */
    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 0;
    fmt_copy(event.text, sizeof(event.text), "BAD PARAM.SFO");
    send_event(&event);
    CHECK(s_state.confirm.kind == UI_CONFIRM_INSTALL_REFUSAL);
    CHECK(strcmp(s_state.confirm.context, "BAD PARAM.SFO") == 0);

    /* A refusal that lands on an open confirm waits for the workspace instead
     * of overwriting the confirm's return target. */
    reset();
    s_state.screen = UI_SCREEN_CONFIRM;
    s_state.confirm_return = UI_SCREEN_WORKSPACE;
    s_state.confirm.kind = UI_CONFIRM_DELETE;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 0;
    fmt_copy(event.text, sizeof(event.text), "BAD PARAM.SFO");
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(s_state.install.error_pending == 1);

    /* R10: behind SERVER the card waits for the workspace. */
    reset();
    s_state.screen = UI_SCREEN_SERVER;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_INSTALL_INFO;
    event.install_ok = 1;
    event.install_count = 1;
    event.install_items = &item;
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    CHECK(s_state.confirm.kind == UI_CONFIRM_NONE);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_INSTALL);
}

static void test_preview_unsafe_remote(void)
{
    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_unsafe_file_rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* A/B */

    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(strcmp(s_state.preview.name, "A/B") == 0);
    CHECK(strcmp(s_state.preview.path, "/A/B") == 0);
    CHECK(s_command_count == 0);
    CHECK(strstr(s_state.status, "UNSAFE NAME") == NULL);

    send_key(UI_KEY_CIRCLE);
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
    CHECK(strcmp(s_state.status, "UNSAFE NAME") == 0);

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD], "UNSAFE NAME") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 1);
}

/* R5/R6: the card follows the cursor; each move cancels the old binding before
 * the new one is captured (KTD3, R16). */
static void test_preview_follow_cursor(void)
{
    reset();
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 2; /* A.TXT */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_DECODING);

    send_key(UI_KEY_UP);
    CHECK(pane->selected == 1);
    CHECK(s_state.preview.state == UI_PREVIEW_FOLDER);
    CHECK(strcmp(s_state.preview.name, "folder") == 0);
    CHECK(strcmp(s_state.preview.path, "ux0:data/folder") == 0);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_CANCEL);
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(s_commands[1].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(strcmp(s_commands[1].path, "ux0:data/folder") == 0);

    send_key(UI_KEY_DOWN);
    CHECK(pane->selected == 2);
    CHECK(s_state.preview.state == UI_PREVIEW_DECODING);
    CHECK(strcmp(s_state.preview.name, "A.TXT") == 0);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_CANCEL);
    CHECK(strcmp(s_commands[0].path, "ux0:data/folder") == 0);
    CHECK(s_commands[1].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(strcmp(s_commands[1].path, "ux0:data/A.TXT") == 0);

    /* R20: Cross on a folder peek opens the folder and closes the card. */
    send_key(UI_KEY_UP);
    CHECK(s_state.preview.state == UI_PREVIEW_FOLDER);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL);
    CHECK(strcmp(command(UI_CMD_OPEN_PATH)->path, "ux0:data/folder") == 0);
}

/* R10/R21: Circle ascends one archive level and only closes at the archive
 * root; Cross on an archive listing is the descend-or-render request. */
static void test_preview_archive_circle(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);

    s_state.preview.state = UI_PREVIEW_ARCHIVE_SUB;
    s_state.preview.archive_depth = 1;
    s_state.preview.entry_count = 5;
    s_state.preview.entry_selected = 2;

    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.preview.state == UI_PREVIEW_ARCHIVE_ROOT);
    CHECK(s_state.preview.archive_depth == 0);
    CHECK(s_state.preview.entry_selected == 0);
    CHECK(s_command_count == 1);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_BACK);

    /* The archive root closes. */
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);

    /* Cross on the listing asks the owner to descend or render the entry. */
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    s_state.preview.entry_count = 4;
    s_state.preview.entry_selected = 3;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_PREVIEW_ENTRY) != NULL);
    CHECK(command(UI_CMD_PREVIEW_ENTRY)->value == 3);
    CHECK(s_state.preview.state == UI_PREVIEW_ARCHIVE_ROOT);

    /* An entry body ignores Cross and Circle returns to its listing. */
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ENTRY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_ARCHIVE_ENTRY);
    CHECK(s_command_count == 0);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.preview.state == UI_PREVIEW_ARCHIVE_ROOT);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(s_command_count == 0);
}

/* R4: L/R cancels an in-flight preview, switches slots, and re-attaches the
 * card to the new view's cursor. */
static void test_preview_switch_pane(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_CROSS);
    s_state.preview.state = UI_PREVIEW_FETCHING_TEXT;

    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(s_state.preview.state == UI_PREVIEW_DECODING);
    CHECK(s_state.preview.pane == UI_PANE_REMOTE);
    CHECK(strcmp(s_state.preview.path, "/B.BIN") == 0);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_CANCEL);
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(s_commands[1].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(strcmp(s_commands[1].path, "/B.BIN") == 0);

    send_key(UI_KEY_L1);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
    CHECK(s_state.preview.pane == UI_PANE_LOCAL);
    CHECK(strcmp(s_state.preview.path, "ux0:data/A.TXT") == 0);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_CANCEL);
    CHECK(strcmp(s_commands[0].path, "/B.BIN") == 0);
    CHECK(s_commands[1].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(strcmp(s_commands[1].path, "ux0:data/A.TXT") == 0);
}

/* R2/R4: Square is the card's extraction key now, so it never marks behind
 * the card; the three screen keys close the card first. */
static void test_preview_square_and_screen_keys(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);

    /* A card state without the third key consumes Square and toggles no
     * mark. */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(s_command_count == 0);
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 0);

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    send_key(UI_KEY_START);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    send_key(UI_KEY_SELECT);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(s_state.screen == UI_SCREEN_SITES);
}

/* R2/R11: Square on the card carries the archive path and the flat row index
 * (never the drawn name), closes the card, and starts the entry job. A remote
 * card keeps the key and refuses without closing. */
static void test_preview_archive_extract_key(void)
{
    static const UiPreviewState no_key[] = {
        UI_PREVIEW_ARCHIVE_EMPTY, UI_PREVIEW_FOLDER, UI_PREVIEW_REFUSED,
        UI_PREVIEW_FAILURE, UI_PREVIEW_PACKAGE_UNLISTABLE,
        UI_PREVIEW_EMPTY_FOLDER, UI_PREVIEW_UP,
    };
    const int flats[2] = {9, 12};
    UiCommand *c;

    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* GAME.ZIP */
    send_key(UI_KEY_CROSS);
    set_preview_entries(flats, 2);
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    s_state.preview.archive_depth = 0;
    s_state.preview.entry_selected = 1;

    send_key(UI_KEY_SQUARE);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);
    c = command(UI_CMD_ARCHIVE_EXTRACT);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(strcmp(c->path, "ux0:data/GAME.ZIP") == 0);
        CHECK(c->index == 12);
        CHECK(c->value == 0);
        CHECK(c->pane == UI_PANE_LOCAL);
    }
    CHECK(mark_count(UI_PANE_LOCAL) == 0);

    /* A subfolder carries the level the worker must match the index against. */
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    set_preview_entries(flats, 2);
    s_state.preview.state = UI_PREVIEW_ARCHIVE_SUB;
    s_state.preview.archive_depth = 2;
    s_state.preview.entry_selected = 0;
    send_key(UI_KEY_SQUARE);
    c = command(UI_CMD_ARCHIVE_EXTRACT);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->index == 9);
        CHECK(c->value == 2);
    }

    /* An entry render and a listable package are both allowed. */
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    set_preview_entries(flats, 2);
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ENTRY;
    s_state.preview.archive_depth = 1;
    s_state.preview.entry_selected = 1;
    send_key(UI_KEY_SQUARE);
    c = command(UI_CMD_ARCHIVE_EXTRACT);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->index == 12);
        CHECK(c->value == 1);
    }

    /* A listable package is a card state of its own: Cross on its pane row is
     * the install refusal, so the card is bound here from that state. */
    memset(&s_state.preview, 0, sizeof(s_state.preview));
    s_state.preview.pane = UI_PANE_LOCAL;
    s_state.preview.state = UI_PREVIEW_PACKAGE;
    snprintf(s_state.preview.name, sizeof(s_state.preview.name),
             "PACKAGE.VPK");
    snprintf(s_state.preview.path, sizeof(s_state.preview.path),
             "ux0:data/PACKAGE.VPK");
    set_preview_entries(flats, 2);
    s_state.preview.entry_selected = 0;
    send_key(UI_KEY_SQUARE);
    c = command(UI_CMD_ARCHIVE_EXTRACT);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->index == 9);
        CHECK(strcmp(c->path, "ux0:data/PACKAGE.VPK") == 0);
    }

    /* The states without the third key consume Square and toggle no mark. */
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    set_preview_entries(flats, 2);
    for (size_t i = 0; i < sizeof(no_key) / sizeof(no_key[0]); ++i) {
        s_state.preview.state = no_key[i];
        s_state.preview.entry_selected = 0;
        send_key(UI_KEY_SQUARE);
        CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
        CHECK(command(UI_CMD_ARCHIVE_EXTRACT) == NULL);
        CHECK(s_command_count == 0);
    }
    CHECK(mark_count(UI_PANE_LOCAL) == 0);

    /* A stored path longer than the 256-byte drawn name still resolves: the
     * command carries the flat index, not the name. */
    memset(s_preview_entries[0].name, 'X',
           sizeof(s_preview_entries[0].name) - 1);
    s_preview_entries[0].name[sizeof(s_preview_entries[0].name) - 1] = '\0';
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    s_state.preview.entry_selected = 0;
    send_key(UI_KEY_SQUARE);
    c = command(UI_CMD_ARCHIVE_EXTRACT);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->index == 9);
        CHECK(strcmp(c->path, "ux0:data/GAME.ZIP") == 0);
    }

    /* A remote archive card shows the key and refuses with DOWNLOAD FIRST;
     * the card stays open and no mark is toggled. */
    reset();
    send_key(UI_KEY_R1);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_archive_rows, 5, 0);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* GAME.ZIP */
    send_key(UI_KEY_CROSS);
    set_preview_entries(flats, 2);
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    s_state.preview.entry_selected = 1;
    send_key(UI_KEY_SQUARE);
    CHECK(strcmp(s_state.status, "DOWNLOAD FIRST") == 0);
    CHECK(command(UI_CMD_ARCHIVE_EXTRACT) == NULL);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
}

/* R1/R10: the whole-archive row reads the cursor even when a marked set is
 * armed, and every refusal has its own reason. */
static void test_extract_action(void)
{
    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* GAME.ZIP */
    set_local_marks("ux0:data/A.TXT", UI_ROW_FILE, 10, "ux0:data/FOLDER",
                    UI_ROW_DIR, 0);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 1);
    CHECK(strcmp(s_state.actions.extract_path, "ux0:data/GAME.ZIP") == 0);
    /* The ledger's general source follows the marks; EXTRACT does not. */
    CHECK(strcmp(s_state.actions.path, "ux0:data/A.TXT") == 0);

    s_state.actions.selected = UI_ACTION_EXTRACT;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    if (command(UI_CMD_RUN_ACTION) != NULL) {
        CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_EXTRACT);
        CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path,
                     "ux0:data/GAME.ZIP") == 0);
        CHECK(command(UI_CMD_RUN_ACTION)->source_type == UI_ROW_FILE);
    }
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.panes[UI_PANE_LOCAL].mark_count == 2);

    /* M55/R1: a disc image is a listable archive, so EXTRACT is offered for
     * the ISO row; the .pkg beside it stays out (R12). */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_disc_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* DISC.ISO */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 1);
    CHECK(strcmp(s_state.actions.extract_path, "ux0:data/DISC.ISO") == 0);

    s_state.panes[UI_PANE_LOCAL].selected = 2; /* GAME.PKG */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT],
                 "NOT AN ARCHIVE") == 0);

    /* A non-archive file, a folder, and ".." each name their own refusal. */
    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT],
                 "NOT AN ARCHIVE") == 0);

    s_state.panes[UI_PANE_LOCAL].selected = 4; /* FOLDER */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT], "FOLDER") == 0);

    s_state.panes[UI_PANE_LOCAL].selected = 0; /* .. */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT], "NO SELECTION") ==
          0);

    /* The virtual root and both read-only mounts refuse by name. */
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT], "ROOT") == 0);

    reset();
    set_archive_rows("gro0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* GAME.ZIP */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT], "READ-ONLY MOUNT") == 0);

    reset();
    set_archive_rows("app0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT], "READ-ONLY MOUNT") == 0);

    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.panes[UI_PANE_LOCAL].loading = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EXTRACT], "READING") == 0);

    /* A remote pane offers neither archive row. */
    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_EXTRACT));
    CHECK(!visible_has(UI_ACTION_COMPRESS));
}

/* R13/R14/R21: COMPRESS reads the marks in this folder, then the cursor, and
 * emits one command per source in one batch. */
static void test_compress_action(void)
{
    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* GAME.ZIP */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 1);
    CHECK(s_state.actions.compress_count == 1);
    CHECK(strcmp(s_state.actions.compress_path, "ux0:data/GAME.ZIP") == 0);
    /* R15: GAME.ZIP is the selected source, so the derived target steps to
     * the copy name instead of overwriting it. */
    CHECK(strcmp(s_state.actions.compress_name, "GAME copy.ZIP") == 0);
    CHECK(s_state.actions.compress_bytes == 303202);
    CHECK(s_state.actions.compress_bytes_known == 1);

    s_state.actions.selected = UI_ACTION_COMPRESS;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    if (command(UI_CMD_RUN_ACTION) != NULL) {
        CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_COMPRESS);
        CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path,
                     "ux0:data/GAME.ZIP") == 0);
        CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path2, "ux0:data") == 0);
        CHECK(command(UI_CMD_RUN_ACTION)->batch_total == 1);
        CHECK(command(UI_CMD_RUN_ACTION)->batch_last == 1);
    }

    /* A folder uses its whole name. */
    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 4; /* FOLDER */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 1);
    CHECK(strcmp(s_state.actions.compress_name, "FOLDER.zip") == 0);

    /* Marks win, and several marks name the pane folder. */
    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    set_local_marks("ux0:data/A.TXT", UI_ROW_FILE, 10, "ux0:data/GAME.ZIP",
                    UI_ROW_FILE, 303202);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 1);
    CHECK(s_state.actions.compress_count == 2);
    CHECK(strcmp(s_state.actions.compress_path, "ux0:data/A.TXT") == 0);
    CHECK(strcmp(s_state.actions.compress_name, "data.zip") == 0);

    s_state.actions.selected = UI_ACTION_COMPRESS;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_RUN_ACTION);
    CHECK(s_commands[1].type == UI_CMD_RUN_ACTION);
    CHECK(s_commands[0].action == UI_ACTION_COMPRESS);
    CHECK(s_commands[1].action == UI_ACTION_COMPRESS);
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(strcmp(s_commands[1].path, "ux0:data/GAME.ZIP") == 0);
    CHECK(strcmp(s_commands[0].path2, "ux0:data") == 0);
    CHECK(s_commands[0].batch_id != 0);
    CHECK(s_commands[0].batch_id == s_commands[1].batch_id);
    CHECK(s_commands[0].batch_index == 0 && s_commands[0].batch_last == 0);
    CHECK(s_commands[1].batch_index == 1 && s_commands[1].batch_last == 1);

    /* A mark kept from another folder refuses with SAME FOLDER ONLY. */
    reset();
    set_archive_rows("ux0:data");
    set_local_marks("ux0:other/A.TXT", UI_ROW_FILE, 10, "ux0:data/GAME.ZIP",
                    UI_ROW_FILE, 303202);
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COMPRESS],
                 "SAME FOLDER ONLY") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_EXTRACT] == 1);

    /* A read-only mount refuses at the folder, before the marks. */
    reset();
    set_archive_rows("gro0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COMPRESS], "READ-ONLY MOUNT") == 0);

    /* The ALL DRIVES root, a volume row, "..", and READING each refuse. */
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COMPRESS], "ROOT") == 0);

    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COMPRESS], "VOLUME ROOT") ==
          0);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 0; /* .. */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COMPRESS], "NO SELECTION") ==
          0);

    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.panes[UI_PANE_LOCAL].loading = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COMPRESS], "READING") == 0);

    /* A volume-root pane is allowed with marks and derives ARCHIVE.zip. */
    reset();
    set_archive_rows("ux0:");
    set_local_marks("ux0:A.TXT", UI_ROW_FILE, 10, "ux0:GAME.ZIP",
                    UI_ROW_FILE, 303202);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COMPRESS] == 1);
    CHECK(strcmp(s_state.actions.compress_name, "ARCHIVE.zip") == 0);
}

/* R5/R16/R22/R23: the three archive confirm kinds and their choice tables. */
static void test_archive_confirms(void)
{
    UiStateEvent event;

    memset(s_confirm_items, 0, sizeof(s_confirm_items));
    s_confirm_items[0].name = "ux0:data/game/readme.txt";
    s_confirm_items[0].size = 12;
    s_confirm_items[0].size_known = 1;
    s_confirm_items[1].name = "ux0:data/game/data.bin";
    s_confirm_items[1].size = 4096;
    s_confirm_items[1].size_known = 1;

    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_ARCHIVE_CONFLICT;
    event.pane = UI_PANE_LOCAL;
    event.items = s_confirm_items;
    event.item_count = 2;
    /* A capped list carries the true total separately, so the card can say
     * "2 OF 20" instead of claiming the overwrite is only its window. */
    event.item_total = 20;
    event.prompt_id = 7;
    snprintf(event.text, sizeof(event.text), "game");
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT);
    CHECK(strcmp(s_state.confirm.title, "FILES ALREADY EXIST") == 0);
    CHECK(strcmp(s_state.confirm.context, "game") == 0);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_SKIP);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_OVERWRITE);
    CHECK(s_state.confirm.choice_count == 3);
    CHECK(s_state.confirm.choice_focus == 0);
    CHECK(s_state.confirm.item_count == 2);
    CHECK(s_state.confirm.item_total == 20);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    if (command(UI_CMD_CONFIRM) != NULL) {
        CHECK(command(UI_CMD_CONFIRM)->confirm == UI_CONFIRM_ARCHIVE_CONFLICT);
        CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_CANCEL);
        CHECK(command(UI_CMD_CONFIRM)->prompt_id == 7);
    }

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_ARCHIVE_TARGET;
    event.pane = UI_PANE_LOCAL;
    event.items = s_confirm_items;
    event.item_count = 1;
    event.prompt_id = 8;
    snprintf(event.text, sizeof(event.text), "ux0:data/game.zip");
    send_event(&event);
    CHECK(s_state.confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    CHECK(strcmp(s_state.confirm.title, "TARGET EXISTS") == 0);
    CHECK(strcmp(s_state.confirm.context, "ux0:data/game.zip") == 0);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_OVERWRITE);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_SAVE_DUPLICATE);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    if (command(UI_CMD_CONFIRM) != NULL) {
        CHECK(command(UI_CMD_CONFIRM)->confirm == UI_CONFIRM_ARCHIVE_TARGET);
        CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_OVERWRITE);
        CHECK(command(UI_CMD_CONFIRM)->prompt_id == 8);
    }
}

/* R10/R21/R33: the archive jobs own the local lane and its dock, report n OF m,
 * and their cancel copy keeps completed entries or the old ZIP. */
static void test_archive_dock_and_directions(void)
{
    UiStateEvent event;

    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.pane = UI_PANE_LOCAL;
    event.direction = XFER_DIR_LOCAL_EXTRACT;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 12;
    snprintf(event.text, sizeof(event.text), "GAME.ZIP");
    send_event(&event);
    CHECK(s_state.local_dock.active == 1);
    CHECK(s_state.local_dock.state == UI_DOCK_ACTIVE);
    CHECK(s_state.local_dock.direction == XFER_DIR_LOCAL_EXTRACT);
    CHECK(s_state.dock.active == 0);
    CHECK(s_state.local_shown == 1);

    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_XFER);
    CHECK(strcmp(s_state.confirm.title, "CANCEL THE EXTRACTION") == 0);
    CHECK(strcmp(s_state.confirm.warning, "COMPLETED ENTRIES STAY.") == 0);
    CHECK(strstr(s_state.confirm.warning, "TRANSFERRED FILE") == NULL);
    /* The committing answer routes to the local lane's cancel. */
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CANCEL_TRANSFER) != NULL);

    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.pane = UI_PANE_LOCAL;
    event.direction = XFER_DIR_LOCAL_COMPRESS;
    event.direction_known = 1;
    snprintf(event.text, sizeof(event.text), "data.zip");
    send_event(&event);
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_XFER);
    CHECK(strcmp(s_state.confirm.title, "CANCEL THE COMPRESSION") == 0);
    CHECK(strcmp(s_state.confirm.warning,
                 "ONLY THE PARTIAL ZIP IS REMOVED.") == 0);
    CHECK(strstr(s_state.confirm.warning, "TRANSFERRED FILE") == NULL);
    send_key(UI_KEY_CIRCLE);

    /* The terminal is the local lane's and carries the attempted count; the
     * network lane and its completion metric are untouched (R33). */
    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.pane = UI_PANE_LOCAL;
    event.direction = XFER_DIR_LOCAL_EXTRACT;
    event.direction_known = 1;
    event.item_index = 1;
    event.item_total = 12;
    snprintf(event.text, sizeof(event.text), "GAME.ZIP");
    send_event(&event);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.pane = UI_PANE_LOCAL;
    event.direction = XFER_DIR_LOCAL_EXTRACT;
    event.direction_known = 1;
    event.ok = 1;
    event.item_index = 12;
    event.item_total = 12;
    event.bytes = 4096;
    event.total = 4096;
    event.total_known = 1;
    event.elapsed_ms = 1000;
    event.elapsed_known = 1;
    snprintf(event.text, sizeof(event.text), "EXTRACTED 12 OF 12");
    send_event(&event);
    CHECK(s_state.local_dock.active == 0);
    CHECK(s_state.local_dock.state == UI_DOCK_DONE);
    CHECK(s_state.local_dock.direction == XFER_DIR_LOCAL_EXTRACT);
    CHECK(s_state.local_dock.item_index == 12);
    CHECK(s_state.local_dock.item_total == 12);
    CHECK(s_state.dock.active == 0);

    reset();
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.pane = UI_PANE_LOCAL;
    event.direction = XFER_DIR_LOCAL_COMPRESS;
    event.direction_known = 1;
    snprintf(event.text, sizeof(event.text), "data.zip");
    send_event(&event);
    CHECK(s_state.local_dock.direction == XFER_DIR_LOCAL_COMPRESS);
    CHECK(s_state.dock.active == 0);
}

/* U6/R22/R25: the local ledger carries both archive rows in operation-class
 * order. A folder is exactly ten rows, so DELETE is the last visible row; a
 * text file adds EDIT and the ledger scrolls one row. */
static void test_archive_ledger_rows(void)
{
    reset();
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 11);
    CHECK(s_state.actions.visible[0] == UI_ACTION_COPY);
    CHECK(s_state.actions.visible[1] == UI_ACTION_MOVE);
    CHECK(s_state.actions.visible[2] == UI_ACTION_UPLOAD);
    CHECK(s_state.actions.visible[3] == UI_ACTION_NEW_FOLDER);
    CHECK(s_state.actions.visible[4] == UI_ACTION_NEW_TEXT);
    CHECK(s_state.actions.visible[5] == UI_ACTION_RENAME);
    CHECK(s_state.actions.visible[6] == UI_ACTION_COMPRESS);
    CHECK(s_state.actions.visible[7] == UI_ACTION_INSTALL);
    CHECK(s_state.actions.visible[8] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[9] == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.visible[10] == UI_ACTION_DELETE);
    CHECK(s_state.actions.selected == UI_ACTION_COPY);
    CHECK(s_state.actions.first == 0);

    /* Ten rows fit, so the whole ledger moves without a scroll. */
    for (int i = 0; i < 9; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.first == 0);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_DELETE);
    CHECK(s_state.actions.first == 1);

    for (int i = 0; i < 10; ++i)
        send_key(UI_KEY_UP);
    CHECK(s_state.actions.selected == UI_ACTION_COPY);
    CHECK(s_state.actions.first == 0);

    /* A text file's twelfth row puts DELETE below the fold and scrolls. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(s_state.actions.visible[9] == UI_ACTION_EDIT_TEXT);
    CHECK(s_state.actions.visible[11] == UI_ACTION_DELETE);
    for (int i = 0; i < 11; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_DELETE);
    CHECK(s_state.actions.first == 2);

    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(!visible_has(UI_ACTION_EXTRACT));
    CHECK(!visible_has(UI_ACTION_COMPRESS));
}

/* R7: the stick scrolls the card body and is inert when the body fits; it
 * never moves the pane selection. */
static void test_preview_scroll(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    s_state.preview.scroll = 0;
    s_state.preview.scroll_max = 10;

    send_stick(2);
    CHECK(s_state.preview.scroll == 2);
    send_stick(5);
    CHECK(s_state.preview.scroll == 7);
    send_stick(5);
    CHECK(s_state.preview.scroll == 10);
    send_stick(-3);
    CHECK(s_state.preview.scroll == 7);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(s_command_count == 0);

    s_state.preview.scroll = 0;
    s_state.preview.scroll_max = 0;
    send_stick(5);
    CHECK(s_state.preview.scroll == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);
}

/* R4/R6: Down on the last row takes an active dock; with no lane it wraps and
 * the card follows the new cursor row. */
static void test_preview_dock_exit(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);

    send_key(UI_KEY_DOWN);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 0);
    CHECK(s_state.preview.state == UI_PREVIEW_UP);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(s_state.dock.focused == 0);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_CANCEL);
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(s_commands[1].type == UI_CMD_PREVIEW_BEGIN);

    /* R20: Cross on the ".." peek goes to the parent and closes. */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_GO_PARENT) != NULL);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    s_state.dock.active = 1;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(s_state.dock.focused == 1);
    CHECK(s_state.focus == UI_FOCUS_DOCK);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);
}

/* R23: ALL DRIVES has no preview mode, and a volume row opens instead. */
static void test_preview_all_drives_exit(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "*");
    send_event(&event);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL].path, "*") == 0);
    CHECK(command(UI_CMD_PREVIEW_CANCEL) != NULL);

    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(command(UI_CMD_OPEN_PATH) != NULL);
}

/* R19: a lost session closes the card so the pane's reconnect stays
 * reachable. */
static void test_preview_session_loss(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL LOST");
    send_event(&event);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);
    CHECK(s_command_count == 0);

    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RECONNECT) != NULL);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
}

/* R2: PREVIEW follows the cursor row, never the marks, and is disabled on a
 * directory, "..", the ALL DRIVES root, and a READING pane. */
static void test_preview_action_availability(void)
{
    reset();
    ui_actions_prepare(&s_state);
    CHECK(visible_has(UI_ACTION_PREVIEW));
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 0); /* ".." */

    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PREVIEW], "FOLDER") == 0);

    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 1);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_SQUARE); /* mark the folder: the cursor stays on A.TXT */
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 1);
    s_state.actions.selected = UI_ACTION_PREVIEW;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(strcmp(s_state.preview.name, "A.TXT") == 0);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);

    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PREVIEW], "ROOT") == 0);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PREVIEW], "READING") == 0);

    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_package_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 1);
}

static void test_sites_editor(void)
{
    reset();
    s_state.sites.count = 3;
    send_key(UI_KEY_SELECT);
    CHECK(s_state.screen == UI_SCREEN_SITES);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.sites.selected == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONNECT_SITE) != NULL);
    CHECK(command(UI_CMD_CONNECT_SITE)->index == 1);

    send_key(UI_KEY_SQUARE);
    CHECK(command(UI_CMD_EDIT_SITE) != NULL);
    CHECK(s_state.screen == UI_SCREEN_SITE_EDITOR);
    snprintf(s_state.editor.name, sizeof(s_state.editor.name), "Old");
    s_state.editor.dirty = 0;
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_SITES);

    send_key(UI_KEY_SQUARE);
    s_state.editor.dirty = 1;
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DISCARD);
    CHECK(s_state.confirm.choice_focus == 0);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_KEEP);
    CHECK(s_state.screen == UI_SCREEN_SITE_EDITOR);

    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    send_key(UI_KEY_RIGHT);
    CHECK(s_state.confirm.choice_focus == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_DISCARD);
    CHECK(s_state.screen == UI_SCREEN_SITES);
    CHECK(s_state.editor.dirty == 0);

    send_key(UI_KEY_TRIANGLE);
    CHECK(command(UI_CMD_NEW_SITE) != NULL);
    CHECK(s_state.screen == UI_SCREEN_SITE_EDITOR);
    CHECK(s_state.editor.port == 21);
    CHECK(s_state.editor.anonymous == 1);
    CHECK(s_state.editor.name[0] == '\0');

    s_state.editor.field = UI_FIELD_ANONYMOUS;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.editor.field != UI_FIELD_USERNAME);
    CHECK(s_state.editor.field != UI_FIELD_PASSWORD);
    s_state.editor.anonymous = 0;
    s_state.editor.field = UI_FIELD_ANONYMOUS;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.editor.field == UI_FIELD_USERNAME);

    s_state.editor.field = UI_FIELD_NAME;
    snprintf(s_state.editor.name, sizeof(s_state.editor.name), "Old");
    s_state.editor.dirty = 0;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->title, "SITE NAME") == 0);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->text, "Old") == 0);
    CHECK(s_state.text.open == 1);

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_IME_RESULT;
    event.ok = 0;
    send_event(&event);
    CHECK(s_state.text.open == 0);
    CHECK(strcmp(s_state.editor.name, "Old") == 0);
    CHECK(s_state.editor.field == UI_FIELD_NAME);

    send_key(UI_KEY_CROSS);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_IME_RESULT;
    event.ok = 1;
    snprintf(event.text, sizeof(event.text), "New");
    send_event(&event);
    CHECK(strcmp(s_state.editor.name, "New") == 0);
    CHECK(s_state.editor.dirty == 1);

    s_state.editor.name[0] = '\0';
    send_key(UI_KEY_SQUARE);
    CHECK(command(UI_CMD_SAVE_SITE) == NULL);
    CHECK(strstr(s_state.editor.error, "NAME") != NULL);

    snprintf(s_state.editor.name, sizeof(s_state.editor.name), "Site");
    snprintf(s_state.editor.host, sizeof(s_state.editor.host), "host.test");
    s_state.editor.port = 21;
    send_key(UI_KEY_SQUARE);
    CHECK(command(UI_CMD_SAVE_SITE) != NULL);

    UiStateEvent saved;
    memset(&saved, 0, sizeof(saved));
    saved.kind = UI_EVT_SITE_SAVED;
    saved.ok = 1;
    send_event(&saved);
    CHECK(s_state.editor.dirty == 0);

    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_SITES);
}

static void check_read_only_mount(const char *volume)
{
    reset();
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    snprintf(pane->path, sizeof(pane->path), "%s", volume);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_readonly_rows, 2, 0);
    pane->selected = 1;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_MOVE], "READ-ONLY MOUNT") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_RENAME], "READ-ONLY MOUNT") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "READ-ONLY MOUNT") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "READ-ONLY MOUNT") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_FOLDER],
                 "READ-ONLY MOUNT") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 1);
}

static void test_read_only_actions(void)
{
    /* R60/R59: the existing app0: row and the new system mounts share the
     * same mount-level refusal. */
    check_read_only_mount("app0:");
    check_read_only_mount("os0:");
    check_read_only_mount("host0:");
}

static void test_server_actions(void)
{
    reset();
    send_key(UI_KEY_START);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    CHECK(s_state.server.focus_start == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_START_SERVER) != NULL);
    s_state.server.run = UI_SERVER_ON;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_STOP_SERVER) != NULL);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.server.focus_start == 0);
    /* Cross opens text entry seeded with the live port; the edit command
     * comes back with what the IME returned, not with the current value. */
    send_key(UI_KEY_CROSS);
    const UiCommand *ime = command(UI_CMD_OPEN_IME);
    CHECK(ime != NULL);
    if (ime != NULL) {
        CHECK(ime->field == UI_FIELD_PORT);
        CHECK(ime->value == 5);
        CHECK(strcmp(ime->title, "SERVER PORT") == 0);
        CHECK(strcmp(ime->text, "1337") == 0);
    }
    CHECK(s_state.text.open == 1);
    UiStateEvent typed;
    memset(&typed, 0, sizeof(typed));
    typed.kind = UI_EVT_IME_RESULT;
    typed.ok = 1;
    snprintf(typed.text, sizeof(typed.text), "1338");
    send_event(&typed);
    CHECK(command(UI_CMD_EDIT_PORT) != NULL);
    CHECK(command(UI_CMD_EDIT_PORT)->value == 1338);
    CHECK(s_state.text.open == 0);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(strcmp(s_state.actions.path, "ux0:data") == 0);
    /* The cursor is on ".." in ux0:data, which the protection table treats
     * as protected. Re-enable the action for this direct path check. */
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    s_state.actions.selected = UI_ACTION_DELETE;
    s_state.actions.enabled[UI_ACTION_DELETE] = 1;
    s_state.actions.has_selection = 1;
    snprintf(s_state.actions.path, sizeof(s_state.actions.path), "ux0:");
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(strcmp(s_state.status, "VOLUME ROOT") == 0);

    s_state.actions.enabled[UI_ACTION_DELETE] = 1;
    snprintf(s_state.actions.path, sizeof(s_state.actions.path),
             "ux0:data/A.TXT");
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(s_command_count == 0);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    UiCommand *run = command(UI_CMD_RUN_ACTION);
    CHECK(run != NULL);
    if (run != NULL) {
        CHECK(run->action == UI_ACTION_DELETE);
        CHECK(strcmp(run->path, "ux0:data/A.TXT") == 0);
    }

    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 1);
    CHECK(strcmp(s_state.clip_paths[0].text, "ux0:data/A.TXT") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    reset();
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.marked == 2);
    CHECK(strcmp(s_state.actions.path, "ux0:data/folder") == 0);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 2);
    CHECK(strcmp(s_state.clip_paths[0].text, "ux0:data/folder") == 0);
    CHECK(strcmp(s_state.clip_paths[1].text, "ux0:data/A.TXT") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* Navigate to a different folder and paste. */
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data/sub");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.selected == UI_ACTION_PASTE);
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    CHECK(s_commands[0].type == UI_CMD_RUN_ACTION);
    CHECK(s_commands[1].type == UI_CMD_RUN_ACTION);
    CHECK(strcmp(s_commands[0].path, "ux0:data/folder") == 0);
    CHECK(strcmp(s_commands[1].path, "ux0:data/A.TXT") == 0);
    CHECK(strcmp(s_commands[0].path2, "ux0:data/sub") == 0);
    /* D109: a COPY paste keeps the set armed. */
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 2);
}

static void test_confirm(void)
{
    reset();
    for (int i = 0; i < 12; ++i) {
        s_confirm_items[i].name = "ITEM";
        s_confirm_items[i].size = 1;
        s_confirm_items[i].size_known = 1;
    }

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_DELETE;
    event.items = s_confirm_items;
    event.item_count = 12;
    send_event(&event);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(s_state.confirm.item_scroll == 0);
    CHECK(s_state.confirm.choice_focus == 0);

    for (int i = 0; i < 12; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.confirm.item_scroll == 7);
    for (int i = 0; i < 12; ++i)
        send_key(UI_KEY_UP);
    CHECK(s_state.confirm.item_scroll == 0);

    send_key(UI_KEY_RIGHT);
    CHECK(s_state.confirm.choice_focus == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->confirm == UI_CONFIRM_DELETE);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_DELETE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_DELETE;
    event.items = s_confirm_items;
    event.item_count = 12;
    send_event(&event);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_CANCEL);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static void test_high_risk_action(void)
{
    reset();
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DELETE;
    s_state.actions.enabled[UI_ACTION_DELETE] = 1;
    s_state.actions.has_selection = 1;
    snprintf(s_state.actions.path, sizeof(s_state.actions.path),
             "ur0:tai/x.suprx");
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(s_state.confirm.item_count == 1);
    CHECK(strcmp(s_state.confirm.items[0].name, "ur0:tai/x.suprx") == 0);
    CHECK(s_state.confirm_from_worker == 0);
    CHECK(s_state.confirm.choice_focus == 0);
    send_key(UI_KEY_RIGHT);
    CHECK(s_state.confirm.choice_focus == 1);
    send_key(UI_KEY_CROSS);
    UiCommand *run = command(UI_CMD_RUN_ACTION);
    CHECK(run != NULL);
    if (run != NULL) {
        CHECK(run->action == UI_ACTION_DELETE);
        CHECK(run->value == 0);
        CHECK(strcmp(run->path, "ur0:tai/x.suprx") == 0);
    }
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static void test_action_ime_and_risk(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_RENAME;
    s_state.actions.enabled[UI_ACTION_RENAME] = 1;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->title, "RENAME") == 0);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->text, "folder") == 0);
    CHECK(s_state.pending_action_valid == 1);

    UiStateEvent ime;
    memset(&ime, 0, sizeof(ime));
    ime.kind = UI_EVT_IME_RESULT;
    ime.ok = 1;
    snprintf(ime.text, sizeof(ime.text), "RENAMED");
    send_event(&ime);
    UiCommand *run = command(UI_CMD_RUN_ACTION);
    CHECK(run != NULL);
    if (run != NULL) {
        CHECK(run->action == UI_ACTION_RENAME);
        CHECK(strcmp(run->path, "ux0:data/folder") == 0);
        CHECK(strcmp(run->path2, "ux0:data") == 0);
        CHECK(strcmp(run->text, "RENAMED") == 0);
    }
    CHECK(s_state.pending_action_valid == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 2);

    /* Navigate into a high-risk destination, then paste. */
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ur0:tai");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.selected == UI_ACTION_PASTE);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_command_count == 2);
    for (int i = 0; i < s_command_count; ++i) {
        CHECK(s_commands[i].type == UI_CMD_RUN_ACTION);
        CHECK(s_commands[i].action == UI_ACTION_COPY);
        CHECK(s_commands[i].value == 0);
        CHECK(strcmp(s_commands[i].path2, "ur0:tai") == 0);
    }
    /* D109: the COPY set stays armed after the paste. */
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
}

static void test_local_actions_inside_volume_root(void)
{
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_local_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder, not ".." */
    ui_actions_prepare(&s_state);

    CHECK(strcmp(s_state.actions.path, "ux0:folder") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 1);

    s_state.panes[UI_PANE_LOCAL].selected = 0; /* ".." is no selection */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.has_selection == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "NO SELECTION") == 0);

    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.has_selection == 1);
    CHECK(strcmp(s_state.actions.path, "ux0:") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_FOLDER], "ROOT") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "VOLUME ROOT") == 0);
}

static void test_actions_no_selection(void)
{
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data/EMPTY");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_empty_rows, 1, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    ui_actions_prepare(&s_state);

    CHECK(s_state.actions.has_selection == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "NO SELECTION") ==
          0);

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    s_state.actions.selected = UI_ACTION_DELETE;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(strcmp(s_state.status, "ACTION UNAVAILABLE") == 0);

    s_state.actions.selected = UI_ACTION_NEW_FOLDER;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
}

static void test_marks_pruned_after_delete(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_SQUARE);
    CHECK(ui_state_mark_count(&s_state, UI_PANE_LOCAL) == 1);

    /* The refreshed listing no longer has A.TXT. */
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_local_rows, 2, 0);
    CHECK(ui_state_mark_count(&s_state, UI_PANE_LOCAL) == 0);

    /* R15/D166: a mark in another folder is dropped when that folder's
     * listing begins; only a same-folder reload keeps it. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(ui_state_mark_count(&s_state, UI_PANE_LOCAL) == 1);
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/sub");
    send_event(&event);
    CHECK(ui_state_mark_count(&s_state, UI_PANE_LOCAL) == 0);
}

/* A reload of the folder in place puts the cursor back on the same name, not
 * the same row index, and clamps when that name is gone (R9, KTD7). */
static void test_reload_cursor_by_name(void)
{
    reset();
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data");

    /* The cursor sits on A.TXT at index 2; the reload moves it to index 3. */
    pane->selected = 2;
    send_event(&event);
    CHECK(pane->loading == 1);
    UiRow moved[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "folder", .type = UI_ROW_DIR},
        {.name = "MORE", .type = UI_ROW_DIR},
        {.name = "A.TXT", .type = UI_ROW_FILE, .size = 10, .size_known = 1},
    };
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, moved, 4, 0);
    CHECK(pane->selected == 3);
    CHECK(strcmp(pane->rows[pane->selected].name, "A.TXT") == 0);

    /* A name that is gone keeps the row index and clamps to the new list. */
    pane->selected = 3;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data");
    send_event(&event);
    UiRow shorter[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "folder", .type = UI_ROW_DIR},
    };
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, shorter, 2, 0);
    CHECK(pane->selected == 1);
    CHECK(strcmp(pane->rows[pane->selected].name, "folder") == 0);
}

/* A reload prunes the marks whose names no longer exist and keeps the rest
 * (R9). */
static void test_reload_prunes_marks_by_name(void)
{
    reset();
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    pane->selected = 2; /* A.TXT */
    send_key(UI_KEY_SQUARE);
    pane->selected = 1; /* folder */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 2);

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data");
    send_event(&event);

    UiRow without[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "folder", .type = UI_ROW_DIR},
    };
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, without, 2, 0);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    CHECK(ui_state_is_marked(&s_state, UI_PANE_LOCAL, "ux0:data/folder"));
    CHECK(!ui_state_is_marked(&s_state, UI_PANE_LOCAL, "ux0:data/A.TXT"));
    CHECK(pane->selected == 1);
}

/* A listing that failed on a folder that is gone is replaced by the ALL DRIVES
 * root and one reason. The reducer must land there instead of keeping a
 * LISTING FAILED on the dead path (R9, AE14). */
static void test_vanished_folder_resets_to_root(void)
{
    reset();
    UiPaneState *pane = &s_state.panes[UI_PANE_LOCAL];
    UiStateEvent event;

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "uma0:games");
    send_event(&event);
    CHECK(strcmp(pane->path, "uma0:games") == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_END;
    event.pane = UI_PANE_LOCAL;
    event.ok = 0;
    snprintf(event.text, sizeof(event.text), "NOT FOUND");
    send_event(&event);
    CHECK(strcmp(pane->path, "uma0:games") == 0);
    CHECK(strcmp(pane->error, "NOT FOUND") == 0);

    /* The worker's fallback: the root listing, then the reason. */
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "*");
    send_event(&event);
    CHECK(strcmp(pane->path, "*") == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SET_ROWS;
    event.pane = UI_PANE_LOCAL;
    event.rows = s_volume_rows;
    event.row_count = 2;
    send_event(&event);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_END;
    event.pane = UI_PANE_LOCAL;
    event.ok = 1;
    send_event(&event);
    CHECK(pane->error[0] == '\0');
    CHECK(pane->row_count == 2);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_ERROR;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.text, sizeof(event.text), "FOLDER GONE");
    send_event(&event);
    CHECK(strcmp(pane->path, "*") == 0);
    CHECK(strcmp(pane->error, "FOLDER GONE") == 0);
    CHECK(strcmp(s_state.status, "FOLDER GONE") == 0);
}

static void test_action_returns_to_workspace(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 1);

    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data/sub");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.selected == UI_ACTION_PASTE);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 1);
    s_state.actions.selected = UI_ACTION_DELETE;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
}

static void test_delete_confirm_items(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DELETE;
    s_state.actions.enabled[UI_ACTION_DELETE] = 1;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(s_state.confirm.item_count == 2);
    CHECK(strcmp(s_state.confirm.title, "DELETE 2 ITEMS") == 0);
    CHECK(s_state.confirm.items != NULL);
    CHECK(strcmp(s_state.confirm.items[0].name, "ux0:data/folder") == 0);
    CHECK(strcmp(s_state.confirm.items[1].name, "ux0:data/A.TXT") == 0);
}

static void test_sites_scroll(void)
{
    reset();
    s_state.sites.count = 7;
    for (int i = 0; i < 7; ++i) {
        snprintf(s_state.sites.rows[i].name,
                 sizeof(s_state.sites.rows[i].name), "SITE%d", i);
    }
    send_key(UI_KEY_SELECT);
    for (int i = 0; i < 6; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.sites.selected == 6);
    CHECK(s_state.sites.first == 1);

    /* The seventh Down wraps and resets the window to the top. */
    send_key(UI_KEY_DOWN);
    CHECK(s_state.sites.selected == 0);
    CHECK(s_state.sites.first == 0);

    /* Up on the first site wraps to the last and shows the last window. */
    send_key(UI_KEY_UP);
    CHECK(s_state.sites.selected == 6);
    CHECK(s_state.sites.first == 1);
}

static void test_sites_stick(void)
{
    reset();
    s_state.sites.count = 8;
    for (int i = 0; i < 8; ++i) {
        snprintf(s_state.sites.rows[i].name,
                 sizeof(s_state.sites.rows[i].name), "SITE%d", i);
    }
    send_key(UI_KEY_SELECT);
    for (int i = 0; i < 7; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.sites.selected == 7);
    CHECK(s_state.sites.first == 2);

    /* U4/R7: one row per tilt, clamped; the d-pad wraps. */
    send_stick(1);
    CHECK(s_state.sites.selected == 7);
    CHECK(s_state.sites.first == 2);

    send_stick(-1);
    CHECK(s_state.sites.selected == 6);

    send_stick(-5);
    CHECK(s_state.sites.selected == 5);

    send_stick(5);
    CHECK(s_state.sites.selected == 6);

    s_state.sites.selected = 0;
    send_stick(-5);
    CHECK(s_state.sites.selected == 0);

    send_key(UI_KEY_UP);
    CHECK(s_state.sites.selected == 7);
}

/* R25: only the workspace lists and the site book wrap. ACTIONS, CONFIRM, and
 * the site editor keep their clamped or field-cycling navigation, and a stick
 * event cannot move them. */
static void test_stick_scope(void)
{
    reset();
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    int first_action = s_state.actions.visible[0];
    int last_action =
        s_state.actions.visible[s_state.actions.visible_count - 1];
    send_stick(5);
    CHECK(s_state.actions.selected == first_action);
    send_key(UI_KEY_UP);
    CHECK(s_state.actions.selected == first_action);
    s_state.actions.selected = last_action;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == last_action);

    reset();
    for (int i = 0; i < 12; ++i) {
        s_confirm_items[i].name = "ITEM";
        s_confirm_items[i].size = 1;
        s_confirm_items[i].size_known = 1;
    }
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_DELETE;
    event.items = s_confirm_items;
    event.item_count = 12;
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    send_stick(-5);
    CHECK(s_state.confirm.choice_focus == 0);
    CHECK(s_state.confirm.item_scroll == 0);
    send_key(UI_KEY_LEFT);
    CHECK(s_state.confirm.choice_focus == 0);
    for (int i = 0; i < 12; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.confirm.item_scroll == 7);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.confirm.item_scroll == 7);

    reset();
    s_state.sites.count = 1;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_SQUARE);
    CHECK(s_state.screen == UI_SCREEN_SITE_EDITOR);
    int field = s_state.editor.field;
    send_stick(5);
    CHECK(s_state.editor.field == field);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.editor.field != field);
}

static void test_confirm_busy_guard(void)
{
    reset();
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_DELETE;
    event.items = s_confirm_items;
    event.item_count = 3;
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_CONFLICT;
    send_event(&event);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(strcmp(s_state.status, "CONFIRM BUSY") == 0);

    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static void test_path_busy_prompt(void)
{
    reset();
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_PATH_BUSY;
    event.items = s_confirm_items;
    event.item_count = 1;
    s_confirm_items[0].name = "ux0:data/a.bin";
    send_event(&event);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_PATH_BUSY);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_WAIT);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_SKIP);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choice_focus == 0);

    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->confirm == UI_CONFIRM_PATH_BUSY);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_WAIT);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* The WAIT answer marks the lane that is held, not the pane that issued
     * the job: a download from a local view waits on the network lane. */
    reset();
    event.pane = UI_PANE_REMOTE;
    send_event(&event);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.dock.waiting == 1);
    CHECK(s_state.dock_primary == UI_DOCK_LANE_NETWORK);
    CHECK(s_state.local_dock.waiting == 0);

    reset();
    event.pane = UI_PANE_LOCAL;
    send_event(&event);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.local_dock.waiting == 1);
    CHECK(s_state.dock.waiting == 0);

    reset();
    send_event(&event);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_SKIP);

    reset();
    send_event(&event);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_CANCEL);
}

/* R16/R17/KTD6: the same-folder paste is its own prompt. The safe answer is
 * focused first, the list is the items already here, and the destination folder
 * is the context line. */
static void test_duplicate_prompt(void)
{
    reset();
    s_confirm_items[0].name = "ux0:data/A.TXT";
    s_confirm_items[0].size = 3;
    s_confirm_items[0].size_known = 1;

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_DUPLICATE;
    event.pane = UI_PANE_LOCAL;
    event.items = s_confirm_items;
    event.item_count = 1;
    event.existing_count = 0;
    snprintf(event.text, sizeof(event.text), "ux0:data");
    send_event(&event);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DUPLICATE);
    CHECK(strcmp(s_state.confirm.title, "ITEMS ALREADY HERE") == 0);
    CHECK(strcmp(s_state.confirm.context, "ux0:data") == 0);
    CHECK(strcmp(s_state.confirm.warning,
                 "SAVE DUPLICATES KEEPS THE ORIGINAL.") == 0);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_SAVE_DUPLICATE);
    CHECK(s_state.confirm.choice_count == 2);
    CHECK(s_state.confirm.choice_focus == 0);
    CHECK(s_state.confirm.item_count == 1);

    /* Cross on the focused answer is CANCEL: the paste changes nothing. */
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->confirm == UI_CONFIRM_DUPLICATE);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_CANCEL);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* Right reaches SAVE DUPLICATES; Circle is still CANCEL. */
    reset();
    send_event(&event);
    CHECK(s_state.confirm.choice_focus == 0);
    send_key(UI_KEY_RIGHT);
    CHECK(s_state.confirm.choice_focus == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->confirm == UI_CONFIRM_DUPLICATE);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_SAVE_DUPLICATE);

    reset();
    send_event(&event);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_CANCEL);
}

/* D73: duplicate destination names are refused before any command, and a move
 * source inside another is skipped. */
/* U27: each lane keeps its own dock; both running shows the network lane full
 * and gives the dock cancel a three-choice prompt. */
static void test_two_lane_dock(void)
{
    reset();
    UiStateEvent net;
    memset(&net, 0, sizeof(net));
    net.kind = UI_EVT_TRANSFER_STARTED;
    net.direction = XFER_DIR_DOWNLOAD;
    net.direction_known = 1;
    net.total = 100;
    net.total_known = 1;
    snprintf(net.text, sizeof(net.text), "FILE.BIN");
    send_event(&net);
    CHECK(s_state.dock.active == 1);
    CHECK(s_state.local_dock.active == 0);
    CHECK(s_state.dock_primary == UI_DOCK_LANE_NETWORK);

    UiStateEvent local;
    memset(&local, 0, sizeof(local));
    local.kind = UI_EVT_TRANSFER_STARTED;
    local.direction = XFER_DIR_LOCAL_COPY;
    local.direction_known = 1;
    local.total = 50;
    local.total_known = 1;
    local.item_index = 1;
    local.item_total = 2;
    snprintf(local.text, sizeof(local.text), "LOCAL.BIN");
    send_event(&local);
    CHECK(s_state.local_dock.active == 1);
    CHECK(s_state.local_shown == 1);
    CHECK(s_state.dock_primary == UI_DOCK_LANE_NETWORK);

    UiStateEvent progress;
    memset(&progress, 0, sizeof(progress));
    progress.kind = UI_EVT_TRANSFER_PROGRESS;
    progress.direction = XFER_DIR_LOCAL_COPY;
    progress.direction_known = 1;
    progress.bytes = 10;
    progress.total = 50;
    progress.total_known = 1;
    send_event(&progress);
    CHECK(s_state.local_dock.done == 10);
    CHECK(s_state.dock.done == 0);

    UiStateEvent done;
    memset(&done, 0, sizeof(done));
    done.kind = UI_EVT_TRANSFER_DONE;
    done.direction = XFER_DIR_DOWNLOAD;
    done.direction_known = 1;
    done.bytes = 100;
    done.total = 100;
    done.total_known = 1;
    send_event(&done);
    CHECK(s_state.dock.active == 0);
    CHECK(s_state.local_dock.active == 1);
    CHECK(s_state.dock_primary == UI_DOCK_LANE_LOCAL);

    /* A successful local rename can carry a debris notice. */
    memset(&done, 0, sizeof(done));
    done.kind = UI_EVT_TRANSFER_DONE;
    done.direction = XFER_DIR_LOCAL_RENAME;
    done.direction_known = 1;
    done.notice = 1;
    snprintf(done.text, sizeof(done.text),
             "ASIDE CLEANUP FAILED - OLD COPY KEPT AS NEW.TXT.VFTP.OLD");
    send_event(&done);
    CHECK(s_state.local_dock.state == UI_DOCK_DONE);
    CHECK(s_state.local_dock.notice == 1);
    CHECK(strstr(s_state.local_dock.message, "ASIDE CLEANUP FAILED") != NULL);

    /* The next failure must not wear the old notice. */
    memset(&done, 0, sizeof(done));
    done.kind = UI_EVT_TRANSFER_FAILED;
    done.direction = XFER_DIR_LOCAL_RENAME;
    done.direction_known = 1;
    snprintf(done.text, sizeof(done.text), "RENAME FAILED");
    send_event(&done);
    CHECK(s_state.local_dock.notice == 0);
    CHECK(s_state.local_dock.state == UI_DOCK_FAILED);

    /* Both active again: the dock prompt offers two lanes. */
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.active = 1;
    s_state.local_dock.state = UI_DOCK_ACTIVE;
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_LANES);
    CHECK(strstr(s_state.confirm.warning, "CANCELLED TRANSFERS REMOVE") !=
          NULL);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_KEEP);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_CANCEL_NETWORK);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_CANCEL_LOCAL);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CANCEL_NETWORK) != NULL);

    reset();
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.active = 1;
    s_state.local_dock.state = UI_DOCK_ACTIVE;
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CANCEL_LOCAL) != NULL);
}

/* A waiting local lane is a live lane: a solo waiter opens the two-choice
 * cancel instead of being invisible. */
static void test_waiting_lane_cancel(void)
{
    reset();
    s_state.local_shown = 1;
    s_state.local_dock.waiting = 1;
    s_state.dock.active = 0;
    s_state.dock.state = UI_DOCK_IDLE;
    s_state.dock_primary = UI_DOCK_LANE_LOCAL;
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_XFER);
    CHECK(strstr(s_state.confirm.warning, "TRANSFERRED FILE IS REMOVED") !=
          NULL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_CANCEL);

    /* A waiting lane beside a live network lane offers both lanes. */
    reset();
    s_state.local_shown = 1;
    s_state.local_dock.waiting = 1;
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_LANES);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_CANCEL_LOCAL);

    /* A network PATH BUSY answer marks the network lane waiting, not local. */
    reset();
    static const UiConfirmItem blocker = {"ux0:data/HELD.BIN", 0, 0, 0};
    UiStateEvent request;
    memset(&request, 0, sizeof(request));
    request.kind = UI_EVT_CONFIRM_REQUEST;
    request.confirm = UI_CONFIRM_PATH_BUSY;
    request.pane = UI_PANE_REMOTE;
    request.items = &blocker;
    request.item_count = 1;
    send_event(&request);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_PATH_BUSY);
    send_key(UI_KEY_CROSS); /* WAIT */
    CHECK(s_state.dock.waiting == 1);
    CHECK(s_state.local_dock.waiting == 0);
    CHECK(s_state.dock_primary == UI_DOCK_LANE_NETWORK);

    /* A worker prompt's identity rides the answer back to the worker. */
    reset();
    static const UiConfirmItem one = {"ux0:data/A.TXT", 0, 0, 0};
    UiStateEvent identified;
    memset(&identified, 0, sizeof(identified));
    identified.kind = UI_EVT_CONFIRM_REQUEST;
    identified.confirm = UI_CONFIRM_DELETE;
    identified.prompt_id = 42;
    identified.items = &one;
    identified.item_count = 1;
    send_event(&identified);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    send_key(UI_KEY_CROSS);
    UiCommand *answer = command(UI_CMD_CONFIRM);
    CHECK(answer != NULL);
    CHECK(answer->prompt_id == 42);
}

static void test_paste_guards(void)
{
    reset();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.focus = UI_FOCUS_ACTIONS;
    s_state.actions.selected = UI_ACTION_PASTE;
    s_state.actions.enabled[UI_ACTION_PASTE] = 1;
    s_state.actions.visible[0] = UI_ACTION_PASTE;
    s_state.actions.visible_count = 1;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_count = 2;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:one/x.txt");
    snprintf(s_state.clip_paths[1].text, sizeof(s_state.clip_paths[1].text),
             "ux0:two/x.txt");

    CHECK(send_key(UI_KEY_CROSS) == 0);
    CHECK(strcmp(s_state.status, "SAME DESTINATION") == 0);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);

    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:dest");
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.focus = UI_FOCUS_ACTIONS;
    s_state.actions.selected = UI_ACTION_PASTE;
    s_state.actions.enabled[UI_ACTION_PASTE] = 1;
    s_state.actions.visible[0] = UI_ACTION_PASTE;
    s_state.actions.visible_count = 1;
    snprintf(s_state.actions.dest, sizeof(s_state.actions.dest), "ux0:dest");
    s_state.clip_mode = UI_CLIP_MOVE;
    s_state.clip_count = 2;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/folder");
    snprintf(s_state.clip_paths[1].text, sizeof(s_state.clip_paths[1].text),
             "ux0:data/folder/A.TXT");

    CHECK(send_key(UI_KEY_CROSS) == 1);
    CHECK(s_commands[0].action == UI_ACTION_MOVE);
    CHECK(strcmp(s_commands[0].path, "ux0:data/folder") == 0);
    CHECK(s_commands[0].batch_total == 1);
    CHECK(s_commands[0].batch_last == 1);
}

static void test_dock_cancel_and_site_delete(void)
{
    reset();
    s_state.dock.active = 1;
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_DOWN);
    CHECK(s_state.dock.focused == 1);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_XFER);
    CHECK(s_command_count == 0);
    send_key(UI_KEY_RIGHT);
    CHECK(s_state.confirm.choice_focus == 1);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CANCEL_TRANSFER) != NULL);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.dock.focused == 0);

    s_state.dock.active = 1;
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_KEEP);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.dock.focused == 0);

    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_SELECT);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE_SITE);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_CANCEL);
    CHECK(s_state.screen == UI_SCREEN_SITES);

    send_key(UI_KEY_CIRCLE);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_MOVE);
    send_key(UI_KEY_UP);
    CHECK(s_state.actions.selected == UI_ACTION_COPY);
}

static void test_listing_and_dock(void)
{
    reset();
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.path, sizeof(event.path), "ux0:data/sub");
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_LOCAL].loading == 1);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL].path, "ux0:data/sub") == 0);

    UiRow rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "X", .type = UI_ROW_FILE, .size = 2, .size_known = 1},
    };
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SET_ROWS;
    event.pane = UI_PANE_LOCAL;
    event.rows = rows;
    event.row_count = 2;
    event.truncated = 1;
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_LOCAL].loading == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].row_count == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL].truncated == 1);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_END;
    event.pane = UI_PANE_LOCAL;
    event.ok = 1;
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_LOCAL].loading == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_STARTED;
    event.pane = UI_PANE_LOCAL;
    snprintf(event.text, sizeof(event.text), "X");
    event.total = 100;
    event.total_known = 1;
    send_event(&event);
    CHECK(s_state.dock.active == 1);
    CHECK(s_state.dock.state == UI_DOCK_ACTIVE);
    CHECK(s_state.dock.direction == XFER_DIR_UPLOAD);
    CHECK(s_state.dock.total == 100);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_PROGRESS;
    event.bytes = 50;
    event.total = 100;
    event.total_known = 1;
    send_event(&event);
    CHECK(s_state.dock.done == 50);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.bytes = 100;
    event.total = 100;
    event.total_known = 1;
    send_event(&event);
    CHECK(s_state.dock.active == 0);
    CHECK(s_state.dock.state == UI_DOCK_DONE);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_PROGRESS;
    event.bytes = 99;
    event.total = 100;
    event.total_known = 1;
    send_event(&event);
    CHECK(s_state.dock.state == UI_DOCK_DONE);
    CHECK(s_state.dock.done == 100);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_FAILED;
    snprintf(event.text, sizeof(event.text), "DATA LOST");
    send_event(&event);
    CHECK(s_state.dock.state == UI_DOCK_FAILED);
    CHECK(strstr(s_state.dock.message, "DATA LOST") != NULL);
}

static void test_remote_volume_marks(void)
{
    reset();
    send_key(UI_KEY_R1);
    snprintf(s_state.panes[UI_PANE_REMOTE].path,
             sizeof(s_state.panes[UI_PANE_REMOTE].path), "/UX0:/DATA");
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
    CHECK(ui_state_is_marked(&s_state, UI_PANE_REMOTE, "/UX0:/DATA/B.BIN"));

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.path, sizeof(event.path), "/UX0:/OTHER");
    send_event(&event);
    /* R15/D166: any folder change clears the set, even inside one volume. */
    CHECK(mark_count(UI_PANE_REMOTE) == 0);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.path, sizeof(event.path), "/UR0:/DATA");
    send_event(&event);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);

    reset();
    send_key(UI_KEY_R1);
    snprintf(s_state.panes[UI_PANE_REMOTE].path,
             sizeof(s_state.panes[UI_PANE_REMOTE].path), "/");
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.path, sizeof(event.path), "/GNU/");
    send_event(&event);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
}

static void test_remote_actions_availability(void)
{
    reset();
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.pane == UI_PANE_REMOTE);
    CHECK(s_state.actions.enabled[UI_ACTION_DISCONNECT] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_REFRESH] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD], "NO SELECTION") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 1);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DISCONNECT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DISCONNECT],
                 "NOT CONNECTED") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_REFRESH] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_REFRESH], "NOT CONNECTED") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_FOLDER],
                 "NOT CONNECTED") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    CHECK(ui_state_selected_row(&s_state, UI_PANE_REMOTE) == NULL);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD], "READING") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_REFRESH] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_REFRESH], "READING") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DISCONNECT] == 1);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "REMOTE READING") ==
          0);
}

static void test_remote_read_only_actions(void)
{
    /* R18/R19: a folder whose perm facts grant no write, create, delete, or
     * mkdir dims every remote write row with READ ONLY. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    send_key(UI_KEY_TRIANGLE);

    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_REFRESH] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_DISCONNECT] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_FOLDER], "READ ONLY") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_RENAME], "READ ONLY") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "READ ONLY") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_MOVE], "READ ONLY") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "READ ONLY") == 0);

    /* With a local clipboard armed, PASTE holds DOWNLOAD's row and reads
     * READ ONLY; DOWNLOAD itself disappears from the slot (U5), so the fact
     * under test is the disabled paste. */
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "READ ONLY") == 0);

    /* U10/R13: each write row checks its own bit. A file-write grant keeps
     * PASTE, MOVE, and RENAME live but not NEW FOLDER (mkdir) or DELETE. */
    s_state.panes[UI_PANE_REMOTE].perm_mask = LISTING_PERM_WRITE;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_FOLDER],
                 "READ ONLY") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 1);

    /* The mkdir grant keeps NEW FOLDER live and leaves the file rows off. */
    s_state.panes[UI_PANE_REMOTE].perm_mask = LISTING_PERM_MKDIR;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);

    /* The delete grant enables DELETE alone. */
    s_state.panes[UI_PANE_REMOTE].perm_mask = LISTING_PERM_DELETE;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);

    /* An absent perm fact is unknown, so the folder stays enabled. */
    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 1);

    /* UPLOAD is the local pane's row into the remote view, so a read-only
     * remote folder dims it too. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "READ ONLY") == 0);

    /* The capability arrives on its own event and a new session clears it. */
    reset();
    UiStateEvent perm;
    memset(&perm, 0, sizeof(perm));
    perm.kind = UI_EVT_REMOTE_PERM;
    perm.pane = UI_PANE_REMOTE;
    perm.perm_known = 1;
    perm.perm_mask = 0;
    send_event(&perm);
    CHECK(s_state.panes[UI_PANE_REMOTE].perm_known == 1);
    CHECK(s_state.panes[UI_PANE_REMOTE].perm_mask == 0);

    UiStateEvent lost;
    memset(&lost, 0, sizeof(lost));
    lost.kind = UI_EVT_SESSION_LOST;
    lost.pane = UI_PANE_REMOTE;
    send_event(&lost);
    CHECK(s_state.panes[UI_PANE_REMOTE].perm_known == 0);

    memset(&perm, 0, sizeof(perm));
    perm.kind = UI_EVT_REMOTE_PERM;
    perm.pane = UI_PANE_REMOTE;
    perm.perm_known = 1;
    perm.perm_mask = 0;
    send_event(&perm);
    CHECK(s_state.panes[UI_PANE_REMOTE].perm_known == 1);

    /* The first listing of a new session clears the old server's fact. */
    UiStateEvent begin;
    memset(&begin, 0, sizeof(begin));
    begin.kind = UI_EVT_LISTING_BEGIN;
    begin.pane = UI_PANE_REMOTE;
    snprintf(begin.path, sizeof(begin.path), "/");
    send_event(&begin);
    CHECK(s_state.panes[UI_PANE_REMOTE].perm_known == 0);
}

static void test_action_switch(void)
{
    /* The left pane keeps eleven rows and never offers a switch. */
    reset();
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.visible_count == 11);
    CHECK(!visible_has(UI_ACTION_SWITCH_LOCAL));
    CHECK(!visible_has(UI_ACTION_SWITCH_REMOTE));

    /* The right remote view adds SWITCH TO LOCAL last. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
    s_state.panes[UI_PANE_REMOTE].selected = 0; /* keep the ".." ledger order */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.pane == UI_PANE_REMOTE);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(s_state.actions.visible[7] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[11] == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.enabled[UI_ACTION_SWITCH_LOCAL] == 1);

    /* The switch is reducer-only: no command, the new view is active, and
     * ACTIONS closes. */
    s_state.actions.selected = UI_ACTION_SWITCH_LOCAL;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(s_state.right_view == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.active_pane == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(strcmp(s_state.status, "SWITCHED TO LOCAL") == 0);

    /* The right local view adds SWITCH TO REMOTE last. */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.pane == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(s_state.actions.visible[8] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[9] == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.visible[10] == UI_ACTION_DELETE);
    CHECK(s_state.actions.visible[11] == UI_ACTION_SWITCH_REMOTE);
    CHECK(s_state.actions.enabled[UI_ACTION_SWITCH_REMOTE] == 1);
    s_state.actions.selected = UI_ACTION_SWITCH_REMOTE;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(strcmp(s_state.status, "SWITCHED TO REMOTE") == 0);
    /* D166: the view switch does not change either view's folder, so the
     * remote set stays armed. */
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    /* A disconnected remote view still enters ACTIONS with the switch live. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(s_state.actions.visible[11] == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.enabled[UI_ACTION_SWITCH_LOCAL] == 1);

    /* U2/R4: a lost remote view offers recovery and the switch, nothing
     * that would read its dead listing. */
    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    s_state.panes[UI_PANE_REMOTE].session_lost = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.visible_count == 2);
    CHECK(s_state.actions.visible[0] == UI_ACTION_RECONNECT);
    CHECK(s_state.actions.visible[1] == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.enabled[UI_ACTION_SWITCH_LOCAL] == 1);
    s_state.actions.selected = UI_ACTION_SWITCH_LOCAL;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(s_state.right_view == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.active_pane == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* With both panes local, UPLOAD's NO REMOTE VIEW reason wins over the
     * no-selection reason. */
    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 0; /* ".." */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.has_selection == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "NO REMOTE VIEW") ==
          0);
}

static void test_remote_disconnect_action(void)
{
    reset();
    send_key(UI_KEY_R1);
    snprintf(s_state.panes[UI_PANE_REMOTE].path,
             sizeof(s_state.panes[UI_PANE_REMOTE].path), "/SUB");
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DISCONNECT;
    send_key(UI_KEY_CROSS);

    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DISCONNECT);
    CHECK(command(UI_CMD_RUN_ACTION)->pane == UI_PANE_REMOTE);
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].rows == NULL);
    CHECK(s_state.panes[UI_PANE_REMOTE].site[0] == '\0');
    CHECK(s_state.site_known == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(strcmp(s_state.status, "DISCONNECTED") == 0);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
}

static void test_remote_delete_confirm_and_type(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* REMOTE, a directory */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DELETE;
    send_key(UI_KEY_CROSS);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(s_state.confirm.item_count == 1);
    if (s_state.confirm.item_count == 1)
        CHECK(strcmp(s_state.confirm.local_paths[0], "/REMOTE") == 0);

    s_state.confirm.choice_focus = 1; /* DELETE */
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DELETE);
    CHECK(command(UI_CMD_RUN_ACTION)->pane == UI_PANE_REMOTE);
    CHECK(command(UI_CMD_RUN_ACTION)->source_type == UI_ROW_DIR);
    CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path, "/REMOTE") == 0);
}

static void test_remote_error_clears_reading(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    snprintf(s_state.panes[UI_PANE_REMOTE].pending_path,
             sizeof(s_state.panes[UI_PANE_REMOTE].pending_path), "/NEXT");

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_ERROR;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CWD FAILED");
    send_event(&event);

    CHECK(s_state.panes[UI_PANE_REMOTE].loading == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].pending_path[0] == '\0');
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 1);
    CHECK(strcmp(s_state.panes[UI_PANE_REMOTE].error, "CWD FAILED") == 0);
    CHECK(strcmp(s_state.status, "CWD FAILED") == 0);
}

static void test_session_lost_clears_identity(void)
{
    reset();
    snprintf(s_state.panes[UI_PANE_REMOTE].site,
             sizeof(s_state.panes[UI_PANE_REMOTE].site), "OLD");
    snprintf(s_state.site_host, sizeof(s_state.site_host), "old.example");
    s_state.site_port = 21;
    s_state.site_known = 1;
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL CONNECTION LOST");
    send_event(&event);

    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);
    CHECK(s_state.panes[UI_PANE_REMOTE].loading == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].site[0] == '\0');
    CHECK(s_state.site_known == 0);
    CHECK(s_state.site_host[0] == '\0');
    /* U2/R4: the dead listing and its selection are gone; the path stays
     * for the dim band and the reconnect. */
    CHECK(s_state.panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].selected == 0);
    CHECK(strcmp(s_state.panes[UI_PANE_REMOTE].path, "/") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static UiStateEvent connect_ok_event(void)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_OK;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.site, sizeof(event.site), "HOME NAS");
    snprintf(event.host, sizeof(event.host), "192.168.1.20");
    event.port = 2121;
    return event;
}

static UiStateEvent connect_fail_event(UiStateEventKind kind, const char *text)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = kind;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "%s", text);
    return event;
}

/* A connect from SITES records where it started, replaces the old session
 * before dialing, and lands on the remote view when it succeeds (R13, R21). */
static void test_connect_from_sites_success(void)
{
    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.sites.count = 2;
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 1);
    CHECK(s_state.panes[UI_PANE_REMOTE].row_count == 3);

    send_key(UI_KEY_SELECT);
    CHECK(s_state.screen == UI_SCREEN_SITES);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONNECT_SITE) != NULL);
    CHECK(s_state.sites.connecting == 1);
    CHECK(s_state.sites.connect_from_sites == 1);
    /* A new attempt drops the old session before it dials. */
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].rows == NULL);
    CHECK(s_state.site_known == 0);

    UiStateEvent event = connect_ok_event();
    send_event(&event);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(s_state.focus == UI_FOCUS_LIST);
    CHECK(s_state.sites.connecting == 0);
    CHECK(s_state.sites.connect_from_sites == 0);
    CHECK(s_state.sites.login_failed == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 1);
    CHECK(strcmp(s_state.site_name, "HOME NAS") == 0);
}

/* A success after the user left SITES switches the right view but leaves the
 * screen and the pane focus where the user put them. */
static void test_connect_success_after_leaving_sites(void)
{
    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* The right pane went local while the worker was still dialing. */
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL;
    UiStateEvent event = connect_ok_event();
    send_event(&event);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);
    CHECK(s_state.focus == UI_FOCUS_LIST);

    /* A user browsing the local-right view keeps the keyboard on the view
     * that is now shown. Leaving active_pane on the replaced view would aim
     * every list key at a pane the user cannot see (KTD1). */
    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_CIRCLE);
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    event = connect_ok_event();
    send_event(&event);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);

    /* A user who moved on to SERVER stays there. */
    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_CIRCLE);
    send_key(UI_KEY_START);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    event = connect_ok_event();
    send_event(&event);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    CHECK(s_state.focus == UI_FOCUS_SERVER);
}

/* A failure from SITES keeps SITES in front with the reason on the card for
 * every class: login, resolve, refusal, and a rejected host. */
static void test_connect_failure_stays_on_sites(void)
{
    static const struct {
        UiStateEventKind kind;
        const char *text;
    } cases[] = {
        {UI_EVT_SESSION_LOST, "Login incorrect."},
        {UI_EVT_SESSION_LOST, "RESOLVE FAILED"},
        {UI_EVT_SESSION_LOST, "CONNECT FAILED"},
        {UI_EVT_ERROR, "CONNECT REFUSED"},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        reset();
        s_state.sites.count = 2;
        send_key(UI_KEY_SELECT);
        send_key(UI_KEY_CROSS);
        CHECK(s_state.sites.connect_from_sites == 1);

        UiStateEvent event = connect_fail_event(cases[i].kind, cases[i].text);
        send_event(&event);
        CHECK(s_state.screen == UI_SCREEN_SITES);
        CHECK(s_state.focus == UI_FOCUS_SITES);
        CHECK(s_state.sites.connecting == 0);
        CHECK(s_state.sites.connect_from_sites == 0);
        CHECK(s_state.sites.login_failed == 1);
        CHECK(strcmp(s_state.sites.reply, cases[i].text) == 0);
        CHECK(s_state.panes[UI_PANE_REMOTE].connected == 0);
    }

    /* The stored reason is not cleared by an unrelated local error. */
    UiStateEvent local = connect_fail_event(UI_EVT_ERROR, "NO FOLDER");
    local.pane = UI_PANE_LOCAL;
    send_event(&local);
    CHECK(s_state.sites.login_failed == 1);
    CHECK(strcmp(s_state.sites.reply, "CONNECT REFUSED") == 0);

    /* An unrelated error while the attempt is in flight does not consume it. */
    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_CROSS);
    local = connect_fail_event(UI_EVT_ERROR, "NO FOLDER");
    local.pane = UI_PANE_LOCAL;
    send_event(&local);
    CHECK(s_state.sites.connecting == 1);
    CHECK(s_state.sites.connect_from_sites == 1);
    CHECK(s_state.sites.login_failed == 0);
}

/* A failure that arrives after the user left SITES keeps the current screen
 * and puts the mapped reason on the dock's message line and the site card. */
static void test_connect_failure_after_leaving_sites(void)
{
    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    UiStateEvent event =
        connect_fail_event(UI_EVT_SESSION_LOST, "RESOLVE FAILED");
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.focus == UI_FOCUS_LIST);
    CHECK(strcmp(s_state.status, "RESOLVE FAILED") == 0);
    CHECK(s_state.sites.login_failed == 1);
    CHECK(strcmp(s_state.sites.reply, "RESOLVE FAILED") == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);

    /* The same holds on another screen, and for a rejected host. */
    reset();
    s_state.sites.count = 2;
    send_key(UI_KEY_SELECT);
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_CIRCLE);
    send_key(UI_KEY_START);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    event = connect_fail_event(UI_EVT_ERROR, "CONNECT REFUSED");
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    CHECK(s_state.focus == UI_FOCUS_SERVER);
    CHECK(strcmp(s_state.status, "CONNECT REFUSED") == 0);
    CHECK(strcmp(s_state.sites.reply, "CONNECT REFUSED") == 0);
}

/* A pane reconnect is not a SITES connect; its success does not close a
 * screen the user moved to. */
static void test_pane_reconnect_not_from_sites(void)
{
    reset();
    send_key(UI_KEY_R1);
    UiStateEvent lost = connect_fail_event(UI_EVT_SESSION_LOST, "CONTROL LOST");
    send_event(&lost);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);

    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RECONNECT) != NULL);
    CHECK(s_state.sites.connecting == 1);
    CHECK(s_state.sites.connect_from_sites == 0);

    UiStateEvent event = connect_ok_event();
    send_event(&event);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 0);
}

/* ACTIONS, SITES, and SERVER stay reachable on a lost remote view so the
 * switch row can still take the user to the local pane (R7, KTD4). */
static void test_screen_keys_on_lost_view(void)
{
    reset();
    send_key(UI_KEY_R1);
    UiStateEvent lost = connect_fail_event(UI_EVT_SESSION_LOST, "CONTROL LOST");
    send_event(&lost);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 1);

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.pane == UI_PANE_REMOTE);
    CHECK(s_state.actions.visible_count == 2);
    CHECK(s_state.actions.visible[0] == UI_ACTION_RECONNECT);
    CHECK(s_state.actions.visible[1] == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.enabled[UI_ACTION_SWITCH_LOCAL] == 1);
    s_state.actions.selected = UI_ACTION_SWITCH_LOCAL;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.right_view == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.active_pane == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    reset();
    send_key(UI_KEY_R1);
    lost = connect_fail_event(UI_EVT_SESSION_LOST, "CONTROL LOST");
    send_event(&lost);
    send_key(UI_KEY_SELECT);
    CHECK(s_state.screen == UI_SCREEN_SITES);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    send_key(UI_KEY_START);
    CHECK(s_state.screen == UI_SCREEN_SERVER);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);

    /* Cross still reconnects and Circle still dismisses. */
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RECONNECT) != NULL);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.panes[UI_PANE_REMOTE].session_lost == 0);
}

static void test_remote_marks_pruned(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    /* The same remote folder is listed without B.BIN. */
    UiRow without[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "REMOTE", .type = UI_ROW_DIR},
    };
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, without, 2, 0);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);

    /* R15/D166: a mark in another remote folder is dropped when the root
     * listing begins. */
    s_state.panes[UI_PANE_REMOTE].path[0] = '\0';
    snprintf(s_state.panes[UI_PANE_REMOTE].path,
             sizeof(s_state.panes[UI_PANE_REMOTE].path), "/SUB");
    UiRow sub[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "KEEP.BIN", .type = UI_ROW_FILE},
    };
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, sub, 2, 0);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.path, sizeof(event.path), "/");
    send_event(&event);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_remote_rows, 3, 0);
    CHECK(mark_count(UI_PANE_REMOTE) == 0);
}

static void test_remote_multi_download(void)
{
    reset();
    UiRow rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "ONE.TXT", .type = UI_ROW_FILE, .size = 3, .size_known = 1},
        {.name = "TWO.TXT", .type = UI_ROW_FILE, .size = 5, .size_known = 1},
    };
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_SQUARE);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 2);

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.selected == UI_ACTION_DOWNLOAD);
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    for (int i = 0; i < s_command_count; ++i) {
        CHECK(s_commands[i].type == UI_CMD_RUN_ACTION);
        CHECK(s_commands[i].action == UI_ACTION_DOWNLOAD);
        CHECK(s_commands[i].pane == UI_PANE_REMOTE);
    }
    CHECK(strcmp(s_commands[0].path, "/ONE.TXT") == 0);
    CHECK(strcmp(s_commands[1].path, "/TWO.TXT") == 0);
    CHECK(strcmp(s_commands[0].path2, "ux0:data") == 0);
    CHECK(s_commands[0].total == 3 && s_commands[0].total_known == 1);
    CHECK(s_commands[1].total == 5 && s_commands[1].total_known == 1);
}

static void test_remote_download_from_all_drives(void)
{
    reset();
    /* The local pane starts at the virtual ALL DRIVES root (D53). A download
     * with no concrete folder must reach the worker's ux0:data fallback. */
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.selected == UI_ACTION_DOWNLOAD);
    send_key(UI_KEY_CROSS);

    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DOWNLOAD);
    CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path2, "*") == 0);
    CHECK(strcmp(s_state.status, "PATH TOO LONG") != 0);
}

static void test_high_risk_delete_warning(void)
{
    reset();
    UiRow rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "X.SUPRX", .type = UI_ROW_FILE, .size = 1, .size_known = 1},
    };
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ur0:tai");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, rows, 2, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 1;

    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DELETE;
    send_key(UI_KEY_CROSS);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_DELETE);
    CHECK(strstr(s_state.confirm.warning, "UNDONE") != NULL);
    CHECK(strstr(s_state.confirm.warning, "BOOTING") == NULL);
}

static void test_remote_volume_root_open(void)
{
    reset();
    /* The Vita server lists its volumes as UX0:/UR0:/UMA0:. The colon makes
     * the row unsafe for transfers, but it must still open as a directory. */
    UiRow rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "UX0:", .type = UI_ROW_DIR, .unsafe = 1},
    };
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, rows, 2, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_CROSS);

    UiCommand *open = command(UI_CMD_OPEN_PATH);
    CHECK(open != NULL);
    if (open != NULL) {
        CHECK(open->pane == UI_PANE_REMOTE);
        CHECK(strcmp(open->path, "/UX0:") == 0);
    }
    CHECK(s_state.panes[UI_PANE_REMOTE].loading == 1);
    CHECK(strcmp(s_state.status, "UNSAFE NAME") != 0);
}

static void test_remote_marked_dir_delete_type(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* REMOTE, a directory */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DELETE;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    s_state.confirm.choice_focus = 1;
    send_key(UI_KEY_CROSS);

    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DELETE);
    CHECK(command(UI_CMD_RUN_ACTION)->source_type == UI_ROW_DIR);
    CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path, "/REMOTE") == 0);
}

static void test_remote_refresh_action(void)
{
    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_REFRESH] == 1);
    s_state.actions.selected = UI_ACTION_REFRESH;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_REFRESH) != NULL);
    CHECK(command(UI_CMD_REFRESH)->pane == UI_PANE_REMOTE);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static void test_remote_unsafe_and_folder(void)
{
    reset();
    UiRow rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "A/B", .type = UI_ROW_FILE, .size = 1, .unsafe = 1},
        {.name = "FOLDER", .type = UI_ROW_DIR},
    };
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, rows, 3, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD], "UNSAFE NAME") ==
          0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DELETE], "UNSAFE NAME") ==
          0);
    send_key(UI_KEY_CIRCLE);

    /* R1: the card opens for the unsafe name; it builds no local path. The
     * transfer row keeps refusing it. */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(strcmp(s_state.preview.name, "A/B") == 0);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(s_command_count == 0);
    CHECK(strstr(s_state.status, "UNSAFE NAME") == NULL);
    CHECK(s_state.panes[UI_PANE_REMOTE].error[0] == '\0');
    send_key(UI_KEY_UP);
    CHECK(s_state.preview.state == UI_PREVIEW_UP);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.panes[UI_PANE_REMOTE].error[0] == '\0');

    /* A folder is a valid source now: recursion replaces D65's refusal
     * (R1, R22/R23). */
    reset();
    UiRow folder[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "FOLDER", .type = UI_ROW_DIR},
    };
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, folder, 2, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 1);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD],
                 "FOLDER NOT SUPPORTED") != 0);
    send_key(UI_KEY_CIRCLE);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 1);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD],
                 "FOLDER NOT SUPPORTED") != 0);
}

static void test_cursor_copy_folder(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* folder */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 1);
    CHECK(strcmp(s_state.clip_paths[0].text, "ux0:data/folder") == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static void test_three_view_model(void)
{
    memset(&s_state, 0, sizeof(s_state));
    memset(s_local_marks, 0, sizeof(s_local_marks));
    memset(s_remote_marks, 0, sizeof(s_remote_marks));
    memset(s_local_right_marks, 0, sizeof(s_local_right_marks));

    UiMark *marks[UI_PANE_COUNT] = {s_local_marks, s_remote_marks,
                                    s_local_right_marks};
    int caps[UI_PANE_COUNT] = {16, 16, 16};
    ui_state_init(&s_state, marks, caps);

    CHECK(UI_PANE_LOCAL == 0);
    CHECK(UI_PANE_COUNT == 3);
    CHECK(s_state.right_view == UI_PANE_REMOTE);
    CHECK(ui_pane_right_view(&s_state) == UI_PANE_REMOTE);
    CHECK(ui_pane_remote_view() == UI_PANE_REMOTE);
    CHECK(ui_pane_is_local(UI_PANE_LOCAL) == 1);
    CHECK(ui_pane_is_local(UI_PANE_LOCAL_RIGHT) == 1);
    CHECK(ui_pane_is_local(UI_PANE_REMOTE) == 0);

    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL].path, "*") == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].connected == 1);
    CHECK(strcmp(s_state.panes[UI_PANE_REMOTE].path, "/") == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 0);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL_RIGHT].path, "*") == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].connected == 1);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].marks == s_local_right_marks);
}

/* L/R moves between the left slot and the right slot's current view, and each
 * view keeps its folder, cursor, scroll, and marks (KTD1). */
static void test_views_keep_state(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.panes[UI_PANE_LOCAL].scroll = 1;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    s_state.panes[UI_PANE_LOCAL_RIGHT].scroll = 1;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL_RIGHT) == 1);
    CHECK(ui_state_is_marked(&s_state, UI_PANE_LOCAL_RIGHT, "ur0:data/C.TXT"));

    s_state.right_view = UI_PANE_REMOTE;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL;
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_LOCAL_RIGHT);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL].path, "ux0:data") == 0);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL_RIGHT].path, "ur0:data") == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL].scroll == 1);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].selected == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].scroll == 1);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    CHECK(mark_count(UI_PANE_LOCAL_RIGHT) == 1);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    send_key(UI_KEY_L1);
    CHECK(s_state.active_pane == UI_PANE_LOCAL);

    s_state.right_view = UI_PANE_REMOTE;
    s_state.active_pane = UI_PANE_LOCAL;
    send_key(UI_KEY_R1);
    CHECK(s_state.active_pane == UI_PANE_REMOTE);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].selected == 2);
    CHECK(mark_count(UI_PANE_LOCAL_RIGHT) == 1);
}

/* A listing in the right local view publishes into its own slot and leaves the
 * left view's rows, cursor, and marks untouched. */
static void test_right_local_listing_independent(void)
{
    reset();
    const UiRow *left_rows = s_state.panes[UI_PANE_LOCAL].rows;
    int left_count = s_state.panes[UI_PANE_LOCAL].row_count;
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_BEGIN;
    event.pane = UI_PANE_LOCAL_RIGHT;
    snprintf(event.path, sizeof(event.path), "ur0:data/sub");
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_LOCAL].row_count == left_count);
    CHECK(s_state.panes[UI_PANE_LOCAL].rows == left_rows);
    CHECK(s_state.panes[UI_PANE_LOCAL].selected == 2);

    UiRow sub_rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "SUB.TXT", .type = UI_ROW_FILE, .size = 1, .size_known = 1},
    };
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SET_ROWS;
    event.pane = UI_PANE_LOCAL_RIGHT;
    event.rows = sub_rows;
    event.row_count = 2;
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].row_count == 2);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].rows == sub_rows);
    CHECK(s_state.panes[UI_PANE_LOCAL].rows == left_rows);
    CHECK(s_state.panes[UI_PANE_LOCAL].row_count == left_count);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_LISTING_END;
    event.pane = UI_PANE_LOCAL_RIGHT;
    event.ok = 1;
    send_event(&event);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL_RIGHT].path,
                 "ur0:data/sub") == 0);
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL].path, "ux0:data") == 0);

    /* An eager local open that fails clears its own READING latch. */
    s_state.panes[UI_PANE_LOCAL_RIGHT].loading = 1;
    snprintf(s_state.panes[UI_PANE_LOCAL_RIGHT].pending_path,
             sizeof(s_state.panes[UI_PANE_LOCAL_RIGHT].pending_path),
             "ur0:bad");
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_ERROR;
    event.pane = UI_PANE_LOCAL_RIGHT;
    snprintf(event.text, sizeof(event.text), "INVALID PATH");
    send_event(&event);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].loading == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].pending_path[0] == '\0');
    CHECK(strcmp(s_state.panes[UI_PANE_LOCAL_RIGHT].error,
                 "INVALID PATH") == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].error[0] == '\0');
}

/* A download always targets the left local view; an upload targets the remote
 * view only while the right slot shows it (KTD1, AE10). Cross no longer sends,
 * so the two ledger rows carry the target. */
static void test_transfer_targets(void)
{
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL_RIGHT].path,
             sizeof(s_state.panes[UI_PANE_LOCAL_RIGHT].path), "ur0:other");

    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.selected == UI_ACTION_DOWNLOAD);
    send_key(UI_KEY_CROSS);
    UiCommand *download = command(UI_CMD_RUN_ACTION);
    CHECK(download != NULL);
    if (download != NULL) {
        CHECK(download->action == UI_ACTION_DOWNLOAD);
        CHECK(download->pane == UI_PANE_REMOTE);
        CHECK(strcmp(download->path2, "ux0:data") == 0);
    }

    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    UiCommand *upload = command(UI_CMD_RUN_ACTION);
    CHECK(upload != NULL);
    if (upload != NULL) {
        CHECK(upload->action == UI_ACTION_UPLOAD);
        CHECK(upload->pane == UI_PANE_LOCAL);
        CHECK(strcmp(upload->path2, "/") == 0);
    }

    /* The right local view uploads to the shown remote view. */
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2; /* C.TXT */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    upload = command(UI_CMD_RUN_ACTION);
    CHECK(upload != NULL);
    if (upload != NULL) {
        CHECK(upload->action == UI_ACTION_UPLOAD);
        CHECK(upload->pane == UI_PANE_LOCAL_RIGHT);
        CHECK(strcmp(upload->path2, "/") == 0);
    }

    /* With both panes local there is no upload target. */
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "NO REMOTE VIEW") ==
          0);
    s_state.actions.selected = UI_ACTION_UPLOAD;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) == NULL);
    CHECK(strcmp(s_state.status, "ACTION UNAVAILABLE") == 0);
    send_key(UI_KEY_CIRCLE);

    /* ACTIONS names the same target and dims UPLOAD in both-local mode. */
    s_state.right_view = UI_PANE_REMOTE;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.other, "/") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 1);

    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.other[0] == '\0');
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_UPLOAD], "NO REMOTE VIEW") ==
          0);

    /* The right local view's ledger follows the same target rule. */
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.pane == UI_PANE_LOCAL_RIGHT);
    CHECK(s_state.actions.other[0] == '\0');
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);

    s_state.right_view = UI_PANE_REMOTE;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.other, "ux0:data") == 0);

    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.other, "/") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 1);
}

/* A lost session clears only the remote view's marks; both local views keep
 * their rows, cursor, and marks. */
static void test_session_loss_only_remote(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_SQUARE);
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    send_key(UI_KEY_SQUARE);
    s_state.right_view = UI_PANE_REMOTE;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    CHECK(mark_count(UI_PANE_LOCAL_RIGHT) == 1);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);

    const UiRow *right_rows = s_state.panes[UI_PANE_LOCAL_RIGHT].rows;
    int right_count = s_state.panes[UI_PANE_LOCAL_RIGHT].row_count;
    int right_selected = s_state.panes[UI_PANE_LOCAL_RIGHT].selected;

    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL LOST");
    send_event(&event);

    CHECK(mark_count(UI_PANE_REMOTE) == 0);
    CHECK(mark_count(UI_PANE_LOCAL) == 1);
    CHECK(mark_count(UI_PANE_LOCAL_RIGHT) == 1);
    CHECK(s_state.panes[UI_PANE_REMOTE].connected == 0);
    CHECK(s_state.panes[UI_PANE_LOCAL].connected == 1);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].connected == 1);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].rows == right_rows);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].row_count == right_count);
    CHECK(s_state.panes[UI_PANE_LOCAL_RIGHT].selected == right_selected);
}

/* KTD5/R15: the move question and the move/phase fields on the dock. */
static void test_folder_move_prompt_and_dock(void)
{
    reset();
    s_confirm_items[0].name = "SRC";
    s_confirm_items[0].size = 0;
    s_confirm_items[0].size_known = 0;
    s_confirm_items[1].name = "OTHER";
    s_confirm_items[1].size = 0;
    s_confirm_items[1].size_known = 0;
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_MOVE;
    event.pane = UI_PANE_REMOTE;
    event.items = s_confirm_items;
    event.item_count = 2;
    snprintf(event.text, sizeof(event.text), "4 ENTRIES");
    send_event(&event);

    CHECK(s_state.screen == UI_SCREEN_CONFIRM);
    CHECK(s_state.confirm.kind == UI_CONFIRM_MOVE);
    CHECK(strcmp(s_state.confirm.title, "MOVE") == 0);
    CHECK(strcmp(s_state.confirm.context, "4 ENTRIES") == 0);
    CHECK(s_state.confirm.item_count == 2);
    CHECK(strcmp(s_state.confirm.items[0].name, "SRC") == 0);
    CHECK(strcmp(s_state.confirm.items[1].name, "OTHER") == 0);
    CHECK(strstr(s_state.confirm.warning, "NO SOURCE IS DELETED") != NULL);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_MOVE);
    CHECK(s_state.confirm.choice_count == 2);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_CONFIRM) != NULL);
    CHECK(command(UI_CMD_CONFIRM)->choice == UI_CHOICE_MOVE);

    reset();
    UiStateEvent started;
    memset(&started, 0, sizeof(started));
    started.kind = UI_EVT_TRANSFER_STARTED;
    started.direction = XFER_DIR_DOWNLOAD;
    started.direction_known = 1;
    started.phase = XFER_PHASE_SCAN;
    started.phase_known = 1;
    started.move = 1;
    snprintf(started.text, sizeof(started.text), "SRC");
    send_event(&started);
    CHECK(s_state.dock.active == 1);
    CHECK(s_state.dock.phase == XFER_PHASE_SCAN);
    CHECK(s_state.dock.phase_known == 1);
    CHECK(s_state.dock.move == 1);

    UiStateEvent done;
    memset(&done, 0, sizeof(done));
    done.kind = UI_EVT_TRANSFER_DONE;
    done.direction = XFER_DIR_DOWNLOAD;
    done.direction_known = 1;
    done.phase = XFER_PHASE_DELETE;
    done.phase_known = 1;
    done.move = 1;
    done.bytes = 5;
    done.total = 5;
    done.total_known = 1;
    snprintf(done.text, sizeof(done.text), "SRC");
    send_event(&done);
    CHECK(s_state.dock.state == UI_DOCK_DONE);
    CHECK(s_state.dock.move == 1);
    CHECK(s_state.dock.phase == XFER_PHASE_DELETE);
}

/* U6/R22/R25: the remote ledger sorts by operation class and scrolls one whole
 * row at a time; the left local ledger is ten rows with no switch. */
static void test_remote_ledger_order_and_scroll(void)
{
    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    static const UiAction order[] = {
        UI_ACTION_DOWNLOAD,   UI_ACTION_COPY,       UI_ACTION_MOVE,
        UI_ACTION_NEW_FOLDER, UI_ACTION_NEW_TEXT,   UI_ACTION_RENAME,
        UI_ACTION_INSTALL,    UI_ACTION_PREVIEW,    UI_ACTION_DELETE,
        UI_ACTION_REFRESH,    UI_ACTION_DISCONNECT, UI_ACTION_SWITCH_LOCAL,
    };
    CHECK(s_state.actions.visible_count == 12);
    for (int i = 0; i < 12; ++i)
        CHECK(s_state.actions.visible[i] == (int)order[i]);
    CHECK(s_state.actions.first == 0);

    /* Ten rows draw; the switch is the one below the fold. */
    for (int i = 0; i < 9; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_REFRESH);
    CHECK(s_state.actions.first == 0);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_DISCONNECT);
    CHECK(s_state.actions.first == 1);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.first == 2);

    send_key(UI_KEY_UP);
    CHECK(s_state.actions.selected == UI_ACTION_DISCONNECT);
    CHECK(s_state.actions.first == 2);
    for (int i = 0; i < 10; ++i)
        send_key(UI_KEY_UP);
    CHECK(s_state.actions.selected == UI_ACTION_DOWNLOAD);
    CHECK(s_state.actions.first == 0);

    /* The left local ledger is eleven rows with no switch: transfer out,
     * create, package, inspect, destructive. */
    reset();
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 11);
    CHECK(s_state.actions.visible[0] == UI_ACTION_COPY);
    CHECK(s_state.actions.visible[1] == UI_ACTION_MOVE);
    CHECK(s_state.actions.visible[2] == UI_ACTION_UPLOAD);
    CHECK(s_state.actions.visible[3] == UI_ACTION_NEW_FOLDER);
    CHECK(s_state.actions.visible[4] == UI_ACTION_NEW_TEXT);
    CHECK(s_state.actions.visible[5] == UI_ACTION_RENAME);
    CHECK(s_state.actions.visible[6] == UI_ACTION_COMPRESS);
    CHECK(s_state.actions.visible[7] == UI_ACTION_INSTALL);
    CHECK(s_state.actions.visible[8] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[9] == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.visible[10] == UI_ACTION_DELETE);
    CHECK(!visible_has(UI_ACTION_SWITCH_LOCAL));
    CHECK(s_state.actions.first == 0);

    /* The right local view keeps its switch and both archive rows. */
    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(s_state.actions.visible[8] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[9] == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.visible[10] == UI_ACTION_DELETE);
    CHECK(s_state.actions.visible[11] == UI_ACTION_SWITCH_REMOTE);
}

/* D111: an armed set takes the first four rows on both panes, keeps COPY and
 * MOVE live, and makes all three ledgers scroll. */
static void test_armed_ledger_orders(void)
{
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");

    send_key(UI_KEY_TRIANGLE);
    static const UiAction left[] = {
        UI_ACTION_PASTE,           UI_ACTION_COPY,
        UI_ACTION_MOVE,            UI_ACTION_CLEAR_CLIPBOARD,
        UI_ACTION_UPLOAD,          UI_ACTION_NEW_FOLDER,
        UI_ACTION_NEW_TEXT,        UI_ACTION_RENAME,
        UI_ACTION_COMPRESS,        UI_ACTION_INSTALL,
        UI_ACTION_PREVIEW,         UI_ACTION_EXTRACT,
        UI_ACTION_DELETE,
    };
    CHECK(s_state.actions.visible_count == 13);
    for (int i = 0; i < 13; ++i)
        CHECK(s_state.actions.visible[i] == (int)left[i]);
    CHECK(s_state.actions.selected == UI_ACTION_PASTE);

    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 14);
    CHECK(s_state.actions.visible[0] == UI_ACTION_PASTE);
    CHECK(s_state.actions.visible[10] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[11] == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.visible[12] == UI_ACTION_DELETE);
    CHECK(s_state.actions.visible[13] == UI_ACTION_SWITCH_REMOTE);

    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    static const UiAction remote[] = {
        UI_ACTION_PASTE,      UI_ACTION_COPY,
        UI_ACTION_MOVE,       UI_ACTION_CLEAR_CLIPBOARD,
        UI_ACTION_NEW_FOLDER, UI_ACTION_NEW_TEXT,
        UI_ACTION_RENAME,     UI_ACTION_INSTALL,
        UI_ACTION_PREVIEW,    UI_ACTION_DELETE,
        UI_ACTION_REFRESH,    UI_ACTION_DISCONNECT,
        UI_ACTION_SWITCH_LOCAL,
    };
    CHECK(s_state.actions.visible_count == 13);
    for (int i = 0; i < 13; ++i)
        CHECK(s_state.actions.visible[i] == (int)remote[i]);
    CHECK(!visible_has(UI_ACTION_DOWNLOAD));

    for (int i = 0; i < 12; ++i)
        send_key(UI_KEY_DOWN);
    CHECK(s_state.actions.selected == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.first == 3);
}

/* R10/R12: the remote MOVE row is live for a file and a folder, reaches the
 * left local view, and dims with the two read-only reasons. */
static void test_remote_move_actions(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible[1] == UI_ACTION_COPY);
    CHECK(s_state.actions.visible[2] == UI_ACTION_MOVE);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 1);

    s_state.actions.selected = UI_ACTION_MOVE;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DOWNLOAD);
    CHECK(command(UI_CMD_RUN_ACTION)->move == 1);
    CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path, "/B.BIN") == 0);
    CHECK(strcmp(command(UI_CMD_RUN_ACTION)->path2, "ux0:data") == 0);

    /* A folder is a source too. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* REMOTE, a folder */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 1);

    /* R12: the left local volume is read-only, so a move has nowhere to land. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "app0:data");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_MOVE],
                 "READ-ONLY MOUNT") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD],
                 "READ-ONLY MOUNT") == 0);

    /* R18: the source folder grants no write. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_MOVE], "READ ONLY") == 0);
}

/* R10/R19: PASTE takes DOWNLOAD's row while a local clipboard is armed, reads
 * READ ONLY in a read-only folder, and CLEAR restores DOWNLOAD. */
static void test_remote_paste_slot(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 13);
    CHECK(s_state.actions.visible[0] == UI_ACTION_PASTE);
    CHECK(!visible_has(UI_ACTION_DOWNLOAD));
    CHECK(s_state.actions.selected == UI_ACTION_PASTE);

    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible[0] == UI_ACTION_PASTE);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "READ ONLY") == 0);

    /* CLEAR lives in the local ledger; once it runs, DOWNLOAD is back. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    CHECK(visible_has(UI_ACTION_CLEAR_CLIPBOARD));
    s_state.actions.selected = UI_ACTION_CLEAR_CLIPBOARD;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);
    /* A cleared set leaves no stale origin behind. */
    CHECK(s_state.clip_origin == UI_CLIP_ORIGIN_LOCAL);
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible[0] == UI_ACTION_DOWNLOAD);
    CHECK(visible_has(UI_ACTION_DOWNLOAD));
}

/* R11: a remote paste emits one command per clipboard path into the current
 * remote folder, with the clipboard's intent; the set disarms at its
 * terminal, not at the emit (U1/KD2). */
static void test_remote_paste_emits(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.clip_mode = UI_CLIP_MOVE;
    s_state.clip_count = 2;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    snprintf(s_state.clip_paths[1].text, sizeof(s_state.clip_paths[1].text),
             "ux0:data/folder");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible[0] == UI_ACTION_PASTE);
    s_state.actions.selected = UI_ACTION_PASTE;
    send_key(UI_KEY_CROSS);

    CHECK(s_command_count == 2);
    for (int i = 0; i < 2; ++i) {
        CHECK(s_commands[i].type == UI_CMD_RUN_ACTION);
        CHECK(s_commands[i].action == UI_ACTION_MOVE);
        CHECK(s_commands[i].pane == UI_PANE_REMOTE);
        CHECK(strcmp(s_commands[i].path2, "/") == 0);
        CHECK(s_commands[i].batch_total == 2);
    }
    CHECK(strcmp(s_commands[0].path, "ux0:data/A.TXT") == 0);
    CHECK(strcmp(s_commands[1].path, "ux0:data/folder") == 0);
    CHECK(s_state.clip_mode == UI_CLIP_MOVE);
    CHECK(s_state.clip_count == 2);

    /* The terminal consumes the set it captured. */
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_TRANSFER_DONE;
    event.batch_id = s_commands[0].batch_id;
    event.item_index = 2;
    event.item_total = 2;
    send_event(&event);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);
    CHECK(s_state.clip_count == 0);
}

/* D106-D110: one clipboard with an origin. A remote COPY arms it with the
 * row's type and size, a remote MOVE leaves it alone, and the session funnels
 * drop a remote set without touching a local one. */
static void test_remote_clipboard_arm(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN */
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_origin == UI_CLIP_ORIGIN_REMOTE);
    CHECK(s_state.clip_count == 1);
    CHECK(strcmp(s_state.clip_paths[0].text, "/B.BIN") == 0);
    CHECK(s_state.clip_types[0] == UI_ROW_FILE);
    CHECK(s_state.clip_sizes[0] == 5);
    CHECK(s_state.clip_size_known[0] == 1);

    /* No mark: the row under the cursor, and a folder keeps its type. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* REMOTE, a folder */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_origin == UI_CLIP_ORIGIN_REMOTE);
    CHECK(s_state.clip_count == 1);
    CHECK(strcmp(s_state.clip_paths[0].text, "/REMOTE") == 0);
    CHECK(s_state.clip_types[0] == UI_ROW_DIR);
    CHECK(s_state.clip_size_known[0] == 0);

    /* D107: a remote MOVE is still the one-shot verified move. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_MOVE;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DOWNLOAD);
    CHECK(command(UI_CMD_RUN_ACTION)->move == 1);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);
    CHECK(s_state.clip_count == 0);

    /* D112: a local COPY replaces a remote set and flips the origin. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_origin == UI_CLIP_ORIGIN_LOCAL);
    CHECK(s_state.clip_count == 1);
    CHECK(strcmp(s_state.clip_paths[0].text, "ux0:data/A.TXT") == 0);

    /* Each marked entry freezes its own type and size, not the first one's. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* REMOTE, a folder */
    send_key(UI_KEY_SQUARE);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_SQUARE); /* B.BIN, a file */
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_COPY;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.clip_count == 2);
    CHECK(s_state.clip_types[0] == UI_ROW_DIR);
    CHECK(s_state.clip_size_known[0] == 0);
    CHECK(s_state.clip_types[1] == UI_ROW_FILE);
    CHECK(s_state.clip_sizes[1] == 5);
    CHECK(s_state.clip_size_known[1] == 1);
}

/* D110: a remote set dies with its session; a local set does not, and a
 * local ledger holding a remote set leaves the dead session behind. */
static void test_remote_clipboard_session(void)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_SESSION_LOST;
    event.pane = UI_PANE_REMOTE;
    snprintf(event.text, sizeof(event.text), "CONTROL LOST");

    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    send_event(&event);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);
    CHECK(s_state.clip_origin == UI_CLIP_ORIGIN_LOCAL);
    CHECK(s_state.clip_count == 0);

    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 2;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_event(&event);
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 2);

    /* A local pane with ACTIONS open leaves for WORKSPACE, because the ledger's
     * rows described the session that just died. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(visible_has(UI_ACTION_PASTE));
    send_event(&event);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_PASTE));

    /* A user disconnect says the clip went with it; with none it is plain. */
    reset();
    send_key(UI_KEY_R1);
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DISCONNECT;
    send_key(UI_KEY_CROSS);
    CHECK(strcmp(s_state.status, "DISCONNECTED - CLIPBOARD CLEARED") == 0);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);

    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_DISCONNECT;
    send_key(UI_KEY_CROSS);
    CHECK(strcmp(s_state.status, "DISCONNECTED") == 0);

    /* D110: a reconnect attempt is the third funnel. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].session_lost = 1;
    send_key(UI_KEY_CROSS); /* RECONNECT */
    CHECK(command(UI_CMD_RECONNECT) != NULL);
    CHECK(s_state.clip_mode == UI_CLIP_NONE);
    CHECK(s_state.clip_count == 0);
}

/* D108/D109: a remote set pastes as a download into the active local folder,
 * carries the frozen types, and a COPY set survives for a second paste. */
static void test_remote_clipboard_paste(void)
{
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 2;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/folder");
    s_state.clip_types[0] = UI_ROW_DIR;
    snprintf(s_state.clip_paths[1].text, sizeof(s_state.clip_paths[1].text),
             "/B.BIN");
    s_state.clip_types[1] = UI_ROW_FILE;
    s_state.clip_sizes[1] = 5;
    s_state.clip_size_known[1] = 1;

    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible[0] == UI_ACTION_PASTE);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 1);
    send_key(UI_KEY_CROSS);

    CHECK(s_command_count == 2);
    for (int i = 0; i < 2; ++i) {
        CHECK(s_commands[i].type == UI_CMD_RUN_ACTION);
        CHECK(s_commands[i].action == UI_ACTION_DOWNLOAD);
        CHECK(s_commands[i].move == 0);
        CHECK(s_commands[i].pane == UI_PANE_LOCAL);
        CHECK(strcmp(s_commands[i].path2, "ux0:data") == 0);
        CHECK(s_commands[i].batch_total == 2);
    }
    CHECK(strcmp(s_commands[0].path, "/folder") == 0);
    CHECK(s_commands[0].source_type == UI_ROW_DIR);
    CHECK(strcmp(s_commands[1].path, "/B.BIN") == 0);
    CHECK(s_commands[1].source_type == UI_ROW_FILE);
    /* KTD5: the frozen size reaches the command, where the download preflight
     * and the progress total read it. */
    CHECK(s_commands[0].total_known == 0);
    CHECK(s_commands[1].total == 5);
    CHECK(s_commands[1].total_known == 1);

    /* D109: a COPY paste keeps the set armed... */
    CHECK(s_state.clip_mode == UI_CLIP_COPY);
    CHECK(s_state.clip_count == 2);

    /* ...so a second destination needs no re-arm. */
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:data/two");
    send_key(UI_KEY_TRIANGLE);
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2);
    CHECK(strcmp(s_commands[0].path2, "ux0:data/two") == 0);

    /* Two entries with one basename still resolve to one destination. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 2;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/one/A.TXT");
    snprintf(s_state.clip_paths[1].text, sizeof(s_state.clip_paths[1].text),
             "/two/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.status, "SAME DESTINATION") == 0);
}

/* D108: the destination refusals a local paste already carries, plus the
 * SAME SERVER refusal that only a remote origin can produce. */
static void test_remote_clipboard_refusals(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "SAME SERVER") == 0);
    s_state.actions.selected = UI_ACTION_PASTE;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);

    /* The refusal is applied last, so a read-only folder and a running job
     * cannot mask it. */
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "SAME SERVER") == 0);
    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.phase = XFER_PHASE_SCAN;
    s_state.dock.phase_known = 1;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "SAME SERVER") == 0);

    /* A local destination still refuses: the virtual root and a read-only
     * mount are the two the reducer owns. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "ROOT") == 0);

    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "app0:data");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "READ-ONLY MOUNT") ==
          0);

    /* D108: a remote set on a local pane is a download, so the session and
     * the network lane gate it. ROOT still wins on the virtual root. */
    reset();
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "NOT CONNECTED") == 0);

    s_state.panes[UI_PANE_REMOTE].connected = 1;
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "REMOTE READING") ==
          0);

    s_state.panes[UI_PANE_REMOTE].loading = 0;
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.phase = XFER_PHASE_SCAN;
    s_state.dock.phase_known = 1;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE],
                 "TRANSFER IN PROGRESS") == 0);

    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE], "ROOT") == 0);
}

/* D108/R11: the remote COPY row and its five dim reasons, and the states where
 * COPY stays live because arming writes nothing. */
static void test_remote_copy_states(void)
{
    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(visible_has(UI_ACTION_COPY));
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COPY], "NO SELECTION") == 0);

    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_remote_unsafe_rows, 2, 0);
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COPY], "UNSAFE NAME") == 0);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COPY], "READING") == 0);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_COPY], "NOT CONNECTED") == 0);

    /* Arming writes nothing, so COPY survives a read-only folder, a running
     * job, and a read-only left view. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.phase = XFER_PHASE_SCAN;
    s_state.dock.phase_known = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "app0:data");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD],
                 "READ-ONLY MOUNT") == 0);
}

/* R3: while a folder job runs, the remote write rows, MOVE, a folder open, a
 * folder download, and PASTE dim with TRANSFER IN PROGRESS; the cursor, the
 * marks, the view switch, COPY, and a file download stay live. */
static void test_folder_job_busy_dims(void)
{
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2; /* B.BIN, a file */
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.phase = XFER_PHASE_SCAN;
    s_state.dock.phase_known = 1;
    send_key(UI_KEY_TRIANGLE);

    CHECK(s_state.actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_MOVE],
                 "TRANSFER IN PROGRESS") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_REFRESH] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_REFRESH],
                 "TRANSFER IN PROGRESS") == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_SWITCH_LOCAL] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_PASTE],
                 "TRANSFER IN PROGRESS") == 0);

    /* A folder download would be the second folder transfer. */
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* REMOTE, a folder */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_DOWNLOAD],
                 "TRANSFER IN PROGRESS") == 0);

    /* The file download still queues. */
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    ui_actions_prepare(&s_state);
    s_state.actions.selected = UI_ACTION_DOWNLOAD;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_RUN_ACTION) != NULL);
    CHECK(command(UI_CMD_RUN_ACTION)->action == UI_ACTION_DOWNLOAD);

    /* A remote folder open is refused without starting a listing. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.phase = XFER_PHASE_COPY;
    s_state.dock.phase_known = 1;
    send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.status, "TRANSFER IN PROGRESS") == 0);
    CHECK(s_state.panes[UI_PANE_REMOTE].loading == 0);

    /* Marks stay live during the job. */
    send_key(UI_KEY_SQUARE);
    CHECK(mark_count(UI_PANE_REMOTE) == 1);
}

/* R3/R24: the cancel panel names what the running phase will cost. */
static void test_cancel_phase_copy(void)
{
    static const struct {
        int phase;
        const char *text;
    } cases[] = {
        {XFER_PHASE_SCAN, "NOTHING HAS BEEN TRANSFERRED OR DELETED."},
        {XFER_PHASE_VERIFY, "THE COPIES STAY. NO SOURCE IS DELETED."},
        {XFER_PHASE_DELETE,
         "DELETED SOURCES CANNOT BE RESTORED. THE REMAINING SOURCES STAY."},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        reset();
        s_state.dock.active = 1;
        s_state.dock.state = UI_DOCK_ACTIVE;
        s_state.dock.direction = XFER_DIR_DOWNLOAD;
        s_state.dock.phase = cases[i].phase;
        s_state.dock.phase_known = 1;
        set_focus_for_test(&s_state, UI_FOCUS_DOCK);
        send_key(UI_KEY_CROSS);
        CHECK(s_state.screen == UI_SCREEN_CONFIRM);
        CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_XFER);
        CHECK(strcmp(s_state.confirm.warning, cases[i].text) == 0);
    }

    /* The copy phase keeps the removed-partial wording. */
    reset();
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.phase = XFER_PHASE_COPY;
    s_state.dock.phase_known = 1;
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(strcmp(s_state.confirm.warning,
                 "THE TRANSFERRED FILE IS REMOVED.") == 0);

    /* A local-only cancel is not a folder phase, even if the network lane
     * keeps the last job's phase for its own word. */
    reset();
    s_state.dock.phase = XFER_PHASE_DELETE;
    s_state.dock.phase_known = 1;
    s_state.local_dock.active = 1;
    s_state.local_dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.direction = XFER_DIR_LOCAL_COPY;
    set_focus_for_test(&s_state, UI_FOCUS_DOCK);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.confirm.kind == UI_CONFIRM_CANCEL_XFER);
    CHECK(strcmp(s_state.confirm.warning,
                 "THE TRANSFERRED FILE IS REMOVED.") == 0);
}

static void test_font_failure_gate(void)
{
    reset();
    CHECK(ui_state_writes_allowed(&s_state) == 1);
    s_state.font_ready = 0;
    CHECK(ui_state_writes_allowed(&s_state) == 0);

    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_COPY] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(s_state.actions.enabled[UI_ACTION_DELETE] == 0);

    reset();
    s_state.font_ready = 0;
    s_state.screen = UI_SCREEN_SITE_EDITOR;
    snprintf(s_state.editor.name, sizeof(s_state.editor.name), "HOME");
    snprintf(s_state.editor.host, sizeof(s_state.editor.host), "nas.local");
    s_state.editor.port = 21;
    s_state.editor.anonymous = 1;
    CHECK(send_key(UI_KEY_SQUARE) == 0);
    CHECK(strstr(s_state.editor.error, "FONT UNAVAILABLE") != NULL);

    reset();
    s_state.font_ready = 0;
    s_state.screen = UI_SCREEN_SERVER;
    s_state.server.run = UI_SERVER_OFF;
    s_state.server.focus_start = 1;
    CHECK(send_key(UI_KEY_CROSS) == 0);
    CHECK(strstr(s_state.status, "FONT UNAVAILABLE") != NULL);

    /* Cross on a file is a read now: the card opens under the fallback. The
     * ACTIONS write rows still refuse. */
    reset();
    s_state.font_ready = 0;
    s_state.screen = UI_SCREEN_WORKSPACE;
    s_state.focus = UI_FOCUS_LIST;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    CHECK(send_key(UI_KEY_CROSS) == 1);
    CHECK(s_commands[0].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(s_state.preview.state != UI_PREVIEW_CLOSED);
    CHECK(s_state.status[0] == '\0');
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.screen == UI_SCREEN_ACTIONS);
    CHECK(s_state.actions.enabled[UI_ACTION_PREVIEW] == 1);
    CHECK(s_state.actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strstr(s_state.actions.reason[UI_ACTION_UPLOAD],
                 "FONT UNAVAILABLE") != NULL);

    /* Deleting a saved site is a settings write. */
    reset();
    s_state.font_ready = 0;
    s_state.screen = UI_SCREEN_SITES;
    s_state.sites.count = 1;
    s_state.sites.selected = 0;
    CHECK(send_key(UI_KEY_SELECT) == 0);
    CHECK(strstr(s_state.status, "FONT UNAVAILABLE") != NULL);

    /* The server port is text entry into stored settings. */
    reset();
    s_state.font_ready = 0;
    s_state.screen = UI_SCREEN_SERVER;
    s_state.server.run = UI_SERVER_OFF;
    s_state.server.focus_start = 0;
    CHECK(send_key(UI_KEY_CROSS) == 0);
    CHECK(strstr(s_state.status, "FONT UNAVAILABLE") != NULL);
    s_state.text.open = 1;
    s_state.text.field = UI_FIELD_PORT;
    UiStateEvent port_event;
    memset(&port_event, 0, sizeof(port_event));
    port_event.kind = UI_EVT_IME_RESULT;
    port_event.ok = 1;
    snprintf(port_event.text, sizeof(port_event.text), "2121");
    CHECK(send_event(&port_event) == 0);
    CHECK(strstr(s_state.status, "FONT UNAVAILABLE") != NULL);
    CHECK(command(UI_CMD_EDIT_PORT) == NULL);
}

/* R14/KTD7: an unknown size still confirms, and the accepted fetch carries the
 * unknown size through to the worker (which then applies its 5 MB ceiling). */
static void test_preview_unknown_size_fetch(void)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    send_key(UI_KEY_CROSS);
    /* The bound row's size is unknown, as a remote listing may leave it. */
    s_state.preview.size = 0;
    s_state.preview.size_known = 0;

    memset(s_confirm_items, 0, sizeof(s_confirm_items));
    s_confirm_items[0].name = "A.TXT";
    s_confirm_items[0].size = 0;
    s_confirm_items[0].size_known = 0;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_CONFIRM_REQUEST;
    event.confirm = UI_CONFIRM_PREVIEW_SIZE;
    event.pane = UI_PANE_LOCAL;
    event.items = s_confirm_items;
    event.item_count = 1;
    send_event(&event);

    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    const UiCommand *fetch = command(UI_CMD_PREVIEW_FETCH);
    CHECK(fetch != NULL);
    if (fetch != NULL) {
        CHECK(fetch->total == 0);
        CHECK(fetch->total_known == 0);
        CHECK(strcmp(fetch->path, "ux0:data/A.TXT") == 0);
    }
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

/* R4/R16: Circle during an image fetch cancels and closes in one press. */
static void test_preview_circle_cancels_fetch(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    s_state.preview.state = UI_PREVIEW_FETCHING_IMAGE;

    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    const UiCommand *cancel = command(UI_CMD_PREVIEW_CANCEL);
    CHECK(cancel != NULL);
    if (cancel != NULL)
        CHECK(strcmp(cancel->path, "ux0:data/A.TXT") == 0);
    CHECK(s_command_count == 1);
}

/* R20: a folder peek's begin names the row's kind, so the worker knows to
 * list rather than read a file. */
static void test_preview_folder_begin_kind(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_CROSS);
    send_key(UI_KEY_UP);
    CHECK(s_command_count == 2);
    CHECK(s_commands[1].type == UI_CMD_PREVIEW_BEGIN);
    CHECK(s_commands[1].source_type == UI_ROW_DIR);
    CHECK(strcmp(s_commands[1].path, "ux0:data/folder") == 0);
}

/* U11/R25-R28: the one-field read prompt. The card opens on the worker's
 * request, Cross is the only way into the value, Circle is the only start
 * refusal, and every clear zeroes the value. */
static void password_request(unsigned token, UiPasswordOrigin origin,
                             const char *path, const char *name, int remote,
                             int wrong)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_PASSWORD_REQUIRED;
    event.prompt_id = token;
    event.value = (int)origin;
    event.pane = remote ? UI_PANE_REMOTE : UI_PANE_LOCAL;
    event.remote = remote;
    event.ok = wrong ? 0 : 1;
    snprintf(event.path, sizeof(event.path), "%s", path);
    snprintf(event.text, sizeof(event.text), "%s", name);
    (void)send_event(&event);
}

static void send_ime_result(int ok, const char *text)
{
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_IME_RESULT;
    event.ok = ok;
    if (text != NULL)
        snprintf(event.text, sizeof(event.text), "%s", text);
    (void)send_event(&event);
}

static void test_password_screen(void)
{
    reset();
    CHECK(s_state.preview.state == UI_PREVIEW_CLOSED);
    password_request(7, UI_PASSWORD_ORIGIN_EXTRACT, "ux0:data/zipcrypto.zip",
                     "ZIPCRYPTO.ZIP", 0, 0);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(s_state.password.token == 7);
    CHECK(s_state.password.origin == UI_PASSWORD_ORIGIN_EXTRACT);
    CHECK(s_state.password.remote == 0);
    CHECK(strcmp(s_state.password.path, "ux0:data/zipcrypto.zip") == 0);
    CHECK(strcmp(s_state.password.archive, "ZIPCRYPTO.ZIP") == 0);
    CHECK(strcmp(s_state.password.error, "PASSWORD REQUIRED") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_REQUIRED);
    CHECK(s_state.password.len == 0);
    CHECK(s_state.password.value[0] == '\0');
    CHECK(s_command_count == 0);

    /* One field: the d-pad and every non-committing key are inert. */
    CHECK(send_key(UI_KEY_UP) == 0);
    CHECK(send_key(UI_KEY_DOWN) == 0);
    CHECK(send_key(UI_KEY_LEFT) == 0);
    CHECK(send_key(UI_KEY_RIGHT) == 0);
    CHECK(send_key(UI_KEY_SQUARE) == 0);
    CHECK(send_key(UI_KEY_TRIANGLE) == 0);
    CHECK(send_key(UI_KEY_START) == 0);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(s_state.password.token == 7);

    /* Cross opens the IME for the one masked field. */
    CHECK(send_key(UI_KEY_CROSS) == 1);
    UiCommand *c = command(UI_CMD_OPEN_IME);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->field == UI_FIELD_ARCHIVE_PASSWORD);
        CHECK(c->index == 1); /* masked */
        CHECK(c->value == UI_PASSWORD_MAX);
        CHECK(strcmp(c->title, "ARCHIVE PASSWORD") == 0);
        CHECK(c->text[0] == '\0');
    }
    CHECK(s_state.text.open == 1);
    CHECK(s_state.text.masked == 1);
    CHECK(s_state.text.field == UI_FIELD_ARCHIVE_PASSWORD);
    CHECK(s_state.password.ime_open == 1);

    /* An empty value is not a passphrase and does not start a read. */
    send_ime_result(1, "");
    CHECK(s_command_count == 0);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(strcmp(s_state.password.error, "PASSWORD REQUIRED") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_REQUIRED);
    CHECK(s_state.password.len == 0);
    CHECK(s_state.text.open == 0);

    /* A value goes to the worker and closes the card. The value is not in the
     * command title and the card's own copy is gone. */
    CHECK(send_key(UI_KEY_CROSS) == 1);
    send_ime_result(1, "vitaftpshell");
    CHECK(s_command_count == 1);
    c = command(UI_CMD_PASSWORD_SUBMIT);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->prompt_id == 7);
        CHECK(c->value == (int)UI_PASSWORD_ORIGIN_EXTRACT);
        CHECK(strcmp(c->path, "ux0:data/zipcrypto.zip") == 0);
        CHECK(strcmp(c->text, "vitaftpshell") == 0);
        CHECK(c->title[0] == '\0');
    }
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.password.token == 0);
    CHECK(s_state.password.len == 0);
    CHECK(s_state.password.value[0] == '\0');
    CHECK(s_state.text.value[0] == '\0');

    /* A wrong-password request reopens empty with its own footer. */
    reset();
    password_request(9, UI_PASSWORD_ORIGIN_PREVIEW, "/pub/game.zip",
                     "GAME.ZIP", 1, 1);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(s_state.password.origin == UI_PASSWORD_ORIGIN_PREVIEW);
    CHECK(s_state.password.remote == 1);
    CHECK(strcmp(s_state.password.error, "WRONG PASSWORD") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_WRONG);
    CHECK(s_state.password.len == 0);

    /* An IME cancel keeps the card and the wrong footer. */
    CHECK(send_key(UI_KEY_CROSS) == 1);
    send_ime_result(0, NULL);
    CHECK(s_command_count == 0);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(strcmp(s_state.password.error, "WRONG PASSWORD") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_WRONG);
    CHECK(s_state.password.ime_open == 0);

    /* Circle is the cancel: the command carries the token and the origin,
     * and the preview behind the card is untouched. */
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    CHECK(send_key(UI_KEY_CIRCLE) == 1);
    CHECK(s_command_count == 1);
    c = command(UI_CMD_PASSWORD_CANCEL);
    CHECK(c != NULL);
    if (c != NULL) {
        CHECK(c->prompt_id == 9);
        CHECK(c->value == (int)UI_PASSWORD_ORIGIN_PREVIEW);
        CHECK(c->pane == UI_PANE_REMOTE);
        CHECK(strcmp(c->path, "/pub/game.zip") == 0);
    }
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(strcmp(s_state.status, "PASSWORD REQUIRED") == 0);
    CHECK(s_state.preview.state == UI_PREVIEW_ARCHIVE_ROOT);
    CHECK(s_state.password.token == 0);
    CHECK(s_state.password.value[0] == '\0');
    CHECK(s_state.password.path[0] == '\0');

    /* The IME-unavailable path keeps the card and starts nothing. */
    reset();
    password_request(11, UI_PASSWORD_ORIGIN_EXTRACT, "ux0:data/a.zip", "A.ZIP",
                     0, 0);
    CHECK(send_key(UI_KEY_CROSS) == 1);
    UiStateEvent unavailable;
    memset(&unavailable, 0, sizeof(unavailable));
    unavailable.kind = UI_EVT_IME_UNAVAILABLE;
    (void)send_event(&unavailable);
    CHECK(s_command_count == 0);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(strcmp(s_state.password.error, "TEXT ENTRY UNAVAILABLE") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_IME_UNAVAILABLE);
    CHECK(s_state.text.unavailable == 1);
    /* Circle still cancels rather than only dismissing the notice. */
    CHECK(send_key(UI_KEY_CIRCLE) == 1);
    CHECK(command(UI_CMD_PASSWORD_CANCEL) != NULL);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.password.value[0] == '\0');

    /* A retry after the notice restores the required footer. */
    password_request(12, UI_PASSWORD_ORIGIN_EXTRACT, "ux0:data/a.zip", "A.ZIP",
                     0, 0);
    CHECK(send_key(UI_KEY_CROSS) == 1);
    (void)send_event(&unavailable);
    CHECK(strcmp(s_state.password.error, "TEXT ENTRY UNAVAILABLE") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_IME_UNAVAILABLE);
    CHECK(send_key(UI_KEY_CROSS) == 1);
    CHECK(strcmp(s_state.password.error, "PASSWORD REQUIRED") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_REQUIRED);
    CHECK(s_state.text.unavailable == 0);

    /* A value over the field bound is refused, not truncated or submitted. */
    {
        char long_value[UI_PASSWORD_MAX + 2];
        memset(long_value, 'a', sizeof(long_value));
        long_value[sizeof(long_value) - 1] = '\0';
        send_ime_result(1, long_value);
    }
    CHECK(s_command_count == 0);
    CHECK(s_state.screen == UI_SCREEN_PASSWORD);
    CHECK(strcmp(s_state.password.error, "PASSWORD TOO LONG") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_TOO_LONG);
    CHECK(s_state.password.len == 0);

    /* A new request replaces the old card and zeroes its token/value. */
    fmt_copy(s_state.password.value, sizeof(s_state.password.value),
             "old-value");
    s_state.password.len = 9;
    CHECK(send_key(UI_KEY_CIRCLE) == 1);
    password_request(13, UI_PASSWORD_ORIGIN_PREVIEW, "/x.zip", "X.ZIP", 1, 0);
    CHECK(s_state.password.token == 13);
    CHECK(s_state.password.len == 0);
    CHECK(s_state.password.value[0] == '\0');
    CHECK(strcmp(s_state.password.error, "PASSWORD REQUIRED") == 0);
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_REQUIRED);

    /* The clear helper zeroes every reducer copy. */
    fmt_copy(s_state.password.value, sizeof(s_state.password.value),
             "vitaftpshell");
    s_state.password.len = 12;
    ui_state_password_clear(&s_state);
    CHECK(s_state.password.value[0] == '\0');
    CHECK(s_state.password.len == 0);
    CHECK(s_state.password.path[0] == '\0');
    CHECK(s_state.password.archive[0] == '\0');
    CHECK(s_state.password.token == 0);
    CHECK(s_state.password.error[0] == '\0');
    CHECK(s_state.password.error_kind == UI_PASSWORD_ERROR_NONE);
    CHECK(s_state.password.ime_open == 0);
}

/* --- U6: the text editor ------------------------------------------------- */

static uint32_t s_te_generation;

static void send_texteditor_view(UiTextEditorState state, UiTextEditorSave save,
                                 int dirty, uint32_t line_count,
                                 uint32_t cursor, const char *message)
{
    UiTextEditorView view;

    memset(&view, 0, sizeof(view));
    view.generation = ++s_te_generation;
    view.state = state;
    view.save = save;
    snprintf(view.path, sizeof(view.path), "ux0:data/A.TXT");
    view.line_count = line_count;
    view.cursor_line = cursor;
    view.dirty = dirty;
    view.visible_lines = (int)(line_count < UI_TEXTEDITOR_LINES
                                   ? line_count
                                   : UI_TEXTEDITOR_LINES);
    if (message != NULL)
        snprintf(view.message, sizeof(view.message), "%s", message);
    for (uint32_t i = 0; i < line_count && i < UI_TEXTEDITOR_LINES; ++i) {
        snprintf(view.lines[i].text, sizeof(view.lines[i].text),
                 "LINE %u", i + 1u);
        view.lines[i].len = (uint16_t)strlen(view.lines[i].text);
    }
    ui_state_set_texteditor_view(&s_state, &view);
    /* The app pushes the hold right after adoption; tests do the same so the
     * next event's command list carries only that event's commands. */
    {
        UiCommand hold;
        (void)ui_state_texteditor_hold(&s_state, &hold);
    }
}

static void enter_texteditor(void)
{
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_EDIT_TEXT;
    send_key(UI_KEY_CROSS);
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 3, 0,
                         "");
}

static void preview_text_for_edit(UiPane pane)
{
    memset(&s_state.preview, 0, sizeof(s_state.preview));
    s_state.preview.state = UI_PREVIEW_TEXT;
    s_state.preview.pane = pane;
    s_state.preview.type = UI_ROW_FILE;
    snprintf(s_state.preview.name, sizeof(s_state.preview.name), "A.TXT");
    snprintf(s_state.preview.path, sizeof(s_state.preview.path),
             "ux0:data/A.TXT");
    snprintf(s_state.preview.folder, sizeof(s_state.preview.folder),
             "ux0:data");
}

static void ime_feed(const char *text)
{
    UiStateEvent ime;

    memset(&ime, 0, sizeof(ime));
    ime.kind = UI_EVT_IME_RESULT;
    ime.ok = 1;
    ime.ime_text = text;
    ime.ime_len = strlen(text);
    snprintf(ime.text, sizeof(ime.text), "%s", text);
    send_event(&ime);
}

static void test_edit_text_ledger(void)
{
    /* A file row carries EDIT immediately after PREVIEW. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(s_state.actions.visible[8] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[9] == UI_ACTION_EDIT_TEXT);
    CHECK(s_state.actions.visible[10] == UI_ACTION_EXTRACT);
    CHECK(s_state.actions.visible[11] == UI_ACTION_DELETE);
    CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 1);

    /* A folder, `..`, a package, and an archive have no row at all. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 11);
    CHECK(!visible_has(UI_ACTION_EDIT_TEXT));

    reset();
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_EDIT_TEXT));

    reset();
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_package_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_EDIT_TEXT));
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    ui_actions_prepare(&s_state);
    CHECK(!visible_has(UI_ACTION_EDIT_TEXT));

    reset();
    set_archive_rows("ux0:data");
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_EDIT_TEXT));

    /* The exact path refusals, checked on a synthetic file row. */
    reset();
    {
        static const UiRow config_rows[] = {
            {.name = "..", .type = UI_ROW_UP},
            {.name = "boot_config.txt", .type = UI_ROW_FILE},
        };
        snprintf(s_state.panes[UI_PANE_LOCAL].path,
                 sizeof(s_state.panes[UI_PANE_LOCAL].path), "ur0:tai");
        ui_state_set_rows(&s_state, UI_PANE_LOCAL, config_rows, 2, 0);
        s_state.panes[UI_PANE_LOCAL].selected = 1;
        send_key(UI_KEY_TRIANGLE);
        CHECK(visible_has(UI_ACTION_EDIT_TEXT));
        CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 0);
        CHECK(strcmp(s_state.actions.reason[UI_ACTION_EDIT_TEXT],
                     "BOOT CONFIG DENIED") == 0);
    }

    reset();
    {
        static const UiRow bkp_rows[] = {
            {.name = "..", .type = UI_ROW_UP},
            {.name = "A.TXT.VTPS.BKP", .type = UI_ROW_FILE},
        };
        ui_state_set_rows(&s_state, UI_PANE_LOCAL, bkp_rows, 2, 0);
        s_state.panes[UI_PANE_LOCAL].selected = 1;
        send_key(UI_KEY_TRIANGLE);
        CHECK(visible_has(UI_ACTION_EDIT_TEXT));
        CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 0);
        CHECK(strcmp(s_state.actions.reason[UI_ACTION_EDIT_TEXT],
                     "RECOVERY COPY") == 0);
    }

    reset();
    {
        static const UiRow ro_rows[] = {
            {.name = "..", .type = UI_ROW_UP},
            {.name = "EBOOT.BIN", .type = UI_ROW_FILE},
        };
        snprintf(s_state.panes[UI_PANE_LOCAL].path,
                 sizeof(s_state.panes[UI_PANE_LOCAL].path), "os0:");
        ui_state_set_rows(&s_state, UI_PANE_LOCAL, ro_rows, 2, 0);
        s_state.panes[UI_PANE_LOCAL].selected = 1;
        send_key(UI_KEY_TRIANGLE);
        CHECK(visible_has(UI_ACTION_EDIT_TEXT));
        CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 0);
        CHECK(strcmp(s_state.actions.reason[UI_ACTION_EDIT_TEXT],
                     "READ-ONLY MOUNT") == 0);
    }

    reset();
    {
        static const UiRow protected_rows[] = {
            {.name = "..", .type = UI_ROW_UP},
            {.name = "data", .type = UI_ROW_FILE},
        };
        snprintf(s_state.panes[UI_PANE_LOCAL].path,
                 sizeof(s_state.panes[UI_PANE_LOCAL].path), "ux0:");
        ui_state_set_rows(&s_state, UI_PANE_LOCAL, protected_rows, 2, 0);
        s_state.panes[UI_PANE_LOCAL].selected = 1;
        send_key(UI_KEY_TRIANGLE);
        CHECK(visible_has(UI_ACTION_EDIT_TEXT));
        CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 0);
        CHECK(strcmp(s_state.actions.reason[UI_ACTION_EDIT_TEXT],
                     "PROTECTED PATH") == 0);
    }

    /* A remote file is present and dims READ ONLY when the folder refuses
     * writes. A disconnected session has no edit. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 13);
    CHECK(s_state.actions.visible[7] == UI_ACTION_PREVIEW);
    CHECK(s_state.actions.visible[8] == UI_ACTION_EDIT_TEXT);
    CHECK(s_state.actions.visible[12] == UI_ACTION_SWITCH_LOCAL);
    CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 1);
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.enabled[UI_ACTION_EDIT_TEXT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EDIT_TEXT], "READ ONLY") ==
          0);
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_EDIT_TEXT],
                 "NOT CONNECTED") == 0);
}

static void test_edit_text_ledger_counts(void)
{
    /* The exact rest and armed counts for a file row. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 12);

    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 13);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 13);

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 14);

    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 15);

    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "/B.BIN");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 14);
    CHECK(!visible_has(UI_ACTION_DOWNLOAD));

    /* The multi-VPK INSTALL ALL variant adds its one row at rest (13 left,
     * 14 right). An armed ledger keeps the row too, so it counts 15 and 16
     * here; the plan's armed variant line omits that row. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    set_local_marks("ux0:data/A.VPK", UI_ROW_FILE, 100, "ux0:data/B.VPK",
                    UI_ROW_FILE, 100);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 13);
    CHECK(visible_has(UI_ACTION_INSTALL_ALL));

    reset();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 2;
    set_local_marks("ux0:data/A.VPK", UI_ROW_FILE, 100, "ux0:data/B.VPK",
                    UI_ROW_FILE, 100);
    s_state.panes[UI_PANE_LOCAL_RIGHT].mark_count =
        s_state.panes[UI_PANE_LOCAL].mark_count;
    s_state.panes[UI_PANE_LOCAL_RIGHT].marks =
        s_state.panes[UI_PANE_LOCAL].marks;
    s_state.panes[UI_PANE_LOCAL_RIGHT].marked_bytes =
        s_state.panes[UI_PANE_LOCAL].marked_bytes;
    s_state.panes[UI_PANE_LOCAL_RIGHT].marked_bytes_known =
        s_state.panes[UI_PANE_LOCAL].marked_bytes_known;
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 14);
    CHECK(visible_has(UI_ACTION_INSTALL_ALL));

    /* The remote ledger never carries INSTALL ALL, even with marked VPKs. */
    reset();
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_package_rows, 3, 0);
    s_state.panes[UI_PANE_REMOTE].selected = 2;
    s_state.panes[UI_PANE_REMOTE].mark_count = 2;
    snprintf(s_remote_marks[0].path.text, sizeof(s_remote_marks[0].path.text),
             "/A.VPK");
    snprintf(s_remote_marks[1].path.text, sizeof(s_remote_marks[1].path.text),
             "/B.VPK");
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 12);
    CHECK(!visible_has(UI_ACTION_INSTALL_ALL));

    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    set_local_marks("ux0:data/A.VPK", UI_ROW_FILE, 100, "ux0:data/B.VPK",
                    UI_ROW_FILE, 100);
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "ux0:data/A.TXT");
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.actions.visible_count == 15);
}

static void test_edit_text_open(void)
{
    /* ACTIONS EDIT opens the editor for the cursor file. */
    reset();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_EDIT_TEXT;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_OPENING);
    CHECK(command(UI_CMD_TEXTEDIT_OPEN) != NULL);
    if (command(UI_CMD_TEXTEDIT_OPEN) != NULL)
        CHECK(strcmp(command(UI_CMD_TEXTEDIT_OPEN)->path,
                     "ux0:data/A.TXT") == 0);

    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 3, 0,
                         "");
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(s_state.focus == UI_FOCUS_TEXT_EDITOR);
    CHECK(s_state.texteditor.rail_focus == 0);
    CHECK(s_state.texteditor.rail_index == UI_TEXTEDITOR_ROW_FIND);

    /* The preview's Square key is the second entry. */
    reset();
    preview_text_for_edit(UI_PANE_LOCAL);
    send_key(UI_KEY_SQUARE);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_OPENING);
    CHECK(command(UI_CMD_TEXTEDIT_OPEN) != NULL);

    /* A preview that cannot be edited leaves Square to the card and has no
     * command. */
    reset();
    preview_text_for_edit(UI_PANE_LOCAL);
    snprintf(s_state.preview.path, sizeof(s_state.preview.path),
             "os0:config.txt");
    send_key(UI_KEY_SQUARE);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_CLOSED);
    CHECK(command(UI_CMD_TEXTEDIT_OPEN) == NULL);

    /* A remote preview queues its open, the card says so, and Circle cancels
     * it before the transfer. */
    reset();
    send_key(UI_KEY_R1);
    preview_text_for_edit(UI_PANE_REMOTE);
    send_key(UI_KEY_SQUARE);
    send_texteditor_view(UI_TEXTEDITOR_QUEUED, UI_TEXTEDITOR_SAVE_NONE, 0, 0,
                         0, "WAITING FOR NETWORK LANE");
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.preview.state == UI_PREVIEW_QUEUED);
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_TEXTEDIT_CANCEL_OPEN) != NULL);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_CLOSED);
    CHECK(s_state.preview.state == UI_PREVIEW_TEXT);

    /* A refused open stays on the origin. */
    reset();
    preview_text_for_edit(UI_PANE_LOCAL);
    send_key(UI_KEY_SQUARE);
    {
        UiStateEvent error;
        memset(&error, 0, sizeof(error));
        error.kind = UI_EVT_ERROR;
        error.pane = UI_PANE_LOCAL;
        snprintf(error.text, sizeof(error.text), "NOT A TEXT FILE");
        send_event(&error);
    }
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_CLOSED);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(strcmp(s_state.status, "NOT A TEXT FILE") == 0);
}

static void test_texteditor_keys(void)
{
    enter_texteditor();

    /* Triangle moves between the line list and the rail. */
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.texteditor.rail_focus == 1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(s_state.texteditor.rail_focus == 0);

    /* Up/Down moves the line cursor and keeps the window on it. */
    s_command_count = send_key(UI_KEY_DOWN);
    CHECK(s_state.texteditor.cursor_line == 1);
    CHECK(command(UI_CMD_TEXTEDIT_CURSOR) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_CURSOR)->index == 1);
    CHECK(command(UI_CMD_TEXTEDIT_CURSOR)->value == 0);
    CHECK(command(UI_CMD_TEXTEDIT_PAN) != NULL);
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_DOWN);
    CHECK(s_state.texteditor.cursor_line == 2);
    send_key(UI_KEY_UP);
    CHECK(s_state.texteditor.cursor_line == 1);

    /* Start and Select do nothing. */
    s_command_count = send_key(UI_KEY_START);
    CHECK(s_command_count == 0);
    CHECK(s_state.texteditor.cursor_line == 1);
    s_command_count = send_key(UI_KEY_SELECT);
    CHECK(s_command_count == 0);

    /* The rail runs INSERT and DELETE at the cursor. */
    send_key(UI_KEY_TRIANGLE);
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_INSERT;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2); /* INSERT + the dirty hold */
    CHECK(command(UI_CMD_TEXTEDIT_INSERT) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_INSERT)->index == 2);
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_DELETE;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_TEXTEDIT_DELETE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_DELETE)->index == 1);

    /* A clean SAVE and a clean REVERT are no-ops with their words. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 3, 1,
                         "");
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_SAVE;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.texteditor.message, "NO CHANGES") == 0);
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_REVERT;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.texteditor.message, "NO CHANGES") == 0);

    /* A dirty SAVE emits the command and a dirty REVERT asks. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 3, 1,
                         "");
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_SAVE;
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE) != NULL);
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 3, 1,
                         "");
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_REVERT;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_REVERT);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_REVERT);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);

    /* D-pad Left/Right pans horizontally; the stick pans both axes. */
    send_key(UI_KEY_TRIANGLE);
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 40, 1,
                         "");
    send_key(UI_KEY_RIGHT);
    CHECK(command(UI_CMD_TEXTEDIT_PAN) != NULL);
    CHECK(s_state.texteditor.horizontal > 0);
    send_key(UI_KEY_LEFT);
    CHECK(s_state.texteditor.horizontal == 0);
    {
        UiStateEvent stick;
        memset(&stick, 0, sizeof(stick));
        stick.kind = UI_EVT_STICK;
        stick.stick_x = 3;
        stick.stick_y = 2;
        s_command_count = send_event(&stick);
        CHECK(s_command_count == 1);
        CHECK(command(UI_CMD_TEXTEDIT_PAN) != NULL);
        CHECK(s_state.texteditor.first_line == 2);
        CHECK(s_state.texteditor.horizontal > 0);
    }

    /* REGRESSION: the worker republishes each visible line already sliced at
     * the horizontal offset. Once every slice is empty, the pan step must not
     * come from the slices, or a right pan strands the view and a left pan is
     * dead. The pan is bounded by the longest line and always comes back. */
    {
        UiTextEditorView view;
        static const char *const bodies[] = {"ABCDEFGH", "EFGH", ""};
        int i;

        s_state.texteditor.first_line = 0;
        s_state.texteditor.horizontal = 0;
        for (i = 0; i < 3; ++i) {
            memset(&view, 0, sizeof(view));
            view.generation = ++s_te_generation;
            view.state = UI_TEXTEDITOR_OPEN;
            view.save = UI_TEXTEDITOR_SAVE_NONE;
            snprintf(view.path, sizeof(view.path), "ux0:data/A.TXT");
            view.line_count = 1;
            view.cursor_line = 0;
            view.visible_lines = 1;
            view.horizontal = s_state.texteditor.horizontal;
            snprintf(view.lines[0].text, sizeof(view.lines[0].text), "%s",
                     bodies[i]);
            view.lines[0].len = (uint16_t)strlen(bodies[i]);
            ui_state_set_texteditor_view(&s_state, &view);
            {
                UiCommand hold;
                (void)ui_state_texteditor_hold(&s_state, &hold);
            }
            if (i < 2)
                send_key(UI_KEY_RIGHT);
        }
        CHECK(s_state.texteditor.horizontal == 8);
        s_command_count = send_key(UI_KEY_LEFT);
        CHECK(s_command_count == 1);
        CHECK(command(UI_CMD_TEXTEDIT_PAN) != NULL);
        CHECK(s_state.texteditor.horizontal == 4);
    }

    /* L/R page while no find is active; the step is the fifteen-row viewport
     * (U8/R34), so a 40-line document lands on row 15. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 40, 1,
                         "");
    s_state.texteditor.first_line = 0;
    s_state.texteditor.horizontal = 0;
    send_key(UI_KEY_R1);
    CHECK(command(UI_CMD_TEXTEDIT_PAN) != NULL);
    CHECK(s_state.texteditor.first_line == 15);
}

static void test_texteditor_close_paths(void)
{
    enter_texteditor();
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 3, 0,
                         "");

    /* A dirty Circle asks, with CANCEL first. */
    s_command_count = send_key(UI_KEY_CIRCLE);
    CHECK(s_command_count == 0);
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_CLOSE);
    CHECK(s_state.confirm.choice_count == 3);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_SAVE);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_DISCARD);

    /* CANCEL returns to the buffer. */
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(s_state.confirm.kind == UI_CONFIRM_NONE);

    /* SAVE keeps the editor open and asks the worker to close after it. */
    send_key(UI_KEY_CIRCLE);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE)->value == 1);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);

    /* DISCARD emits a close with no save. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 3, 0,
                         "");
    send_key(UI_KEY_CIRCLE);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE)->value == 0);

    /* A clean Circle closes at once. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 3, 0,
                         "");
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.confirm.kind == UI_CONFIRM_NONE);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE)->value == 0);

    /* A running save refuses the close and a queued save is cancelled. */
    send_texteditor_view(UI_TEXTEDITOR_SAVING, UI_TEXTEDITOR_SAVE_RUNNING, 1, 3,
                         0, "SAVING");
    s_command_count = send_key(UI_KEY_CIRCLE);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.texteditor.message, "SAVE IN PROGRESS") == 0);

    /* R30: the save stream walks the live buffer, so a running save also
     * refuses the rail's INSERT/DELETE/REVERT and the line-list IME edit. */
    send_texteditor_view(UI_TEXTEDITOR_SAVING, UI_TEXTEDITOR_SAVE_RUNNING, 1, 3,
                         0, "SAVING");
    s_state.texteditor.rail_focus = 1;
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_INSERT;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(command(UI_CMD_TEXTEDIT_INSERT) == NULL);
    CHECK(strcmp(s_state.texteditor.message, "SAVE IN PROGRESS") == 0);
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_DELETE;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(command(UI_CMD_TEXTEDIT_DELETE) == NULL);
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_REVERT;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(s_state.confirm.kind == UI_CONFIRM_NONE);
    s_state.texteditor.rail_focus = 0;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(command(UI_CMD_OPEN_IME) == NULL);
    CHECK(strcmp(s_state.texteditor.message, "SAVE IN PROGRESS") == 0);

    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_QUEUED, 1, 3, 0,
                         "");
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_TEXTEDIT_CANCEL_SAVE) != NULL);
    CHECK(strcmp(s_state.texteditor.message, "SAVE CANCELLED") == 0);

    /* Circle clears a find and leaves the rail before it closes. */
    enter_texteditor();
    s_state.texteditor.find_active = 1;
    send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) == NULL);
    CHECK(s_state.texteditor.find_active == 0);
    send_key(UI_KEY_TRIANGLE);
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.texteditor.rail_focus == 0);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) == NULL);
}

static void test_texteditor_find_replace(void)
{
    enter_texteditor();

    /* FIND: the rail row opens the card; Cross edits the term field. */
    send_key(UI_KEY_TRIANGLE);
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_FIND;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_FIND);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_FIND);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_CANCEL);
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2); /* OPEN_IME + the IME hold */
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(command(UI_CMD_OPEN_IME)->field == UI_FIELD_TEXTEDIT_TERM);
    ime_feed("ALPHA");
    CHECK(strcmp(s_state.texteditor.find_term, "ALPHA") == 0);

    /* Square toggles MATCH CASE; Right moves to the slabs; Cross runs it. */
    send_key(UI_KEY_SQUARE);
    CHECK(s_state.texteditor.match_case == 1);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_TEXTEDIT_FIND) != NULL);
    CHECK(strcmp(command(UI_CMD_TEXTEDIT_FIND)->text, "ALPHA") == 0);
    CHECK(command(UI_CMD_TEXTEDIT_FIND)->value == 1);
    CHECK(s_state.texteditor.find_active == 1);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);

    /* L/R step the held find instead of paging. */
    s_state.texteditor.first_line = 0;
    send_key(UI_KEY_R1);
    CHECK(command(UI_CMD_TEXTEDIT_FIND) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_FIND)->index == 1);
    send_key(UI_KEY_L1);
    CHECK(command(UI_CMD_TEXTEDIT_FIND)->index == -1);
    CHECK(s_state.texteditor.first_line == 0);

    /* A find that finds nothing ends the active highlight. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 3, 0,
                         "NOT FOUND");
    CHECK(s_state.texteditor.find_active == 0);

    /* REPLACE: two fields, then the term command precedes the replacement. */
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_REPLACE;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_REPLACE);
    CHECK(s_state.confirm.choice_count == 3);
    send_key(UI_KEY_CROSS);
    ime_feed("ALPHA");
    send_key(UI_KEY_DOWN);
    send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(command(UI_CMD_OPEN_IME)->field == UI_FIELD_TEXTEDIT_REPLACEMENT);
    ime_feed("BRAVO");
    CHECK(strcmp(s_state.texteditor.replace_text, "BRAVO") == 0);
    send_key(UI_KEY_RIGHT);
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 3); /* FIND, REPLACE, and the dirty hold */
    CHECK(s_commands[0].type == UI_CMD_TEXTEDIT_FIND);
    CHECK(strcmp(s_commands[0].text, "ALPHA") == 0);
    CHECK(s_commands[1].type == UI_CMD_TEXTEDIT_REPLACE);
    CHECK(strcmp(s_commands[1].text, "BRAVO") == 0);

    /* REPLACE ALL carries the third choice. */
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_REPLACE;
    send_key(UI_KEY_CROSS);
    s_state.texteditor.find_term[0] = '\0';
    s_state.texteditor.replace_text[0] = '\0';
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS); /* empty term: the card stays and warns */
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_REPLACE);
    CHECK(s_command_count == 0);
    CHECK(s_state.confirm.warning[0] != '\0');

    /* REPLACE ALL runs from the third slab and carries the replacement. */
    send_key(UI_KEY_CIRCLE); /* close the empty-term card */
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_REPLACE;
    send_key(UI_KEY_CROSS);
    snprintf(s_state.texteditor.find_term,
             sizeof(s_state.texteditor.find_term), "ALPHA");
    snprintf(s_state.texteditor.replace_text,
             sizeof(s_state.texteditor.replace_text), "BRAVO");
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_RIGHT);
    s_command_count = send_key(UI_KEY_CROSS);
    {
        int finds = 0;
        int alls = 0;
        for (int i = 0; i < s_command_count; ++i) {
            if (s_commands[i].type == UI_CMD_TEXTEDIT_FIND)
                finds++;
            if (s_commands[i].type == UI_CMD_TEXTEDIT_REPLACE_ALL)
                alls++;
        }
        CHECK(finds == 1);
        CHECK(alls == 1);
        {
            UiCommand *all = command(UI_CMD_TEXTEDIT_REPLACE_ALL);
            CHECK(all != NULL);
            if (all != NULL)
                CHECK(strcmp(all->text, "BRAVO") == 0);
        }
    }
}

static void test_texteditor_ime(void)
{
    enter_texteditor();

    /* Cross seeds the system dialog from the visible current line. */
    {
        UiTextEditorView view;
        memset(&view, 0, sizeof(view));
        view.generation = ++s_te_generation;
        view.state = UI_TEXTEDITOR_OPEN;
        view.line_count = 3;
        view.cursor_line = 1;
        snprintf(view.path, sizeof(view.path), "ux0:data/A.TXT");
        snprintf(view.current_line, sizeof(view.current_line), "LINE TWO");
        view.current_len = 8;
        snprintf(view.lines[0].text, sizeof(view.lines[0].text), "LINE ONE");
        view.lines[0].len = 8;
        snprintf(view.lines[1].text, sizeof(view.lines[1].text), "LINE TWO");
        view.lines[1].len = 8;
        ui_state_set_texteditor_view(&s_state, &view);
    }
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 2); /* OPEN_IME + the IME hold */
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(command(UI_CMD_OPEN_IME)->field == UI_FIELD_TEXTEDIT_LINE);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->text, "LINE TWO") == 0);
    CHECK(command(UI_CMD_OPEN_IME)->value == 2048);

    /* A complete result replaces the line; a truncated one never does. */
    ime_feed("LINE TWO CHANGED");
    CHECK(command(UI_CMD_TEXTEDIT_EDIT) != NULL);
    CHECK(strcmp(command(UI_CMD_TEXTEDIT_EDIT)->text, "LINE TWO CHANGED") == 0);
    CHECK(command(UI_CMD_TEXTEDIT_EDIT)->index == 1);

    {
        UiStateEvent ime;
        memset(&ime, 0, sizeof(ime));
        ime.kind = UI_EVT_IME_RESULT;
        ime.ok = 1;
        ime.truncated = 1;
        ime.ime_text = "TOO LONG";
        ime.ime_len = 8;
        s_command_count = send_event(&ime);
        CHECK(command(UI_CMD_TEXTEDIT_EDIT) == NULL);
        CHECK(strcmp(s_state.texteditor.message, "TEXT ENTRY TRUNCATED") == 0);
    }

    /* An overlong line refuses its IME edit but stays open. */
    {
        UiTextEditorView view;
        memset(&view, 0, sizeof(view));
        view.generation = ++s_te_generation;
        view.state = UI_TEXTEDITOR_OPEN;
        view.line_count = 1;
        view.overlong = 1;
        ui_state_set_texteditor_view(&s_state, &view);
        {
            UiCommand hold;
            (void)ui_state_texteditor_hold(&s_state, &hold);
        }
    }
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.texteditor.message, "LINE TOO LONG") == 0);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);

    /* A missing system dialog keeps the line and names the surface. */
    {
        UiStateEvent unavailable;
        memset(&unavailable, 0, sizeof(unavailable));
        unavailable.kind = UI_EVT_IME_UNAVAILABLE;
        send_event(&unavailable);
    }
    CHECK(strcmp(s_state.texteditor.message, "TEXT ENTRY UNAVAILABLE") == 0);
}

static void test_texteditor_prompts(void)
{
    static const UiTextEditorPrompt prompts[] = {
        UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
        UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED,
        UI_TEXTEDITOR_PROMPT_STATUS_UNKNOWN,
    };
    static const UiConfirmKind kinds[] = {
        UI_CONFIRM_TEXTEDIT_FILE_CHANGED,
        UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED,
        UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN,
    };

    for (size_t i = 0; i < sizeof(prompts) / sizeof(prompts[0]); ++i) {
        UiStateEvent prompt;
        enter_texteditor();
        send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 3,
                             0, "");
        memset(&prompt, 0, sizeof(prompt));
        prompt.kind = UI_EVT_TEXTEDIT;
        prompt.value = (int)prompts[i];
        snprintf(prompt.text, sizeof(prompt.text), "PROMPT");
        send_event(&prompt);
        CHECK(s_state.confirm.kind == kinds[i]);
        CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
        CHECK(s_state.confirm.choices[1] == UI_CHOICE_OVERWRITE);
        send_key(UI_KEY_RIGHT);
        send_key(UI_KEY_CROSS);
        CHECK(command(UI_CMD_TEXTEDIT_SAVE) != NULL);
        CHECK(command(UI_CMD_TEXTEDIT_SAVE)->value == 1);
        CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    }

    /* BACKUP FAILED, SAVE UNCONFIRMED, and PATH BUSY have one CLOSE. */
    {
        static const UiTextEditorPrompt one_shot[] = {
            UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
            UI_TEXTEDITOR_PROMPT_SAVE_UNCONFIRMED,
            UI_TEXTEDITOR_PROMPT_PATH_BUSY,
        };
        for (size_t i = 0; i < sizeof(one_shot) / sizeof(one_shot[0]); ++i) {
            UiStateEvent prompt;
            enter_texteditor();
            send_texteditor_view(UI_TEXTEDITOR_OPEN,
                                 UI_TEXTEDITOR_SAVE_NONE, 1, 3, 0, "");
            memset(&prompt, 0, sizeof(prompt));
            prompt.kind = UI_EVT_TEXTEDIT;
            prompt.value = (int)one_shot[i];
            send_event(&prompt);
            CHECK(s_state.confirm.choice_count == 1);
            CHECK(s_state.confirm.choices[0] == UI_CHOICE_CLOSE);
            send_key(UI_KEY_CROSS);
            CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
        }
    }

    /* A lost session keeps the editor open; RECONNECT is the answer. */
    enter_texteditor();
    send_texteditor_view(UI_TEXTEDITOR_SESSION_LOST,
                         UI_TEXTEDITOR_SAVE_NONE, 1, 3, 0, "SESSION LOST");
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_SESSION_LOST);
    {
        UiStateEvent prompt;
        memset(&prompt, 0, sizeof(prompt));
        prompt.kind = UI_EVT_TEXTEDIT;
        prompt.value = UI_TEXTEDITOR_PROMPT_RECONNECT;
        snprintf(prompt.text, sizeof(prompt.text), "SESSION LOST");
        send_event(&prompt);
        CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_RECONNECT);
        CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
        CHECK(s_state.confirm.choices[1] == UI_CHOICE_RECONNECT);
        send_key(UI_KEY_RIGHT);
        send_key(UI_KEY_CROSS);
        CHECK(command(UI_CMD_TEXTEDIT_RECONNECT) != NULL);
    }

    /* An unknown-size open asks on the origin; EDIT releases the read. */
    reset();
    send_key(UI_KEY_R1);
    preview_text_for_edit(UI_PANE_REMOTE);
    send_key(UI_KEY_SQUARE);
    {
        UiStateEvent prompt;
        memset(&prompt, 0, sizeof(prompt));
        prompt.kind = UI_EVT_TEXTEDIT;
        prompt.value = UI_TEXTEDITOR_PROMPT_EDIT;
        snprintf(prompt.text, sizeof(prompt.text), "SIZE UNKNOWN");
        send_event(&prompt);
        CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_SIZE);
        CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
        CHECK(s_state.confirm.choices[1] == UI_CHOICE_EDIT);
        send_key(UI_KEY_RIGHT);
        send_key(UI_KEY_CROSS);
        CHECK(command(UI_CMD_TEXTEDIT_OPEN) != NULL);
        CHECK(command(UI_CMD_TEXTEDIT_OPEN)->value == 1);
        CHECK(s_state.texteditor.state == UI_TEXTEDITOR_OPENING);
    }

    /* SIZE CANCEL ends the open and restores the covered preview. */
    reset();
    send_key(UI_KEY_R1);
    preview_text_for_edit(UI_PANE_REMOTE);
    send_key(UI_KEY_SQUARE);
    send_texteditor_view(UI_TEXTEDITOR_QUEUED, UI_TEXTEDITOR_SAVE_NONE, 0, 0, 0,
                         "WAITING FOR NETWORK LANE");
    {
        UiStateEvent prompt;
        memset(&prompt, 0, sizeof(prompt));
        prompt.kind = UI_EVT_TEXTEDIT;
        prompt.value = UI_TEXTEDITOR_PROMPT_EDIT;
        send_event(&prompt);
        CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_SIZE);
        send_key(UI_KEY_CIRCLE);
        CHECK(command(UI_CMD_TEXTEDIT_OPEN) != NULL);
        CHECK(command(UI_CMD_TEXTEDIT_OPEN)->value == 0);
        CHECK(s_state.texteditor.state == UI_TEXTEDITOR_CLOSED);
        CHECK(s_state.preview.state == UI_PREVIEW_TEXT);
    }
}

static void test_texteditor_hidden_close(void)
{
    enter_texteditor();
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 3, 0,
                         "");
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_CLOSE);
    /* A queued save appears behind the card; SAVE hides the screen while the
     * job keeps its buffer and claim. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_QUEUED, 1, 3, 0,
                         "WAITING FOR NETWORK LANE");
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.texteditor.hidden == 1);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.texteditor.state != UI_TEXTEDITOR_CLOSED);

    /* A failed save reopens the editor dirty with its reason. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_FAILED, 1, 3, 0,
                         "BACKUP FAILED");
    CHECK(s_state.texteditor.hidden == 0);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(s_state.texteditor.dirty == 1);

    /* A successful terminal drops the job and leaves the origin. */
    send_texteditor_view(UI_TEXTEDITOR_CLOSED, UI_TEXTEDITOR_SAVE_SAVED, 0, 3,
                         0, "");
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_CLOSED);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
}

static void test_texteditor_hold(void)
{
    UiTextEditorView view;
    UiCommand hold;

    enter_texteditor();
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 0);

    /* A dirty window latches one hold; a repeat frame sends nothing. */
    memset(&view, 0, sizeof(view));
    view.generation = ++s_te_generation;
    view.state = UI_TEXTEDITOR_OPEN;
    view.dirty = 1;
    view.line_count = 3;
    ui_state_set_texteditor_view(&s_state, &view);
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 1);
    CHECK(hold.type == UI_CMD_TEXTEDIT_HOLD && hold.value == 1);
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 0);

    /* A clean window drops it; the IME open holds even when clean. */
    memset(&view, 0, sizeof(view));
    view.generation = ++s_te_generation;
    view.state = UI_TEXTEDITOR_OPEN;
    view.dirty = 0;
    view.line_count = 3;
    ui_state_set_texteditor_view(&s_state, &view);
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 1);
    CHECK(hold.value == 0);

    s_state.text.open = 1;
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 1);
    CHECK(hold.value == 1);
    s_state.text.open = 0;
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 1);
    CHECK(hold.value == 0);

    /* A closed window releases the hold. */
    s_state.texteditor.dirty = 1;
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 1);
    CHECK(hold.value == 1);
    s_state.texteditor.state = UI_TEXTEDITOR_CLOSED;
    CHECK(ui_state_texteditor_hold(&s_state, &hold) == 1);
    CHECK(hold.value == 0);
}

/* U9/R12: the untitled buffer's view carries no path. */
static void send_new_texteditor_view(UiTextEditorState state,
                                     UiTextEditorSave save, int dirty,
                                     uint32_t line_count, const char *message)
{
    UiTextEditorView view;

    memset(&view, 0, sizeof(view));
    view.generation = ++s_te_generation;
    view.state = state;
    view.save = save;
    view.line_count = line_count;
    view.dirty = dirty;
    view.visible_lines = (int)(line_count < UI_TEXTEDITOR_LINES
                                   ? line_count
                                   : UI_TEXTEDITOR_LINES);
    if (message != NULL)
        snprintf(view.message, sizeof(view.message), "%s", message);
    for (uint32_t i = 0; i < line_count && i < UI_TEXTEDITOR_LINES; ++i) {
        snprintf(view.lines[i].text, sizeof(view.lines[i].text), "LINE %u",
                 i + 1u);
        view.lines[i].len = (uint16_t)strlen(view.lines[i].text);
    }
    ui_state_set_texteditor_view(&s_state, &view);
    {
        UiCommand hold;
        (void)ui_state_texteditor_hold(&s_state, &hold);
    }
}

static void test_new_text_ledger(void)
{
    /* The row sits immediately after NEW FOLDER in both orders. */
    reset();
    send_key(UI_KEY_TRIANGLE);
    CHECK(visible_has(UI_ACTION_NEW_TEXT));
    CHECK(s_state.actions.visible[3] == UI_ACTION_NEW_FOLDER);
    CHECK(s_state.actions.visible[4] == UI_ACTION_NEW_TEXT);
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_TEXT] == 1);

    reset();
    send_key(UI_KEY_R1);
    send_key(UI_KEY_TRIANGLE);
    CHECK(visible_has(UI_ACTION_NEW_TEXT));
    CHECK(s_state.actions.visible[3] == UI_ACTION_NEW_FOLDER);
    CHECK(s_state.actions.visible[4] == UI_ACTION_NEW_TEXT);

    /* A read-only local mount dims with the mount reason. */
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "os0:");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_readonly_rows, 2, 0);
    send_key(UI_KEY_TRIANGLE);
    CHECK(visible_has(UI_ACTION_NEW_TEXT));
    CHECK(s_state.actions.enabled[UI_ACTION_NEW_TEXT] == 0);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_TEXT],
                 "READ-ONLY MOUNT") == 0);

    /* The ALL DRIVES root has no new-file row at all. */
    reset();
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_volume_rows, 2, 0);
    send_key(UI_KEY_TRIANGLE);
    CHECK(!visible_has(UI_ACTION_NEW_TEXT));

    /* A remote pane dims while it reads, when it is disconnected, and when its
     * permissions refuse every write. */
    reset();
    send_key(UI_KEY_R1);
    s_state.panes[UI_PANE_REMOTE].loading = 1;
    ui_actions_prepare(&s_state);
    CHECK(visible_has(UI_ACTION_NEW_TEXT));
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_TEXT], "READING") == 0);

    s_state.panes[UI_PANE_REMOTE].loading = 0;
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_TEXT],
                 "NOT CONNECTED") == 0);

    s_state.panes[UI_PANE_REMOTE].connected = 1;
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    ui_actions_prepare(&s_state);
    CHECK(strcmp(s_state.actions.reason[UI_ACTION_NEW_TEXT], "READ ONLY") == 0);
}

static void test_new_text_open_and_save(void)
{
    /* The action opens an untitled buffer with no path. */
    reset();
    send_key(UI_KEY_TRIANGLE);
    s_state.actions.selected = UI_ACTION_NEW_TEXT;
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_WORKSPACE);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_OPENING);
    CHECK(s_state.texteditor.new_file == 1);
    CHECK(command(UI_CMD_TEXTEDIT_NEW) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_OPEN) == NULL);
    if (command(UI_CMD_TEXTEDIT_NEW) != NULL)
        CHECK(command(UI_CMD_TEXTEDIT_NEW)->pane == UI_PANE_LOCAL);
    send_new_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 1,
                             "");
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(s_state.texteditor.state == UI_TEXTEDITOR_OPEN);
    CHECK(s_state.texteditor.new_file == 1);
    CHECK(s_state.texteditor.path[0] == '\0');

    /* An untouched buffer has nothing to save. */
    send_new_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 1,
                             "");
    s_state.texteditor.rail_focus = 1;
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_SAVE;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_command_count == 0);
    CHECK(strcmp(s_state.texteditor.message, "NO CHANGES") == 0);

    /* A dirty Save asks for the name first; the command carries the typed
     * name and no close. */
    send_new_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 1,
                             "");
    s_state.texteditor.rail_focus = 1;
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_SAVE;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE) == NULL);
    CHECK(command(UI_CMD_OPEN_IME)->field == UI_FIELD_NAME);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->title, "FILE NAME") == 0);
    CHECK(s_state.text.open == 1);
    ime_feed("notes");
    CHECK(command(UI_CMD_TEXTEDIT_SAVE) != NULL);
    CHECK(strcmp(command(UI_CMD_TEXTEDIT_SAVE)->text, "notes") == 0);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE)->value == 0);
    CHECK(strcmp(s_state.texteditor.new_name, "notes") == 0);
    CHECK(s_state.texteditor.name_prompt == 0);

    /* An existing target shows the overwrite card; CANCEL returns to the
     * editor and sends the negative answer. */
    {
        UiStateEvent prompt;
        memset(&prompt, 0, sizeof(prompt));
        prompt.kind = UI_EVT_TEXTEDIT;
        prompt.value = UI_TEXTEDITOR_PROMPT_FILE_CHANGED;
        prompt.ok = 0;
        snprintf(prompt.text, sizeof(prompt.text), "FILE CHANGED");
        send_event(&prompt);
    }
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_FILE_CHANGED);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_OVERWRITE);
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE)->value == 0);
    CHECK(s_state.texteditor.path[0] == '\0');

    /* A failed first save keeps the name; the next Save seeds it. */
    send_new_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_FAILED, 1,
                             1, "SAVE FAILED");
    CHECK(s_state.texteditor.path[0] == '\0');
    CHECK(s_state.texteditor.new_file == 1);
    s_state.texteditor.rail_focus = 1;
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_SAVE;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(strcmp(command(UI_CMD_OPEN_IME)->text, "notes") == 0);

    /* Back on an untouched buffer closes with no save and no name prompt. */
    send_new_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 1,
                             "");
    s_state.texteditor.rail_focus = 0;
    s_command_count = send_key(UI_KEY_CIRCLE);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE)->value == 0);
    CHECK(command(UI_CMD_OPEN_IME) == NULL);

    /* Back with edits asks SAVE/DISCARD/CANCEL; SAVE asks the name and the
     * answer carries the close-after flag. */
    send_new_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 1,
                             "");
    s_state.texteditor.rail_focus = 0;
    send_key(UI_KEY_CIRCLE);
    CHECK(s_state.confirm.kind == UI_CONFIRM_TEXTEDIT_CLOSE);
    CHECK(s_state.confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(s_state.confirm.choices[1] == UI_CHOICE_SAVE);
    CHECK(s_state.confirm.choices[2] == UI_CHOICE_DISCARD);
    send_key(UI_KEY_RIGHT);
    send_key(UI_KEY_CROSS);
    CHECK(s_state.screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(command(UI_CMD_OPEN_IME) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_CLOSE) == NULL);
    if (command(UI_CMD_OPEN_IME) != NULL)
        CHECK(strcmp(command(UI_CMD_OPEN_IME)->text, "notes") == 0);
    ime_feed("notes");
    CHECK(command(UI_CMD_TEXTEDIT_SAVE) != NULL);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE)->value == 1);

    /* Once the worker publishes the created path, the buffer is no longer
     * untitled and Save sends the save directly. */
    send_texteditor_view(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 1, 0,
                         "");
    CHECK(s_state.texteditor.new_file == 0);
    CHECK(strcmp(s_state.texteditor.path, "ux0:data/A.TXT") == 0);
    s_state.texteditor.rail_focus = 1;
    s_state.texteditor.rail_index = UI_TEXTEDITOR_ROW_SAVE;
    s_command_count = send_key(UI_KEY_CROSS);
    CHECK(command(UI_CMD_TEXTEDIT_SAVE) != NULL);
    CHECK(command(UI_CMD_OPEN_IME) == NULL);
}

int main(void)
{
    test_workspace_nav();
    test_three_view_model();
    test_views_keep_state();
    test_right_local_listing_independent();
    test_transfer_targets();
    test_session_loss_only_remote();
    test_stick_selection();
    test_stick_clamp();
    test_dock_entry();
    test_marks();
    test_clear_at_terminal();
    test_session_lost_reconnect();
    test_pane_keys_and_cursor_memory();
    test_probe_on_actions();
    test_server_bind_failure();
    test_open_and_parent();
    test_preview_open_and_close();
    test_preview_size_confirm();
    test_install_cross();
    test_install_action_rows();
    test_package_preview();
    test_install_card();
    test_remote_install_intent();
    test_preview_unsafe_remote();
    test_preview_follow_cursor();
    test_preview_archive_circle();
    test_preview_archive_extract_key();
    test_preview_switch_pane();
    test_preview_square_and_screen_keys();
    test_preview_scroll();
    test_preview_dock_exit();
    test_preview_all_drives_exit();
    test_preview_session_loss();
    test_preview_action_availability();
    test_preview_unknown_size_fetch();
    test_preview_circle_cancels_fetch();
    test_preview_folder_begin_kind();
    test_sites_editor();
    test_server_actions();
    test_read_only_actions();
    test_confirm();
    test_high_risk_action();
    test_action_ime_and_risk();
    test_local_actions_inside_volume_root();
    test_actions_no_selection();
    test_marks_pruned_after_delete();
    test_reload_cursor_by_name();
    test_reload_prunes_marks_by_name();
    test_vanished_folder_resets_to_root();
    test_action_returns_to_workspace();
    test_cursor_copy_folder();
    test_delete_confirm_items();
    test_sites_scroll();
    test_sites_stick();
    test_stick_scope();
    test_confirm_busy_guard();
    test_path_busy_prompt();
    test_duplicate_prompt();
    test_folder_move_prompt_and_dock();
    test_remote_ledger_order_and_scroll();
    test_armed_ledger_orders();
    test_archive_ledger_rows();
    test_extract_action();
    test_compress_action();
    test_archive_confirms();
    test_archive_dock_and_directions();
    test_remote_move_actions();
    test_remote_paste_slot();
    test_remote_paste_emits();
    test_remote_clipboard_arm();
    test_remote_clipboard_session();
    test_remote_clipboard_paste();
    test_remote_clipboard_refusals();
    test_remote_copy_states();
    test_folder_job_busy_dims();
    test_cancel_phase_copy();
    test_font_failure_gate();
    test_two_lane_dock();
    test_waiting_lane_cancel();
    test_paste_guards();
    test_dock_cancel_and_site_delete();
    test_listing_and_dock();
    test_remote_volume_marks();
    test_remote_marks_pruned();
    test_remote_actions_availability();
    test_remote_read_only_actions();
    test_action_switch();
    test_remote_disconnect_action();
    test_remote_refresh_action();
    test_remote_delete_confirm_and_type();
    test_remote_marked_dir_delete_type();
    test_remote_multi_download();
    test_remote_download_from_all_drives();
    test_high_risk_delete_warning();
    test_remote_volume_root_open();
    test_remote_unsafe_and_folder();
    test_remote_error_clears_reading();
    test_session_lost_clears_identity();
    test_connect_from_sites_success();
    test_connect_success_after_leaving_sites();
    test_connect_failure_stays_on_sites();
    test_connect_failure_after_leaving_sites();
    test_pane_reconnect_not_from_sites();
    test_screen_keys_on_lost_view();
    test_password_screen();
    test_edit_text_ledger();
    test_edit_text_ledger_counts();
    test_new_text_ledger();
    test_new_text_open_and_save();
    test_edit_text_open();
    test_texteditor_keys();
    test_texteditor_close_paths();
    test_texteditor_find_replace();
    test_texteditor_ime();
    test_texteditor_prompts();
    test_texteditor_hidden_close();
    test_texteditor_hold();

    if (s_failures != 0) {
        fprintf(stderr, "test_uistate: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_uistate: OK\n");
    return 0;
}
