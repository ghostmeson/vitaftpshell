/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "core/archive_plan.h"
#include "core/handoff.h"
#include "core/listing.h"
#include "core/xfer_plan.h"
#include "fake_clock.h"
#include "fake_fs.h"
#include "fake_ime.h"
#include "fake_input.h"
#include "fake_log.h"
#include "fake_power.h"
#include "fake_promoter.h"
#include "fake_net.h"
#include "fake_peer.h"
#include "gfx/draw.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

#define PEER_ADDR 0xC0A8012Au
#define PEER_PORT 21

/* The shared scripted peer in tools/fake/fake_peer.c. The suite scripts the
 * answers before the client connects. */
static FakePeer *peer_new(void)
{
    FakePeer *peer = fake_peer_create();
    CHECK(peer != NULL);
    return peer;
}

static App *start_app(void)
{
    AppPorts ports;
    ports.net = fake_net_port();
    ports.fs = fake_fs_port();
    ports.input = fake_input_port();
    ports.ime = fake_ime_port();
    ports.clock = fake_clock_port();
    ports.log = fake_log_port();
    ports.power = fake_power_port();
    ports.promoter = fake_promoter_port();
    /* The host stand-in for the adapter-owned install-tree value (D99). */
    ports.install_alias = "ux0:app/VFTPSHELL";
    ports.font_ready = 1;

    App *app = app_create(&ports, 0);
    CHECK(app != NULL);
    if (app != NULL)
        CHECK(app_start(app) == 1);
    return app;
}

/* Every user-visible mount, so the ALL DRIVES listing and its read-only
 * flags can be asserted (R1, R2). */
static App *make_app_all_mounts(void)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    static const char *const mounts[] = {"ux0:",  "ur0:",  "uma0:", "imc0:",
                                         "gro0:", "grw0:", "app0:"};
    for (int i = 0; i < 7; ++i)
        fake_fs_add_dir(mounts[i]);
    fake_fs_add_dir("ux0:data");
    return start_app();
}

static App *make_app_ex(const char *seed_path, const char *seed_text,
                        const char *seed_dir, const char *seed_path2,
                        const char *seed_text2)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_dir("ur0:");
    fake_fs_add_dir("ur0:tai");
    if (seed_path != NULL && seed_text != NULL)
        fake_fs_seed_file(seed_path, seed_text, strlen(seed_text));
    if (seed_path2 != NULL && seed_text2 != NULL)
        fake_fs_seed_file(seed_path2, seed_text2, strlen(seed_text2));
    if (seed_dir != NULL)
        fake_fs_add_dir(seed_dir);

    return start_app();
}

static App *make_app(void)
{
    return make_app_ex(NULL, NULL, NULL, NULL, NULL);
}

static void press(App *app, uint32_t button)
{
    fake_input_set(button, 0, 0, 0, 0, 0);
    (void)app_tick(app);
}

/*
 * K2/K3: Cross is OPEN now. A transfer is the ACTIONS DOWNLOAD row, which acts
 * on the marked set when one is armed.
 */
static void start_download(App *app)
{
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));
}

static void pump(App *app, FakePeer *peer, int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        (void)app_tick(app);
        if (peer != NULL)
            fake_peer_serve(peer);
    }
}

/* R24: a cancelled transfer keeps its terminal visible with the counts and
 * the reason, so the lane is DONE + cancelled rather than IDLE. */
static void expect_cancelled_dock(App *app)
{
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.cancelled == 1);
}

static void connect_site_listing(App *app, FakePeer *peer, const char *listing,
                                 const char *payload)
{
    fake_net_set_resolve(PEER_ADDR, 0);
    fake_net_set_link(1, 1, PEER_ADDR, 0);

    press(app, INPUT_BIT(INPUT_SELECT));
    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    press(app, INPUT_BIT(INPUT_CROSS));
    (void)app_tick(app);

    fake_peer_set_listing(peer, listing);
    fake_peer_set_payload(peer, payload);
    fake_peer_open(peer);

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
        if (remote->connected && !remote->loading && remote->row_count >= 2)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].row_count >= 2);

    /* A successful connect from SITES returns to the workspace by itself
     * (R21). Only close SITES when it is still in front. */
    if (app_state(app)->screen == UI_SCREEN_SITES)
        press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->right_view == UI_PANE_REMOTE);
    CHECK(app_state(app)->active_pane == UI_PANE_REMOTE);
}

static void connect_site(App *app, FakePeer *peer)
{
    static const char *listing =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    connect_site_listing(app, peer, listing, "HELLO");
}

static void select_remote(App *app)
{
    /* A connect from SITES already activates the remote view; R1 names the
     * right slot whether or not it is already active. */
    if (app_state(app)->active_pane != UI_PANE_REMOTE)
        press(app, INPUT_BIT(INPUT_R1));
    CHECK(app_state(app)->active_pane == UI_PANE_REMOTE);
}

/* Isolate a test from the lazy write probe: the folder's facts are already
 * known, so opening ACTIONS sends no probe. */
static void remote_perms_known(App *app)
{
    app_state(app)->panes[UI_PANE_REMOTE].perm_known = 1;
    app_state(app)->panes[UI_PANE_REMOTE].perm_mask = LISTING_PERM_WRITES;
}

static void select_local(App *app)
{
    if (app_state(app)->active_pane != UI_PANE_LOCAL)
        press(app, INPUT_BIT(INPUT_L1));
    CHECK(app_state(app)->active_pane == UI_PANE_LOCAL);
}

static void press_connect(App *app)
{
    /* Selecting a site from SITES opens the delete confirm, so only enter it
     * when the current screen is not already SITES. */
    if (app_state(app)->screen != UI_SCREEN_SITES)
        press(app, INPUT_BIT(INPUT_SELECT));
    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    press(app, INPUT_BIT(INPUT_CROSS));
}

static int log_has(const char *needle)
{
    for (unsigned i = 0; i < fake_log_count(); ++i) {
        const char *line = fake_log_line(i);
        if (line != NULL && strstr(line, needle) != NULL)
            return 1;
    }
    return 0;
}

/* Count log lines mentioning `needle`. Record details are percent-encoded, so a
 * message with spaces has to be matched as the log writes it: "%20" between
 * words (see logev_format). */
static int log_count(const char *needle)
{
    int count = 0;
    for (unsigned i = 0; i < fake_log_count(); ++i) {
        const char *line = fake_log_line(i);
        if (line != NULL && strstr(line, needle) != NULL)
            count++;
    }
    return count;
}

/* The polled remote pane row, or NULL. */
static const UiRow *remote_row_named(App *app, const char *name)
{
    const UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
    for (int i = 0; i < pane->row_count; ++i) {
        if (strcmp(pane->rows[i].name, name) == 0)
            return &pane->rows[i];
    }
    return NULL;
}

static int content_is(const char *path, const char *expected)
{
    char buf[64];
    size_t n = fake_fs_read_file(path, buf, sizeof(buf));
    return n == strlen(expected) && memcmp(buf, expected, n) == 0;
}

/* The file's stored text contains `needle`: the report's own rows (U7). */
static int file_holds(const char *path, const char *needle)
{
    char buf[8192];
    size_t n = fake_fs_read_file(path, buf, sizeof(buf) - 1);
    buf[n] = '\0';
    return strstr(buf, needle) != NULL;
}

/* A destination that is a folder, or whose parent vanished, must end as one
 * failed item and leave the lane usable for the next transfer. */
static void test_download_destination_failure(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    fake_fs_add_dir("ux0:data/TEST.BIN");
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);

    for (int i = 0; i < 60; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->dock.state == UI_DOCK_FAILED)
            break;
    }

    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(app_state(app)->dock.active == 0);
    CHECK(app_state(app)->dock.message[0] != '\0');
    CHECK(strstr(app_state(app)->dock.message, "FOLDER") != NULL);
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN.vftp.part"));

    /* The lane is idle: the same item succeeds once the folder is gone. */
    FsPort *fs = fake_fs_port();
    CHECK(fs->rmdir(fs->ctx, "ux0:data/TEST.BIN") == FS_OK);
    start_download(app);
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.active == 0);
    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN.vftp.part"));

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void select_local_named(App *app, const char *name);
static void select_view_named(App *app, UiPane view, const char *name);
static void enter_ux0_data(App *app);
static void start_upload(App *app, FakePeer *peer);
static void enter_local_named(App *app, const char *name, const char *path);

/* A local job starts beside a held download (D72), and a lane cancel never
 * touches the other lane. */
static void test_two_lanes_progress(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/DEST");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    fake_peer_set_hold_data(peer, 1);
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 && app_state(app)->dock.active)
            break;
    }
    CHECK(fake_peer_retr_count(peer) > 0);
    CHECK(app_state(app)->dock.active == 1);

    /* A local copy starts while the download is live; the old guard refused it. */
    press(app, INPUT_BIT(INPUT_L1));
    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));
    enter_local_named(app, "DEST", "ux0:data/DEST");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 40);

    CHECK(fake_fs_exists("ux0:data/DEST/A.TXT"));
    CHECK(app_state(app)->dock.active == 1);
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_shown == 1);
    CHECK(!log_has("TRANSFER IN PROGRESS"));

    /* Cancelling the idle local lane must not stop the download. */
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    pump(app, peer, 5);
    CHECK(app_state(app)->dock.active == 1);

    /* Cancel the download from the dock. */
    for (int i = 0; i < 4; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->dock.focused == 1);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 40);
    CHECK(fake_peer_abort_count(peer) > 0);
    expect_cancelled_dock(app);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* Two cancel presses before the worker reads must both land: the network
 * cancel aborts the download and the local cancel is not an overwrite. */
static void test_two_cancel_presses(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    fake_peer_set_hold_data(peer, 1);
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 && app_state(app)->dock.active)
            break;
    }
    CHECK(fake_peer_retr_count(peer) > 0);
    CHECK(app_state(app)->dock.active == 1);

    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);

    pump(app, peer, 40);
    CHECK(fake_peer_abort_count(peer) > 0);
    expect_cancelled_dock(app);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* D73: a colliding paste answered WAIT resumes when the blocker releases and
 * re-applies the existing-destination rule. */
static void test_wait_resume_rechecks(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/SRC");
    fake_fs_seed_file("ux0:data/SRC/TEST.BIN", "B", 1);

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    fake_peer_set_hold_data(peer, 1);
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 && app_state(app)->dock.active)
            break;
    }
    CHECK(app_state(app)->dock.active == 1);

    /* Copy a file named TEST.BIN into the folder the download is writing. */
    press(app, INPUT_BIT(INPUT_L1));
    enter_ux0_data(app);
    enter_local_named(app, "SRC", "ux0:data/SRC");
    select_local_named(app, "TEST.BIN");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS)); /* arm the clipboard */
    select_local_named(app, "..");
    press(app, INPUT_BIT(INPUT_CROSS)); /* back to ux0:data */
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") == 0)
            break;
    }
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") == 0);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 10);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_PATH_BUSY);
    CHECK(app_state(app)->confirm.choices[0] == UI_CHOICE_WAIT);
    press(app, INPUT_BIT(INPUT_CROSS)); /* WAIT */
    CHECK(app_state(app)->local_dock.waiting == 1);

    /* The destination appears during the wait; the resume must ask. */
    fake_fs_seed_file("ux0:data/TEST.BIN", "X", 1);

    /* Stop the download so the reservation releases. */
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    pump(app, peer, 40);

    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM &&
            app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT)
            break;
    }
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name,
                 "ux0:data/TEST.BIN") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* A kept `.vftp.old` is visible and marked; the never-valid `.part` is not
 * listed at all (D81). */
static void test_aside_debris_row(void)
{
    App *app = make_app_ex("ux0:data/K.BIN.VFTP.OLD", "KEEP", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/A.TXT", "A", 1);
    fake_fs_seed_file("ux0:data/K.BIN.VFTP.PART", "X", 1);

    enter_ux0_data(app);
    const UiPaneState *local = &app_state(app)->panes[UI_PANE_LOCAL];
    int aside = -1;
    int part = -1;
    for (int i = 0; i < local->row_count; ++i) {
        if (strcmp(local->rows[i].name, "K.BIN.VFTP.OLD") == 0)
            aside = i;
        if (strcmp(local->rows[i].name, "K.BIN.VFTP.PART") == 0)
            part = i;
    }
    CHECK(aside >= 0);
    CHECK(part < 0);
    if (aside >= 0)
        CHECK(local->rows[aside].debris == 1);

    app_destroy(app);
}

/* The app holds the listing slot its rows point at across frames. A refresh
 * publishes a newer generation; the app adopts it and releases the old slot in
 * the same step, so the worker can never rewrite a visible row. */
static void test_app_listing_slot_held(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    UiPaneState *pane = &app_state(app)->panes[UI_PANE_LOCAL];
    for (int i = 0; i < 80 && pane->row_count == 0; ++i)
        (void)app_tick(app);
    CHECK(pane->row_count > 0);
    if (pane->row_count == 0) {
        app_destroy(app);
        return;
    }

    Handoff *handoff = app_handoff(app);
    HandoffListings *listings = &handoff->listings[UI_PANE_LOCAL];
    int held = listings->reader_slot;
    CHECK(held >= 0);
    if (held < 0) {
        app_destroy(app);
        return;
    }
    CHECK(listings->slots[held].held == 1);
    CHECK(pane->rows == (const UiRow *)listings->slots[held].rows);
    uint32_t generation = listings->slots[held].generation;

    /* A frame with no new listing must leave the slot held; the old code
     * released it at the end of every frame and kept the row pointer. */
    (void)app_tick(app);
    CHECK(listings->slots[held].held == 1);
    CHECK(listings->reader_slot == held);

    /* A refresh publishes a newer generation; adoption moves the hold. */
    UiCommand refresh;
    memset(&refresh, 0, sizeof(refresh));
    refresh.type = UI_CMD_REFRESH;
    refresh.pane = UI_PANE_LOCAL;
    CHECK(handoff_command_push(handoff, &refresh) == 1);

    int adopted = 0;
    for (int i = 0; i < 80 && !adopted; ++i) {
        (void)app_tick(app);
        if (listings->reader_slot != held)
            adopted = 1;
    }
    CHECK(adopted);
    if (!adopted) {
        app_destroy(app);
        return;
    }

    int next = listings->reader_slot;
    CHECK(next >= 0 && next != held);
    CHECK(listings->slots[next].held == 1);
    CHECK(listings->slots[next].generation > generation);
    CHECK(listings->slots[held].held == 0);
    CHECK(pane->rows == (const UiRow *)listings->slots[next].rows);

    app_destroy(app);
}

/* A successful local rename whose aside cleanup fails keeps the operation
 * green and names the kept copy (the end-to-end notice path). */
static void test_local_rename_aside_notice(void)
{
    App *app = make_app_ex("ux0:data/OLD.TXT", "NEW", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/NEW.TXT", "OLD", 3);
    fake_fs_set_rename_replaces(0);
    fake_fs_fail_remove_from(0);

    enter_ux0_data(app);
    select_local_named(app, "OLD.TXT");
    fake_ime_queue_text("NEW.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 5; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_RENAME);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT)); /* OVERWRITE */
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        if (app_state(app)->local_dock.state == UI_DOCK_DONE &&
            app_state(app)->local_dock.notice)
            break;
    }
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.notice == 1);
    CHECK(strstr(app_state(app)->local_dock.message, "ASIDE CLEANUP FAILED") !=
          NULL);
    CHECK(content_is("ux0:data/NEW.TXT", "NEW"));
    CHECK(fake_fs_exists("ux0:data/NEW.TXT.vftp.old"));

    app_destroy(app);
}

/* A SIZE-only preflight still refuses a destination the current remote
 * listing shows as a folder. */
static void test_upload_preflight_size_folder(void)
{
    App *app = make_app_ex("ux0:data/DEST", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "DEST");

    static const char *listing =
        "type=dir;modify=20240101000000; DEST\r\n"
        "type=file;size=5;modify=20240101000000; F.BIN\r\n";
    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, listing, "HELLO");
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/DEST");
    fake_peer_set_exists_size(peer, 0);

    start_upload(app, peer);
    CHECK(fake_peer_size_count(peer) == 1);
    /* The row already types the destination, so no refresh is asked for. */
    CHECK(fake_peer_listing_count(peer) == 1);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(strstr(app_state(app)->status, "DESTINATION IS A FOLDER") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_connect_list_download(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    /* The remote list is BIG.BIN, TEST.BIN; one Down selects TEST.BIN. */
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    CHECK(ui_state_mark_count(app_state(app), UI_PANE_REMOTE) == 1);
    start_download(app);

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }

    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN.vftp.part"));

    CHECK(log_has("app_start"));
    CHECK(log_has("screen=WORKSPACE"));
    CHECK(log_has("screen=SITES"));
    CHECK(log_has("key=SELECT"));
    CHECK(log_has("cmd=connect_site"));
    /* The worker logs the resolved IPv4 address before the connect. */
    CHECK(log_has("path=192.168.1.42"));
    CHECK(log_has("list"));
    CHECK(log_has("transfer_start"));
    CHECK(log_has("transfer_done"));

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* A successful connect from SITES leaves SITES by itself and shows the remote
 * listing, without a separate Circle (R21, AE6). */
static void test_connect_from_sites_returns(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->right_view == UI_PANE_REMOTE);
    CHECK(app_state(app)->active_pane == UI_PANE_REMOTE);
    CHECK(app_state(app)->focus == UI_FOCUS_LIST);
    CHECK(app_state(app)->sites.connecting == 0);
    CHECK(remote_row_named(app, "TEST.BIN") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* U2/R4: a dropped session clears the dead listing but keeps the last path,
 * and RECONNECT's first listing asks for that path instead of the root. */
static void test_reconnect_last_path(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    static const char *listing =
        "type=dir;modify=20240101000000; SUB\r\n"
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n";
    static const char *sub =
        "type=file;size=3;modify=20240101000000; INNER.TXT\r\n";
    connect_site_listing(app, peer, listing, "HELLO");
    fake_peer_set_sub_listing(peer, sub);
    select_view_named(app, UI_PANE_REMOTE, "SUB");
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
        if (strcmp(pane->path, "/SUB") == 0 && !pane->loading)
            break;
    }
    CHECK(strcmp(app_state(app)->panes[UI_PANE_REMOTE].path, "/SUB") == 0);
    CHECK(remote_row_named(app, "INNER.TXT") != NULL);

    /* Drop the control channel; the client reports the lost session. */
    fake_net_reset_peer(fake_peer_control(peer));
    for (int i = 0; i < 200; ++i) {
        (void)app_tick(app);
        if (app_state(app)->panes[UI_PANE_REMOTE].session_lost)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].session_lost == 1);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].selected == 0);
    CHECK(strcmp(app_state(app)->panes[UI_PANE_REMOTE].path, "/SUB") == 0);

    /* The lost ledger offers RECONNECT first; its first listing is /SUB. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.visible_count == 2);
    CHECK(app_state(app)->actions.visible[0] == (int)UI_ACTION_RECONNECT);
    CHECK(app_state(app)->actions.selected == (int)UI_ACTION_RECONNECT);
    press(app, INPUT_BIT(INPUT_CROSS));
    (void)app_tick(app);
    fake_peer_open(peer);
    for (int i = 0; i < 200; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
        if (pane->connected && !pane->loading)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(strcmp(fake_peer_last_list_path(peer), "/SUB") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* Leaving SITES while the worker dials keeps the screen and the pane focus;
 * only the right slot's view switches to remote (R13). */
static void test_connect_success_after_leaving_sites(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    fake_net_set_resolve(PEER_ADDR, 0);
    fake_net_set_link(1, 1, PEER_ADDR, 0);
    press_connect(app);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->active_pane == UI_PANE_LOCAL);

    static const char *listing =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    fake_peer_set_listing(peer, listing);
    fake_peer_set_payload(peer, "HELLO");
    fake_peer_open(peer);
    pump(app, peer, 120);

    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->right_view == UI_PANE_REMOTE);
    CHECK(app_state(app)->active_pane == UI_PANE_LOCAL);
    CHECK(remote_row_named(app, "TEST.BIN") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* Resolve and refused-port failures are session events. SITES stays in front
 * with the reason on the card; a user who left before the outcome keeps the
 * workspace and reads the reason on the dock (R22, AE6). */
static void test_connect_failure_reasons(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, PEER_ADDR, 0);

    fake_net_set_resolve(0, 1);
    press_connect(app);
    pump(app, NULL, 20);
    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    CHECK(app_state(app)->sites.connecting == 0);
    CHECK(app_state(app)->sites.login_failed == 1);
    CHECK(strcmp(app_state(app)->sites.reply, "RESOLVE FAILED") == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].session_lost == 1);

    /* A refused port is the same failure path. */
    fake_net_set_resolve(PEER_ADDR, 0);
    fake_net_set_connect_result(NET_REFUSED);
    press_connect(app);
    pump(app, NULL, 20);
    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    CHECK(app_state(app)->sites.login_failed == 1);
    CHECK(strcmp(app_state(app)->sites.reply, "CONNECT FAILED") == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 0);

    /* Leave SITES while the worker is still waiting for the greeting; the
     * later timeout lands on the dock's message line and the site card. */
    press_connect(app);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    fake_clock_advance(6000);
    pump(app, NULL, 5);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->active_pane == UI_PANE_LOCAL);
    CHECK(app_state(app)->sites.login_failed == 1);
    CHECK(strstr(app_state(app)->sites.reply, "TIMEOUT") != NULL);
    CHECK(strcmp(app_state(app)->status, app_state(app)->sites.reply) == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 0);

    app_destroy(app);
}

/* Selecting a site drops the live session before dialing; when the new attempt
 * fails the session and its rows are gone, and SITES carries the reason. */
static void test_failed_connect_replaces_session(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].row_count >= 2);

    fake_net_set_resolve(0, 1);
    press_connect(app);
    pump(app, NULL, 20);

    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    CHECK(app_state(app)->sites.login_failed == 1);
    CHECK(strcmp(app_state(app)->sites.reply, "RESOLVE FAILED") == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(app_state(app)->site_known == 0);
    CHECK(app_state(app)->right_view == UI_PANE_REMOTE);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void select_view_named(App *app, UiPane view, const char *name)
{
    if (app_state(app)->active_pane != view)
        press(app, view == UI_PANE_LOCAL ? INPUT_BIT(INPUT_L1)
                                         : INPUT_BIT(INPUT_R1));
    CHECK(app_state(app)->active_pane == view);

    /* Drive the cursor to the row by index, never across the last row: with a
     * transfer active that boundary enters the dock instead of wrapping. */
    const UiPaneState *pane = &app_state(app)->panes[view];
    int target = -1;
    for (int i = 0; i < pane->row_count; ++i) {
        if (strcmp(pane->rows[i].name, name) == 0) {
            target = i;
            break;
        }
    }
    CHECK(target >= 0);
    if (target < 0)
        return;

    for (int guard = 0; guard <= pane->row_count; ++guard) {
        const UiPaneState *live = &app_state(app)->panes[view];
        if (live->selected == target)
            return;
        press(app, live->selected < target ? INPUT_BIT(INPUT_DOWN)
                                           : INPUT_BIT(INPUT_UP));
    }
}

static void select_local_named(App *app, const char *name)
{
    select_view_named(app, UI_PANE_LOCAL, name);
}

/* List one view's folder through the worker command the UI would send, and
 * wait for that view to settle. Used to place the second local view. */
static void open_view_path(App *app, UiPane view, const char *path)
{
    UiCommand open;
    memset(&open, 0, sizeof(open));
    open.type = UI_CMD_OPEN_PATH;
    open.pane = view;
    snprintf(open.path, sizeof(open.path), "%s", path);
    CHECK(handoff_command_push(app_handoff(app), &open) == 1);

    UiPaneState *pane = &app_state(app)->panes[view];
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        pane = &app_state(app)->panes[view];
        if (strcmp(pane->path, path) == 0 && !pane->loading &&
            pane->row_count > 0)
            break;
    }
    CHECK(strcmp(pane->path, path) == 0);
    CHECK(!pane->loading);
    CHECK(pane->row_count > 0);
}

/* Switch the right slot between its local and remote views through ACTIONS. */
static void switch_right_view(App *app, int to_local)
{
    UiPane slot = app_state(app)->right_view;
    if (app_state(app)->active_pane != slot)
        press(app, INPUT_BIT(INPUT_R1));
    CHECK(app_state(app)->active_pane == slot);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    int want = (int)(to_local ? UI_ACTION_SWITCH_LOCAL
                              : UI_ACTION_SWITCH_REMOTE);
    for (int guard = 0;
         guard < 16 && app_state(app)->actions.selected != want; ++guard)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == want);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    UiPane expected = to_local ? UI_PANE_LOCAL_RIGHT : UI_PANE_REMOTE;
    CHECK(app_state(app)->right_view == expected);
    CHECK(app_state(app)->active_pane == expected);
}

static void enter_ux0_data(App *app)
{
    pump(app, NULL, 10);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:") == 0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 1)
            break;
    }
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") ==
                0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 2)
            break;
    }
    pump(app, NULL, 5);
}

static void enter_local_named(App *app, const char *name, const char *path)
{
    select_local_named(app, name);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, path) == 0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 1)
            break;
    }
    pump(app, NULL, 5);
}

static void test_local_file_actions(void)
{
    App *app = make_app_ex("ux0:data/OLD.TXT", "BYE", NULL, NULL, NULL);
    if (app == NULL)
        return;

    CHECK(fake_fs_exists("ux0:"));
    CHECK(fake_fs_exists("ux0:data"));
    CHECK(fake_fs_exists("ux0:data/OLD.TXT"));
    pump(app, NULL, 10);

    const UiPaneState *local = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(strcmp(local->path, "*") == 0);
    CHECK(local->row_count >= 2);

    /* Enter ux0: from the all-drives root. */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        local = &app_state(app)->panes[UI_PANE_LOCAL];
        if (strcmp(local->path, "ux0:") == 0 && local->row_count >= 1)
            break;
    }
    CHECK(strcmp(local->path, "ux0:") == 0);
    CHECK(local->row_count >= 1);
    /* A volume root has no ".." row; data is row 0. */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        local = &app_state(app)->panes[UI_PANE_LOCAL];
        if (strcmp(local->path, "ux0:data") == 0 && local->row_count >= 2)
            break;
    }
    CHECK(strcmp(local->path, "ux0:data") == 0);
    pump(app, NULL, 5);
    select_local_named(app, "OLD.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    CHECK(strcmp(app_state(app)->actions.path, "ux0:data/OLD.TXT") == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DELETE] == 1);
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 10);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(!fake_fs_exists("ux0:data/OLD.TXT"));

    /* New folder through the IME. */
    fake_ime_queue_text("NEWDIR");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 3; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_NEW_FOLDER);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 10);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(fake_fs_exists("ux0:data/NEWDIR"));
    pump(app, NULL, 5);

    /* Rename the new folder through the IME. */
    select_local_named(app, "NEWDIR");
    fake_ime_queue_text("RENAMED");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 5; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_RENAME);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 10);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(fake_fs_exists("ux0:data/RENAMED"));
    CHECK(!fake_fs_exists("ux0:data/NEWDIR"));

    app_destroy(app);
}

static void test_local_new_folder_without_selection(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/EMPTY", NULL, NULL);
    if (app == NULL)
        return;

    pump(app, NULL, 10);

    /* ALL DRIVES -> ux0: -> ux0:data -> EMPTY. */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:") == 0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 1)
            break;
    }
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:") == 0);

    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") ==
                0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 2)
            break;
    }
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") == 0);
    pump(app, NULL, 5);

    select_local_named(app, "EMPTY");
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path,
                   "ux0:data/EMPTY") == 0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count == 1)
            break;
    }
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path,
                 "ux0:data/EMPTY") == 0);
    CHECK(app_state(app)->panes[UI_PANE_LOCAL].row_count == 1);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    CHECK(app_state(app)->actions.has_selection == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_COPY] == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_MOVE] == 0);

    /* NEW FOLDER is the only live action; it still creates in this folder. */
    fake_ime_queue_text("SUB");
    for (int i = 0; i < 3; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_NEW_FOLDER);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 10);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(fake_fs_exists("ux0:data/EMPTY/SUB"));

    app_destroy(app);
}

static void test_clipboard_copy(void)
{
    App *app = make_app_ex("ux0:data/SRC.TXT", "HELLO", "ux0:data/DEST",
                           NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "SRC.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->clip_mode == UI_CLIP_COPY);
    CHECK(app_state(app)->clip_count == 1);
    CHECK(strcmp(app_state(app)->clip_paths[0].text, "ux0:data/SRC.TXT") == 0);

    enter_local_named(app, "DEST", "ux0:data/DEST");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);

    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    /* U1/KD2: the paste terminal consumes the set; one job, one clip. */
    CHECK(app_state(app)->clip_mode == UI_CLIP_NONE);
    CHECK(app_state(app)->clip_count == 0);
    CHECK(fake_fs_exists("ux0:data/DEST/SRC.TXT"));
    CHECK(fake_fs_exists("ux0:data/SRC.TXT"));
    CHECK(content_is("ux0:data/DEST/SRC.TXT", "HELLO"));

    app_destroy(app);
}

static void test_clipboard_move(void)
{
    App *app = make_app_ex("ux0:data/SRC.TXT", "HELLO", "ux0:data/DEST",
                           NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "SRC.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* COPY -> MOVE */
    CHECK(app_state(app)->actions.selected == UI_ACTION_MOVE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->clip_mode == UI_CLIP_MOVE);

    enter_local_named(app, "DEST", "ux0:data/DEST");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);

    CHECK(!fake_fs_exists("ux0:data/SRC.TXT"));
    CHECK(fake_fs_exists("ux0:data/DEST/SRC.TXT"));
    CHECK(content_is("ux0:data/DEST/SRC.TXT", "HELLO"));
    /* D109: the MOVE set clears after its paste. */
    CHECK(app_state(app)->clip_mode == UI_CLIP_NONE);
    CHECK(app_state(app)->clip_count == 0);

    app_destroy(app);
}

static void test_delete_confirm_fresh(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;

    enter_ux0_data(app);

    /* Delete A and let the listing refresh prune its mark. */
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN)); /* COPY..DELETE */
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name,
                 "ux0:data/A.TXT") == 0);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(!fake_fs_exists("ux0:data/A.TXT"));
    CHECK(ui_state_mark_count(app_state(app), UI_PANE_LOCAL) == 0);

    /* The next delete must name B, never the removed A. */
    select_local_named(app, "B.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name,
                 "ux0:data/B.TXT") == 0);
    press(app, INPUT_BIT(INPUT_CROSS)); /* focus is CANCEL */
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(fake_fs_exists("ux0:data/B.TXT"));

    app_destroy(app);
}

static void test_delete_inside_tai_and_protected(void)
{
    App *app = make_app_ex("ur0:tai/x.suprx", "X", NULL,
                           "ur0:tai/boot_config.txt", "CONFIG");
    if (app == NULL)
        return;

    pump(app, NULL, 10);
    enter_local_named(app, "ur0:", "ur0:");
    enter_local_named(app, "tai", "ur0:tai");

    /* D87: a tai file needs the ordinary delete confirmation, not the retired
     * high-risk gate. */
    select_local_named(app, "x.suprx");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DELETE);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name,
                 "ur0:tai/x.suprx") == 0);
    press(app, INPUT_BIT(INPUT_CROSS)); /* CANCEL */
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(fake_fs_exists("ur0:tai/x.suprx"));

    /* Confirm it. */
    select_local_named(app, "x.suprx");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(!fake_fs_exists("ur0:tai/x.suprx"));

    /* boot_config.txt is denied before a confirmation can open. */
    select_local_named(app, "boot_config.txt");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_NONE);
    CHECK(app_state(app)->status[0] != '\0');
    CHECK(fake_fs_exists("ur0:tai/boot_config.txt"));

    app_destroy(app);
}

static void test_cancel(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    /* Select BIG.BIN directly (row 1). */
    press(app, INPUT_BIT(INPUT_DOWN));
    start_download(app);

    fake_peer_set_hold_data(peer, 1);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 && app_state(app)->dock.active)
            break;
    }
    CHECK(fake_peer_retr_count(peer) > 0);
    CHECK(app_state(app)->dock.active == 1);
    CHECK(app_state(app)->dock.total == 5);
    CHECK(app_state(app)->dock.total_known == 1);

    /* Down to the last row, then into the dock, Cross, Right, Cross. */
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->dock.focused == 1);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));

    pump(app, peer, 40);
    CHECK(fake_peer_abort_count(peer) > 0);
    CHECK(!fake_fs_exists("ux0:data/BIG.BIN"));
    CHECK(!fake_fs_exists("ux0:data/BIG.BIN.vftp.part"));
    expect_cancelled_dock(app);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_save_failure(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    const SiteBook *book = worker_sites(app_worker(app));
    CHECK(book != NULL);
    CHECK(site_book_count(book) == 1);

    UiCommand save;
    memset(&save, 0, sizeof(save));
    save.type = UI_CMD_SAVE_SITE;
    save.index = 0;
    const Site *site = site_book_at(book, 0);
    if (site != NULL)
        save.site = *site;

    fake_fs_fail_op(FAKE_FS_OP_OPEN, FS_NO_SPACE);
    CHECK(handoff_command_push(app_handoff(app), &save) == 1);
    pump(app, NULL, 20);

    CHECK(app_state(app)->sites.save_unavailable == 1);
    CHECK(site_book_count(worker_sites(app_worker(app))) == 1);

    app_destroy(app);
}

static void test_shutdown_cancels(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_DOWN));
    start_download(app);
    fake_peer_set_hold_data(peer, 1);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0)
            break;
    }
    CHECK(fake_peer_retr_count(peer) > 0);

    UiCommand quit;
    memset(&quit, 0, sizeof(quit));
    quit.type = UI_CMD_QUIT;
    CHECK(handoff_command_push(app_handoff(app), &quit) == 1);
    CHECK(app_tick(app) == 0);

    CHECK(!fake_fs_exists("ux0:data/BIG.BIN"));
    CHECK(!fake_fs_exists("ux0:data/BIG.BIN.vftp.part"));

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_navigation(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    static const char *root =
        "type=dir;size=0;modify=20240101000000; SUB\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *sub =
        "type=file;size=3;modify=20240101000000; IN.TXT\r\n";

    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, root, NULL);
    fake_peer_set_sub_listing(peer, sub);
    select_remote(app);

    /* At the remote root there is no ".." row; SUB is row 0. */
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        UiPaneState *r = &app_state(app)->panes[UI_PANE_REMOTE];
        if (!r->loading && strcmp(r->path, "/SUB") == 0 &&
            r->row_count >= 2)
            break;
    }

    UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    CHECK(fake_peer_cwd_count(peer) == 1);
    CHECK(remote->loading == 0);
    CHECK(strcmp(remote->path, "/SUB") == 0);
    CHECK(remote->row_count >= 2);
    CHECK(remote->rows != NULL);
    if (remote->rows != NULL)
        CHECK(strcmp(remote->rows[1].name, "IN.TXT") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_read_only_folder(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    enter_ux0_data(app);

    static const char *root =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";

    FakePeer *peer = peer_new();
    /* R18: the login folder grants only enter and list; the MLST after connect
     * is the first fact, so the pane is read-only before the first action. */
    fake_peer_set_mlst_perm(peer, "el", NULL);
    connect_site_listing(app, peer, root, NULL);

    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }

    UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    CHECK(remote->perm_known == 1);
    CHECK((remote->perm_mask & LISTING_PERM_WRITES) == 0);

    select_remote(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DOWNLOAD] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_REFRESH] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DISCONNECT] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_NEW_FOLDER],
                 "READ ONLY") == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_RENAME] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_RENAME],
                 "READ ONLY") == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_DELETE],
                 "READ ONLY") == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_MOVE] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_MOVE],
                 "READ ONLY") == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_PASTE],
                 "READ ONLY") == 0);
    press(app, INPUT_BIT(INPUT_CIRCLE));

    /* The local pane's UPLOAD targets that same folder, so it dims too. */
    select_local(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.enabled[UI_ACTION_UPLOAD] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_UPLOAD],
                 "READ ONLY") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_perm_unknown_enabled(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (!app_state(app)->panes[UI_PANE_REMOTE].loading)
            break;
    }

    /* R18: the fake peer refuses MLST and its listing has no cdir row, which
     * is what the app's own server reports. Unknown stays enabled. */
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 0);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_RENAME] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DELETE] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_REFRESH] == 1);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_perm_from_cdir(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    static const char *root =
        "type=cdir;perm=el; .\r\n"
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";

    FakePeer *peer = peer_new();
    /* The login listing's own row supplies the mask when MLST is absent. */
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    connect_site_listing(app, peer, root, NULL);

    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }

    UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    CHECK(remote->perm_known == 1);
    CHECK((remote->perm_mask & LISTING_PERM_WRITES) == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_perm_navigation_clears(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    static const char *root =
        "type=dir;size=0;modify=20240101000000; SUB\r\n"
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n";
    static const char *sub =
        "type=file;size=3;modify=20240101000000; IN.TXT\r\n";

    FakePeer *peer = peer_new();
    fake_peer_set_mlst_perm(peer, "el", NULL);
    connect_site_listing(app, peer, root, NULL);

    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);

    fake_peer_set_sub_listing(peer, sub);
    select_remote(app);
    press(app, INPUT_BIT(INPUT_CROSS)); /* SUB is row 0 at the root */

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        UiPaneState *r = &app_state(app)->panes[UI_PANE_REMOTE];
        if (!r->loading && strcmp(r->path, "/SUB") == 0)
            break;
    }

    /* The subfolder reports nothing: the root's read-only mark must not
     * travel with the pane (R18). */
    UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    CHECK(strcmp(remote->path, "/SUB") == 0);
    CHECK(remote->perm_known == 0);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 1);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_write_refusal_never_marks(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    fake_peer_set_mkd_fail(peer, 1);
    connect_site(app, peer);
    select_remote(app);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 0);

    /* R18: a 550 on a write fails that entry and never turns the folder
     * read-only; the refusal is also the reply for a missing or protected
     * path. */
    fake_ime_queue_text("NEWDIR");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> MOVE */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> NEW FOLDER */
    CHECK(app_state(app)->actions.selected == UI_ACTION_NEW_FOLDER);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 100);

    /* The lazy probe also sends one MKD; the user's folder is the next. */
    CHECK(fake_peer_mkd_count(peer) >= 1);
    CHECK(app_state(app)->status[0] != '\0');
    /* The probe's file half still succeeded, so the folder is known writable
     * for files; only the mkdir bit is absent (R13). */
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           LISTING_PERM_MKDIR) == 0);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           (LISTING_PERM_WRITE | LISTING_PERM_CREATE)) != 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* U10/R13: opening ACTIONS on an unknown remote folder probes MKD/RMD and
 * STOR/DELE, reports the observed bits, and re-gates the open ledger. */
static void test_remote_probe(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 0);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           LISTING_PERM_WRITES) == LISTING_PERM_WRITES);
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DELETE] == 1);
    CHECK(fake_peer_mkd_count(peer) >= 1);
    CHECK(fake_peer_stor_count(peer) >= 1);
    CHECK(fake_peer_dele_count(peer) >= 1);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/editor/spool/probe.bin"));

    /* A refused MKD leaves the mkdir bit absent; the file half still runs. */
    fake_peer_destroy(peer);
    app_destroy(app);

    app = make_app();
    if (app == NULL)
        return;
    peer = peer_new();
    fake_peer_set_mkd_fail(peer, 1);
    connect_site(app, peer);
    select_remote(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           LISTING_PERM_MKDIR) == 0);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           (LISTING_PERM_WRITE | LISTING_PERM_CREATE)) != 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_NEW_FOLDER],
                 "READ ONLY") == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_UPLOAD] == 1);

    /* A refused STOR leaves the file-write bits absent. */
    fake_peer_destroy(peer);
    app_destroy(app);

    app = make_app();
    if (app == NULL)
        return;
    peer = peer_new();
    fake_peer_set_stor_fail(peer, 1);
    connect_site(app, peer);
    select_remote(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           (LISTING_PERM_WRITE | LISTING_PERM_CREATE)) == 0);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_NEW_FOLDER] == 1);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_UPLOAD] == 0);

    /* A pre-existing .vtps.probe is never adopted: the folder stays unknown
     * and the leftover is named. */
    fake_peer_destroy(peer);
    app_destroy(app);
    app = make_app();
    if (app == NULL)
        return;
    peer = peer_new();
    fake_peer_set_exists_path(peer, "/.vtps.probe");
    connect_site(app, peer);
    select_remote(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known ||
            strstr(app_state(app)->status, "PROBE FILE EXISTS") != NULL)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 0);
    CHECK(strstr(app_state(app)->status, "PROBE FILE EXISTS") != NULL);

    /* A refused removal leaves the folder unknown and reports the leftover. */
    fake_peer_destroy(peer);
    app_destroy(app);
    app = make_app();
    if (app == NULL)
        return;
    peer = peer_new();
    fake_peer_set_delete_fail(peer, "/.vtps.probe");
    connect_site(app, peer);
    select_remote(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 200; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (strstr(app_state(app)->status, "PROBE NOT REMOVED") != NULL)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 0);
    CHECK(strstr(app_state(app)->status, "PROBE NOT REMOVED") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_mutations(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    static const char *root =
        "type=dir;size=0;modify=20240101000000; SUB\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";

    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, root, NULL);
    select_remote(app);

    /* NEW FOLDER: cursor on ".." is no selection; the folder is the target. */
    fake_ime_queue_text("NEWDIR");
    remote_perms_known(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> MOVE */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> NEW FOLDER */
    CHECK(app_state(app)->actions.selected == UI_ACTION_NEW_FOLDER);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 80);
    CHECK(fake_peer_mkd_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    /* RENAME the directory (row 0 at the remote root). */
    press(app, INPUT_BIT(INPUT_UP));
    press(app, INPUT_BIT(INPUT_UP));
    fake_ime_queue_text("RENAMED");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> MOVE */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> NEW FOLDER */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> NEW TEXT FILE */
    press(app, INPUT_BIT(INPUT_DOWN)); /* -> RENAME */
    CHECK(app_state(app)->actions.selected == UI_ACTION_RENAME);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 80);
    CHECK(fake_peer_rename_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    /* DELETE the directory: the command must use RMD, not the local planner. */
    press(app, INPUT_BIT(INPUT_UP));
    press(app, INPUT_BIT(INPUT_UP));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 8; ++i)
        press(app, INPUT_BIT(INPUT_DOWN)); /* -> DELETE */
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 80);
    CHECK(fake_peer_rmd_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_disconnect_and_reconnect(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    /* DISCONNECT is the twelfth remote action. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DISCONNECT);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);

    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].row_count == 0);
    CHECK(app_state(app)->site_known == 0);
    CHECK(fake_net_is_open(fake_peer_control(peer)) == 0);

    /* A connect while a session is shown as connected must tear it down and
     * start a new one instead of returning CONNECT REFUSED. */
    static const char *listing =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    UiCommand connect;
    memset(&connect, 0, sizeof(connect));
    connect.type = UI_CMD_CONNECT_SITE;
    connect.index = 0;
    CHECK(handoff_command_push(app_handoff(app), &connect) == 1);
    (void)app_tick(app);

    FakePeer *again = peer_new();
    fake_peer_set_listing(again, listing);
    fake_peer_set_payload(again, "HELLO");
    fake_peer_open(again);
    pump(app, again, 120);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(fake_peer_listing_count(again) >= 1);
    CHECK(fake_peer_cwd_count(again) == 0); /* the first listing needs no CWD */

    fake_peer_destroy(again);
    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_unsafe_name(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    static const char *root =
        "type=file;size=5;modify=20240101000000; EVIL/NAME\r\n"
        "type=file;size=3;modify=20240101000000; OK.TXT\r\n";

    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, root, NULL);
    select_remote(app);

    UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    CHECK(remote->row_count >= 2);
    int unsafe_index = -1;
    for (int i = 0; i < remote->row_count; ++i) {
        if (strcmp(remote->rows[i].name, "EVIL/NAME") == 0)
            unsafe_index = i;
    }
    CHECK(unsafe_index >= 0);
    if (unsafe_index < 0) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    CHECK(remote->rows[unsafe_index].unsafe == 1);

    remote->selected = unsafe_index;
    press(app, INPUT_BIT(INPUT_CROSS));
    /* R1: the card opens but starts no read; the reason is the card's. */
    CHECK(app_state(app)->preview.state == UI_PREVIEW_FAILURE);
    CHECK(strstr(app_state(app)->preview.reason, "UNSAFE NAME") != NULL);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    press(app, INPUT_BIT(INPUT_CIRCLE));

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_DOWNLOAD],
                 "UNSAFE NAME") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_volume_root_open(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    static const char *root =
        "type=dir;modify=20240101000000; UX0:\r\n"
        "type=dir;modify=20240101000000; UR0:\r\n";

    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, root, NULL);
    select_remote(app);

    UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    int target = -1;
    for (int i = 0; i < remote->row_count; ++i) {
        if (strcmp(remote->rows[i].name, "UX0:") == 0)
            target = i;
    }
    CHECK(target >= 0);
    if (target < 0) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }

    remote->selected = target;
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_cwd_count(peer) > 0)
            break;
    }
    CHECK(fake_peer_cwd_count(peer) == 1);
    CHECK(strcmp(fake_peer_cwd(peer), "/UX0:") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_remote_refresh(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    static const char *fresh =
        "type=file;size=7;modify=20240101000000; NEW.TXT\r\n"
        "type=file;size=9;modify=20240101000000; OTHER.TXT\r\n";
    fake_peer_set_listing(peer, fresh);

    remote_perms_known(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 10; ++i) /* DOWNLOAD, COPY, MOVE, ... -> REFRESH */
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_REFRESH);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        const UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
        if (!remote->loading && remote->row_count >= 2)
            break;
    }

    const UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
    CHECK(remote->row_count >= 2);
    CHECK(remote->rows != NULL);
    if (remote->rows != NULL) {
        int found = 0;
        for (int i = 0; i < remote->row_count; ++i) {
            if (strcmp(remote->rows[i].name, "NEW.TXT") == 0)
                found = 1;
        }
        CHECK(found == 1);
    }

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_upload_conflict(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    pump(app, NULL, 10);
    press(app, INPUT_BIT(INPUT_CROSS)); /* ux0: */
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:") == 0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 1)
            break;
    }
    press(app, INPUT_BIT(INPUT_CROSS)); /* ux0:data */
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") ==
                0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 2)
            break;
    }
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 5);

    /* First attempt: the remote file exists, so the batch asks. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    press(app, INPUT_BIT(INPUT_RIGHT)); /* SKIP */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 40);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    /* Second attempt: OVERWRITE. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT)); /* OVERWRITE */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_stor_count(peer) > 0 &&
            app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/UP.TXT") == 0);

    /* Let the post-upload remote refresh settle before the next action. */
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (!app_state(app)->panes[UI_PANE_REMOTE].loading)
            break;
    }

    /* A third attempt chooses CANCEL: the batch stops, no STOR. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_CROSS)); /* CANCEL is focused first */
    pump(app, peer, 40);
    CHECK(fake_peer_stor_count(peer) == 1);
    /* CANCEL must be observed as a cancellation, not look like SKIP. */
    expect_cancelled_dock(app);
    CHECK(strcmp(app_state(app)->status, "NETWORK CANCELLED") == 0);

    /* CANCEL cleared the batch latch: a new attempt asks again. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_CIRCLE));

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void start_upload(App *app, FakePeer *peer)
{
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 120);
}

static void test_upload_preflight_unsupported(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);

    /* A server that does not implement MLST keeps the old direct STOR. */
    start_upload(app, peer);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* When MLST is refused, SIZE still detects an existing destination. */
static void test_upload_preflight_size_fallback(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 5);

    start_upload(app, peer);
    CHECK(fake_peer_size_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);

    press(app, INPUT_BIT(INPUT_RIGHT)); /* SKIP */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 40);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_upload_preflight_directory(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_DIR);

    start_upload(app, peer);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(strstr(app_state(app)->status, "DESTINATION IS A FOLDER") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_upload_preflight_failure(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_FAIL);

    start_upload(app, peer);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(strstr(app_state(app)->status, "REMOTE CHECK FAILED") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* Start an upload through the actions ledger and drive the probe to its SIZE
 * answer, leaving the peer unable to answer the refresh that follows. */
static void start_upload_until_size(App *app, FakePeer *peer)
{
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_size_count(peer) == 1)
            break;
    }
    CHECK(fake_peer_size_count(peer) == 1);
    /* The answer is read on the next step; the peer then stays silent, so the
     * refresh it asks for is still in flight. */
    for (int i = 0; i < 4; ++i)
        (void)app_tick(app);
}

/* AE4: the listing published when the session opened has no DEST row; the one
 * refresh the preflight asks for types it as a folder, so the STOR is refused
 * before it is sent. */
static void test_upload_preflight_refresh_folder(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 5);
    CHECK(fake_peer_listing_count(peer) == 1);

    fake_peer_set_listing(peer, "type=dir;modify=20240101000000; UP.TXT\r\n");

    start_upload(app, peer);
    CHECK(fake_peer_size_count(peer) == 1);
    /* One refresh, and no listing rescheduled after it: the lanes went idle
     * with the batch over, so a second listing would be a loop (KTD4). */
    CHECK(fake_peer_listing_count(peer) == 2);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(strstr(app_state(app)->status, "DESTINATION IS A FOLDER") != NULL);

    /* The refreshed rows are the pane's rows, not a private copy. */
    const UiRow *row = remote_row_named(app, "UP.TXT");
    CHECK(row != NULL);
    if (row != NULL)
        CHECK(row->type == UI_ROW_DIR);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* R7: a destination the current listing already shows as a file needs no
 * refresh; the overwrite decision applies directly. */
static void test_upload_preflight_refresh_not_for_listed_file(void)
{
    App *app = make_app_ex("ux0:data/TEST.BIN", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "TEST.BIN");

    FakePeer *peer = peer_new();
    connect_site(app, peer); /* the open listing already holds TEST.BIN */
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/TEST.BIN");
    fake_peer_set_exists_size(peer, 5);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(fake_peer_size_count(peer) == 1);
    /* The row says file; nothing to refresh. */
    CHECK(fake_peer_listing_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);

    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT)); /* OVERWRITE */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_stor_count(peer) > 0)
            break;
    }
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/TEST.BIN") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* AE5: SIZE reports no such destination, so no refresh is asked for and the
 * STOR proceeds (R7, R10). */
static void test_upload_preflight_refresh_not_needed(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/OTHER.TXT");

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_stor_count(peer) > 0)
            break;
    }
    CHECK(fake_peer_size_count(peer) == 1);
    CHECK(fake_peer_listing_count(peer) == 1); /* the open listing only */
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/UP.TXT") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* AE6, reachable half: a second item with the same destination name is queued
 * while the refresh is in flight. The arriving refresh decides the item it was
 * asked for; the new item runs its own probe and is decided by that (KTD3). */
static void test_upload_preflight_refresh_names_its_own_item(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 5);

    start_upload_until_size(app, peer);

    /* The same destination again, queued behind the item whose refresh owns
     * the lane. The UI cannot do this itself (the pane is READING), so the
     * command the ledger would emit is pushed directly. */
    UiCommand second;
    memset(&second, 0, sizeof(second));
    second.type = UI_CMD_TRANSFER;
    second.pane = UI_PANE_LOCAL;
    second.source_type = UI_ROW_FILE;
    snprintf(second.path, sizeof(second.path), "ux0:data/UP.TXT");
    snprintf(second.path2, sizeof(second.path2), "/");
    CHECK(handoff_command_push(app_handoff(app), &second) == 1);
    (void)app_tick(app);

    /* The refreshed listing refuses the first item. The second one's own SIZE
     * then says the name is gone, so it is stored instead of inheriting the
     * first item's folder answer. */
    fake_peer_set_listing(peer, "type=dir;modify=20240101000000; UP.TXT\r\n");
    fake_peer_set_exists_path(peer, "/GONE.TXT");
    pump(app, peer, 160);

    CHECK(fake_peer_size_count(peer) == 2);
    /* Open, one refresh, the post-upload refresh. */
    CHECK(fake_peer_listing_count(peer) == 3);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/UP.TXT") == 0);
    CHECK(log_count("DESTINATION%20IS%20A%20FOLDER") == 1);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* R7: the refresh is asked for only while the pane shows the destination's own
 * parent. A batch queued in /SUB that runs with the pane back in / leaves the
 * destination untyped and asks for no listing. */
static void test_upload_preflight_refresh_parent_not_shown(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/SUB/UP.TXT");
    fake_peer_set_exists_size(peer, 5);

    UiCommand upload;
    memset(&upload, 0, sizeof(upload));
    upload.type = UI_CMD_TRANSFER;
    upload.pane = UI_PANE_LOCAL;
    upload.source_type = UI_ROW_FILE;
    snprintf(upload.path, sizeof(upload.path), "ux0:data/UP.TXT");
    snprintf(upload.path2, sizeof(upload.path2), "/SUB");
    CHECK(handoff_command_push(app_handoff(app), &upload) == 1);
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(fake_peer_size_count(peer) == 1);
    /* No refresh: /SUB is not what the pane shows. */
    CHECK(fake_peer_listing_count(peer) == 1);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);

    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT)); /* OVERWRITE */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_stor_count(peer) > 0)
            break;
    }
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/SUB/UP.TXT") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* R9: a cancel while the refresh owns the lane is refused, and the item still
 * reaches its decision when the listing ends. */
static void test_upload_preflight_refresh_refuses_cancel(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 5);

    start_upload_until_size(app, peer);

    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    (void)app_tick(app);
    CHECK(strstr(app_state(app)->status, "REMOTE CHECK IN PROGRESS") != NULL);

    fake_peer_set_listing(peer, "type=dir;modify=20240101000000; UP.TXT\r\n");
    pump(app, peer, 120);
    CHECK(fake_peer_listing_count(peer) == 2);
    CHECK(fake_peer_stor_count(peer) == 0);
    /* The refused cancel left the item in place: the refresh still decides it. */
    CHECK(strstr(app_state(app)->status, "DESTINATION IS A FOLDER") != NULL);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* R9: a refresh whose listing fails leaves the destination untyped and reports
 * one listing error; the item then proceeds on the file path. */
static void test_upload_preflight_refresh_failure(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 5);

    start_upload_until_size(app, peer);
    fake_peer_set_list_fail(peer, 1);

    for (int i = 0; i < 60; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    /* MLSD and its LIST fallback are both refused; the untyped destination
     * then follows the existing overwrite decision. */
    CHECK(fake_peer_list_fail_count(peer) == 2);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(strstr(app_state(app)->panes[UI_PANE_REMOTE].error,
                 "REMOTE LISTING FAILED") != NULL);
    /* One failed listing on the log: the refresh, not a retry loop. */
    CHECK(log_count("stage=read\tcls=server") == 1);

    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT)); /* OVERWRITE */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_stor_count(peer) > 0)
            break;
    }
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/UP.TXT") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* R9: each item refreshes at most once. Two marked uploads each refresh their
 * own parent once and are each refused as a folder. */
static void test_upload_preflight_refresh_once_per_item(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "B.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 1);
    fake_peer_set_exists_path(peer, "/A.TXT");
    fake_peer_set_second_exists_path(peer, "/B.TXT");
    fake_peer_set_exists_size(peer, 1);
    fake_peer_set_listing(peer, "type=dir;modify=20240101000000; A.TXT\r\n");

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 240; ++i) {
        (void)app_tick(app);
        /* The first refresh types only A; retarget the peer so the second
         * item's refresh is needed and types only B. */
        if (fake_peer_listing_count(peer) == 2)
            fake_peer_set_listing(peer,
                                  "type=dir;modify=20240101000000; B.TXT\r\n");
        fake_peer_serve(peer);
    }
    CHECK(fake_peer_size_count(peer) == 2);    /* each item asked for itself */
    /* Open, A's refresh, B's refresh. */
    CHECK(fake_peer_listing_count(peer) == 3);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(log_count("DESTINATION%20IS%20A%20FOLDER") == 2);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* A download that lands on a read-only mount is refused before an item
 * exists, with the mount reason rather than a generic transfer failure (R2). */
static void test_download_read_only_destination(void)
{
    App *app = make_app_ex(NULL, NULL, "app0:", NULL, NULL);
    if (app == NULL)
        return;

    pump(app, NULL, 10);
    /* app0: is a volume root, so it has no parent row; one file gives the
     * listing a row and leaves BIG.BIN free to name the refused destination. */
    fake_fs_seed_file("app0:PLACE.TXT", "P", 1);
    open_view_path(app, UI_PANE_LOCAL, "app0:");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    /* R12: the ledger dims the download row before an item exists. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DOWNLOAD] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_DOWNLOAD],
                 "READ-ONLY MOUNT") == 0);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    pump(app, peer, 30);

    CHECK(app_state(app)->dock.active == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_IDLE);
    CHECK(!fake_fs_exists("app0:BIG.BIN"));
    CHECK(!fake_fs_exists("app0:BIG.BIN.vftp.part"));

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_download_conflict(void)
{
    App *app = make_app_ex("ux0:data/TEST.BIN", "OLD!!", NULL, NULL, NULL);
    if (app == NULL)
        return;

    pump(app, NULL, 10);
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    /* The remote list is BIG.BIN, TEST.BIN; one Down selects TEST.BIN. */
    press(app, INPUT_BIT(INPUT_DOWN));
    start_download(app);
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);

    /* SKIP keeps the local bytes and starts no RETR. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 60);
    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(content_is("ux0:data/TEST.BIN", "OLD!!"));

    /* OVERWRITE runs the RETR and replaces the destination. */
    start_download(app);
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM)
            break;
    }
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 &&
            app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }
    CHECK(fake_peer_retr_count(peer) == 1);
    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* A download that loses the final reply ends the lane; the remaining queued
 * item must be named in the one terminal instead of vanishing with the session. */
static void test_download_final_reply_loses_queue(void)
{
    App *app = make_app_ex("ux0:data/SEED.TXT", "SEED", NULL, NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=5;modify=20240101000000; A.BIN\r\n"
        "type=file;size=5;modify=20240101000000; B.BIN\r\n";
    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, listing, "HELLO");
    fake_peer_set_hold_final(peer, 1);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_SQUARE)); /* A.BIN is row 0 */
    press(app, INPUT_BIT(INPUT_DOWN));   /* B.BIN */
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 &&
            app_state(app)->dock.state == UI_DOCK_ACTIVE)
            break;
    }
    CHECK(fake_peer_retr_count(peer) == 1);

    /* Let the client read the data EOF and enter DRAINING before the clock
     * jumps; otherwise the stage deadline wins the race. */
    pump(app, peer, 10);
    fake_clock_advance(10001);
    for (int i = 0; i < 60; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->dock.state == UI_DOCK_FAILED)
            break;
    }

    CHECK(fake_peer_retr_count(peer) == 1);
    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(app_state(app)->dock.file_kept == 1);
    CHECK(strstr(app_state(app)->dock.message, "FINAL REPLY MISSING") != NULL);
    CHECK(strstr(app_state(app)->dock.message, "1 ITEM CANCELLED") != NULL);
    CHECK(content_is("ux0:data/A.BIN", "HELLO"));
    CHECK(!fake_fs_exists("ux0:data/B.BIN"));

    /* The lane survives the terminal: reconnect the saved site and move one
     * more file through the same worker. */
    UiCommand reconnect;
    memset(&reconnect, 0, sizeof(reconnect));
    reconnect.type = UI_CMD_RECONNECT;
    CHECK(handoff_command_push(app_handoff(app), &reconnect) == 1);
    (void)app_tick(app);

    static const char *again_listing =
        "type=file;size=5;modify=20240101000000; C.BIN\r\n";
    FakePeer *again = peer_new();
    fake_peer_set_listing(again, again_listing);
    fake_peer_set_payload(again, "WORLD");
    fake_peer_open(again);
    pump(app, again, 120);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(fake_peer_listing_count(again) >= 1);

    if (app_state(app)->active_pane != UI_PANE_REMOTE)
        press(app, INPUT_BIT(INPUT_R1));
    CHECK(app_state(app)->active_pane == UI_PANE_REMOTE);
    (void)app_tick(app);
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        fake_peer_serve(again);
        if (fake_peer_retr_count(again) > 0 &&
            app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }
    CHECK(fake_peer_retr_count(again) == 1);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(content_is("ux0:data/C.BIN", "WORLD"));

    fake_peer_destroy(again);
    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_listing_cap(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_fs_add_dir("ux0:data/BIG");
    char path[64];
    for (int i = 0; i < 2001; ++i) {
        snprintf(path, sizeof(path), "ux0:data/BIG/F%04d.TXT", i);
        fake_fs_add_file(path, 1);
    }

    pump(app, NULL, 10);
    enter_ux0_data(app);
    enter_local_named(app, "BIG", "ux0:data/BIG");

    const UiPaneState *local = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(strcmp(local->path, "ux0:data/BIG") == 0);
    CHECK(local->row_count == WORKER_LIST_CAP);
    CHECK(local->truncated == 1);
    CHECK(local->loading == 0);
    CHECK(local->error[0] == '\0');

    /* A small folder must not inherit the previous truncation badge. */
    press(app, INPUT_BIT(INPUT_CIRCLE));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") ==
                0 &&
            !app_state(app)->panes[UI_PANE_LOCAL].loading)
            break;
    }
    local = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(strcmp(local->path, "ux0:data") == 0);
    CHECK(local->truncated == 0);

    app_destroy(app);
}

static void test_log_never_contains_a_password(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    const SiteBook *book = worker_sites(app_worker(app));
    CHECK(book != NULL && site_book_count(book) == 1);

    UiCommand save;
    memset(&save, 0, sizeof(save));
    save.type = UI_CMD_SAVE_SITE;
    save.index = 0;
    if (book != NULL && site_book_count(book) == 1)
        save.site = *site_book_at(book, 0);
    snprintf(save.site.password, sizeof(save.site.password),
             "SENTINEL-PASSWORD-42");

    CHECK(handoff_command_push(app_handoff(app), &save) == 1);
    pump(app, NULL, 20);

    CHECK(fake_log_count() > 0);
    CHECK(!log_has("SENTINEL-PASSWORD-42"));
    app_destroy(app);
}

static void test_quit_with_server(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, 0xC0A81DC0u, 0); /* 192.168.29.192 */
    press(app, INPUT_BIT(INPUT_START));
    CHECK(app_state(app)->screen == UI_SCREEN_SERVER);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);

    CHECK(app_state(app)->server.run != UI_SERVER_OFF);
    CHECK(app_state(app)->server.address_known == 1);
    CHECK(strcmp(app_state(app)->server.address, "192.168.29.192") == 0);
    /* Start binds the control listener only; a slot's data listener binds on
     * its first PASV, so a fresh server owns exactly one. */
    CHECK(fake_net_listener_count() == 1);
    NetSocket *listener = fake_net_listener_at(0);
    CHECK(fake_net_is_open(listener) == 1);

    UiCommand quit;
    memset(&quit, 0, sizeof(quit));
    quit.type = UI_CMD_QUIT;
    CHECK(handoff_command_push(app_handoff(app), &quit) == 1);
    CHECK(app_tick(app) == 0);
    CHECK(fake_net_is_open(listener) == 0);

    app_destroy(app);
}

/* R6: the SERVER port editor refuses one past the last startable port and
 * names the range; 65531 itself starts and reaches ON with four data ports
 * inside uint16_t. */
static void test_server_port_ceiling(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, PEER_ADDR, 0);

    UiCommand edit;
    memset(&edit, 0, sizeof(edit));
    edit.type = UI_CMD_EDIT_PORT;
    edit.value = 65532;
    CHECK(handoff_command_push(app_handoff(app), &edit) == 1);
    pump(app, NULL, 10);
    CHECK(strstr(app_state(app)->panes[UI_PANE_REMOTE].error,
                 "PORT MUST BE 1024-65531") != NULL);
    CHECK(worker_settings(app_worker(app))->server_port == 1337);

    edit.value = 65531;
    CHECK(handoff_command_push(app_handoff(app), &edit) == 1);
    pump(app, NULL, 10);
    CHECK(worker_settings(app_worker(app))->server_port == 65531);

    press(app, INPUT_BIT(INPUT_START));
    CHECK(app_state(app)->screen == UI_SCREEN_SERVER);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);

    CHECK(app_state(app)->server.run == UI_SERVER_ON);
    CHECK(app_state(app)->server.port == 65531);
    CHECK(fake_net_listener_count() == 1);
    CHECK(fake_net_listener_addr(0).port == 65531);

    app_destroy(app);
}

/* The SERVER port field opens text entry: the typed value reaches the worker,
 * and a refused value leaves the saved port alone. */
static void test_server_port_editor(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, PEER_ADDR, 0);
    press(app, INPUT_BIT(INPUT_START));
    CHECK(app_state(app)->screen == UI_SCREEN_SERVER);
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->server.focus_start == 0);

    fake_ime_queue_text("1338");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(worker_settings(app_worker(app))->server_port == 1338);
    CHECK(app_state(app)->server.port == 1338);

    fake_ime_queue_text("65532");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(worker_settings(app_worker(app))->server_port == 1338);
    CHECK(strstr(app_state(app)->panes[UI_PANE_REMOTE].error,
                 "PORT MUST BE 1024-65531") != NULL);

    /* R7: while the server runs, a confirmed edit is refused with the
     * worker's reason and the saved port stays. */
    press(app, INPUT_BIT(INPUT_UP));
    CHECK(app_state(app)->server.focus_start == 1);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(app_state(app)->server.run == UI_SERVER_ON);
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->server.focus_start == 0);
    fake_ime_queue_text("1339");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(worker_settings(app_worker(app))->server_port == 1338);
    CHECK(strstr(app_state(app)->panes[UI_PANE_REMOTE].error,
                 "STOP THE SERVER FIRST") != NULL);

    app_destroy(app);
}

/* The start path refuses a port the editor and the settings loader would never
 * let through, so that branch is a backstop: the test plants the value through
 * the read-only accessor (the harness drives the worker inline). A refused start
 * reports one error and never reaches ON. */
static void test_server_start_refused_port(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, PEER_ADDR, 0);
    Settings *settings = (Settings *)worker_settings(app_worker(app));
    settings->server_port = 65532;

    press(app, INPUT_BIT(INPUT_START));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);

    CHECK(app_state(app)->server.run == UI_SERVER_OFF);
    CHECK(fake_net_listener_count() == 0);
    CHECK(strstr(app_state(app)->panes[UI_PANE_REMOTE].error, "65532") != NULL);
    CHECK(log_count("PORT%2065532") == 1);
    CHECK(!log_has("server_start"));

    app_destroy(app);
}

static void test_local_batch_terminal(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/C.TXT", "C", 1);
    fake_fs_add_dir("ux0:data/DEST");

    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "B.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "C.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    enter_local_named(app, "DEST", "ux0:data/DEST");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 80);

    CHECK(fake_fs_exists("ux0:data/DEST/A.TXT"));
    CHECK(fake_fs_exists("ux0:data/DEST/B.TXT"));
    CHECK(fake_fs_exists("ux0:data/DEST/C.TXT"));
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.item_total == 3);
    CHECK(app_state(app)->local_dock.item_index == 3);
    CHECK(app_state(app)->local_dock.skipped == 0);
    CHECK(app_state(app)->local_dock.failed == 0);
    CHECK(app_state(app)->dock_primary == UI_DOCK_LANE_LOCAL);

    app_destroy(app);
}

/* A refused item still counts: the terminal must report 2 copied and 1
 * failed, not three copied. The refusal happens before run_plan, so the
 * advance step is the only place that can record it. */
static void test_local_batch_refused_item(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/C.TXT", "C", 1);
    fake_fs_add_dir("ux0:data/DEST");

    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "B.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "C.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_CROSS));

    enter_local_named(app, "DEST", "ux0:data/DEST");
    FsPort *fs = fake_fs_port();
    CHECK(fs->remove(fs->ctx, "ux0:data/B.TXT") == FS_OK);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 120);

    CHECK(fake_fs_exists("ux0:data/DEST/A.TXT"));
    CHECK(!fake_fs_exists("ux0:data/DEST/B.TXT"));
    CHECK(fake_fs_exists("ux0:data/DEST/C.TXT"));
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.item_total == 3);
    CHECK(app_state(app)->local_dock.item_index == 2);
    CHECK(app_state(app)->local_dock.failed == 1);
    CHECK(app_state(app)->local_dock.skipped == 0);

    app_destroy(app);
}

static void test_local_batch_preflight(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/C.TXT", "C", 1);
    fake_fs_add_dir("ux0:data/DEST");
    fake_fs_seed_file("ux0:data/DEST/A.TXT", "OLD-A", 5);
    fake_fs_seed_file("ux0:data/DEST/B.TXT", "OLD-B", 5);

    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "B.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_local_named(app, "C.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    enter_local_named(app, "DEST", "ux0:data/DEST");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 30);

    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    CHECK(app_state(app)->confirm.item_count == 2);
    CHECK(app_state(app)->confirm.existing_count == 2);
    if (app_state(app)->confirm.item_count == 2) {
        CHECK(strcmp(app_state(app)->confirm.items[0].name,
                     "ux0:data/DEST/A.TXT") == 0);
        CHECK(strcmp(app_state(app)->confirm.items[1].name,
                     "ux0:data/DEST/B.TXT") == 0);
    }

    /* CANCEL, SKIP, OVERWRITE: move to SKIP and confirm. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 60);

    CHECK(content_is("ux0:data/DEST/A.TXT", "OLD-A"));
    CHECK(content_is("ux0:data/DEST/B.TXT", "OLD-B"));
    CHECK(fake_fs_exists("ux0:data/DEST/C.TXT"));
    CHECK(app_state(app)->local_dock.item_total == 3);
    CHECK(app_state(app)->local_dock.item_index == 1);
    CHECK(app_state(app)->local_dock.skipped == 2);
    CHECK(app_state(app)->local_dock.failed == 0);

    app_destroy(app);
}

static void test_local_conflict_prompt(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/DEST");
    fake_fs_seed_file("ux0:data/DEST/A.TXT", "OLD", 3);

    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    enter_local_named(app, "DEST", "ux0:data/DEST");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 30);

    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    CHECK(app_state(app)->confirm.item_count == 1);
    if (app_state(app)->confirm.item_count == 1) {
        CHECK(strcmp(app_state(app)->confirm.items[0].name,
                     "ux0:data/DEST/A.TXT") == 0);
    }

    /* CANCEL, SKIP, OVERWRITE: move to SKIP and confirm. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);

    CHECK(content_is("ux0:data/DEST/A.TXT", "OLD"));
    CHECK(app_state(app)->local_dock.item_total == 1);
    CHECK(app_state(app)->local_dock.skipped == 1);
    CHECK(app_state(app)->local_dock.failed == 0);

    app_destroy(app);
}

/* The clipboard is built in one folder, so the same-folder question fires
 * when PASTE targets the folder the items came from. Save duplicates takes the
 * copy rule; cancel changes nothing (R16, R17, AE4). */
static void test_local_duplicate_prompt(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    /* The cursor stays on A.TXT, so PASTE targets ux0:data itself. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);

    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DUPLICATE);
    CHECK(strcmp(app_state(app)->confirm.title, "ITEMS ALREADY HERE") == 0);
    CHECK(strcmp(app_state(app)->confirm.context, "ux0:data") == 0);
    CHECK(strcmp(app_state(app)->confirm.warning,
                 "SAVE DUPLICATES KEEPS THE ORIGINAL.") == 0);
    CHECK(app_state(app)->confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(app_state(app)->confirm.choices[1] == UI_CHOICE_SAVE_DUPLICATE);
    CHECK(app_state(app)->confirm.choice_focus == 0);
    CHECK(app_state(app)->confirm.item_count == 1);
    if (app_state(app)->confirm.item_count == 1)
        CHECK(strcmp(app_state(app)->confirm.items[0].name,
                     "ux0:data/A.TXT") == 0);

    /* CANCEL is the focused answer and changes nothing. */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);
    CHECK(!fake_fs_exists("ux0:data/A copy.TXT"));
    CHECK(content_is("ux0:data/A.TXT", "A"));

    /* U1/KD2: the cancelled paste consumed the set too. Re-arm the COPY,
     * then SAVE DUPLICATES takes A copy.TXT and leaves the original. */
    CHECK(app_state(app)->clip_mode == UI_CLIP_NONE);
    CHECK(app_state(app)->clip_count == 0);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    app_state(app)->actions.selected = UI_ACTION_COPY;
    press(app, INPUT_BIT(INPUT_CROSS));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DUPLICATE);
    press(app, INPUT_BIT(INPUT_RIGHT));
    CHECK(app_state(app)->confirm.choice_focus == 1);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 160);

    CHECK(content_is("ux0:data/A.TXT", "A"));
    CHECK(fake_fs_exists("ux0:data/A copy.TXT"));
    CHECK(content_is("ux0:data/A copy.TXT", "A"));
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.skipped == 0);
    CHECK(app_state(app)->local_dock.failed == 0);

    /* A second run takes the next free name (AE4) from a fresh COPY. */
    CHECK(app_state(app)->clip_mode == UI_CLIP_NONE);
    select_local_named(app, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    app_state(app)->actions.selected = UI_ACTION_COPY;
    press(app, INPUT_BIT(INPUT_CROSS));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DUPLICATE);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 160);

    CHECK(content_is("ux0:data/A copy.TXT", "A"));
    CHECK(fake_fs_exists("ux0:data/A copy 2.TXT"));
    CHECK(content_is("ux0:data/A copy 2.TXT", "A"));
    CHECK(content_is("ux0:data/A.TXT", "A"));

    app_destroy(app);
}

/* A local COPY that did not arrive as a batch (no batch id) reaches the
 * planner directly; its duplicate need asks the same question through the
 * single-item answer path (KTD6). */
static void test_local_duplicate_single(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;

    pump(app, NULL, 10);
    UiCommand copy;
    memset(&copy, 0, sizeof(copy));
    copy.type = UI_CMD_RUN_ACTION;
    copy.action = UI_ACTION_COPY;
    copy.pane = UI_PANE_LOCAL;
    snprintf(copy.path, sizeof(copy.path), "ux0:data/A.TXT");
    snprintf(copy.path2, sizeof(copy.path2), "ux0:data");
    CHECK(handoff_command_push(app_handoff(app), &copy) == 1);
    pump(app, NULL, 60);

    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DUPLICATE);
    CHECK(app_state(app)->confirm.item_count == 1);

    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 160);

    CHECK(content_is("ux0:data/A.TXT", "A"));
    CHECK(fake_fs_exists("ux0:data/A copy.TXT"));
    CHECK(content_is("ux0:data/A copy.TXT", "A"));
    CHECK(app_state(app)->local_dock.failed == 0);

    app_destroy(app);
}

/* The one clipboard a user can build in the pane lives in one folder, so a
 * mixed batch (an item already in the destination plus another folder's item)
 * is pushed as the worker sees it: two commands of one batch (R19, AE5). */
static void push_batch_action(App *app, UiAction action, const char *source,
                              const char *destination, unsigned id, int index,
                              int total)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_RUN_ACTION;
    command.action = action;
    command.pane = UI_PANE_LOCAL;
    command.source_type = UI_ROW_FILE;
    command.batch_id = id;
    command.batch_index = index;
    command.batch_total = total;
    command.batch_last = index + 1 >= total;
    snprintf(command.path, sizeof(command.path), "%s", source);
    snprintf(command.path2, sizeof(command.path2), "%s", destination);
    CHECK(handoff_command_push(app_handoff(app), &command) == 1);
}

static int named_index(const UiConfirm *confirm, const char *name)
{
    for (int i = 0; i < confirm->item_count; ++i) {
        if (strcmp(confirm->items[i].name, name) == 0)
            return i;
    }
    return -1;
}

/* A mixed batch asks the conflict prompt once and counts only the destinations
 * that would be replaced; the already-here item is named as staying, stays
 * unchanged, and the terminal counts it as skipped (R19, AE5). */
static void test_local_mixed_batch(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:other");
    fake_fs_seed_file("ux0:other/B.TXT", "NEW", 3);
    fake_fs_seed_file("ux0:data/B.TXT", "OLD", 3);

    pump(app, NULL, 10);
    push_batch_action(app, UI_ACTION_COPY, "ux0:data/A.TXT", "ux0:data", 1, 0,
                      2);
    push_batch_action(app, UI_ACTION_COPY, "ux0:other/B.TXT", "ux0:data", 1, 1,
                      2);
    pump(app, NULL, 60);

    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    CHECK(app_state(app)->confirm.existing_count == 1);
    CHECK(app_state(app)->confirm.item_count == 2);
    int named_b = named_index(&app_state(app)->confirm, "ux0:data/B.TXT");
    int named_a = named_index(&app_state(app)->confirm, "ux0:data/A.TXT");
    CHECK(named_b >= 0);
    CHECK(named_a >= 0);
    if (named_b >= 0)
        CHECK(app_state(app)->confirm.items[named_b].stays == 0);
    if (named_a >= 0)
        CHECK(app_state(app)->confirm.items[named_a].stays == 1);

    /* CANCEL, SKIP EXISTING, OVERWRITE ALL: the third choice replaces B. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 200);

    CHECK(content_is("ux0:data/A.TXT", "A"));
    CHECK(content_is("ux0:data/B.TXT", "NEW"));
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.item_total == 2);
    CHECK(app_state(app)->local_dock.item_index == 1);
    CHECK(app_state(app)->local_dock.skipped == 1);
    CHECK(app_state(app)->local_dock.failed == 0);
    CHECK(app_state(app)->local_dock.cancelled == 0);

    app_destroy(app);
}

/* R19: an already-here source in a mixed MOVE stays in place and never fails
 * the batch; the rest moves. No other destination exists, so nothing asks. */
static void test_local_mixed_move(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:other");
    fake_fs_seed_file("ux0:other/B.TXT", "B", 1);

    pump(app, NULL, 10);
    push_batch_action(app, UI_ACTION_MOVE, "ux0:data/A.TXT", "ux0:data", 2, 0,
                      2);
    push_batch_action(app, UI_ACTION_MOVE, "ux0:other/B.TXT", "ux0:data", 2, 1,
                      2);
    pump(app, NULL, 200);

    CHECK(app_state(app)->screen != UI_SCREEN_CONFIRM);
    CHECK(fake_fs_exists("ux0:data/A.TXT"));
    CHECK(content_is("ux0:data/A.TXT", "A"));
    CHECK(!fake_fs_exists("ux0:other/B.TXT"));
    CHECK(content_is("ux0:data/B.TXT", "B"));
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.item_total == 2);
    CHECK(app_state(app)->local_dock.skipped == 1);
    CHECK(app_state(app)->local_dock.failed == 0);

    app_destroy(app);
}

/* The prompt names at most the items its view holds: a 17-item paste must not
 * claim 17 in a 16-item handoff list (KTD6). */
static void test_local_duplicate_prompt_fits(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    char name[32];
    char path[64];
    for (int i = 0; i < 17; ++i) {
        snprintf(name, sizeof(name), "F%02d.TXT", i);
        snprintf(path, sizeof(path), "ux0:data/%s", name);
        fake_fs_seed_file(path, "X", 1);
    }

    pump(app, NULL, 10);
    for (int i = 0; i < 17; ++i) {
        snprintf(name, sizeof(name), "F%02d.TXT", i);
        snprintf(path, sizeof(path), "ux0:data/%s", name);
        push_batch_action(app, UI_ACTION_COPY, path, "ux0:data", 3, i, 17);
    }
    pump(app, NULL, 80);

    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DUPLICATE);
    CHECK(app_state(app)->confirm.item_count == 16);
    CHECK(app_state(app)->confirm.item_count == HANDOFF_CONFIRM_ITEMS);
    CHECK(app_state(app)->confirm.context[0] != '\0');

    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 600; ++i) {
        (void)app_tick(app);
        if (app_state(app)->local_dock.state == UI_DOCK_DONE)
            break;
    }

    CHECK(fake_fs_exists("ux0:data/F00 copy.TXT"));
    CHECK(fake_fs_exists("ux0:data/F16 copy.TXT"));
    CHECK(app_state(app)->local_dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->local_dock.item_total == 17);
    CHECK(app_state(app)->local_dock.failed == 0);
    CHECK(app_state(app)->local_dock.skipped == 0);

    app_destroy(app);
}

/* A worker confirmation raised while a local dialog owns the screen waits for
 * that dialog instead of replacing it or vanishing. */
static void test_deferred_worker_confirmation(void)
{
    App *app = make_app_ex("ux0:data/UP.TXT", "UP", NULL, "ux0:data/DEL.TXT",
                           "DEL");
    if (app == NULL)
        return;

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_local(app);
    fake_peer_set_exists_path(peer, "/UP.TXT");
    fake_peer_set_exists_size(peer, 2);

    enter_ux0_data(app);
    select_local_named(app, "DEL.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DELETE);

    /* Queue the upload behind the open dialog. */
    UiCommand up;
    memset(&up, 0, sizeof(up));
    up.type = UI_CMD_TRANSFER;
    up.pane = UI_PANE_LOCAL;
    snprintf(up.path, sizeof(up.path), "ux0:data/UP.TXT");
    snprintf(up.path2, sizeof(up.path2), "/");
    up.total = 2;
    up.total_known = 1;
    CHECK(handoff_command_push(app_handoff(app), &up) == 1);
    pump(app, peer, 80);

    /* The worker prompt waits; the local dialog still owns the screen. */
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_DELETE);

    /* Answer the local dialog with CANCEL; the deferred prompt appears. */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 80);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);

    press(app, INPUT_BIT(INPUT_RIGHT)); /* SKIP */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 40);
    CHECK(fake_peer_stor_count(peer) == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

static void test_local_rename_conflict(void)
{
    App *app = make_app_ex("ux0:data/OLD.TXT", "OLD", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/NEW.TXT", "NEW", 3);
    enter_ux0_data(app);

    select_local_named(app, "OLD.TXT");
    fake_ime_queue_text("NEW.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 5; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_RENAME);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    press(app, INPUT_BIT(INPUT_RIGHT)); /* SKIP */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);

    CHECK(fake_fs_exists("ux0:data/OLD.TXT"));
    CHECK(content_is("ux0:data/NEW.TXT", "NEW"));
    CHECK(app_state(app)->local_dock.skipped == 1);
    CHECK(app_state(app)->local_dock.failed == 0);

    select_local_named(app, "OLD.TXT");
    fake_ime_queue_text("NEW.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 5; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT)); /* OVERWRITE */
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);

    CHECK(!fake_fs_exists("ux0:data/OLD.TXT"));
    CHECK(content_is("ux0:data/NEW.TXT", "OLD"));
    CHECK(app_state(app)->local_dock.failed == 0);

    app_destroy(app);
}

/* U3: the right local view's ALL DRIVES listing is ready at start, so the
 * first switch has rows without a reducer command. */
static void test_third_local_view_at_start(void)
{
    App *app = make_app_all_mounts();
    if (app == NULL)
        return;

    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    for (int i = 0; i < 80 && right->row_count == 0; ++i)
        (void)app_tick(app);

    CHECK(strcmp(right->path, "*") == 0);
    /* ALL DRIVES is the volume table in order, with the read-only mounts
     * marked on the row (R1, R2). */
    static const char *const names[] = {"ux0:",  "ur0:",  "uma0:", "imc0:",
                                        "gro0:", "grw0:", "app0:"};
    CHECK(right->row_count == 7);
    for (int i = 0; i < 7 && i < right->row_count; ++i) {
        CHECK(strcmp(right->rows[i].name, names[i]) == 0);
        int ro = strcmp(names[i], "app0:") == 0 ||
                 strcmp(names[i], "gro0:") == 0;
        CHECK(right->rows[i].readonly == ro);
    }
    CHECK(app_state(app)->panes[UI_PANE_LOCAL].row_count == 7);
    CHECK(right->rows != app_state(app)->panes[UI_PANE_LOCAL].rows);
    CHECK(right->connected == 1);

    app_destroy(app);
}

/* R57/R71: every mounted row in table order, with the read-only class on
 * each system and dev mount. */
static App *make_app_full_mounts(void)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    static const char *const mounts[] = {
        "ux0:",  "ur0:",  "uma0:", "imc0:", "gro0:", "grw0:", "app0:",
        "os0:",  "vs0:",  "sa0:",  "pd0:",  "vd0:",  "tm0:",  "ud0:",
        "sd0:",  "xmc0:", "host0:"};
    for (int i = 0; i < 17; ++i)
        fake_fs_add_dir(mounts[i]);
    fake_fs_add_dir("ux0:data");
    return start_app();
}

static void test_full_drive_list(void)
{
    App *app = make_app_full_mounts();
    if (app == NULL)
        return;

    UiPaneState *pane = &app_state(app)->panes[UI_PANE_LOCAL];
    for (int i = 0; i < 80 && pane->row_count == 0; ++i)
        (void)app_tick(app);

    static const char *const names[] = {
        "ux0:",  "ur0:",  "uma0:", "imc0:", "gro0:", "grw0:", "app0:",
        "os0:",  "vs0:",  "sa0:",  "pd0:",  "vd0:",  "tm0:",  "ud0:",
        "sd0:",  "xmc0:", "host0:"};
    static const char *const read_only[] = {
        "gro0:", "app0:", "os0:", "vs0:", "sa0:", "pd0:", "vd0:", "tm0:",
        "ud0:", "sd0:", "host0:"};

    CHECK(pane->row_count == 17);
    for (int i = 0; i < 17 && i < pane->row_count; ++i) {
        CHECK(strcmp(pane->rows[i].name, names[i]) == 0);
        int want_ro = 0;
        for (size_t r = 0; r < sizeof(read_only) / sizeof(read_only[0]); ++r)
            if (strcmp(names[i], read_only[r]) == 0)
                want_ro = 1;
        CHECK(pane->rows[i].readonly == want_ro);
    }

    app_destroy(app);
}

/* R71/AE25: a PCH-1000 exposes no internal card, so `imc0:` is absent rather
 * than an empty or failed row; the other writable mounts still show. */
static void test_pch1000_drive_list(void)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    static const char *const mounts[] = {"ux0:",  "ur0:",  "uma0:",
                                         "gro0:", "grw0:", "app0:"};
    for (int i = 0; i < 6; ++i)
        fake_fs_add_dir(mounts[i]);
    fake_fs_add_dir("ux0:data");

    App *app = start_app();
    if (app == NULL)
        return;

    UiPaneState *pane = &app_state(app)->panes[UI_PANE_LOCAL];
    for (int i = 0; i < 80 && pane->row_count == 0; ++i)
        (void)app_tick(app);

    CHECK(pane->row_count == 6);
    static const char *const absent[] = {"imc0:", "xmc0:", "sd0:", "host0:"};
    for (int i = 0; i < pane->row_count; ++i)
        for (size_t a = 0; a < sizeof(absent) / sizeof(absent[0]); ++a)
            CHECK(strcmp(pane->rows[i].name, absent[a]) != 0);

    app_destroy(app);
}

/* A listing in the right local view must not touch the left view's rows,
 * cursor, or marks (KTD1). */
static void test_right_local_listing_keeps_left(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;

    enter_ux0_data(app);
    UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    for (int i = 0; i < 40 && left->row_count < 2; ++i)
        (void)app_tick(app);
    CHECK(strcmp(left->path, "ux0:data") == 0);
    CHECK(left->row_count >= 2);
    if (left->row_count < 2) {
        app_destroy(app);
        return;
    }
    const UiRow *left_rows = left->rows;
    int left_count = left->row_count;
    int left_selected = left->selected;

    UiCommand open;
    memset(&open, 0, sizeof(open));
    open.type = UI_CMD_OPEN_PATH;
    open.pane = UI_PANE_LOCAL_RIGHT;
    snprintf(open.path, sizeof(open.path), "ur0:tai");
    CHECK(handoff_command_push(app_handoff(app), &open) == 1);

    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        if (strcmp(right->path, "ur0:tai") == 0 && !right->loading &&
            right->row_count > 0)
            break;
    }
    CHECK(strcmp(right->path, "ur0:tai") == 0);
    CHECK(right->row_count > 0);

    left = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(strcmp(left->path, "ux0:data") == 0);
    CHECK(left->rows == left_rows);
    CHECK(left->row_count == left_count);
    CHECK(left->selected == left_selected);

    app_destroy(app);
}

/* A refused local action paints the pane that issued it, not the left pane. */
static void test_right_local_error_on_right(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    pump(app, NULL, 10);

    UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(left->error[0] == '\0');
    CHECK(right->error[0] == '\0');

    UiCommand open;
    memset(&open, 0, sizeof(open));
    open.type = UI_CMD_OPEN_PATH;
    open.pane = UI_PANE_LOCAL_RIGHT;
    snprintf(open.path, sizeof(open.path), "bogus");
    CHECK(handoff_command_push(app_handoff(app), &open) == 1);
    pump(app, NULL, 10);

    CHECK(strcmp(right->error, "INVALID PATH") == 0);
    CHECK(left->error[0] == '\0');

    /* The issuing view survives the local run/plan path too: a refused
     * protected action paints the right local pane, not the left. */
    UiCommand remove;
    memset(&remove, 0, sizeof(remove));
    remove.type = UI_CMD_RUN_ACTION;
    remove.pane = UI_PANE_LOCAL_RIGHT;
    remove.action = UI_ACTION_DELETE;
    snprintf(remove.path, sizeof(remove.path), "ux0:");
    CHECK(handoff_command_push(app_handoff(app), &remove) == 1);
    pump(app, NULL, 10);

    CHECK(strcmp(right->error, "VOLUME ROOT") == 0);
    CHECK(left->error[0] == '\0');

    app_destroy(app);
}

/* AE13: a delete in the left pane reloads the right local view showing that
 * folder, keeps its cursor on a surviving name, and prunes the deleted name's
 * mark (R9, KTD7). */
static void test_cross_view_delete_reload(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/C.TXT", "C", 1);

    enter_ux0_data(app);
    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:data");

    /* The right view marks the file the left pane will delete, then parks its
     * cursor on B.TXT, which survives. */
    select_view_named(app, UI_PANE_LOCAL_RIGHT, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    CHECK(ui_state_mark_count(app_state(app), UI_PANE_LOCAL_RIGHT) == 1);
    select_view_named(app, UI_PANE_LOCAL_RIGHT, "B.TXT");
    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(right->selected == 3); /* .., vitaFTPShell, A.TXT, B.TXT, C.TXT */

    /* The left pane deletes A.TXT through ACTIONS. */
    select_view_named(app, UI_PANE_LOCAL, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN)); /* COPY..DELETE */
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
        if (!right->loading && right->row_count == 4 &&
            ui_state_mark_count(app_state(app), UI_PANE_LOCAL_RIGHT) == 0)
            break;
    }

    CHECK(!fake_fs_exists("ux0:data/A.TXT"));
    right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(strcmp(right->path, "ux0:data") == 0);
    CHECK(right->row_count == 4); /* .., vitaFTPShell, B.TXT, C.TXT */
    CHECK(right->selected == 2);
    CHECK(strcmp(right->rows[right->selected].name, "B.TXT") == 0);
    CHECK(ui_state_mark_count(app_state(app), UI_PANE_LOCAL_RIGHT) == 0);

    app_destroy(app);
}

/* A view showing a folder the batch did not touch is not reloaded (R9). */
static void test_unaffected_local_view_stays(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;

    enter_ux0_data(app);
    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ur0:tai");

    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    const UiRow *rows = right->rows;
    int row_count = right->row_count;
    int selected = right->selected;
    int scroll = right->scroll;

    select_view_named(app, UI_PANE_LOCAL, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 11; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 160);

    CHECK(!fake_fs_exists("ux0:data/A.TXT"));
    right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(strcmp(right->path, "ur0:tai") == 0);
    CHECK(right->rows == rows);
    CHECK(right->row_count == row_count);
    CHECK(right->selected == selected);
    CHECK(right->scroll == scroll);

    app_destroy(app);
}

/* A cross-folder move changes two parents, so both local views reload; each
 * keeps its cursor on the name it had (R9, KTD7). */
static void test_move_reloads_both_parents(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:other");
    fake_fs_seed_file("ux0:other/KEEP.TXT", "K", 1);

    enter_ux0_data(app);
    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:other");

    /* The left pane marks A.TXT but leaves the cursor on B.TXT. */
    select_view_named(app, UI_PANE_LOCAL, "A.TXT");
    press(app, INPUT_BIT(INPUT_SQUARE));
    select_view_named(app, UI_PANE_LOCAL, "B.TXT");
    CHECK(app_state(app)->panes[UI_PANE_LOCAL].selected == 3);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* COPY -> MOVE */
    CHECK(app_state(app)->actions.selected == UI_ACTION_MOVE);
    press(app, INPUT_BIT(INPUT_CROSS));

    /* The right pane keeps its cursor on KEEP.TXT while the move lands. */
    select_view_named(app, UI_PANE_LOCAL_RIGHT, "KEEP.TXT");
    CHECK(app_state(app)->panes[UI_PANE_LOCAL_RIGHT].selected == 1);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        const UiPaneState *r = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
        if (!r->loading && r->row_count == 3)
            break;
    }

    CHECK(!fake_fs_exists("ux0:data/A.TXT"));
    CHECK(fake_fs_exists("ux0:other/A.TXT"));

    const UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(left->row_count == 3); /* .., vitaFTPShell, B.TXT */
    CHECK(left->selected == 2);
    CHECK(strcmp(left->rows[left->selected].name, "B.TXT") == 0);

    const UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(right->row_count == 3); /* .., A.TXT, KEEP.TXT */
    CHECK(right->selected == 2);
    CHECK(strcmp(right->rows[right->selected].name, "KEEP.TXT") == 0);

    app_destroy(app);
}

/* A copy changes only the destination folder: the destination view reloads
 * and the source view stays exactly as it was (R9, KTD7). */
static void test_copy_reloads_destination_only(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/DEST");
    fake_fs_seed_file("ux0:data/DEST/KEEP.TXT", "K", 1);

    enter_ux0_data(app);
    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:data/DEST");

    select_view_named(app, UI_PANE_LOCAL, "A.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    const UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    const UiRow *left_rows = left->rows;
    int left_count = left->row_count;
    int left_selected = left->selected;

    select_view_named(app, UI_PANE_LOCAL_RIGHT, "KEEP.TXT");
    CHECK(app_state(app)->panes[UI_PANE_LOCAL_RIGHT].selected == 1);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));

    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
        if (!right->loading && right->row_count == 3)
            break;
    }

    CHECK(fake_fs_exists("ux0:data/A.TXT"));
    CHECK(fake_fs_exists("ux0:data/DEST/A.TXT"));
    right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(right->row_count == 3); /* .., A.TXT, KEEP.TXT */
    CHECK(right->selected == 2);
    CHECK(strcmp(right->rows[right->selected].name, "KEEP.TXT") == 0);

    left = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(left->rows == left_rows);
    CHECK(left->row_count == left_count);
    CHECK(left->selected == left_selected);

    app_destroy(app);
}

/* A rename changes the parent of both operands; the view showing that folder
 * reloads and the old name is gone (R9, KTD7). */
static void test_rename_reloads_parent(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;

    enter_ux0_data(app);
    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:data");
    select_view_named(app, UI_PANE_LOCAL_RIGHT, "A.TXT");
    CHECK(app_state(app)->panes[UI_PANE_LOCAL_RIGHT].selected == 2);

    select_view_named(app, UI_PANE_LOCAL, "B.TXT");
    fake_ime_queue_text("C.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 5; ++i)
        press(app, INPUT_BIT(INPUT_DOWN)); /* COPY..RENAME */
    CHECK(app_state(app)->actions.selected == UI_ACTION_RENAME);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 40);

    CHECK(!fake_fs_exists("ux0:data/B.TXT"));
    CHECK(fake_fs_exists("ux0:data/C.TXT"));

    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(right->row_count == 4); /* .., vitaFTPShell, A.TXT, C.TXT */
    CHECK(right->selected == 2);
    CHECK(strcmp(right->rows[right->selected].name, "A.TXT") == 0);
    int seen_c = 0;
    for (int i = 0; i < right->row_count; ++i) {
        CHECK(strcmp(right->rows[i].name, "B.TXT") != 0);
        if (strcmp(right->rows[i].name, "C.TXT") == 0)
            seen_c = 1;
    }
    CHECK(seen_c == 1);

    app_destroy(app);
}

/* A download changes its destination folder, so every local view showing that
 * folder reloads, hidden or not (R9, KTD7). */
static void test_download_reloads_both_local_views(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, "ux0:data/B.TXT", "B");
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/Z.TXT", "Z", 1);

    enter_ux0_data(app);
    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:data");
    select_view_named(app, UI_PANE_LOCAL_RIGHT, "Z.TXT");
    CHECK(app_state(app)->panes[UI_PANE_LOCAL_RIGHT].selected == 4);
    switch_right_view(app, 0);

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    /* TEST.BIN lands in ux0:data, the left view's folder. */
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);

    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        const UiPaneState *r = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
        if (app_state(app)->dock.state == UI_DOCK_DONE && !r->loading &&
            r->row_count == 6)
            break;
    }

    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));
    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(right->row_count == 6); /* .., vitaFTPShell, A, B, TEST, Z */
    CHECK(right->selected == 5);
    CHECK(strcmp(right->rows[right->selected].name, "Z.TXT") == 0);

    const UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    int left_seen = 0;
    for (int i = 0; i < left->row_count; ++i) {
        if (strcmp(left->rows[i].name, "TEST.BIN") == 0)
            left_seen = 1;
    }
    CHECK(left_seen == 1);

    switch_right_view(app, 1);
    right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(strcmp(right->path, "ux0:data") == 0);
    CHECK(right->selected == 5);
    CHECK(strcmp(right->rows[right->selected].name, "Z.TXT") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* AE14: a folder that disappeared makes the view fall back to ALL DRIVES with
 * a reason, not a permanent failure on the dead path (R9). */
static void test_local_view_falls_back_from_removed_mount(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    fake_fs_add_dir("uma0:");
    fake_fs_add_dir("uma0:games");
    fake_fs_seed_file("uma0:games/OLD.TXT", "OLD", 3);

    open_view_path(app, UI_PANE_LOCAL, "uma0:games");
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "uma0:games") ==
          0);

    FsPort *fs = fake_fs_port();
    CHECK(fs->remove(fs->ctx, "uma0:games/OLD.TXT") == FS_OK);
    CHECK(fs->rmdir(fs->ctx, "uma0:games") == FS_OK);
    CHECK(fs->rmdir(fs->ctx, "uma0:") == FS_OK);

    /* Circle walks to the parent, which is gone too. */
    press(app, INPUT_BIT(INPUT_CIRCLE));

    UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        left = &app_state(app)->panes[UI_PANE_LOCAL];
        if (strcmp(left->path, "*") == 0 && !left->loading) {
            if (left->error[0] != '\0' && left->row_count > 0)
                break;
        }
    }

    left = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(strcmp(left->path, "*") == 0);
    CHECK(left->row_count >= 2);
    CHECK(strcmp(left->error, "FOLDER GONE") == 0);
    CHECK(log_count("FOLDER%20GONE") == 1);
    for (int i = 0; i < left->row_count; ++i)
        CHECK(strcmp(left->rows[i].name, "uma0:") != 0);

    app_destroy(app);
}

/* A hidden local view that loses its folder is reset while it is hidden, so
 * showing it lands on ALL DRIVES with the reason (R9). */
static void test_hidden_local_view_falls_back_when_shown(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    fake_fs_add_dir("uma0:");
    fake_fs_add_dir("uma0:games");
    fake_fs_seed_file("uma0:games/OLD.TXT", "OLD", 3);

    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "uma0:games");
    switch_right_view(app, 0);
    CHECK(app_state(app)->right_view == UI_PANE_REMOTE);

    FsPort *fs = fake_fs_port();
    CHECK(fs->remove(fs->ctx, "uma0:games/OLD.TXT") == FS_OK);
    CHECK(fs->rmdir(fs->ctx, "uma0:games") == FS_OK);
    CHECK(fs->rmdir(fs->ctx, "uma0:") == FS_OK);

    /* The hidden view lists again while the remote view is on screen. */
    UiCommand refresh;
    memset(&refresh, 0, sizeof(refresh));
    refresh.type = UI_CMD_REFRESH;
    refresh.pane = UI_PANE_LOCAL_RIGHT;
    CHECK(handoff_command_push(app_handoff(app), &refresh) == 1);

    UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    for (int i = 0; i < 120; ++i) {
        (void)app_tick(app);
        right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
        if (strcmp(right->path, "*") == 0 && !right->loading &&
            right->error[0] != '\0' && right->row_count > 0)
            break;
    }
    CHECK(strcmp(right->path, "*") == 0);
    CHECK(strcmp(right->error, "FOLDER GONE") == 0);

    /* Showing the view keeps the fallback and its reason. */
    switch_right_view(app, 1);
    right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(strcmp(right->path, "*") == 0);
    CHECK(right->row_count >= 2);
    CHECK(strcmp(right->error, "FOLDER GONE") == 0);
    CHECK(log_count("FOLDER%20GONE") == 1);
    for (int i = 0; i < right->row_count; ++i)
        CHECK(strcmp(right->rows[i].name, "uma0:") != 0);

    app_destroy(app);
}

/* --- U2: the private remote walk --------------------------------------- */

#define WALK_TICKS_MAX 400

/* One download root: the plan names the remote source and the local
 * destination, and the walker lists the source. */
static XferPlan *walk_plan_new(const char *remote, const char *local)
{
    XferPlan *plan = xfer_plan_create(XFER_PLAN_DOWNLOAD);
    CHECK(plan != NULL);
    if (plan == NULL)
        return NULL;
    CHECK(xfer_plan_add_root(plan, remote, local, XFER_ENTRY_DIR, 0, 1) == 0);
    return plan;
}

static void walk_run(App *app, FakePeer *peer)
{
    for (int i = 0; i < WALK_TICKS_MAX && worker_walk_active(app_worker(app));
         ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
}

/* What a walk must leave alone: the pane's rows, folder, cursor, and reason.
 * The generation slot is behind `rows`, so an unpublished listing cannot have
 * replaced either. */
typedef struct {
    const UiRow *rows;
    int row_count;
    char path[PATH_MAX_LEN];
    int selected;
    int loading;
    char error[128];
} PaneSnapshot;

static void pane_snapshot(App *app, PaneSnapshot *snap)
{
    const UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
    snap->rows = pane->rows;
    snap->row_count = pane->row_count;
    snprintf(snap->path, sizeof(snap->path), "%s", pane->path);
    snap->selected = pane->selected;
    snap->loading = pane->loading;
    snprintf(snap->error, sizeof(snap->error), "%s", pane->error);
}

static int pane_unchanged(App *app, const PaneSnapshot *snap)
{
    const UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
    return pane->rows == snap->rows && pane->row_count == snap->row_count &&
           strcmp(pane->path, snap->path) == 0 &&
           pane->selected == snap->selected && pane->loading == snap->loading &&
           strcmp(pane->error, snap->error) == 0;
}

/* Scenario 1: a three-level tree is walked with absolute paths and the pane
 * keeps the rows and folder it had (KTD3). */
static void test_walk_nested_tree(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=dir;modify=20240101000000; B\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *b =
        "type=file;size=7;modify=20240101000000; C.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_listing(peer, "/A/B", b);

    PaneSnapshot remote;
    pane_snapshot(app, &remote);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    CHECK(worker_walk_active(worker) == 1);
    walk_run(app, peer);

    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 1);
    CHECK(worker_walk_plan(worker) == plan);
    CHECK(worker_walk_folders(worker) == 2);
    CHECK(plan->ok == 1 && plan->finalized == 1);
    CHECK(plan->entry_count == 4);
    CHECK(plan->root_count == 1);
    CHECK(plan->dir_count == 2 && plan->file_count == 2);
    CHECK(plan->total_bytes == 12 && plan->bytes_known == 1);
    CHECK(plan->skipped_count == 0);

    CHECK(xfer_plan_parent(plan, 1) == 0);
    CHECK(plan->entries[1].type == XFER_ENTRY_DIR);
    CHECK(strcmp(xfer_plan_source(plan, 1), "/A/B") == 0);
    CHECK(strcmp(xfer_plan_dest(plan, 1), "ux0:data/A/B") == 0);
    CHECK(xfer_plan_parent(plan, 3) == 1);
    CHECK(strcmp(xfer_plan_source(plan, 3), "/A/B/C.TXT") == 0);
    CHECK(strcmp(xfer_plan_dest(plan, 3), "ux0:data/A/B/C.TXT") == 0);

    /* Every listing named an absolute path, and the connect's own listing
     * stayed outside the walk. */
    CHECK(fake_peer_listing_count(peer) == 3);
    CHECK(strcmp(fake_peer_last_list_path(peer), "/A/B") == 0);

    CHECK(pane_unchanged(app, &remote));
    CHECK(remote_row_named(app, "TEST.BIN") != NULL);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* Scenario 3: one refused subfolder is one skip, and a sibling folder after it
 * still lists. */
static void test_walk_refused_subfolder_continues(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=dir;modify=20240101000000; B\r\n"
        "type=dir;modify=20240101000000; C\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *c =
        "type=file;size=9;modify=20240101000000; C.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_refused(peer, "/A/B", 1);
    fake_peer_set_path_listing(peer, "/A/C", c);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    walk_run(app, peer);

    CHECK(worker_walk_done(worker) == 1);
    CHECK(plan->finalized == 1);
    CHECK(plan->skipped_count == 1);
    CHECK(xfer_plan_list_count(plan, XFER_LIST_MISSING) == 1);
    int skip = xfer_plan_list_at(plan, XFER_LIST_MISSING, 0);
    CHECK(skip >= 0);
    if (skip >= 0) {
        CHECK(plan->entries[skip].skip_reason == XFER_SKIP_LIST_REFUSED);
        CHECK(strcmp(xfer_plan_source(plan, skip), "/A/B") == 0);
        CHECK(strcmp(xfer_plan_dest(plan, skip), "ux0:data/A/B") == 0);
    }
    /* B's directory, C's directory, and C's file are all in the plan; the
     * refused folder is the only miss. */
    CHECK(plan->file_count == 2);
    CHECK(plan->dir_count == 3);
    CHECK(strcmp(fake_peer_last_list_path(peer), "/A/C") == 0);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* Scenario 4: a 2,001-row folder transfers the first 2,000 and records one
 * remainder skip (R5). */
static void test_walk_listing_cap_keeps_first_rows(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    enum { ROWS = WORKER_LIST_CAP + 1 };
    size_t cap = (size_t)ROWS * 64u;
    char *listing = malloc(cap);
    CHECK(listing != NULL);
    if (listing == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    size_t used = 0;
    for (int i = 1; i <= ROWS; ++i)
        used += (size_t)snprintf(listing + used, cap - used,
                                 "type=file;size=1;modify=20240101000000; "
                                 "F%04d.BIN\r\n",
                                 i);
    fake_peer_set_path_listing(peer, "/BIG", listing);

    XferPlan *plan = walk_plan_new("/BIG", "ux0:data/BIG");
    if (plan == NULL) {
        free(listing);
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/BIG"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    walk_run(app, peer);

    CHECK(worker_walk_done(worker) == 1);
    CHECK(plan->finalized == 1);
    CHECK(plan->entry_count == WORKER_LIST_CAP + 2);
    CHECK(plan->file_count == WORKER_LIST_CAP);
    CHECK(plan->skipped_count == 1);
    CHECK(plan->total_bytes == WORKER_LIST_CAP);
    CHECK(xfer_plan_list_count(plan, XFER_LIST_MISSING) == 1);
    int skip = xfer_plan_list_at(plan, XFER_LIST_MISSING, 0);
    CHECK(skip >= 0);
    if (skip >= 0) {
        CHECK(plan->entries[skip].skip_reason == XFER_SKIP_LIST_CAP);
        CHECK(strcmp(xfer_plan_source(plan, skip), "/BIG") == 0);
    }
    /* The 2,000th row is the last planned file; row 2,001 is the remainder. */
    CHECK(strcmp(xfer_plan_source(plan, WORKER_LIST_CAP), "/BIG/F2000.BIN") ==
          0);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
    free(listing);
}

/* Scenario 5: a folder renamed between two listings is refused, and that
 * refusal never reaches the pane. */
static void test_walk_rename_between_listings_is_refusal(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=dir;modify=20240101000000; B\r\n"
        "type=dir;modify=20240101000000; C\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_refused(peer, "/A/B", 1);
    fake_peer_set_path_refused(peer, "/A/C", 1);

    PaneSnapshot remote;
    pane_snapshot(app, &remote);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    walk_run(app, peer);

    CHECK(worker_walk_done(worker) == 1);
    CHECK(plan->skipped_count == 2);
    for (int i = 0; i < plan->entry_count; ++i) {
        if (plan->entries[i].status != XFER_STATUS_SKIPPED)
            continue;
        CHECK(plan->entries[i].skip_reason == XFER_SKIP_LIST_REFUSED);
    }
    /* The pane never sees the walk's failed listing: no rows and no error. */
    CHECK(pane_unchanged(app, &remote));
    CHECK(remote.error[0] == '\0');
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* Scenario 6: a cancel stops the walk with the plan unfinished, moves nothing,
 * and writes no report. */
static void test_walk_cancel_moves_nothing(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=dir;modify=20240101000000; B\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *b =
        "type=file;size=7;modify=20240101000000; C.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_listing(peer, "/A/B", b);

    PaneSnapshot remote;
    pane_snapshot(app, &remote);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);

    /* Let the first folder's request leave, then cancel while it is in
     * flight. The latch stops the walk on the next step and the client's
     * listing is cancelled with it. */
    (void)app_tick(app);
    CHECK(worker_walk_active(worker) == 1);
    worker_walk_cancel(worker);
    (void)app_tick(app);
    fake_peer_serve(peer);
    for (int i = 0; i < 20; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }

    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 0);
    CHECK(plan->finalized == 0);
    CHECK(plan->ok == 1);
    CHECK(strcmp(worker_walk_refusal(worker), "CANCELLED") == 0);
    CHECK(plan->entry_count == 1); /* only the root the caller seeded */
    CHECK(!fake_fs_exists("ux0:data/A"));
    CHECK(!fake_fs_exists("ux0:data/A/skipped.txt"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(pane_unchanged(app, &remote));
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* Scenario 7: the connect's own first listing is refused, which ends the
 * session, and the walk armed behind it stops unfinished. */
static void test_walk_first_listing_failure_ends_walk(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }

    fake_net_set_resolve(PEER_ADDR, 0);
    fake_net_set_link(1, 1, PEER_ADDR, 0);
    press(app, INPUT_BIT(INPUT_SELECT));
    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    press(app, INPUT_BIT(INPUT_CROSS));
    (void)app_tick(app);

    fake_peer_set_listing(
        peer, "type=file;size=5;modify=20240101000000; TEST.BIN\r\n");
    /* MLSD and its LIST fallback are both refused. During the connect's first
     * listing the client treats the refusal as terminal: the session cannot
     * browse, so the walk must not outlive it. */
    fake_peer_set_list_fail(peer, 1);
    fake_peer_open(peer);

    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    CHECK(worker_walk_active(worker) == 1);

    for (int i = 0; i < 120; ++i) {
        if (!worker_walk_active(worker) &&
            !app_state(app)->panes[UI_PANE_REMOTE].connected)
            break;
        (void)app_tick(app);
        fake_peer_serve(peer);
    }

    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 0);
    CHECK(plan->finalized == 0);
    CHECK(plan->entry_count == 1);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 0);
    CHECK(strstr(worker_walk_refusal(worker), "SESSION LOST") != NULL);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* Scenario 8: a data failure on a later folder skips that folder and keeps the
 * session, so the walk still completes. */
static void test_walk_later_listing_failure_skips_folder(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=dir;modify=20240101000000; B\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);

    /* Wait for /A's listing to be served, then fail the next data connect,
     * which is /A/B's listing. */
    for (int i = 0; i < 100 && fake_peer_listing_count(peer) < 2; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(fake_peer_listing_count(peer) == 2);
    fake_net_set_connect_result(NET_ERROR);
    walk_run(app, peer);

    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 1);
    CHECK(plan->finalized == 1);
    /* Root, A.TXT, B, and one refused subtree for B. */
    CHECK(plan->entry_count == 4);
    CHECK(plan->file_count == 1);
    CHECK(plan->dir_count == 2);
    CHECK(plan->skipped_count == 1);
    CHECK(xfer_plan_list_count(plan, XFER_LIST_MISSING) == 1);
    int skip = xfer_plan_list_at(plan, XFER_LIST_MISSING, 0);
    CHECK(skip >= 0);
    if (skip >= 0)
        CHECK(plan->entries[skip].skip_reason == XFER_SKIP_LIST_REFUSED);
    /* The session survived the failed folder. */
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].session_lost == 0);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* The begin contract: one walk at a time, a session is required before the
 * first folder starts, and a plan or root the walk cannot use is refused with
 * a named reason instead of half-walking. */
static void test_walk_begin_guards(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    Worker *worker = app_worker(app);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    XferPlan *upload = xfer_plan_create(XFER_PLAN_UPLOAD);
    XferPlan *relative = walk_plan_new("A", "ux0:data/A");
    CHECK(upload != NULL && relative != NULL);
    if (plan == NULL || upload == NULL || relative == NULL) {
        xfer_plan_free(plan);
        xfer_plan_free(upload);
        xfer_plan_free(relative);
        app_destroy(app);
        return;
    }
    xfer_plan_add_root(upload, "ux0:data/A", "/A", XFER_ENTRY_DIR, 0, 1);
    const char *roots[1] = {"/A"};
    const char *relative_roots[1] = {"A"};

    /* Without a session the walk stops itself with the reason. */
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    CHECK(worker_walk_active(worker) == 1);
    (void)app_tick(app);
    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 0);
    CHECK(strcmp(worker_walk_refusal(worker), "SESSION LOST") == 0);

    /* The upload half of the walk belongs to the job, not here. */
    CHECK(worker_walk_begin(worker, upload, roots, 1) == 0);
    CHECK(worker_walk_active(worker) == 0);
    CHECK(strcmp(worker_walk_refusal(worker), "UPLOAD WALK NOT BUILT") == 0);

    /* The walk lists absolute paths only. */
    CHECK(worker_walk_begin(worker, relative, relative_roots, 1) == 0);
    CHECK(strcmp(worker_walk_refusal(worker), "INVALID ROOT") == 0);

    /* A second begin cannot replace the walk already running. */
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 0);
    CHECK(worker_walk_active(worker) == 1);
    worker_walk_cancel(worker);
    (void)app_tick(app);
    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 0);
    CHECK(strcmp(worker_walk_refusal(worker), "CANCELLED") == 0);

    app_destroy(app);
    xfer_plan_free(plan);
    xfer_plan_free(upload);
    xfer_plan_free(relative);
}

/* Scenario 8, the data-stream shape: the socket dies mid-listing, the client
 * is still LISTING at LISTING_END and READY right after, so the folder is
 * skipped and the walk keeps the session. */
static void test_walk_stream_failure_skips_folder(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=dir;modify=20240101000000; B\r\n"
        "type=dir;modify=20240101000000; C\r\n"
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *c =
        "type=file;size=9;modify=20240101000000; C.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_reset(peer, "/A/B", 1);
    fake_peer_set_path_listing(peer, "/A/C", c);

    XferPlan *plan = walk_plan_new("/A", "ux0:data/A");
    if (plan == NULL) {
        fake_peer_destroy(peer);
        app_destroy(app);
        return;
    }
    const char *roots[1] = {"/A"};
    Worker *worker = app_worker(app);
    CHECK(worker_walk_begin(worker, plan, roots, 1) == 1);
    /* The aborted listing holds the client for its grace window, which is
     * measured on the clock; a host run has to move it. */
    for (int i = 0; i < WALK_TICKS_MAX && worker_walk_active(worker); ++i) {
        fake_clock_advance(10);
        (void)app_tick(app);
        fake_peer_serve(peer);
    }

    CHECK(worker_walk_active(worker) == 0);
    CHECK(worker_walk_done(worker) == 1);
    CHECK(plan->finalized == 1);
    CHECK(plan->skipped_count == 1);
    CHECK(plan->file_count == 2);
    int skip = xfer_plan_list_at(plan, XFER_LIST_MISSING, 0);
    CHECK(skip >= 0);
    if (skip >= 0) {
        CHECK(plan->entries[skip].skip_reason == XFER_SKIP_LIST_REFUSED);
        CHECK(strcmp(xfer_plan_source(plan, skip), "/A/B") == 0);
    }
    CHECK(strcmp(fake_peer_last_list_path(peer), "/A/C") == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].connected == 1);

    app_destroy(app);
    xfer_plan_free(plan);
    fake_peer_destroy(peer);
}

/* --- U3/U4: the folder job --------------------------------------------- */

#define FOLDER_TICKS_MAX 800

static int folder_download(App *app, const char *remote, const char *local,
                           int move)
{
    const char *sources[1] = {remote};
    int types[1] = {UI_ROW_DIR};
    uint64_t sizes[1] = {0};
    int known[1] = {1};
    WorkerFolderRequest request;
    memset(&request, 0, sizeof(request));
    request.direction = XFER_PLAN_DOWNLOAD;
    request.move = move;
    request.origin = UI_PANE_REMOTE;
    request.destination = local;
    request.source_count = 1;
    request.sources = sources;
    request.types = types;
    request.sizes = sizes;
    request.size_known = known;
    return worker_folder_begin(app_worker(app), &request);
}

static int folder_upload(App *app, const char *local, const char *remote,
                         int move)
{
    const char *sources[1] = {local};
    int types[1] = {UI_ROW_DIR};
    WorkerFolderRequest request;
    memset(&request, 0, sizeof(request));
    request.direction = XFER_PLAN_UPLOAD;
    request.move = move;
    request.origin = UI_PANE_LOCAL;
    request.destination = remote;
    request.source_count = 1;
    request.sources = sources;
    request.types = types;
    return worker_folder_begin(app_worker(app), &request);
}

static int folder_prompt(App *app, FakePeer *peer, UiConfirmKind kind,
                         int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        if (app_state(app)->screen == UI_SCREEN_CONFIRM &&
            app_state(app)->confirm.kind == kind)
            return 1;
        if (!worker_folder_active(app_worker(app)))
            return 0;
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    return 0;
}

static void folder_answer(App *app, UiChoice choice)
{
    UiCommand answer;
    memset(&answer, 0, sizeof(answer));
    answer.type = UI_CMD_CONFIRM;
    answer.confirm = app_state(app)->confirm.kind;
    answer.prompt_id = app_state(app)->confirm.prompt_id;
    answer.choice = choice;
    CHECK(handoff_command_push(app_handoff(app), &answer) == 1);
}

static void folder_run(App *app, FakePeer *peer)
{
    for (int i = 0; i < FOLDER_TICKS_MAX &&
                    worker_folder_active(app_worker(app));
         ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
}

static void folder_expect_idle(App *app)
{
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE ||
          app_state(app)->dock.state == UI_DOCK_FAILED);
}

/* U5: push one command of a marked transfer set, exactly as the reducer emits
 * it: one command per mark, stamped with one batch. */
static void push_transfer_command(App *app, UiAction action, UiPane pane,
                                  int type, const char *source,
                                  const char *destination, unsigned id,
                                  int index, int total, int move)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_RUN_ACTION;
    command.action = action;
    command.pane = pane;
    command.source_type = type;
    command.move = move;
    command.batch_id = id;
    command.batch_index = index;
    command.batch_total = total;
    command.batch_last = index + 1 >= total;
    snprintf(command.path, sizeof(command.path), "%s", source);
    snprintf(command.path2, sizeof(command.path2), "%s", destination);
    CHECK(handoff_command_push(app_handoff(app), &command) == 1);
}

/* U5: a MOVE clipboard pasted on the remote pane starts the job with move on,
 * verifies the upload, and then deletes the local source (R11). */
static void test_paste_move_folder_bridge(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *dest =
        "type=file;size=5;modify=20240101000000; F.TXT\r\n";
    fake_peer_set_path_listing(peer, "/SRC", dest);

    push_transfer_command(app, UI_ACTION_MOVE, UI_PANE_REMOTE, UI_ROW_DIR,
                          "ux0:data/SRC", "/", 11, 0, 1, 0);
    for (int i = 0; i < 40 && !worker_folder_active(app_worker(app)); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(!fake_fs_exists("ux0:data/SRC/F.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* U5: a MOVE clipboard of only files also verifies the upload and deletes the
 * local source; it never falls back to the plain upload queue (R11, K4). */
static void test_paste_move_file_bridge(void)
{
    App *app = make_app_ex("ux0:data/G.TXT", "HELLO", NULL, NULL, NULL);
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *dest =
        "type=file;size=5;modify=20240101000000; G.TXT\r\n";
    fake_peer_set_path_listing(peer, "/", dest);

    push_transfer_command(app, UI_ACTION_MOVE, UI_PANE_REMOTE, UI_ROW_FILE,
                          "ux0:data/G.TXT", "/", 5, 0, 1, 1);
    for (int i = 0; i < 40 && !worker_folder_active(app_worker(app)); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_CONFLICT, 200) == 1);
    /* The real confirm: CANCEL -> SKIP -> OVERWRITE (Left/Right focus). */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    /* CANCEL -> MOVE. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(!fake_fs_exists("ux0:data/G.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* U5: a pure file paste keeps the existing one-item-per-file queue instead of
 * starting a folder job. */
static void test_paste_file_set_queues(void)
{
    App *app = make_app_ex("ux0:data/G.TXT", "HELLO", NULL, "ux0:data/H.TXT",
                           "HELLO");
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    push_transfer_command(app, UI_ACTION_COPY, UI_PANE_REMOTE, UI_ROW_FILE,
                          "ux0:data/G.TXT", "/", 9, 0, 2, 0);
    push_transfer_command(app, UI_ACTION_COPY, UI_PANE_REMOTE, UI_ROW_FILE,
                          "ux0:data/H.TXT", "/", 9, 1, 2, 0);
    for (int i = 0; i < 160 && fake_peer_stor_count(peer) < 2; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(fake_peer_stor_count(peer) == 2);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* U5: the MOVE row's command is a DOWNLOAD with the verified-delete flag, and
 * the worker's bridge carries that flag into the one job even for a file. */
static void test_remote_move_file_bridge(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    push_transfer_command(app, UI_ACTION_DOWNLOAD, UI_PANE_REMOTE, UI_ROW_FILE,
                          "/TEST.BIN", "ux0:data", 10, 0, 1, 1);
    for (int i = 0; i < 40 && !worker_folder_active(app_worker(app)); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));
    CHECK(fake_peer_dele_count(peer) == 1);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* U5: two marked folders are one job with both roots, never a first job plus a
 * refused second (R1, R3). */
static void test_folder_marked_set_one_job(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *b =
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_listing(peer, "/B", b);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    push_transfer_command(app, UI_ACTION_DOWNLOAD, UI_PANE_REMOTE, UI_ROW_DIR,
                          "/A", "ux0:data", 7, 0, 2, 0);
    push_transfer_command(app, UI_ACTION_DOWNLOAD, UI_PANE_REMOTE, UI_ROW_DIR,
                          "/B", "ux0:data", 7, 1, 2, 0);
    for (int i = 0; i < 40 && !worker_folder_active(app_worker(app)); ++i)
        (void)app_tick(app);
    CHECK(worker_folder_active(app_worker(app)) == 1);

    folder_run(app, peer);
    folder_expect_idle(app);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(content_is("ux0:data/B/B.TXT", "HELLO"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* D108/D109: a remote COPY armed on the server pastes as a download into a
 * local view, keeps the source, and the set survives for a second folder. */
static void test_remote_clipboard_download(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/ONE", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/TWO");
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    /* Cursor on TEST.BIN (row 1); COPY is the second remote row. */
    press(app, INPUT_BIT(INPUT_DOWN));
    remote_perms_known(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->clip_mode == UI_CLIP_COPY);
    CHECK(app_state(app)->clip_origin == UI_CLIP_ORIGIN_REMOTE);
    CHECK(app_state(app)->clip_count == 1);

    /* Paste into ux0:data/ONE. */
    select_local(app);
    enter_ux0_data(app);
    enter_local_named(app, "ONE", "ux0:data/ONE");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }

    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.direction == XFER_DIR_DOWNLOAD);
    CHECK(content_is("ux0:data/ONE/TEST.BIN", "HELLO"));
    /* The server copy is a copy, not a move. */
    CHECK(fake_peer_retr_count(peer) == 1);
    CHECK(fake_peer_dele_count(peer) == 0);

    /* D109: the set is still armed, so the second folder needs no re-arm. */
    CHECK(app_state(app)->clip_mode == UI_CLIP_COPY);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    pump(app, NULL, 10);
    enter_local_named(app, "TWO", "ux0:data/TWO");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 200 && fake_peer_retr_count(peer) < 2; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    pump(app, peer, 40);
    CHECK(fake_peer_retr_count(peer) == 2);
    CHECK(content_is("ux0:data/TWO/TEST.BIN", "HELLO"));

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* AE1: the remote set also pastes into the right local view, which is the slot
 * where a pane-derived direction would silently upload. */
static void test_remote_clipboard_right_view(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/R", NULL, NULL);
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_DOWN)); /* TEST.BIN */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->clip_origin == UI_CLIP_ORIGIN_REMOTE);

    switch_right_view(app, 1);
    CHECK(app_state(app)->right_view == UI_PANE_LOCAL_RIGHT);
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:data/R");

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.pane == UI_PANE_LOCAL_RIGHT);
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->dock.state == UI_DOCK_DONE)
            break;
    }

    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.direction == XFER_DIR_DOWNLOAD);
    CHECK(content_is("ux0:data/R/TEST.BIN", "HELLO"));
    CHECK(fake_peer_retr_count(peer) == 1);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* D108: a remote folder arms as one entry and pastes as one folder job, with
 * no conflict question when the destination is empty. */
static void test_remote_clipboard_folder(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    static const char *root =
        "type=dir;modify=20240101000000; SUB\r\n"
        "type=file;size=5;modify=20240101000000; F.TXT\r\n";
    static const char *sub =
        "type=file;size=5;modify=20240101000000; N.TXT\r\n";
    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, root, "HELLO");
    fake_peer_set_path_listing(peer, "/SUB", sub);
    select_remote(app);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    /* The remote root has no ".." row, so SUB is already under the cursor. */
    CHECK(strcmp(app_state(app)->panes[UI_PANE_REMOTE].rows[0].name, "SUB") ==
          0);
    remote_perms_known(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));

    CHECK(app_state(app)->clip_origin == UI_CLIP_ORIGIN_REMOTE);
    CHECK(app_state(app)->clip_count == 1);
    CHECK(app_state(app)->clip_types[0] == UI_ROW_DIR);

    select_local(app);
    enter_ux0_data(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 80 && !worker_folder_active(app_worker(app)); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 1);
    folder_run(app, peer);
    folder_expect_idle(app);

    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(app_state(app)->dock.direction == XFER_DIR_DOWNLOAD);
    CHECK(content_is("ux0:data/SUB/N.TXT", "HELLO"));
    CHECK(worker_folder_last_skipped(app_worker(app)) == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* D108: the destination conflict question still asks once for a remote set,
 * and SKIP EXISTING still delivers the item that does not conflict. The second
 * half is what separates SKIP from CANCEL: a cancel would move nothing. */
static void test_remote_clipboard_conflict(void)
{
    App *app = make_app_ex("ux0:data/CONF/A.TXT", "OLD", "ux0:data/CONF",
                           NULL, NULL);
    if (app == NULL)
        return;
    static const char *listing =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    FakePeer *peer = peer_new();
    connect_site_listing(app, peer, listing, "HELLO");
    select_remote(app);

    /* Mark both remote files and arm them as one set. */
    press(app, INPUT_BIT(INPUT_DOWN)); /* A.TXT */
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* B.TXT */
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->clip_count == 2);

    select_local(app);
    enter_ux0_data(app);
    enter_local_named(app, "CONF", "ux0:data/CONF");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_CROSS));

    for (int i = 0; i < 80 &&
                    app_state(app)->confirm.kind != UI_CONFIRM_CONFLICT;
         ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_CONFLICT);
    CHECK(app_state(app)->confirm.item_count == 1);
    press(app, INPUT_BIT(INPUT_RIGHT)); /* CANCEL -> SKIP EXISTING */
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 160 && fake_peer_retr_count(peer) < 1; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    pump(app, peer, 40);

    /* A.TXT kept its bytes; B.TXT arrived, so the answer really was SKIP. */
    CHECK(content_is("ux0:data/CONF/A.TXT", "OLD"));
    CHECK(content_is("ux0:data/CONF/B.TXT", "HELLO"));
    CHECK(fake_peer_retr_count(peer) == 1);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* D108: a read-only destination refuses the paste in the ledger, before any
 * command exists, so no byte is requested. */
static void test_remote_clipboard_read_only_destination(void)
{
    App *app = make_app_all_mounts();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    press(app, INPUT_BIT(INPUT_CROSS));

    /* Place the left view on the read-only game card. */
    select_local(app);
    select_local_named(app, "app0:");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 10);
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "app0:") == 0);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.enabled[UI_ACTION_PASTE] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_PASTE],
                 "READ-ONLY MOUNT") == 0);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 20);
    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(strcmp(app_state(app)->status, "ACTION UNAVAILABLE") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* D110: the session drop clears the armed set and leaves no PASTE row, and a
 * paste that had already started leaves no half-written file. */
static void test_remote_clipboard_session_drop(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN)); /* DOWNLOAD -> COPY */
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->clip_mode == UI_CLIP_COPY);

    /* Start the paste and prove the server saw the RETR, then drop the link. */
    select_local(app);
    enter_ux0_data(app);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    fake_peer_set_hold_data(peer, 1);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 160 && fake_peer_retr_count(peer) < 1; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(fake_peer_retr_count(peer) == 1);
    fake_net_reset_peer(fake_peer_control(peer));
    for (int i = 0; i < 200; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (!app_state(app)->dock.active)
            break;
    }

    CHECK(app_state(app)->clip_mode == UI_CLIP_NONE);
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN"));
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN.vftp.part"));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    int paste_visible = 0;
    for (int i = 0; i < app_state(app)->actions.visible_count; ++i) {
        if (app_state(app)->actions.visible[i] == (int)UI_ACTION_PASTE)
            paste_visible = 1;
    }
    CHECK(!paste_visible);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* U5: a clipboard paste with a folder is one upload job; a plain file set
 * keeps the existing one-item-per-file queue. */
static void test_paste_batch_one_folder_job(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    fake_fs_seed_file("ux0:data/G.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    push_transfer_command(app, UI_ACTION_COPY, UI_PANE_REMOTE, UI_ROW_DIR,
                          "ux0:data/SRC", "/", 8, 0, 2, 0);
    push_transfer_command(app, UI_ACTION_COPY, UI_PANE_REMOTE, UI_ROW_FILE,
                          "ux0:data/G.TXT", "/", 8, 1, 2, 0);
    for (int i = 0; i < 40 && !worker_folder_active(app_worker(app)); ++i)
        (void)app_tick(app);
    CHECK(worker_folder_active(app_worker(app)) == 1);

    folder_run(app, peer);
    folder_expect_idle(app);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(fake_peer_mkd_count(peer) == 1);
    CHECK(fake_peer_stor_count(peer) == 2);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A folder download scans, copies, and ends DOWNLOADED (U3 scenario 1). */
static void test_folder_download_copy(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    CHECK(worker_folder_active(app_worker(app)) == 1);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.direction == XFER_DIR_DOWNLOAD);
    CHECK(app_state(app)->dock.move == 0);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(worker_folder_last_skipped(app_worker(app)) == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A folder upload ends UPLOADED and sends one MKD and one STOR (scenario 2). */
static void test_folder_upload_copy(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    PaneSnapshot remote;
    pane_snapshot(app, &remote);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_upload(app, "ux0:data/SRC", "/", 0) == 1);
    folder_run(app, peer);

    folder_expect_idle(app);
    /* The job's own listings never move the pane; the terminal's R9 refresh
     * may publish new rows, so the folder and cursor are what stay put. */
    CHECK(strcmp(app_state(app)->panes[UI_PANE_REMOTE].path, remote.path) == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].selected == remote.selected);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.direction == XFER_DIR_UPLOAD);
    CHECK(fake_peer_mkd_count(peer) == 1);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(strcmp(fake_peer_last_stor(peer), "/SRC/F.TXT") == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* SKIP at the one conflict question leaves the existing file and transfers
 * the rest (R4, U3 scenario 3). */
static void test_folder_conflict_skip(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/A", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/A/A.TXT", "OLD", 3);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_CONFLICT, 200) == 1);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name, "A.TXT") == 0);
    folder_answer(app, UI_CHOICE_SKIP);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(content_is("ux0:data/A/A.TXT", "OLD"));
    CHECK(content_is("ux0:data/A/B.TXT", "HELLO"));
    CHECK(fake_peer_retr_count(peer) == 1);
    CHECK(worker_folder_last_skipped(app_worker(app)) == 1);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R15: the move question names the roots and warns that a skip or an
 * unverified copy keeps every source; CANCEL ends before the first byte. */
static void test_folder_move_confirm_cancel(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    CHECK(strstr(app_state(app)->confirm.warning,
                 "NO SOURCE IS DELETED") != NULL);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name, "A") == 0);
    folder_answer(app, UI_CHOICE_CANCEL);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(!fake_fs_exists("ux0:data/A/A.TXT"));
    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(fake_peer_dele_count(peer) == 0);
    CHECK(fake_peer_rmd_count(peer) == 0);
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(!fake_fs_exists("ux0:data/A/skipped.txt"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A verified download move deletes the remote source and ends MOVED. */
/* R14: a move whose copy skipped one entry keeps every source, including the
 * entries that copied and verified; no delete is issued. */
static void test_folder_move_with_skip_keeps_sources(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/A.TXT", "OLD", 3);
    fake_fs_seed_file("ux0:data/SRC/B.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    /* `/` holds SRC, and /SRC already holds A.TXT, so the one conflict
     * question appears for that file. */
    fake_peer_set_path_listing(
        peer, "/", "type=dir;size=0;modify=20240101000000; SRC\r\n");
    fake_peer_set_path_listing(
        peer, "/SRC",
        "type=file;size=3;modify=20240101000000; A.TXT\r\n");

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_CONFLICT, 200) == 1);
    /* The real confirm: CANCEL -> SKIP. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    /* CANCEL -> MOVE. */
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(fake_peer_stor_count(peer) == 1); /* B.TXT only */
    CHECK(fake_peer_dele_count(peer) == 0);
    CHECK(fake_peer_rmd_count(peer) == 0);
    CHECK(fake_fs_exists("ux0:data/SRC/A.TXT"));
    CHECK(fake_fs_exists("ux0:data/SRC/B.TXT"));
    CHECK(worker_folder_last_skipped(app_worker(app)) == 1);

    app_destroy(app);
    fake_peer_destroy(peer);
}

static void test_folder_download_move(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(fake_peer_dele_count(peer) == 1);
    CHECK(fake_peer_rmd_count(peer) == 1);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A verified upload move deletes the local source and ends MOVED. */
static void test_folder_upload_move(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *dest =
        "type=file;size=5;modify=20240101000000; F.TXT\r\n";
    fake_peer_set_path_listing(peer, "/SRC", dest);

    PaneSnapshot remote;
    pane_snapshot(app, &remote);

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(strcmp(app_state(app)->panes[UI_PANE_REMOTE].path, remote.path) == 0);
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].selected == remote.selected);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(!fake_fs_exists("ux0:data/SRC/F.TXT"));
    CHECK(!fake_fs_exists("ux0:data/SRC"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R13: a short file, an unknown size, and a case-only name each leave the
 * source unverified; no source is deleted (U4 scenarios 2-4). */
static void test_folder_verify_unverified_keeps_sources(void)
{
    static const struct {
        const char *listing;
        const char *label;
    } cases[] = {
        {"type=file;size=4;modify=20240101000000; F.TXT\r\n", "short"},
        {"type=file; F.TXT\r\n", "unknown"},
        {"type=file;size=5;modify=20240101000000; f.txt\r\n", "case"},
    };

    for (int c = 0; c < 3; ++c) {
        App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
        if (app == NULL)
            return;
        fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
        FakePeer *peer = peer_new();
        connect_site(app, peer);
        fake_peer_set_path_listing(peer, "/SRC", cases[c].listing);

        CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
        CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
        folder_answer(app, UI_CHOICE_MOVE);
        folder_run(app, peer);

        CHECK(worker_folder_active(app_worker(app)) == 0);
        CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
        CHECK(strstr(app_state(app)->dock.message, "UNVERIFIED") != NULL);
        CHECK(fake_fs_exists("ux0:data/SRC/F.TXT"));
        CHECK(fake_peer_dele_count(peer) == 0);
        CHECK(fake_peer_rmd_count(peer) == 0);

        app_destroy(app);
        fake_peer_destroy(peer);
    }
}

/* Unmatched destination rows are ignored, never counted as truncation (R13). */
static void test_folder_verify_extra_rows(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *dest =
        "type=file;size=5;modify=20240101000000; F.TXT\r\n"
        "type=file;size=9;modify=20240101000000; EXTRA.TXT\r\n"
        "type=dir;modify=20240101000000; OTHER\r\n";
    fake_peer_set_path_listing(peer, "/SRC", dest);

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(!fake_fs_exists("ux0:data/SRC/F.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A destination folder larger than the collector verifies its planned entry
 * with MLST instead of calling the folder truncated (R13, KTD4). */
static void test_folder_verify_overflow(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    size_t cap = (size_t)(WORKER_LIST_CAP + 2) * 40u;
    char *listing = malloc(cap);
    CHECK(listing != NULL);
    if (listing == NULL) {
        app_destroy(app);
        fake_peer_destroy(peer);
        return;
    }
    size_t used = 0;
    for (int i = 0; i <= WORKER_LIST_CAP; ++i)
        used += (size_t)snprintf(listing + used, cap - used,
                                 "type=file;size=1; X%04d.BIN\r\n", i);
    fake_peer_set_path_listing(peer, "/SRC", listing);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_NORMAL);
    fake_peer_set_exists_path(peer, "/SRC/F.TXT");
    fake_peer_set_exists_size(peer, 5);

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(!fake_fs_exists("ux0:data/SRC/F.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
    free(listing);
}

/* A failed delete keeps the verified copy and stops before its folder. */
static void test_folder_delete_failure_keeps_copy(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_delete_fail(peer, "/A/A.TXT");

    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(fake_peer_dele_count(peer) == 1);
    CHECK(fake_peer_rmd_count(peer) == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

static void folder_push_cancel(App *app)
{
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
}

static void folder_push_file_transfer(App *app, const char *remote,
                                      const char *local)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_TRANSFER;
    command.pane = UI_PANE_REMOTE;
    command.source_type = UI_ROW_FILE;
    command.total = 5;
    command.total_known = 1;
    snprintf(command.path, sizeof(command.path), "%s", remote);
    snprintf(command.path2, sizeof(command.path2), "%s", local);
    CHECK(handoff_command_push(app_handoff(app), &command) == 1);
}

/* A cancel during the scan moves nothing and writes no report (R3, U3). */
static void test_folder_cancel_scan(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    folder_push_cancel(app);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    expect_cancelled_dock(app);
    CHECK(!fake_fs_exists("ux0:data/A/A.TXT"));
    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A cancel during the copy removes the in-flight partial and ends one
 * terminal (R8, R14). */
static void test_folder_cancel_copy(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_hold_data(peer, 1);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    for (int i = 0; i < 200 && fake_peer_retr_count(peer) == 0; ++i) {
        fake_clock_advance(10);
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(fake_peer_retr_count(peer) == 1);
    folder_push_cancel(app);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    expect_cancelled_dock(app);
    CHECK(!fake_fs_exists("ux0:data/A/A.TXT"));
    CHECK(!fake_fs_exists("ux0:data/A/A.TXT.vftp.part"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A cancel during the delete stops between commands; the remaining source and
 * its verified copy stay (R14). */
static void test_folder_cancel_delete(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);

    int cancelled = 0;
    for (int i = 0; i < FOLDER_TICKS_MAX; ++i) {
        if (!worker_folder_active(app_worker(app)))
            break;
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (!cancelled && fake_peer_dele_count(peer) >= 1) {
            folder_push_cancel(app);
            cancelled = 1;
        }
    }
    folder_run(app, peer);

    CHECK(cancelled == 1);
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(fake_peer_dele_count(peer) == 1);
    CHECK(fake_peer_rmd_count(peer) == 0);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(content_is("ux0:data/A/B.TXT", "HELLO"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A session loss in each phase ends the job exactly once (AE7). */
static void folder_loss_run(App *app, FakePeer *peer)
{
    for (int i = 0; i < 300 && worker_folder_active(app_worker(app)); ++i) {
        fake_clock_advance(10000);
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
}

static void test_folder_session_loss_phases(void)
{
    unsigned before;

    /* SCAN */
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    (void)app_tick(app);
    fake_net_reset_peer(fake_peer_control(peer));
    folder_loss_run(app, peer);
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    for (int i = 0; i < 20; ++i) {
        fake_clock_advance(10000);
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    app_destroy(app);
    fake_peer_destroy(peer);

    /* COPY */
    app = make_app();
    if (app == NULL)
        return;
    peer = peer_new();
    connect_site(app, peer);
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_hold_data(peer, 1);
    before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    for (int i = 0; i < 200 && fake_peer_retr_count(peer) == 0; ++i) {
        fake_clock_advance(10);
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(fake_peer_retr_count(peer) == 1);
    fake_net_reset_peer(fake_peer_control(peer));
    folder_loss_run(app, peer);
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    app_destroy(app);
    fake_peer_destroy(peer);

    /* VERIFY: two destination folders keep the phase alive across a step. */
    app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/SRC/B");
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    fake_fs_seed_file("ux0:data/SRC/B/C.TXT", "HELLO", 5);
    peer = peer_new();
    connect_site(app, peer);
    static const char *b =
        "type=file;size=5;modify=20240101000000; C.TXT\r\n";
    fake_peer_set_path_listing(peer, "/SRC", b);
    fake_peer_set_path_listing(peer, "/SRC/B", b);
    before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    int lost = 0;
    for (int i = 0; i < FOLDER_TICKS_MAX; ++i) {
        if (!worker_folder_active(app_worker(app)))
            break;
        (void)app_tick(app);
        if (!lost && worker_folder_phase(app_worker(app)) == XFER_PHASE_VERIFY) {
            fake_net_reset_peer(fake_peer_control(peer));
            lost = 1;
        }
        fake_peer_serve(peer);
    }
    folder_loss_run(app, peer);
    CHECK(lost == 1);
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(fake_fs_exists("ux0:data/SRC/F.TXT"));
    app_destroy(app);
    fake_peer_destroy(peer);

    /* DELETE: a download move has remote deletes to lose. */
    app = make_app();
    if (app == NULL)
        return;
    peer = peer_new();
    connect_site(app, peer);
    fake_peer_set_path_listing(peer, "/A", a);
    before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    lost = 0;
    for (int i = 0; i < FOLDER_TICKS_MAX; ++i) {
        if (!worker_folder_active(app_worker(app)))
            break;
        (void)app_tick(app);
        if (!lost && worker_folder_phase(app_worker(app)) == XFER_PHASE_DELETE) {
            fake_net_reset_peer(fake_peer_control(peer));
            lost = 1;
        }
        fake_peer_serve(peer);
    }
    folder_loss_run(app, peer);
    CHECK(lost == 1);
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A file transfer queues behind the job while a second folder job is refused
 * (R3, U3 scenario 4). */
static void test_folder_queue_and_second_folder(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    unsigned terminals = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    folder_push_file_transfer(app, "/TEST.BIN", "ux0:data");
    CHECK(folder_download(app, "/A", "ux0:data", 0) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == terminals);
    folder_run(app, peer);
    for (int i = 0; i < 200 && worker_folder_active(app_worker(app)); ++i)
        (void)app_tick(app);
    /* Let the queued file run after the job's terminal. */
    for (int i = 0; i < 200 && !content_is("ux0:data/TEST.BIN", "HELLO"); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }

    CHECK(worker_folder_terminal_count(app_worker(app)) == terminals + 1);
    CHECK(fake_peer_retr_count(peer) == 3);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(content_is("ux0:data/A/B.TXT", "HELLO"));
    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A REFRESH queued behind the job waits for its terminal and never runs
 * between the job's own listings (R3, U3 scenario 5). */
static void test_folder_refresh_waits(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    UiCommand refresh;
    memset(&refresh, 0, sizeof(refresh));
    refresh.type = UI_CMD_REFRESH;
    refresh.pane = UI_PANE_REMOTE;
    CHECK(handoff_command_push(app_handoff(app), &refresh) == 1);

    for (int i = 0; i < 3; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 1);
    CHECK(fake_peer_listing_count(peer) <= 2); /* connect + the scan */
    folder_run(app, peer);
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(fake_peer_listing_count(peer) == 3);
    CHECK(strcmp(fake_peer_last_list_path(peer), "/") == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A protected source refuses the move's delete and keeps the copy (KTD8). */
static void test_folder_protected_source(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    CHECK(fake_fs_exists("ur0:tai"));

    CHECK(folder_upload(app, "ur0:tai", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(strstr(app_state(app)->dock.message, "PROTECTED") != NULL);
    CHECK(fake_fs_exists("ur0:tai"));
    CHECK(fake_peer_dele_count(peer) == 0);
    CHECK(fake_peer_rmd_count(peer) == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A destination that is a file where the plan needs a folder is skipped with
 * its whole subtree (R4, R5). */
static void test_folder_over_file_skipped(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    static const char *listing =
        "type=file;size=5;modify=20240101000000; SRC\r\n"
        "type=file;size=5;modify=20240101000000; OTHER.BIN\r\n";
    connect_site_listing(app, peer, listing, "HELLO");

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 0) == 1);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(worker_folder_last_skipped(app_worker(app)) >= 1);
    CHECK(fake_peer_mkd_count(peer) == 0);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(fake_fs_exists("ux0:data/SRC/F.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A failed upload deletes its remote partial (R8, U4 scenario 11). */
static void test_folder_upload_partial_cleanup(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    fake_peer_set_stor_fail(peer, 1);

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 0) == 1);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(fake_peer_stor_count(peer) == 1);
    CHECK(fake_peer_dele_count(peer) == 1);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* A cancel during verification keeps every copy and deletes no source
 * (R13, R14). */
static void test_folder_cancel_verify(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/SRC/B");
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    fake_fs_seed_file("ux0:data/SRC/B/C.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *b =
        "type=file;size=5;modify=20240101000000; C.TXT\r\n";
    fake_peer_set_path_listing(peer, "/SRC", b);
    fake_peer_set_path_listing(peer, "/SRC/B", b);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_upload(app, "ux0:data/SRC", "/", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);

    int cancelled = 0;
    for (int i = 0; i < FOLDER_TICKS_MAX; ++i) {
        if (!worker_folder_active(app_worker(app)))
            break;
        (void)app_tick(app);
        if (!cancelled &&
            worker_folder_phase(app_worker(app)) == XFER_PHASE_VERIFY) {
            folder_push_cancel(app);
            cancelled = 1;
        }
        fake_peer_serve(peer);
    }
    folder_run(app, peer);

    CHECK(cancelled == 1);
    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    expect_cancelled_dock(app);
    CHECK(fake_fs_exists("ux0:data/SRC/F.TXT"));
    CHECK(fake_peer_dele_count(peer) == 0);
    CHECK(fake_peer_rmd_count(peer) == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* KTD11: a local job holding a descendant asks WAIT/SKIP/CANCEL before the
 * folder scan can take its root reservation. */
static void test_folder_path_busy(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/SRC");
    fake_fs_add_dir("ux0:data/DEST");
    fake_fs_add_dir("ux0:data/DEST/A");
    enum { FILES = 20 };
    char path[PATH_MAX_LEN];
    for (int i = 0; i < FILES; ++i) {
        snprintf(path, sizeof(path), "ux0:data/SRC/F%02d.TXT", i);
        fake_fs_seed_file(path, "HELLO", 5);
    }

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    for (int i = 0; i < FILES; ++i) {
        UiCommand copy;
        memset(&copy, 0, sizeof(copy));
        copy.type = UI_CMD_RUN_ACTION;
        copy.pane = UI_PANE_LOCAL;
        copy.action = UI_ACTION_COPY;
        copy.batch_id = 7;
        copy.batch_index = i;
        copy.batch_total = FILES;
        copy.batch_last = i + 1 == FILES;
        snprintf(copy.path, sizeof(copy.path), "ux0:data/SRC/F%02d.TXT", i);
        snprintf(copy.path2, sizeof(copy.path2), "ux0:data/DEST/A");
        CHECK(handoff_command_push(app_handoff(app), &copy) == 1);
    }
    for (int i = 0; i < 3; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(app_state(app)->local_dock.active == 1);

    unsigned before = worker_folder_terminal_count(app_worker(app));
    CHECK(folder_download(app, "/A", "ux0:data/DEST", 0) == 1);
    int asked = 0;
    for (int i = 0; i < 200 && worker_folder_active(app_worker(app)); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM &&
            app_state(app)->confirm.kind == UI_CONFIRM_PATH_BUSY) {
            asked = 1;
            break;
        }
    }
    CHECK(asked == 1);
    folder_answer(app, UI_CHOICE_CANCEL);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(worker_folder_terminal_count(app_worker(app)) == before + 1);
    CHECK(!fake_fs_exists("ux0:data/DEST/A/A.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R5/U6: an upload into the pane's read-only folder skips every source before
 * the first byte. */
static void test_folder_upload_read_only_destination(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data/SRC", NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_seed_file("ux0:data/SRC/F.TXT", "HELLO", 5);
    FakePeer *peer = peer_new();
    static const char *root =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    fake_peer_set_mlst_perm(peer, "el", NULL);
    connect_site_listing(app, peer, root, NULL);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);

    CHECK(folder_upload(app, "ux0:data/SRC", "/", 0) == 1);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(worker_folder_last_skipped(app_worker(app)) >= 1);
    CHECK(fake_peer_mkd_count(peer) == 0);
    CHECK(fake_peer_stor_count(peer) == 0);
    CHECK(fake_fs_exists("ux0:data/SRC/F.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* U7: push one file-transfer command with a size the pane claims. */
static void push_file_transfer_sized(App *app, const char *remote,
                                     const char *local, uint64_t total,
                                     int known, unsigned batch_id,
                                     int index, int total_items)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_TRANSFER;
    command.pane = UI_PANE_REMOTE;
    command.source_type = UI_ROW_FILE;
    command.total = total;
    command.total_known = known;
    command.batch_id = batch_id;
    command.batch_index = index;
    command.batch_total = total_items;
    command.batch_last = index + 1 >= total_items;
    snprintf(command.path, sizeof(command.path), "%s", remote);
    snprintf(command.path2, sizeof(command.path2), "%s", local);
    CHECK(handoff_command_push(app_handoff(app), &command) == 1);
}

/* U7: one mark of a folder set, exactly as the reducer emits it. */
static void push_folder_transfer(App *app, const char *remote,
                                 const char *local, unsigned batch_id,
                                 int index, int total)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_RUN_ACTION;
    command.action = UI_ACTION_DOWNLOAD;
    command.pane = UI_PANE_REMOTE;
    command.source_type = UI_ROW_DIR;
    command.batch_id = batch_id;
    command.batch_index = index;
    command.batch_total = total;
    command.batch_last = index + 1 >= total;
    snprintf(command.path, sizeof(command.path), "%s", remote);
    snprintf(command.path2, sizeof(command.path2), "%s", local);
    CHECK(handoff_command_push(app_handoff(app), &command) == 1);
}

/* A single-file folder job: a MOVE is the file path that owns a report. */
static int folder_file_download(App *app, const char *remote, const char *local,
                                int move)
{
    const char *sources[1] = {remote};
    int types[1] = {UI_ROW_FILE};
    uint64_t sizes[1] = {5};
    int known[1] = {1};
    WorkerFolderRequest request;
    memset(&request, 0, sizeof(request));
    request.direction = XFER_PLAN_DOWNLOAD;
    request.move = move;
    request.origin = UI_PANE_REMOTE;
    request.destination = local;
    request.source_count = 1;
    request.sources = sources;
    request.types = types;
    request.sizes = sizes;
    request.size_known = known;
    return worker_folder_begin(app_worker(app), &request);
}

/* R20: a single known-size download over free space refuses before the first
 * byte and names the shortfall. */
static void test_download_space_single_file(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    fake_fs_set_free("ux0:", 50, 1);
    push_file_transfer_sized(app, "/BIG.BIN", "ux0:data", 100, 1, 0, 0, 1);
    pump(app, peer, 20);

    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_IDLE);
    CHECK(strstr(app_state(app)->status, "NOT ENOUGH SPACE") != NULL);
    CHECK(strstr(app_state(app)->status, "50 B SHORT") != NULL);
    CHECK(!fake_fs_exists("ux0:data/BIG.BIN"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R20: a marked file set sums its known bytes and refuses as one request. */
static void test_download_space_marked_set(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    fake_fs_set_free("ux0:", 100, 1);
    push_file_transfer_sized(app, "/TEST.BIN", "ux0:data", 60, 1, 44, 0, 2);
    push_file_transfer_sized(app, "/BIG.BIN", "ux0:data", 60, 1, 44, 1, 2);
    pump(app, peer, 20);

    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(strstr(app_state(app)->status, "NOT ENOUGH SPACE") != NULL);
    CHECK(strstr(app_state(app)->status, "20 B SHORT") != NULL);
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN"));
    CHECK(!fake_fs_exists("ux0:data/BIG.BIN"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R20: a folder download sums the finalized plan; the refusal lands before
 * any byte and writes no report (no copy phase began). */
static void test_download_space_folder(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_fs_set_free("ux0:", 9, 1);

    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(strstr(app_state(app)->dock.message, "NOT ENOUGH SPACE") != NULL);
    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(!fake_fs_exists("ux0:data/A/A.TXT"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R20: a volume that reports no free space skips the check. */
static void test_download_space_unknown_free(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_fs_set_free("ux0:", 0, 0);

    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(app_state(app)->panes[UI_PANE_LOCAL].free_known == 0);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R20: an unknown size is counted as nothing, so the sum is a lower bound;
 * a known part that already exceeds free space still refuses. */
static void test_download_space_unknown_size(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    fake_fs_set_free("ux0:", 100, 1);
    push_file_transfer_sized(app, "/BIG.BIN", "ux0:data", 120, 1, 45, 0, 2);
    push_file_transfer_sized(app, "/TEST.BIN", "ux0:data", 0, 0, 45, 1, 2);
    pump(app, peer, 20);

    CHECK(fake_peer_retr_count(peer) == 0);
    CHECK(strstr(app_state(app)->status, "NOT ENOUGH SPACE") != NULL);

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R21/R22: a folder job that copied writes one truthful report; a skip with
 * no local path is REMOTE and a completed entry is not listed. */
static void test_report_folder_with_skip(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; BAD:NAME.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(worker_folder_last_skipped(app_worker(app)) == 1);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(!fake_fs_exists("ux0:data/A/BAD:NAME.TXT"));

    CHECK(fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(file_holds("ux0:data/skipped.txt", "vitaFTPShell transfer report\n"));
    CHECK(file_holds("ux0:data/skipped.txt", "direction: DOWNLOAD\n"));
    CHECK(file_holds("ux0:data/skipped.txt", "roots: /A -> ux0:data\n"));
    CHECK(file_holds("ux0:data/skipped.txt", "missing: 1\n"));
    CHECK(file_holds("ux0:data/skipped.txt",
                "SKIPPED REMOTE /A/BAD:NAME.TXT - UNSAFE NAME\n"));
    CHECK(!file_holds("ux0:data/skipped.txt", "A/A.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* AE9: a marked set from two folders writes one report in the pane's folder. */
static void test_report_marked_set_one_report(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    static const char *b =
        "type=file;size=5;modify=20240101000000; BAD:NAME.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_path_listing(peer, "/B", b);

    push_folder_transfer(app, "/A", "ux0:data", 77, 0, 2);
    push_folder_transfer(app, "/B", "ux0:data", 77, 1, 2);
    for (int i = 0; i < 40 && !worker_folder_active(app_worker(app)); ++i)
        (void)app_tick(app);
    CHECK(worker_folder_active(app_worker(app)) == 1);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(!fake_fs_exists("ux0:data/skipped 2.txt"));
    CHECK(file_holds("ux0:data/skipped.txt", "roots: /A (+1 MORE) -> ux0:data\n"));
    CHECK(file_holds("ux0:data/skipped.txt",
                "SKIPPED REMOTE /B/BAD:NAME.TXT - UNSAFE NAME\n"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R14: a move that stops deleting names every source it kept. */
static void test_report_partial_move_names_sources(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n"
        "type=file;size=5;modify=20240101000000; B.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_peer_set_delete_fail(peer, "/A/A.TXT");

    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_FAILED);
    CHECK(strstr(app_state(app)->dock.message, "Permission denied") != NULL);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(content_is("ux0:data/A/B.TXT", "HELLO"));
    CHECK(fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(file_holds("ux0:data/skipped.txt", "missing: 2\n"));
    CHECK(file_holds("ux0:data/skipped.txt",
                "NOT DELETED REMOTE /A/A.TXT - Permission denied.\n"));
    CHECK(file_holds("ux0:data/skipped.txt",
                "NOT DELETED REMOTE /A - Permission denied.\n"));
    CHECK(!file_holds("ux0:data/skipped.txt", "NOT DELETED REMOTE /A/B.TXT"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R22: a move deletes a source folder, so its report sits in the folder
 * above and survives. */
static void test_report_move_leaves_report_in_parent(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    static const char *a =
        "type=file;size=5;modify=20240101000000; A.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);

    CHECK(folder_download(app, "/A", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.move == 1);
    CHECK(content_is("ux0:data/A/A.TXT", "HELLO"));
    CHECK(fake_peer_dele_count(peer) == 1);
    CHECK(fake_peer_rmd_count(peer) == 1);
    CHECK(fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(!fake_fs_exists("ux0:data/A/skipped.txt"));
    CHECK(file_holds("ux0:data/skipped.txt", "missing: 0\n"));
    CHECK(file_holds("ux0:data/skipped.txt",
                "transfer complete - nothing is missing\n"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R22: a report that cannot be written changes nothing about the transfer;
 * the terminal reason carries the notice on the same line. */
static void test_report_write_failure_keeps_outcome(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    /* Only a skip: no transfer writes, so the report's own write is the next
     * one and the failure is aimed at it. */
    static const char *a =
        "type=file;size=5;modify=20240101000000; BAD:NAME.TXT\r\n";
    fake_peer_set_path_listing(peer, "/A", a);
    fake_fs_fail_op(FAKE_FS_OP_WRITE, FS_IO);

    CHECK(folder_download(app, "/A", "ux0:data", 0) == 1);
    folder_run(app, peer);

    CHECK(worker_folder_active(app_worker(app)) == 0);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(strstr(app_state(app)->dock.message, "REPORT NOT SAVED") != NULL);
    CHECK(strstr(app_state(app)->dock.message, "SKIPPED") != NULL);
    CHECK(fake_fs_exists("ux0:data/A"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt.tmp"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R22: the transfer wrote skipped.txt itself, so the report takes the free
 * name and leaves the transferred file alone. */
static void test_report_free_name_after_transfer(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    CHECK(folder_file_download(app, "/skipped.txt", "ux0:data", 1) == 1);
    CHECK(folder_prompt(app, peer, UI_CONFIRM_MOVE, 200) == 1);
    folder_answer(app, UI_CHOICE_MOVE);
    folder_run(app, peer);

    folder_expect_idle(app);
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(strstr(app_state(app)->dock.message, "REPORT: skipped 2.txt") !=
          NULL);
    CHECK(content_is("ux0:data/skipped.txt", "HELLO"));
    CHECK(fake_fs_exists("ux0:data/skipped 2.txt"));
    CHECK(file_holds("ux0:data/skipped 2.txt",
                "transfer complete - nothing is missing\n"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/* R20/KTD10: a write to the volume invalidates the cached free space, so the
 * next preflight reads the platform again instead of the stale value. */
static void test_download_space_cache_invalidated(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);

    /* The first preflight fills the cache with 1000 and admits the item. */
    fake_fs_set_free("ux0:", 1000, 1);
    push_file_transfer_sized(app, "/TEST.BIN", "ux0:data", 5, 1, 0, 0, 1);
    for (int i = 0; i < 120 && !content_is("ux0:data/TEST.BIN", "HELLO"); ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
    }
    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));
    CHECK(fake_peer_retr_count(peer) == 1);

    /* The platform now reports no space. Only an invalidated cache sees it. */
    fake_fs_set_free("ux0:", 0, 1);
    push_file_transfer_sized(app, "/BIG.BIN", "ux0:data", 100, 1, 0, 0, 1);
    pump(app, peer, 20);

    CHECK(fake_peer_retr_count(peer) == 1);
    CHECK(strstr(app_state(app)->status, "NOT ENOUGH SPACE") != NULL);
    CHECK(!fake_fs_exists("ux0:data/BIG.BIN"));

    app_destroy(app);
    fake_peer_destroy(peer);
}

/*
 * U7/R29: a plan waiting on a reservation keeps the network tick wait and still
 * refuses a second local action. The held download owns ux0:data/TEST.BIN, so
 * the paste into ux0:data asks PATH BUSY and WAIT parks the plan on the lane.
 */
static void test_local_lane_waiting_plan(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/SRC");
    fake_fs_seed_file("ux0:data/SRC/TEST.BIN", "B", 1);

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    fake_peer_set_hold_data(peer, 1);
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 && app_state(app)->dock.active)
            break;
    }
    CHECK(fake_peer_retr_count(peer) > 0);
    CHECK(app_state(app)->dock.active == 1);

    /* Paste a local file into the folder the download is writing. */
    press(app, INPUT_BIT(INPUT_L1));
    enter_ux0_data(app);
    enter_local_named(app, "SRC", "ux0:data/SRC");
    select_local_named(app, "TEST.BIN");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_COPY);
    press(app, INPUT_BIT(INPUT_CROSS));
    select_local_named(app, "..");
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 40; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") == 0)
            break;
    }
    CHECK(strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") == 0);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_PASTE);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 10);
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_PATH_BUSY);
    press(app, INPUT_BIT(INPUT_CROSS)); /* WAIT */

    Worker *worker = app_worker(app);
    CHECK(worker_local_kind(worker) == LOCAL_JOB_WAIT);
    CHECK(worker_local_busy(worker) == 1);
    /* A waiting plan is not a running job: the client may still block. */
    CHECK(worker_local_net_wait_ms(worker) != 0);

    /* A second local action is refused while the plan waits. */
    UiCommand blocked;
    memset(&blocked, 0, sizeof(blocked));
    blocked.type = UI_CMD_RUN_ACTION;
    blocked.action = UI_ACTION_NEW_FOLDER;
    blocked.pane = UI_PANE_LOCAL;
    snprintf(blocked.path, sizeof(blocked.path), "%s", "ux0:data");
    snprintf(blocked.path2, sizeof(blocked.path2), "%s", "ux0:data");
    snprintf(blocked.text, sizeof(blocked.text), "%s", "BLOCKED");
    CHECK(handoff_command_push(app_handoff(app), &blocked) == 1);
    pump(app, peer, 5);
    CHECK(!fake_fs_exists("ux0:data/BLOCKED"));
    CHECK(log_has("LOCAL%20JOB%20IN%20PROGRESS"));
    CHECK(worker_local_kind(worker) == LOCAL_JOB_WAIT);

    /* Drop the wait and the held download; the lane goes idle. */
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    pump(app, peer, 5);
    CHECK(worker_local_kind(worker) == LOCAL_JOB_NONE);
    CHECK(worker_local_busy(worker) == 0);

    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    pump(app, peer, 40);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/*
 * U7/R29/R33: a running archive job owns the lane. A second local action is
 * refused, the network tick wait is zero, and the dock's single-lane cancel
 * reaches the archive latch instead of aborting the live download.
 */
static void test_local_lane_archive_owner(void)
{
    App *app = make_app_ex("ux0:data/A.TXT", "A", NULL, NULL, NULL);
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/DEST");

    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);

    fake_peer_set_hold_data(peer, 1);
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    start_download(app);
    for (int i = 0; i < 80; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (fake_peer_retr_count(peer) > 0 && app_state(app)->dock.active)
            break;
    }
    CHECK(fake_peer_retr_count(peer) > 0);
    CHECK(app_state(app)->dock.active == 1);

    Worker *worker = app_worker(app);
    int owner = 0;
    CHECK(worker_local_begin(worker, LOCAL_JOB_EXTRACT, &owner) == 1);
    CHECK(worker_local_kind(worker) == LOCAL_JOB_EXTRACT);
    CHECK(worker_local_busy(worker) == 1);
    CHECK(worker_local_net_wait_ms(worker) == 0);
    XferDirection direction = XFER_DIR_DOWNLOAD;
    CHECK(worker_local_archive_direction(worker, &direction) == 1);
    CHECK(direction == XFER_DIR_LOCAL_EXTRACT);
    /* Only one local job kind may own the lane. */
    CHECK(worker_local_begin(worker, LOCAL_JOB_COMPRESS, &owner) == 0);

    /* A local action is refused while the archive job owns the lane. */
    UiCommand copy;
    memset(&copy, 0, sizeof(copy));
    copy.type = UI_CMD_RUN_ACTION;
    copy.action = UI_ACTION_COPY;
    copy.pane = UI_PANE_LOCAL;
    snprintf(copy.path, sizeof(copy.path), "%s", "ux0:data/A.TXT");
    snprintf(copy.path2, sizeof(copy.path2), "%s", "ux0:data/DEST");
    CHECK(handoff_command_push(app_handoff(app), &copy) == 1);
    pump(app, peer, 5);
    CHECK(!fake_fs_exists("ux0:data/DEST/A.TXT"));
    CHECK(log_has("LOCAL%20JOB%20IN%20PROGRESS"));
    CHECK(worker_local_kind(worker) == LOCAL_JOB_EXTRACT);

    /* The dock cancel is the single-lane command; it must reach the local
     * owner and not the network transfer. */
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_TRANSFER;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    pump(app, peer, 5);
    CHECK(worker_local_cancel_pending(worker) == 1);
    CHECK(worker_local_kind(worker) == LOCAL_JOB_EXTRACT);
    CHECK(fake_peer_abort_count(peer) == 0);
    CHECK(app_state(app)->dock.active == 1);

    /* One terminal releases the lane; the download is still live. */
    worker_local_end(worker);
    CHECK(worker_local_kind(worker) == LOCAL_JOB_NONE);
    CHECK(worker_local_busy(worker) == 0);
    CHECK(worker_local_cancel_pending(worker) == 0);
    CHECK(worker_local_net_wait_ms(worker) != 0);
    CHECK(worker_local_archive_direction(worker, &direction) == 0);

    /* R33: the creation lane logs a plain record, never the transfer-done
     * record the completion metric counts. */
    CHECK(worker_local_begin(worker, LOCAL_JOB_COMPRESS, &owner) == 1);
    CHECK(worker_local_archive_direction(worker, &direction) == 1);
    CHECK(direction == XFER_DIR_LOCAL_COMPRESS);
    int done_before = log_count("\ttransfer_done\t");
    worker_local_log_archive(worker, "ux0:data/game.zip", "archive done");
    CHECK(log_count("\ttransfer_done\t") == done_before);
    CHECK(log_has("archive%20done"));
    worker_local_end(worker);

    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);
    pump(app, peer, 40);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/*
 * U7: the archive terminal reloads the view showing the wrapper and a view
 * inside it, but leaves a view showing the wrapper's parent alone.
 */
static void test_local_lane_reload_tree(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    fake_fs_add_dir("ux0:data/game");
    fake_fs_add_dir("ux0:data/game/sub");
    pump(app, NULL, 10);

    switch_right_view(app, 1);
    open_view_path(app, UI_PANE_LOCAL, "ux0:data/game");
    open_view_path(app, UI_PANE_LOCAL_RIGHT, "ux0:data/game/sub");

    fake_fs_seed_file("ux0:data/game/readme.txt", "R", 1);
    fake_fs_seed_file("ux0:data/game/sub/new.txt", "N", 1);
    worker_local_reload_tree(app_worker(app), "ux0:data/game");
    pump(app, NULL, 10);

    /* The wrapper view sees the extracted file. */
    const UiPaneState *left = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(strcmp(left->path, "ux0:data/game") == 0);
    int seen_readme = 0;
    for (int i = 0; i < left->row_count; ++i) {
        if (strcmp(left->rows[i].name, "readme.txt") == 0)
            seen_readme = 1;
    }
    CHECK(seen_readme == 1);

    /* The view inside the wrapper sees its own new file. */
    const UiPaneState *right = &app_state(app)->panes[UI_PANE_LOCAL_RIGHT];
    CHECK(strcmp(right->path, "ux0:data/game/sub") == 0);
    int seen_new = 0;
    for (int i = 0; i < right->row_count; ++i) {
        if (strcmp(right->rows[i].name, "new.txt") == 0)
            seen_new = 1;
    }
    CHECK(seen_new == 1);

    /* A view showing the parent is not inside the wrapper: it is not reloaded
     * by this terminal (the caller names the parent folder separately). */
    open_view_path(app, UI_PANE_LOCAL, "ux0:data");
    left = &app_state(app)->panes[UI_PANE_LOCAL];
    const UiRow *parent_rows = left->rows;
    int parent_count = left->row_count;
    fake_fs_seed_file("ux0:data/game/extra.txt", "E", 1);
    worker_local_reload_tree(app_worker(app), "ux0:data/game");
    pump(app, NULL, 10);
    left = &app_state(app)->panes[UI_PANE_LOCAL];
    CHECK(left->rows == parent_rows);
    CHECK(left->row_count == parent_count);

    app_destroy(app);
}

/* --- U8: extraction job -------------------------------------------------- */

typedef struct {
    Handoff *handoff;
    Worker *worker;
} ArchiveHarness;

typedef struct {
    HandoffEvent terminal;
    int seen;
} ArchiveOutcome;

/* The fixtures live beside the source; the test may be launched from the
 * repository root or from the build directory. */
static size_t load_archive_fixture(const char *name, unsigned char *buf,
                                   size_t cap)
{
    static const char *const prefixes[] = {
        "tools/test/fixtures/", "../tools/test/fixtures/",
        "../../tools/test/fixtures/", "../../../tools/test/fixtures/"};
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s%s", prefixes[i], name);
        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;
        size_t len = fread(buf, 1, cap, file);
        int too_long = fgetc(file) != EOF;
        fclose(file);
        return too_long ? 0 : len;
    }
    return 0;
}

static int harness_worker_start(ArchiveHarness *harness)
{
    harness->handoff = calloc(1, sizeof(Handoff));
    CHECK(harness->handoff != NULL);
    if (harness->handoff == NULL)
        return 0;
    handoff_init(harness->handoff);

    fake_power_reset();
    fake_promoter_reset();

    WorkerPorts ports;
    memset(&ports, 0, sizeof(ports));
    ports.net = fake_net_port();
    ports.fs = fake_fs_port();
    ports.clock = fake_clock_port();
    ports.log = fake_log_port();
    ports.power = fake_power_port();
    ports.promoter = fake_promoter_port();
    /* D127: this harness builds the worker directly, so it initializes the
     * power port the way app_create does. */
    CHECK(ports.power->init(ports.power->ctx) == 1);
    harness->worker = worker_create(&ports, harness->handoff);
    CHECK(harness->worker != NULL);
    if (harness->worker == NULL) {
        free(harness->handoff);
        harness->handoff = NULL;
        return 0;
    }
    worker_start(harness->worker);
    worker_step(harness->worker);
    return 1;
}

static int archive_harness_start(ArchiveHarness *harness, const char *fixture,
                                 const char *archive_path)
{
    unsigned char bytes[16384];
    size_t len = load_archive_fixture(fixture, bytes, sizeof(bytes));
    CHECK(len > 0);
    if (len == 0)
        return 0;

    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_seed_file(archive_path, bytes, len);

    return harness_worker_start(harness);
}

static void archive_harness_free(ArchiveHarness *harness)
{
    if (harness->worker != NULL)
        worker_destroy(harness->worker);
    free(harness->handoff);
    memset(harness, 0, sizeof(*harness));
}

static int archive_begin(ArchiveHarness *harness, const char *archive_path,
                         int whole, int row_index, int depth,
                         const char *password)
{
    ArchiveExtractRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.archive_path = archive_path;
    request.row_index = row_index;
    request.depth = depth;
    request.whole_archive = whole;
    request.password = password;
    request.password_len = password != NULL ? strlen(password) : 0;
    return worker_archive_extract_begin(harness->worker, &request);
}

static int archive_wait_confirm(ArchiveHarness *harness, HandoffConfirm *out,
                                int max_steps)
{
    for (int i = 0; i < max_steps; ++i) {
        if (handoff_confirm_take(harness->handoff, out))
            return 1;
        if (worker_local_kind(harness->worker) == LOCAL_JOB_NONE)
            return 0;
        worker_step(harness->worker);
    }
    return handoff_confirm_take(harness->handoff, out);
}

static void archive_answer(ArchiveHarness *harness,
                           const HandoffConfirm *confirm, UiChoice choice)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_CONFIRM;
    command.confirm = confirm->kind;
    command.choice = choice;
    command.prompt_id = confirm->id;
    command.pane = confirm->pane;
    CHECK(handoff_command_push(harness->handoff, &command) == 1);
    worker_step(harness->worker);
}

static ArchiveOutcome archive_finish(ArchiveHarness *harness, int max_steps)
{
    ArchiveOutcome outcome;
    memset(&outcome, 0, sizeof(outcome));
    outcome.terminal.kind = HANDOFF_EVT_ERROR;

    for (int i = 0; i < max_steps; ++i) {
        if (worker_local_kind(harness->worker) == LOCAL_JOB_NONE)
            break;
        worker_step(harness->worker);
    }

    HandoffEvent event;
    while (handoff_event_pop(harness->handoff, &event)) {
        if (event.kind == HANDOFF_EVT_TRANSFER_DONE ||
            event.kind == HANDOFF_EVT_TRANSFER_CANCELLED) {
            outcome.terminal = event;
            outcome.seen = 1;
        }
    }
    return outcome;
}

static void archive_cancel_lane(ArchiveHarness *harness)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(harness->handoff, &command) == 1);
}

/* U11/R25: a paused extraction emits its request and keeps the lane; the
 * harness pops events until it finds that request, so a terminal or a progress
 * record cannot hide it. */
static int archive_wait_password(ArchiveHarness *harness,
                                 HandoffEvent *out, int max_steps)
{
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < max_steps; ++i) {
        worker_step(harness->worker);
        HandoffEvent event;
        while (handoff_event_pop(harness->handoff, &event)) {
            if (event.kind == HANDOFF_EVT_PASSWORD_REQUIRED) {
                *out = event;
                return 1;
            }
        }
        if (worker_local_kind(harness->worker) == LOCAL_JOB_NONE)
            break;
    }
    return 0;
}

static void archive_password_cancel(ArchiveHarness *harness,
                                    const HandoffEvent *request)
{
    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_PASSWORD_CANCEL;
    command.prompt_id = request->token;
    command.value = request->password_origin;
    command.pane = request->pane;
    snprintf(command.path, sizeof(command.path), "%s", request->path);
    CHECK(handoff_command_push(harness->handoff, &command) == 1);
    worker_step(harness->worker);
}

/* AE1: one root collapses into the wrapper; the report says the extraction
 * completed, and the archive terminal stays out of the transfer metric. */
static void test_archive_single_root_collapse(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;

    int done_before = log_count("\ttransfer_done\t");
    CHECK(archive_begin(&harness, "ux0:data/game.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(outcome.terminal.direction == XFER_DIR_LOCAL_EXTRACT);
    CHECK(outcome.terminal.item_index == 2);
    CHECK(outcome.terminal.item_total == 2);
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);
    CHECK(worker_local_busy(harness.worker) == 0);

    CHECK(fake_fs_exists("ux0:data/game"));
    CHECK(content_is("ux0:data/game/readme.txt", "single root readme\n"));
    CHECK(fake_fs_exists("ux0:data/game/empty.bin"));
    CHECK(!fake_fs_exists("ux0:data/game/game"));
    CHECK(file_holds("ux0:data/game/skipped.txt", "extraction complete"));
    CHECK(!fake_fs_exists("ux0:data/game/readme.txt.vftp.part"));

    /* R33: the terminal is a plain log record, never the transfer-done one. */
    CHECK(log_count("\ttransfer_done\t") == done_before);
    CHECK(log_has("EXTRACTED%202%20OF%202"));

    archive_harness_free(&harness);
}

/* AE2: one prompt names only the replaced file; SKIP ALL keeps it and a
 * second job's OVERWRITE ALL replaces it. */
static void test_archive_collision_skip_and_overwrite(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;
    fake_fs_add_dir("ux0:data/game");
    fake_fs_seed_file("ux0:data/game/readme.txt", "OLD\n", 4);

    CHECK(archive_begin(&harness, "ux0:data/game.zip", 1, -1, 0, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 1000) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT);
    CHECK(confirm.item_count == 1);
    CHECK(strcmp(confirm.items[0].name, "ux0:data/game/readme.txt") == 0);
    archive_answer(&harness, &confirm, UI_CHOICE_SKIP);

    ArchiveOutcome skipped = archive_finish(&harness, 2000);
    CHECK(skipped.seen);
    CHECK(skipped.terminal.ok == 1);
    CHECK(skipped.terminal.batch_skipped >= 1);
    CHECK(content_is("ux0:data/game/readme.txt", "OLD\n"));
    CHECK(file_holds("ux0:data/game/skipped.txt", "readme.txt"));
    CHECK(file_holds("ux0:data/game/skipped.txt", "EXISTS"));

    /* The second job sees the extracted `empty.bin` too, so it may name more
     * than one replacement; OVERWRITE ALL covers the whole job. */
    CHECK(archive_begin(&harness, "ux0:data/game.zip", 1, -1, 0, NULL) == 1);
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 1000) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT);
    CHECK(confirm.item_count >= 1);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);

    ArchiveOutcome replaced = archive_finish(&harness, 2000);
    CHECK(replaced.seen);
    CHECK(replaced.terminal.ok == 1);
    CHECK(content_is("ux0:data/game/readme.txt", "single root readme\n"));

    archive_harness_free(&harness);
}

/* AE4: every unsafe stored path is skipped and named, and the job completes.
 * libarchive normalizes `a\b.txt` to `a/b.txt` before the core sees it, so
 * that fixture lands safely under the wrapper; the traversal, absolute, and
 * volume prefixes are the skipped ones. */
static void test_archive_traversal_skips(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "trav.zip", "ux0:data/trav.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/trav.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(content_is("ux0:data/trav/safe.txt", "safe\n"));
    CHECK(content_is("ux0:data/trav/a/b.txt", "backslash\n"));
    CHECK(!fake_fs_exists("ux0:data/trav/evil.txt"));
    CHECK(file_holds("ux0:data/trav/skipped.txt", "../evil.txt"));
    CHECK(file_holds("ux0:data/trav/skipped.txt", "TRAVERSAL"));
    CHECK(file_holds("ux0:data/trav/skipped.txt", "/abs.txt"));
    CHECK(file_holds("ux0:data/trav/skipped.txt", "ux0:evil.txt"));
    CHECK(outcome.terminal.batch_skipped == 3);

    archive_harness_free(&harness);
}

/* A corrupt ZIP entry is a skip and the stream resynchronises; the later
 * entry still lands and the temp is gone. */
static void test_archive_corrupt_zip_skips(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "broken.zip", "ux0:data/broken.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/broken.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(content_is("ux0:data/broken/good.txt", "good entry\n"));
    CHECK(content_is("ux0:data/broken/later.txt", "still listed\n"));
    CHECK(!fake_fs_exists("ux0:data/broken/broken.txt"));
    CHECK(!fake_fs_exists("ux0:data/broken/broken.txt.vftp.part"));
    CHECK(file_holds("ux0:data/broken/skipped.txt", "broken.txt"));
    CHECK(file_holds("ux0:data/broken/skipped.txt", "CORRUPT ENTRY"));
    CHECK(outcome.terminal.item_index == 3);
    CHECK(outcome.terminal.item_total == 3);

    archive_harness_free(&harness);
}

/* A corrupt stream-compressed TAR cannot resynchronise: the job stops with
 * the completed entries kept and names the reason. */
static void test_archive_corrupt_tar_stops(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "corrupt-small.tar.gz",
                               "ux0:data/corrupt.tar.gz"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/corrupt.tar.gz", 1, -1, 0, NULL) ==
          1);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "CORRUPT") != NULL);
    CHECK(content_is("ux0:data/corrupt/good.txt", "good stream entry\n"));
    CHECK(!fake_fs_exists("ux0:data/corrupt/big.bin"));
    CHECK(!fake_fs_exists("ux0:data/corrupt/big.bin.vftp.part"));

    archive_harness_free(&harness);
}

/* R5: a duplicate stored path is known before the write pass and answered by
 * the one prompt. */
static void test_archive_duplicate_prompt(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "duplicate.zip",
                               "ux0:data/duplicate.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/duplicate.zip", 1, -1, 0, NULL) ==
          1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 1000) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT);
    CHECK(confirm.item_count == 1);
    CHECK(strcmp(confirm.items[0].name, "ux0:data/duplicate/dup.txt") == 0);
    archive_answer(&harness, &confirm, UI_CHOICE_SKIP);

    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(content_is("ux0:data/duplicate/dup.txt", "first copy\n"));
    CHECK(file_holds("ux0:data/duplicate/skipped.txt", "dup.txt"));
    CHECK(outcome.terminal.batch_skipped >= 1);

    /* OVERWRITE ALL makes the later copy win. */
    CHECK(archive_begin(&harness, "ux0:data/duplicate.zip", 1, -1, 0, NULL) ==
          1);
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 1000) == 1);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);
    ArchiveOutcome replaced = archive_finish(&harness, 2000);
    CHECK(replaced.seen);
    CHECK(replaced.terminal.ok == 1);
    CHECK(content_is("ux0:data/duplicate/dup.txt", "second copy\n"));

    archive_harness_free(&harness);
}

/* AE3/R6: cancel inside entry 12 removes its temp and keeps the 11 completed
 * entries; the created wrapper stays because work exists, and the report is
 * written inside it. */
static void test_archive_cancel_mid_entry(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "extract-cancel.zip",
                               "ux0:data/extract-cancel.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/extract-cancel.zip", 1, -1, 0,
                        NULL) == 1);
    for (int i = 0; i < 200; ++i) {
        if (fake_fs_exists("ux0:data/extract-cancel/f11.txt"))
            break;
        worker_step(harness.worker);
    }
    CHECK(fake_fs_exists("ux0:data/extract-cancel/f11.txt"));
    CHECK(!fake_fs_exists("ux0:data/extract-cancel/big.bin"));

    /* One more step starts entry 12 and writes its first chunk. */
    worker_step(harness.worker);
    CHECK(!fake_fs_exists("ux0:data/extract-cancel/big.bin"));
    CHECK(fake_fs_exists("ux0:data/extract-cancel/big.bin.vftp.part"));

    archive_cancel_lane(&harness);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(outcome.terminal.batch_cancelled == 1);
    CHECK(outcome.terminal.item_index == 12);
    CHECK(outcome.terminal.item_total == 13);
    CHECK(fake_fs_exists("ux0:data/extract-cancel/f01.txt"));
    CHECK(fake_fs_exists("ux0:data/extract-cancel/f11.txt"));
    CHECK(!fake_fs_exists("ux0:data/extract-cancel/big.bin"));
    CHECK(!fake_fs_exists("ux0:data/extract-cancel/big.bin.vftp.part"));
    CHECK(file_holds("ux0:data/extract-cancel/skipped.txt", "cancelled"));

    archive_harness_free(&harness);
}

/* R6: a cancel before the first entry removes the empty created wrapper and
 * moves the report into the archive's own folder. */
static void test_archive_cancel_before_first(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/game.zip", 1, -1, 0, NULL) == 1);
    for (int i = 0; i < 20; ++i) {
        if (fake_fs_exists("ux0:data/game") &&
            !fake_fs_exists("ux0:data/game/readme.txt"))
            break;
        worker_step(harness.worker);
    }
    CHECK(fake_fs_exists("ux0:data/game"));
    CHECK(!fake_fs_exists("ux0:data/game/readme.txt"));

    archive_cancel_lane(&harness);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(outcome.terminal.batch_cancelled == 1);
    CHECK(!fake_fs_exists("ux0:data/game"));
    CHECK(fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(file_holds("ux0:data/skipped.txt", "cancelled"));
    CHECK(!fake_fs_exists("ux0:data/readme.txt.vftp.part"));

    archive_harness_free(&harness);
}

/* Ctrl: a cancel while the scan is still reading aborts before the first
 * entry and leaves no wrapper, partial tree, or report. */
static void test_archive_cancel_scan(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "scan-cancel.tar.gz",
                               "ux0:data/scan-cancel.tar.gz"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/scan-cancel.tar.gz", 1, -1, 0,
                        NULL) == 1);
    worker_step(harness.worker);
    CHECK(!fake_fs_exists("ux0:data/scan-cancel"));

    archive_cancel_lane(&harness);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(outcome.terminal.batch_cancelled == 1);
    CHECK(!fake_fs_exists("ux0:data/scan-cancel"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));

    archive_harness_free(&harness);
}

/* R4: the worker writes a single-file stream to the archive's stem with no
 * report. The scan's raw stream format is enabled, so both the gzip and bzip2
 * legs extract the payload unconditionally. */
static void test_archive_stream_output(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "notes.txt.gz",
                               "ux0:data/notes.txt.gz"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/notes.txt.gz", 1, -1, 0, NULL) ==
          1);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(outcome.terminal.item_index == 1);
    CHECK(outcome.terminal.item_total == 1);
    CHECK(content_is("ux0:data/notes", "stream payload\n"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));
    CHECK(!fake_fs_exists("ux0:data/notes/skipped.txt"));

    archive_harness_free(&harness);

    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "notes.txt.bz2",
                               "ux0:data/notes.txt.bz2"))
        return;
    CHECK(archive_begin(&harness, "ux0:data/notes.txt.bz2", 1, -1, 0, NULL) ==
          1);
    ArchiveOutcome bzip = archive_finish(&harness, 2000);
    CHECK(bzip.seen);
    CHECK(bzip.terminal.ok == 1);
    CHECK(content_is("ux0:data/notes", "stream payload\n"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));

    archive_harness_free(&harness);
}

/* #8/R4: a ZIP renamed to a stream suffix still lists its own entries. The
 * filename-only stream mode must refuse it instead of extracting the first
 * entry to the stem and calling that success. */
static void test_archive_stream_name_must_be_raw(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "multi-entry.gz",
                               "ux0:data/multi-entry.gz"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/multi-entry.gz", 1, -1, 0, NULL) ==
          1);
    ArchiveOutcome outcome = archive_finish(&harness, 1000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "NOT AN ARCHIVE") != NULL);
    CHECK(!fake_fs_exists("ux0:data/multi-entry"));
    CHECK(!fake_fs_exists("ux0:data/multi-entry.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/skipped.txt"));

    archive_harness_free(&harness);
}

/* R25/R26: a needed password pauses the scan without a wrapper; Circle cancels
 * with the required word; a wrong direct value still terminals, a correct one
 * is remembered and reused without another prompt. */
static void test_archive_password_memory(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "zipcrypto.zip",
                               "ux0:data/zipcrypto.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/zipcrypto.zip", 1, -1, 0, NULL) ==
          1);
    HandoffEvent request;
    CHECK(archive_wait_password(&harness, &request, 1000) == 1);
    CHECK(request.again == 0);
    CHECK(request.password_origin == UI_PASSWORD_ORIGIN_EXTRACT);
    CHECK(request.remote == 0);
    CHECK(strcmp(request.path, "ux0:data/zipcrypto.zip") == 0);
    CHECK(strcmp(request.detail, "zipcrypto.zip") == 0);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    /* The lane stays held while the read waits, so a second extraction cannot
     * start behind the prompt. */
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_EXTRACT);
    CHECK(archive_begin(&harness, "ux0:data/zipcrypto.zip", 1, -1, 0, NULL) ==
          0);
    /* A value over the field bound is refused without leaving the job stuck:
     * the card reopens under a fresh token. */
    {
        UiCommand oversize;
        memset(&oversize, 0, sizeof(oversize));
        oversize.type = UI_CMD_PASSWORD_SUBMIT;
        oversize.prompt_id = request.token;
        oversize.value = request.password_origin;
        oversize.pane = request.pane;
        memset(oversize.text, 'x', WORKER_PASSWORD_MAX + 1);
        oversize.text[WORKER_PASSWORD_MAX + 1] = '\0';
        CHECK(handoff_command_push(harness.handoff, &oversize) == 1);
        worker_step(harness.worker);
    }
    HandoffEvent again;
    CHECK(archive_wait_password(&harness, &again, 1000) == 1);
    CHECK(again.token != request.token);
    CHECK(again.again == 0);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    archive_password_cancel(&harness, &again);
    ArchiveOutcome cancelled = archive_finish(&harness, 1000);
    CHECK(cancelled.seen);
    CHECK(cancelled.terminal.ok == 0);
    CHECK(cancelled.terminal.batch_cancelled == 1);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));

    CHECK(archive_begin(&harness, "ux0:data/zipcrypto.zip", 1, -1, 0,
                        "wrong") == 1);
    ArchiveOutcome wrong = archive_finish(&harness, 1000);
    CHECK(wrong.seen);
    CHECK(wrong.terminal.ok == 0);
    CHECK(strstr(wrong.terminal.detail, "WRONG PASSWORD") != NULL);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    char remembered[WORKER_PASSWORD_MAX + 1];
    CHECK(worker_password_lookup(harness.worker, "ux0:data/zipcrypto.zip",
                                 remembered, sizeof(remembered)) == 0);

    CHECK(archive_begin(&harness, "ux0:data/zipcrypto.zip", 1, -1, 0,
                        "vitaftpshell") == 1);
    ArchiveOutcome correct = archive_finish(&harness, 1000);
    CHECK(correct.seen);
    CHECK(correct.terminal.ok == 1);
    CHECK(content_is("ux0:data/zipcrypto/secret.txt",
                     "aes secret payload\n"));
    CHECK(worker_password_lookup(harness.worker, "ux0:data/zipcrypto.zip",
                                 remembered, sizeof(remembered)) == 1);
    CHECK(strcmp(remembered, "vitaftpshell") == 0);

    /* Clear the destination so the remembered-password leg sees no collision. */
    FsPort *fs = fake_fs_port();
    CHECK(fs->remove(fs->ctx, "ux0:data/zipcrypto/secret.txt") == FS_OK);
    CHECK(fs->remove(fs->ctx, "ux0:data/zipcrypto/skipped.txt") == FS_OK);
    CHECK(fs->rmdir(fs->ctx, "ux0:data/zipcrypto") == FS_OK);

    CHECK(archive_begin(&harness, "ux0:data/zipcrypto.zip", 1, -1, 0, NULL) ==
          1);
    ArchiveOutcome reused = archive_finish(&harness, 1000);
    CHECK(reused.seen);
    CHECK(reused.terminal.ok == 1);
    CHECK(content_is("ux0:data/zipcrypto/secret.txt",
                     "aes secret payload\n"));

    /* The table's clear and the quit path both zero the remembered value. */
    worker_password_remember(harness.worker, "ux0:data/zipcrypto.zip",
                             "vitaftpshell", 12);
    CHECK(worker_password_lookup(harness.worker, "ux0:data/zipcrypto.zip",
                                 remembered, sizeof(remembered)) == 1);
    worker_password_clear(harness.worker, "ux0:data/zipcrypto.zip");
    CHECK(worker_password_lookup(harness.worker, "ux0:data/zipcrypto.zip",
                                 remembered, sizeof(remembered)) == 0);

    /* A remote preview's site-plus-path key is stored verbatim, so case is
     * significant and the local table cannot collide with it. */
    worker_password_remember(harness.worker, "vita.example|/pub/game.zip",
                             "remote", 6);
    CHECK(worker_password_lookup(harness.worker, "vita.example|/pub/game.zip",
                                 remembered, sizeof(remembered)) == 1);
    CHECK(strcmp(remembered, "remote") == 0);
    CHECK(worker_password_lookup(harness.worker,
                                 "VITA.EXAMPLE|/PUB/GAME.ZIP", remembered,
                                 sizeof(remembered)) == 0);
    worker_password_clear(harness.worker, "vita.example|/pub/game.zip");
    CHECK(worker_password_lookup(harness.worker, "vita.example|/pub/game.zip",
                                 remembered, sizeof(remembered)) == 0);

    worker_password_remember(harness.worker, "ux0:data/zipcrypto.zip",
                             "vitaftpshell", 12);
    UiCommand quit;
    memset(&quit, 0, sizeof(quit));
    quit.type = UI_CMD_QUIT;
    CHECK(handoff_command_push(harness.handoff, &quit) == 1);
    worker_step(harness.worker);
    CHECK(worker_quit(harness.worker) == 1);
    CHECK(worker_password_lookup(harness.worker, "ux0:data/zipcrypto.zip",
                                 remembered, sizeof(remembered)) == 0);

    archive_harness_free(&harness);
}

/* Destroying the worker mid-entry must close the source and remove the temp;
 * the ASan build of this suite is the memory evidence for the path. */
static void test_archive_destroy_mid_job(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "extract-cancel.zip",
                               "ux0:data/extract-cancel.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/extract-cancel.zip", 1, -1, 0,
                        NULL) == 1);
    for (int i = 0; i < 200; ++i) {
        if (fake_fs_exists("ux0:data/extract-cancel/f11.txt"))
            break;
        worker_step(harness.worker);
    }
    worker_step(harness.worker); /* start a temp */
    CHECK(worker_local_busy(harness.worker) == 1);
    CHECK(fake_fs_exists("ux0:data/extract-cancel/big.bin.vftp.part"));
    archive_harness_free(&harness);
    CHECK(!fake_fs_exists("ux0:data/extract-cancel/big.bin.vftp.part"));
}

/* R9: a known shortfall refuses before writing; a write that returns NO SPACE
 * is terminal, removes the temp, and keeps completed entries. */
static void test_archive_space_terminals(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;

    fake_fs_set_free("ux0:", 0, 1);
    CHECK(archive_begin(&harness, "ux0:data/game.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome shortfall = archive_finish(&harness, 1000);
    CHECK(shortfall.seen);
    CHECK(shortfall.terminal.ok == 0);
    CHECK(strstr(shortfall.terminal.detail, "NOT ENOUGH SPACE") != NULL);
    CHECK(!fake_fs_exists("ux0:data/game"));
    CHECK(!fake_fs_exists("ux0:data/game/readme.txt"));

    archive_harness_free(&harness);

    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "extract-nospace.zip",
                               "ux0:data/extract-nospace.zip"))
        return;
    CHECK(archive_begin(&harness, "ux0:data/extract-nospace.zip", 1, -1, 0,
                        NULL) == 1);
    ArchiveOutcome full = archive_finish(&harness, 2000);
    CHECK(full.seen);
    CHECK(full.terminal.ok == 0);
    CHECK(strstr(full.terminal.detail, "NO SPACE") != NULL);
    CHECK(content_is("ux0:data/extract-nospace/first.txt", "first\n"));
    CHECK(!fake_fs_exists("ux0:data/extract-nospace/big.bin"));
    CHECK(!fake_fs_exists("ux0:data/extract-nospace/big.bin.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/extract-nospace/after.txt"));

    archive_harness_free(&harness);
}

/* R5/R7: a file/directory type mismatch is skipped and reported, never
 * replaced. */
static void test_archive_type_mismatch(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "extract-mismatch.zip",
                               "ux0:data/mismatch.zip"))
        return;
    fake_fs_add_dir("ux0:data/mismatch");
    fake_fs_add_dir("ux0:data/mismatch/thing.txt");
    fake_fs_seed_file("ux0:data/mismatch/folder", "I AM A FILE", 11);

    CHECK(archive_begin(&harness, "ux0:data/mismatch.zip", 1, -1, 0, NULL) ==
          1);
    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(content_is("ux0:data/mismatch/ok.txt", "ok\n"));
    CHECK(fake_fs_exists("ux0:data/mismatch/thing.txt"));
    CHECK(fake_fs_exists("ux0:data/mismatch/folder"));
    CHECK(!fake_fs_exists("ux0:data/mismatch/folder/inner.txt"));
    CHECK(file_holds("ux0:data/mismatch/skipped.txt", "thing.txt"));
    CHECK(file_holds("ux0:data/mismatch/skipped.txt", "TYPE MISMATCH"));
    CHECK(file_holds("ux0:data/mismatch/skipped.txt", "folder"));
    CHECK(outcome.terminal.batch_skipped >= 3);

    archive_harness_free(&harness);
}

/* R5: a case-only duplicate is the same name on the console; SKIP ALL keeps
 * the first copy instead of overwriting it. */
static void test_archive_case_collision(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "case-collision.zip",
                               "ux0:data/case.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/case.zip", 1, -1, 0, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 1000) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT);
    CHECK(confirm.item_count == 1);
    archive_answer(&harness, &confirm, UI_CHOICE_SKIP);

    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(content_is("ux0:data/case/README.TXT", "upper copy\n"));
    CHECK(!content_is("ux0:data/case/README.TXT", "lower copy\n"));
    CHECK(file_holds("ux0:data/case/skipped.txt", "readme.txt"));

    archive_harness_free(&harness);
}

/* #9/#10: a wrapper that is already a directory probes every child, but the
 * prompt keeps only its 16-row list. The true replacement total and the
 * replaced-byte sum stay uncapped, so the free-space preflight includes the
 * four names the list cannot show. */
static void test_archive_many_collisions(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "many-collisions.zip",
                               "ux0:data/many.zip"))
        return;

    fake_fs_add_dir("ux0:data/many");
    for (int i = 1; i <= 20; ++i) {
        char path[64];
        snprintf(path, sizeof(path), "ux0:data/many/c%02d.txt", i);
        fake_fs_add_file(path, 4096);
    }
    /* The declared 20 bytes, the 256 KiB margin, and the 16 listed names'
     * 64 KiB all fit; the true 20 names' 80 KiB does not. A preflight that
     * summed only the list would let the job start and overwrite 20 files. */
    fake_fs_set_free("ux0:", (256u * 1024u) + 20u + (16u * 4096u) + 1u, 1);

    CHECK(archive_begin(&harness, "ux0:data/many.zip", 1, -1, 0, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 1000) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT);
    CHECK(confirm.item_count == 16);
    CHECK(confirm.item_total == 20);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);

    ArchiveOutcome outcome = archive_finish(&harness, 2000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "NOT ENOUGH SPACE") != NULL);
    CHECK(!fake_fs_exists("ux0:data/many/c01.txt.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/many/c20.txt.vftp.part"));

    archive_harness_free(&harness);
}

/* #7: one name classifier owns the suffix table. The suffix is case-folded,
 * and a file named exactly `.zip` has no name before the dot to classify. */
static void test_archive_name_classifier(void)
{
    CHECK(archive_name_classify("ux0:data/GAME.ZIP") == ARCHIVE_NAME_ZIP);
    CHECK(archive_name_classify("ux0:data/game.ZipX") == ARCHIVE_NAME_ZIP);
    CHECK(archive_name_classify("ux0:data/game.VPK") == ARCHIVE_NAME_ZIP);
    CHECK(archive_name_classify("ux0:data/game.JAR") == ARCHIVE_NAME_ZIP);
    CHECK(archive_name_classify("ux0:data/game.CBZ") == ARCHIVE_NAME_ZIP);
    CHECK(archive_name_classify("ux0:data/game.EPUB") == ARCHIVE_NAME_ZIP);
    CHECK(archive_name_classify("ux0:data/game.TAR.GZ") ==
          ARCHIVE_NAME_COMPRESSED_TAR);
    CHECK(archive_name_classify("ux0:data/game.TGZ") ==
          ARCHIVE_NAME_COMPRESSED_TAR);
    CHECK(archive_name_classify("ux0:data/game.TAR.BZ2") ==
          ARCHIVE_NAME_COMPRESSED_TAR);
    CHECK(archive_name_classify("ux0:data/game.TAR.ZST") ==
          ARCHIVE_NAME_COMPRESSED_TAR);
    CHECK(archive_name_classify("ux0:data/game.7Z") ==
          ARCHIVE_NAME_UNDECRYPTABLE);
    CHECK(archive_name_classify("ux0:data/game.RAR") ==
          ARCHIVE_NAME_UNDECRYPTABLE);
    CHECK(archive_name_classify("ux0:data/notes.TXT.GZ") ==
          ARCHIVE_NAME_STREAM);
    CHECK(archive_name_classify("ux0:data/notes.BZ2") == ARCHIVE_NAME_STREAM);
    CHECK(archive_name_classify("ux0:data/notes.ZST") == ARCHIVE_NAME_STREAM);
    CHECK(archive_name_classify("ux0:data/.ZIP") == ARCHIVE_NAME_OTHER);
    CHECK(archive_name_classify("ux0:data/.gz") == ARCHIVE_NAME_OTHER);
    CHECK(archive_name_classify("ux0:data/game.tar") == ARCHIVE_NAME_OTHER);
    CHECK(archive_name_classify(NULL) == ARCHIVE_NAME_OTHER);
}

/* R1: the worker backstops the pane's refusals: a remote card, a non-archive,
 * and a read-only volume never take the lane. */
static void test_archive_begin_refusals(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;

    ArchiveExtractRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_REMOTE;
    request.archive_path = "ux0:data/game.zip";
    request.whole_archive = 1;
    CHECK(worker_archive_extract_begin(harness.worker, &request) == 0);
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);
    CHECK(log_has("DOWNLOAD%20FIRST"));

    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.archive_path = "ux0:data/notes.txt";
    request.whole_archive = 1;
    fake_fs_seed_file("ux0:data/notes.txt", "not an archive\n", 15);
    CHECK(worker_archive_extract_begin(harness.worker, &request) == 1);
    ArchiveOutcome bad = archive_finish(&harness, 1000);
    CHECK(bad.seen);
    CHECK(bad.terminal.ok == 0);
    CHECK(strstr(bad.terminal.detail, "NOT AN ARCHIVE") != NULL);
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);
    CHECK(log_has("NOT%20AN%20ARCHIVE"));

    fake_fs_add_dir("gro0:");
    fake_fs_seed_file("gro0:game.zip", "PK", 2);
    request.archive_path = "gro0:game.zip";
    CHECK(worker_archive_extract_begin(harness.worker, &request) == 0);
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);
    CHECK(log_has("READ%20ONLY"));

    archive_harness_free(&harness);
}

/* KTD8: the card's flat index extracts one file or one folder subtree under
 * the same wrapper and collapse rules. */
static void test_archive_card_selection(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/game.zip", 0, 1, 1, NULL) == 1);
    ArchiveOutcome one = archive_finish(&harness, 2000);
    CHECK(one.seen);
    CHECK(one.terminal.ok == 1);
    CHECK(one.terminal.item_index == 1);
    CHECK(one.terminal.item_total == 1);
    CHECK(content_is("ux0:data/game/readme.txt", "single root readme\n"));
    CHECK(!fake_fs_exists("ux0:data/game/empty.bin"));

    archive_harness_free(&harness);

    /* A stale level (the card said root but the row is one level down) refuses
     * rather than extracting another row. */
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;
    CHECK(archive_begin(&harness, "ux0:data/game.zip", 0, 1, 0, NULL) == 1);
    ArchiveOutcome stale = archive_finish(&harness, 1000);
    CHECK(stale.seen);
    CHECK(stale.terminal.ok == 0);
    CHECK(strstr(stale.terminal.detail, "ENTRY NOT FOUND") != NULL);
    CHECK(!fake_fs_exists("ux0:data/game/readme.txt"));

    archive_harness_free(&harness);

    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;
    CHECK(archive_begin(&harness, "ux0:data/game.zip", 0, 0, 0, NULL) == 1);
    ArchiveOutcome folder = archive_finish(&harness, 2000);
    CHECK(folder.seen);
    CHECK(folder.terminal.ok == 1);
    CHECK(folder.terminal.item_index == 2);
    CHECK(folder.terminal.item_total == 2);
    CHECK(content_is("ux0:data/game/readme.txt", "single root readme\n"));
    CHECK(fake_fs_exists("ux0:data/game/empty.bin"));
    CHECK(!fake_fs_exists("ux0:data/game/game"));

    archive_harness_free(&harness);
}

/* R5: a file with the wrapper's name refuses with NAME IN USE before any
 * entry is written. */
static void test_archive_name_in_use(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "single-root.zip",
                               "ux0:data/game.zip"))
        return;
    fake_fs_seed_file("ux0:data/game", "NOT A DIR", 9);

    CHECK(archive_begin(&harness, "ux0:data/game.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome outcome = archive_finish(&harness, 1000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "NAME IN USE") != NULL);
    CHECK(content_is("ux0:data/game", "NOT A DIR"));

    archive_harness_free(&harness);
}

/* AE14: an empty archive refuses without creating a wrapper. */
static void test_archive_empty(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!archive_harness_start(&harness, "empty.zip", "ux0:data/empty.zip"))
        return;

    CHECK(archive_begin(&harness, "ux0:data/empty.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome outcome = archive_finish(&harness, 1000);
    CHECK(outcome.seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "EMPTY ARCHIVE") != NULL);
    CHECK(!fake_fs_exists("ux0:data/empty"));

    archive_harness_free(&harness);
}

/* --- U9: creation job ---------------------------------------------------- */

static int create_harness_start(ArchiveHarness *harness)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    return harness_worker_start(harness);
}

static int create_begin(ArchiveHarness *harness, const char *folder,
                        const char *const *sources, int count,
                        const char *passphrase)
{
    ArchiveCompressRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.pane_folder = folder;
    request.source_count = count;
    request.sources = sources;
    request.passphrase = passphrase;
    request.passphrase_len = passphrase != NULL ? strlen(passphrase) : 0;
    return worker_archive_compress_begin(harness->worker, &request);
}

typedef struct {
    HandoffEvent started;
    int started_seen;
    HandoffEvent progress;
    int progress_seen;
    HandoffEvent terminal;
    int terminal_seen;
} CreateOutcome;

/* Run the job to its one terminal and keep every event it published. The
 * prompts must already be answered; a job still waiting on one ends here with
 * no terminal, which every caller treats as a failure. */
static CreateOutcome create_finish(ArchiveHarness *harness, int max_steps)
{
    CreateOutcome outcome;
    memset(&outcome, 0, sizeof(outcome));
    outcome.terminal.kind = HANDOFF_EVT_ERROR;

    for (int i = 0; i < max_steps; ++i) {
        if (worker_local_kind(harness->worker) == LOCAL_JOB_NONE)
            break;
        worker_step(harness->worker);
    }

    HandoffEvent event;
    while (handoff_event_pop(harness->handoff, &event)) {
        switch (event.kind) {
        case HANDOFF_EVT_TRANSFER_STARTED:
            outcome.started = event;
            outcome.started_seen = 1;
            break;
        case HANDOFF_EVT_PROGRESS:
            outcome.progress = event;
            outcome.progress_seen = 1;
            break;
        case HANDOFF_EVT_TRANSFER_DONE:
        case HANDOFF_EVT_TRANSFER_CANCELLED:
            outcome.terminal = event;
            outcome.terminal_seen = 1;
            break;
        default:
            break;
        }
    }
    return outcome;
}

/* U7/R10/AE7: a creation job past its target must reach its terminal without
 * a second card. The pre-fix flow queued the password card here, so a take
 * that finds one is the regression. It runs the lane to its terminal exactly
 * like create_finish, which then only drains the published events. */
static int create_no_card(ArchiveHarness *harness, int max_steps)
{
    for (int i = 0; i < max_steps; ++i) {
        HandoffConfirm confirm;
        memset(&confirm, 0, sizeof(confirm));
        if (handoff_confirm_take(harness->handoff, &confirm))
            return 0;
        if (worker_local_kind(harness->worker) == LOCAL_JOB_NONE)
            return 1;
        worker_step(harness->worker);
    }
    return 1;
}

/* The archive inspection stays inside its 16 KiB read buffer. The first local
 * header is at offset 0. */
static unsigned create_le16(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

/* R18/R23: 8 is deflate, 99 is WinZip AES. -1 means the bytes are not a ZIP
 * local header. */
static int create_zip_method(const char *path)
{
    unsigned char bytes[16384];
    size_t len = fake_fs_read_file(path, bytes, sizeof(bytes));
    if (len < 30 || bytes[0] != 'P' || bytes[1] != 'K' || bytes[2] != 3 ||
        bytes[3] != 4)
        return -1;
    return (int)create_le16(bytes + 8);
}

/* WinZip AES strength: 1 = 128, 2 = 192, 3 = 256. The 0x9901 extra field
 * carries it after the version and the "AE" vendor id. */
static int create_zip_aes_strength(const char *path)
{
    unsigned char bytes[16384];
    size_t len = fake_fs_read_file(path, bytes, sizeof(bytes));
    if (len < 30 || bytes[0] != 'P' || bytes[1] != 'K' || bytes[2] != 3 ||
        bytes[3] != 4)
        return -1;
    size_t name = create_le16(bytes + 26);
    size_t extra = create_le16(bytes + 28);
    size_t off = 30 + name;
    size_t end = off + extra;
    while (off + 4 <= end && off + 4 <= len) {
        unsigned id = create_le16(bytes + off);
        unsigned size = create_le16(bytes + off + 2);
        off += 4;
        if (id == 0x9901 && size >= 5 && off + 5 <= len)
            return bytes[off + 4];
        off += size;
    }
    return -1;
}

static int create_zip_contains(const char *path, const char *text)
{
    unsigned char bytes[16384];
    size_t len = fake_fs_read_file(path, bytes, sizeof(bytes));
    size_t n = strlen(text);
    if (len < n)
        return 0;
    for (size_t i = 0; i + n <= len; ++i) {
        if (memcmp(bytes + i, text, n) == 0)
            return 1;
    }
    return 0;
}

static int create_same_file(const char *path, const unsigned char *want,
                            size_t want_len)
{
    unsigned char bytes[16384];
    size_t len = fake_fs_read_file(path, bytes, sizeof(bytes));
    return len == want_len && memcmp(bytes, want, want_len) == 0;
}

/* AE7: one file uses its stem, and the archive opens unprotected with the
 * source bytes. The job logs a plain record and leaves the lane idle. */
static void test_create_single_file(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_seed_file("ux0:data/readme.txt", "hello zip\n", 10);

    const char *sources[] = {"ux0:data/readme.txt"};
    int done_before = log_count("\ttransfer_done\t");
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);

    /* U7/R10/AE7: a free target asks nothing. The begin used to queue the
     * creation password card before the first step ran, so this take is the
     * regression check: no card, and the lane is already writing. */
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(handoff_confirm_take(harness.handoff, &confirm) == 0);
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_COMPRESS);

    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.started_seen);
    CHECK(outcome.started.direction == XFER_DIR_LOCAL_COMPRESS);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(outcome.terminal.direction == XFER_DIR_LOCAL_COMPRESS);
    CHECK(outcome.terminal.item_index == 1);
    CHECK(outcome.terminal.item_total == 1);
    CHECK(fake_fs_exists("ux0:data/readme.zip"));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.old"));
    CHECK(create_zip_method("ux0:data/readme.zip") == 8);
    CHECK(create_zip_contains("ux0:data/readme.zip", "readme.txt"));
    CHECK(log_count("\ttransfer_done\t") == done_before);
    CHECK(log_has("COMPRESSED%201%20OF%201"));
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);
    CHECK(worker_local_busy(harness.worker) == 0);

    /* R24/R19: the committed ZIP is a real archive and extracts with no
     * password prompt. */
    CHECK(archive_begin(&harness, "ux0:data/readme.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome extracted = archive_finish(&harness, 2000);
    CHECK(extracted.seen);
    CHECK(extracted.terminal.ok == 1);
    CHECK(content_is("ux0:data/readme/readme.txt", "hello zip\n"));

    archive_harness_free(&harness);
}

/* R14/R17: one folder uses its whole name and recurses under it; an empty
 * folder still gets a directory header. */
static void test_create_folder_and_empty(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_add_dir("ux0:data/game");
    fake_fs_seed_file("ux0:data/game/readme.txt", "game readme\n", 12);
    fake_fs_add_dir("ux0:data/empty");

    const char *game[] = {"ux0:data/game"};
    CHECK(create_begin(&harness, "ux0:data", game, 1, NULL) == 1);
    CreateOutcome folder = create_finish(&harness, 2000);
    CHECK(folder.terminal_seen);
    CHECK(folder.terminal.ok == 1);
    CHECK(folder.terminal.item_index == 2);
    CHECK(folder.terminal.item_total == 2);
    CHECK(fake_fs_exists("ux0:data/game.zip"));
    CHECK(create_zip_contains("ux0:data/game.zip", "game/"));
    CHECK(create_zip_contains("ux0:data/game.zip", "game/readme.txt"));

    const char *empty[] = {"ux0:data/empty"};
    CHECK(create_begin(&harness, "ux0:data", empty, 1, NULL) == 1);
    CreateOutcome empty_zip = create_finish(&harness, 2000);
    CHECK(empty_zip.terminal_seen);
    CHECK(empty_zip.terminal.ok == 1);
    CHECK(empty_zip.terminal.item_index == 1);
    CHECK(empty_zip.terminal.item_total == 1);
    CHECK(fake_fs_exists("ux0:data/empty.zip"));
    CHECK(create_zip_contains("ux0:data/empty.zip", "empty/"));

    archive_harness_free(&harness);
}

/* AE7: three marks in one folder use the folder's name, not a mark's. */
static void test_create_marks_name(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_add_dir("ux0:data/games");
    fake_fs_seed_file("ux0:data/games/a.txt", "A", 1);
    fake_fs_seed_file("ux0:data/games/b.txt", "B", 1);
    fake_fs_add_dir("ux0:data/games/c");
    fake_fs_seed_file("ux0:data/games/c/d.txt", "D", 1);

    const char *sources[] = {"ux0:data/games/a.txt", "ux0:data/games/b.txt",
                             "ux0:data/games/c"};
    CHECK(create_begin(&harness, "ux0:data/games", sources, 3, NULL) == 1);
    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.ok == 1);
    CHECK(fake_fs_exists("ux0:data/games/games.zip"));
    CHECK(create_zip_contains("ux0:data/games/games.zip", "a.txt"));
    CHECK(create_zip_contains("ux0:data/games/games.zip", "b.txt"));
    CHECK(create_zip_contains("ux0:data/games/games.zip", "c/d.txt"));

    archive_harness_free(&harness);
}

/* R14/R15: a volume-root pane with marks derives ARCHIVE.zip, and a selected
 * game.zip is never overwritten by its own output. */
static void test_create_volume_root_and_source_collision(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_seed_file("ux0:a.txt", "A", 1);
    fake_fs_seed_file("ux0:b.txt", "B", 1);
    fake_fs_seed_file("ux0:data/game.zip", "SOURCE ZIP", 10);

    const char *marks[] = {"ux0:a.txt", "ux0:b.txt"};
    CHECK(create_begin(&harness, "ux0:", marks, 2, NULL) == 1);
    CreateOutcome root = create_finish(&harness, 2000);
    CHECK(root.terminal_seen);
    CHECK(root.terminal.ok == 1);
    CHECK(fake_fs_exists("ux0:ARCHIVE.zip"));

    const char *zip[] = {"ux0:data/game.zip"};
    CHECK(create_begin(&harness, "ux0:data", zip, 1, NULL) == 1);
    CreateOutcome collision = create_finish(&harness, 2000);
    CHECK(collision.terminal_seen);
    CHECK(collision.terminal.ok == 1);
    CHECK(content_is("ux0:data/game.zip", "SOURCE ZIP"));
    CHECK(fake_fs_exists("ux0:data/game copy.zip"));
    CHECK(create_zip_contains("ux0:data/game copy.zip", "game.zip"));

    archive_harness_free(&harness);
}

/* R16: CANCEL keeps the old archive; REPLACE swaps only at commit; KEEP BOTH
 * takes the copy-name rule. The platform that cannot replace on rename must
 * take the aside path. */
static void test_create_target_conflict(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_seed_file("ux0:data/readme.txt", "new payload\n", 12);
    fake_fs_seed_file("ux0:data/readme.zip", "OLD ZIP", 7);
    fake_fs_set_rename_replaces(0);

    const char *sources[] = {"ux0:data/readme.txt"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    CHECK(confirm.pane == UI_PANE_LOCAL);
    CHECK(confirm.item_count == 1);
    CHECK(strcmp(confirm.items[0].name, "ux0:data/readme.zip") == 0);
    archive_answer(&harness, &confirm, UI_CHOICE_CANCEL);
    CreateOutcome cancelled = create_finish(&harness, 2000);
    CHECK(cancelled.terminal_seen);
    CHECK(cancelled.terminal.kind == HANDOFF_EVT_TRANSFER_CANCELLED);
    CHECK(content_is("ux0:data/readme.zip", "OLD ZIP"));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.part"));

    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);
    /* U7/R10: REPLACE is the last question; no password card follows. */
    CHECK(create_no_card(&harness, 2000) == 1);
    CreateOutcome replaced = create_finish(&harness, 2000);
    CHECK(replaced.terminal_seen);
    CHECK(replaced.terminal.ok == 1);
    CHECK(create_zip_method("ux0:data/readme.zip") == 8);
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.old"));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.part"));

    unsigned char kept[16384];
    size_t kept_len = fake_fs_read_file("ux0:data/readme.zip", kept,
                                        sizeof(kept));
    CHECK(kept_len > 0);

    /* REPLACE with a failing source keeps the old target byte for byte. */
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);
    fake_fs_fail_op(FAKE_FS_OP_READ, FS_DENIED);
    CreateOutcome failed = create_finish(&harness, 2000);
    CHECK(failed.terminal_seen);
    CHECK(failed.terminal.ok == 0);
    CHECK(strstr(failed.terminal.detail, "readme.txt") != NULL);
    CHECK(create_same_file("ux0:data/readme.zip", kept, kept_len));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.old"));

    /* KEEP BOTH leaves the existing archive alone and picks a free name. */
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    archive_answer(&harness, &confirm, UI_CHOICE_SAVE_DUPLICATE);
    CreateOutcome both = create_finish(&harness, 2000);
    CHECK(both.terminal_seen);
    CHECK(both.terminal.ok == 1);
    CHECK(fake_fs_exists("ux0:data/readme copy.zip"));
    CHECK(create_same_file("ux0:data/readme.zip", kept, kept_len));

    archive_harness_free(&harness);
}

/* #13/R16: a lone `.vftp.old` beside a missing target is what the temp-open
 * recovery would restore; the commit would then replace it without a question.
 * The creation preflight treats it as an existing target, and CANCEL leaves it
 * byte for byte. */
static void test_create_stale_aside_prompts(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;

    fake_fs_seed_file("ux0:data/readme.txt", "R", 1);
    fake_fs_seed_file("ux0:data/readme.zip.vftp.old", "OLD ASIDE", 9);

    const char *sources[] = {"ux0:data/readme.txt"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    archive_answer(&harness, &confirm, UI_CHOICE_CANCEL);

    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.kind == HANDOFF_EVT_TRANSFER_CANCELLED);
    CHECK(outcome.terminal.ok == 0);
    CHECK(outcome.terminal.batch_cancelled == 1);
    CHECK(!fake_fs_exists("ux0:data/readme.zip"));
    CHECK(content_is("ux0:data/readme.zip.vftp.old", "OLD ASIDE"));
    CHECK(!fake_fs_exists("ux0:data/readme.zip.vftp.part"));

    archive_harness_free(&harness);
}

/* R15: the target may not land inside a selected folder; R13: a mark from
 * another folder refuses and a read-only volume refuses before writing. */
static void test_create_refusals(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_add_dir("ux0:data/game");
    fake_fs_seed_file("ux0:data/game/x.txt", "X", 1);
    fake_fs_seed_file("ux0:data/readme.txt", "R", 1);
    fake_fs_add_dir("ux0:data/readme.zip");

    const char *inside[] = {"ux0:data/game"};
    CHECK(create_begin(&harness, "ux0:data/game", inside, 1, NULL) == 0);
    CHECK(log_has("TARGET%20INSIDE%20SELECTION"));
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);

    const char *cross[] = {"ux0:data/game/x.txt"};
    CHECK(create_begin(&harness, "ux0:data", cross, 1, NULL) == 0);
    CHECK(log_has("SAME%20FOLDER%20ONLY"));

    const char *volume[] = {"ux0:"};
    CHECK(create_begin(&harness, "ux0:", volume, 1, NULL) == 0);
    CHECK(log_has("SAME%20FOLDER%20ONLY"));

    fake_fs_add_dir("gro0:");
    fake_fs_add_dir("gro0:data");
    fake_fs_seed_file("gro0:data/file.txt", "G", 1);
    const char *readonly[] = {"gro0:data/file.txt"};
    CHECK(create_begin(&harness, "gro0:data", readonly, 1, NULL) == 0);
    CHECK(log_has("READ%20ONLY"));

    CHECK(create_begin(&harness, "ux0:data", NULL, 0, NULL) == 0);
    CHECK(log_has("NOTHING%20SELECTED"));

    const char *file[] = {"ux0:data/readme.txt"};
    CHECK(create_begin(&harness, "ux0:data", file, 1, NULL) == 0);
    CHECK(log_has("NAME%20IN%20USE"));

    ArchiveCompressRequest remote;
    memset(&remote, 0, sizeof(remote));
    remote.pane = UI_PANE_REMOTE;
    remote.pane_folder = "ux0:data";
    remote.source_count = 1;
    remote.sources = file;
    CHECK(worker_archive_compress_begin(harness.worker, &remote) == 0);
    CHECK(log_has("DOWNLOAD%20FIRST"));

    archive_harness_free(&harness);
}

/* R17: an unreadable entry fails the whole job and its temp is gone; an
 * existing target is untouched. */
static void test_create_unreadable_entry(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_seed_file("ux0:data/bad.txt", "BAD", 3);
    fake_fs_seed_file("ux0:data/bad.zip", "OLD", 3);

    const char *sources[] = {"ux0:data/bad.txt"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);
    fake_fs_fail_op(FAKE_FS_OP_READ, FS_DENIED);
    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "bad.txt") != NULL);
    CHECK(content_is("ux0:data/bad.zip", "OLD"));
    CHECK(!fake_fs_exists("ux0:data/bad.zip.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/bad.zip.vftp.old"));

    /* A folder listing that fails is the same all-or-nothing failure. */
    fake_fs_add_dir("ux0:data/locked");
    fake_fs_seed_file("ux0:data/locked/inside.txt", "I", 1);
    const char *folder[] = {"ux0:data/locked"};
    CHECK(create_begin(&harness, "ux0:data", folder, 1, NULL) == 1);
    fake_fs_fail_op(FAKE_FS_OP_LIST, FS_DENIED);
    CreateOutcome unreadable = create_finish(&harness, 2000);
    CHECK(unreadable.terminal_seen);
    CHECK(unreadable.terminal.ok == 0);
    CHECK(strstr(unreadable.terminal.detail, "locked") != NULL);
    CHECK(!fake_fs_exists("ux0:data/locked.zip"));
    CHECK(!fake_fs_exists("ux0:data/locked.zip.vftp.part"));

    archive_harness_free(&harness);
}

/* R17: a source whose size changes after the entry-time stat fails. The fake
 * filesystem completes a small file in one step, so the step after the entry
 * start is the point where the source is swapped. */
static void test_create_size_change(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;

    static unsigned char big[12288];
    static unsigned char bigger[16384];
    memset(big, 'A', sizeof(big));
    memset(bigger, 'B', sizeof(bigger));
    fake_fs_seed_file("ux0:data/big.bin", big, sizeof(big));

    const char *sources[] = {"ux0:data/big.bin"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);

    /* PREFLIGHT opens the temp; the next step stats the source and opens it. */
    worker_step(harness.worker);
    CHECK(fake_fs_exists("ux0:data/big.zip.vftp.part"));
    worker_step(harness.worker);
    fake_fs_seed_file("ux0:data/big.bin", bigger, sizeof(bigger));

    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "big.bin") != NULL);
    CHECK(strstr(outcome.terminal.detail, "SIZE CHANGED") != NULL);
    CHECK(!fake_fs_exists("ux0:data/big.zip"));
    CHECK(!fake_fs_exists("ux0:data/big.zip.vftp.part"));

    /* A change between the begin stat and the entry start is still a change
     * during the job; the begin size is the root's baseline. */
    static unsigned char root_a[100];
    static unsigned char root_b[200];
    memset(root_a, 'F', sizeof(root_a));
    memset(root_b, 'G', sizeof(root_b));
    fake_fs_seed_file("ux0:data/root.bin", root_a, sizeof(root_a));
    const char *root_sources[] = {"ux0:data/root.bin"};
    CHECK(create_begin(&harness, "ux0:data", root_sources, 1, NULL) == 1);
    fake_fs_seed_file("ux0:data/root.bin", root_b, sizeof(root_b));
    CreateOutcome root = create_finish(&harness, 2000);
    CHECK(root.terminal_seen);
    CHECK(root.terminal.ok == 0);
    CHECK(strstr(root.terminal.detail, "root.bin") != NULL);
    CHECK(strstr(root.terminal.detail, "SIZE CHANGED") != NULL);
    CHECK(!fake_fs_exists("ux0:data/root.zip"));
    CHECK(!fake_fs_exists("ux0:data/root.zip.vftp.part"));

    /* The documented limit: a same-size content change is invisible because
     * the Vita stat reports no mtime (D48). The job succeeds and stores the
     * bytes it read. */
    static unsigned char same[12288];
    memset(same, 'D', sizeof(same));
    fake_fs_seed_file("ux0:data/same.bin", big, sizeof(big));
    const char *same_sources[] = {"ux0:data/same.bin"};
    CHECK(create_begin(&harness, "ux0:data", same_sources, 1, NULL) == 1);
    worker_step(harness.worker);
    worker_step(harness.worker);
    fake_fs_seed_file("ux0:data/same.bin", same, sizeof(same));
    CreateOutcome hidden = create_finish(&harness, 2000);
    CHECK(hidden.terminal_seen);
    CHECK(hidden.terminal.ok == 1);
    CHECK(create_zip_method("ux0:data/same.zip") == 8);
    CHECK(archive_begin(&harness, "ux0:data/same.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome same_extract = archive_finish(&harness, 2000);
    CHECK(same_extract.seen);
    CHECK(same_extract.terminal.ok == 1);
    unsigned char got[16384];
    size_t got_len =
        fake_fs_read_file("ux0:data/same/same.bin", got, sizeof(got));
    CHECK(got_len == sizeof(same));
    CHECK(got_len > 0 && got[0] == 'D' && got[got_len - 1] == 'D');

    archive_harness_free(&harness);
}

/* R18: a close failure invalidates the output and removes the temp; no target
 * is published. The source is closed before the commit, so the one close the
 * fake refuses is the temp's. */
static void test_create_close_failure(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_seed_file("ux0:data/close.txt", "close\n", 6);

    const char *sources[] = {"ux0:data/close.txt"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);

    worker_step(harness.worker); /* preflight: temp and writer */
    worker_step(harness.worker); /* entry start: stat and open */
    worker_step(harness.worker); /* read, entry end, source close */
    fake_fs_fail_op(FAKE_FS_OP_CLOSE, FS_IO);

    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "CLOSE FAILED") != NULL);
    CHECK(!fake_fs_exists("ux0:data/close.zip"));
    CHECK(!fake_fs_exists("ux0:data/close.zip.vftp.part"));
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);

    archive_harness_free(&harness);
}

/* R19: a cancel removes the temp and leaves the old target untouched. */
static void test_create_cancel(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;

    static unsigned char big[12288];
    memset(big, 'C', sizeof(big));
    fake_fs_seed_file("ux0:data/big.bin", big, sizeof(big));
    fake_fs_seed_file("ux0:data/big.zip", "OLD ARCHIVE", 11);

    const char *sources[] = {"ux0:data/big.bin"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    HandoffConfirm confirm;
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);

    worker_step(harness.worker);
    CHECK(fake_fs_exists("ux0:data/big.zip.vftp.part"));
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(harness.handoff, &cancel) == 1);

    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.kind == HANDOFF_EVT_TRANSFER_CANCELLED);
    CHECK(outcome.terminal.ok == 0);
    CHECK(outcome.terminal.batch_cancelled == 1);
    CHECK(content_is("ux0:data/big.zip", "OLD ARCHIVE"));
    CHECK(!fake_fs_exists("ux0:data/big.zip.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/big.zip.vftp.old"));
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_NONE);

    archive_harness_free(&harness);
}

/* R10/R22-R24: a creation asks no password question and writes an unprotected
 * ZIP. The host-only `passphrase` hook still reaches AES-256 and the session
 * remembers it, so extraction opens without a prompt. */
static void test_create_password(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    fake_fs_seed_file("ux0:data/secret.txt", "secret\n", 7);

    const char *sources[] = {"ux0:data/secret.txt"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, "vitaftpshell") == 1);
    CreateOutcome aes = create_finish(&harness, 2000);
    CHECK(aes.started_seen);
    CHECK(aes.terminal_seen);
    CHECK(aes.terminal.ok == 1);
    CHECK(create_zip_method("ux0:data/secret.zip") == 99);
    CHECK(create_zip_aes_strength("ux0:data/secret.zip") == 3);

    char remembered[WORKER_PASSWORD_MAX + 1];
    CHECK(worker_password_lookup(harness.worker, "ux0:data/secret.zip",
                                 remembered, sizeof(remembered)) == 1);
    CHECK(strcmp(remembered, "vitaftpshell") == 0);

    CHECK(archive_begin(&harness, "ux0:data/secret.zip", 1, -1, 0, NULL) == 1);
    ArchiveOutcome extracted = archive_finish(&harness, 2000);
    CHECK(extracted.seen);
    CHECK(extracted.terminal.ok == 1);
    CHECK(content_is("ux0:data/secret/secret.txt", "secret\n"));
    CHECK(!log_has("vitaftpshell"));

    /* R24: an unprotected REPLACE clears the stale value, so the next open
     * does not try the old password on the new archive. */
    HandoffConfirm confirm;
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    memset(&confirm, 0, sizeof(confirm));
    CHECK(archive_wait_confirm(&harness, &confirm, 100) == 1);
    CHECK(confirm.kind == UI_CONFIRM_ARCHIVE_TARGET);
    archive_answer(&harness, &confirm, UI_CHOICE_OVERWRITE);
    /* U7/R10: the overwrite answer is the last question. */
    CHECK(create_no_card(&harness, 2000) == 1);
    CreateOutcome replaced = create_finish(&harness, 2000);
    CHECK(replaced.terminal_seen);
    CHECK(replaced.terminal.ok == 1);
    CHECK(create_zip_method("ux0:data/secret.zip") == 8);
    CHECK(worker_password_lookup(harness.worker, "ux0:data/secret.zip",
                                 remembered, sizeof(remembered)) == 0);

    /* R10/AE7: a free target writes the unprotected archive with no card at
     * all. The console has no password answer, so the `passphrase` hook above
     * is the only way to a protected ZIP and the only test of it. */
    fake_fs_seed_file("ux0:data/plain.txt", "plain\n", 6);
    const char *plain[] = {"ux0:data/plain.txt"};
    CHECK(create_begin(&harness, "ux0:data", plain, 1, NULL) == 1);
    CHECK(handoff_confirm_take(harness.handoff, &confirm) == 0);
    CreateOutcome plain_zip = create_finish(&harness, 2000);
    CHECK(plain_zip.started_seen);
    CHECK(plain_zip.terminal_seen);
    CHECK(plain_zip.terminal.ok == 1);
    CHECK(create_zip_method("ux0:data/plain.zip") == 8);
    CHECK(!fake_fs_exists("ux0:data/plain.zip.vftp.part"));

    archive_harness_free(&harness);
}

/* R19/R29: a shutdown while the creation job owns the lane still removes its
 * temp and releases the handles. */
static void test_create_destroy_mid_job(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;

    static unsigned char big[12288];
    memset(big, 'E', sizeof(big));
    fake_fs_seed_file("ux0:data/big.bin", big, sizeof(big));

    const char *sources[] = {"ux0:data/big.bin"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, "vitaftpshell") == 1);
    CHECK(worker_local_kind(harness.worker) == LOCAL_JOB_COMPRESS);
    worker_step(harness.worker);
    CHECK(fake_fs_exists("ux0:data/big.zip.vftp.part"));

    archive_harness_free(&harness);
    CHECK(!fake_fs_exists("ux0:data/big.zip"));
    CHECK(!fake_fs_exists("ux0:data/big.zip.vftp.part"));
}

/* R20: a known shortfall refuses before the temp is opened. */
static void test_create_space(void)
{
    ArchiveHarness harness;
    memset(&harness, 0, sizeof(harness));
    if (!create_harness_start(&harness))
        return;
    static unsigned char bytes[8192];
    memset(bytes, 'S', sizeof(bytes));
    fake_fs_seed_file("ux0:data/big.bin", bytes, sizeof(bytes));
    fake_fs_set_free("ux0", 1024, 1);

    const char *sources[] = {"ux0:data/big.bin"};
    CHECK(create_begin(&harness, "ux0:data", sources, 1, NULL) == 1);
    CreateOutcome outcome = create_finish(&harness, 2000);
    CHECK(outcome.terminal_seen);
    CHECK(outcome.terminal.ok == 0);
    CHECK(strstr(outcome.terminal.detail, "NOT ENOUGH SPACE") != NULL);
    CHECK(!fake_fs_exists("ux0:data/big.zip"));
    CHECK(!fake_fs_exists("ux0:data/big.zip.vftp.part"));

    archive_harness_free(&harness);
}

/* --- U11: the password card through the real app ------------------------ */

static void app_seed_archive(const char *fixture, const char *path)
{
    unsigned char bytes[16384];
    size_t len = load_archive_fixture(fixture, bytes, sizeof(bytes));
    CHECK(len > 0);
    if (len > 0)
        fake_fs_seed_file(path, bytes, len);
}

static void app_select_local(App *app, const char *name)
{
    UiPaneState *pane = &app_state(app)->panes[UI_PANE_LOCAL];
    for (int i = 0; i < pane->row_count; ++i) {
        if (strcmp(pane->rows[i].name, name) == 0) {
            pane->selected = i;
            return;
        }
    }
    CHECK(0 && "row missing");
}

static int app_wait_screen(App *app, UiScreen screen, int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        (void)app_tick(app);
        if (app_state(app)->screen == screen)
            return 1;
    }
    return app_state(app)->screen == screen;
}

static int app_wait_password_error(App *app, const char *error, int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        (void)app_tick(app);
        if (app_state(app)->screen == UI_SCREEN_PASSWORD &&
            strcmp(app_state(app)->password.error, error) == 0)
            return 1;
    }
    return 0;
}

static void app_actions_choose(App *app, UiAction action)
{
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    for (int guard = 0;
         guard < 16 && app_state(app)->actions.selected != (int)action;
         ++guard)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == (int)action);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
}

static void app_begin_extract(App *app)
{
    app_select_local(app, "zipcrypto.zip");
    app_actions_choose(app, UI_ACTION_EXTRACT);
}

static void app_begin_preview(App *app)
{
    app_select_local(app, "zipcrypto.zip");
    app_actions_choose(app, UI_ACTION_PREVIEW);
}

static int handoff_has_text(const Handoff *handoff, const char *needle)
{
    for (int i = 0; i < HANDOFF_CMD_CAP; ++i) {
        if (strstr(handoff->commands[i].command.text, needle) != NULL ||
            strstr(handoff->commands[i].command.title, needle) != NULL)
            return 1;
    }
    return 0;
}

static void remove_extracted_tree(void)
{
    FsPort *fs = fake_fs_port();
    (void)fs->remove(fs->ctx, "ux0:data/zipcrypto/secret.txt");
    (void)fs->remove(fs->ctx, "ux0:data/zipcrypto/skipped.txt");
    (void)fs->rmdir(fs->ctx, "ux0:data/zipcrypto");
}

/* R25/R26: the extraction pauses on an encrypted entry, Circle cancels with
 * no wrapper, a wrong value reopens WRONG PASSWORD, and a correct one is
 * remembered and reused. The passphrase never reaches the log or a command
 * title, and the consumed slots are zeroed. */
static void test_password_extraction_flow(void)
{
    CHECK(UI_PASSWORD_MAX == WORKER_PASSWORD_MAX);
    App *app = make_app();
    app_seed_archive("zipcrypto.zip", "ux0:data/zipcrypto.zip");
    open_view_path(app, UI_PANE_LOCAL, "ux0:data");

    app_begin_extract(app);
    CHECK(app_wait_screen(app, UI_SCREEN_PASSWORD, 300));
    CHECK(app_state(app)->password.token != 0);
    CHECK(app_state(app)->password.origin == UI_PASSWORD_ORIGIN_EXTRACT);
    CHECK(app_state(app)->password.remote == 0);
    CHECK(strcmp(app_state(app)->password.archive, "zipcrypto.zip") == 0);
    CHECK(strcmp(app_state(app)->password.error, "PASSWORD REQUIRED") == 0);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    CHECK(worker_local_kind(app_worker(app)) == LOCAL_JOB_EXTRACT);

    /* Circle cancels; the dock keeps the required word and no wrapper or
     * partial tree exists. */
    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(strcmp(app_state(app)->status, "PASSWORD REQUIRED") == 0);
    pump(app, NULL, 40);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    CHECK(worker_local_kind(app_worker(app)) == LOCAL_JOB_NONE);

    /* An unavailable IME leaves the card and starts nothing. */
    app_begin_extract(app);
    CHECK(app_wait_screen(app, UI_SCREEN_PASSWORD, 300));
    fake_ime_queue_unavailable();
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 20);
    CHECK(app_state(app)->screen == UI_SCREEN_PASSWORD);
    CHECK(strcmp(app_state(app)->password.error, "TEXT ENTRY UNAVAILABLE") ==
          0);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    press(app, INPUT_BIT(INPUT_CIRCLE));
    pump(app, NULL, 40);
    CHECK(worker_local_kind(app_worker(app)) == LOCAL_JOB_NONE);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));

    /* A wrong value clears the memory and reopens the card. */
    app_begin_extract(app);
    CHECK(app_wait_screen(app, UI_SCREEN_PASSWORD, 300));
    fake_ime_queue_text("SENTINEL-WRONG-42");
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_wait_password_error(app, "WRONG PASSWORD", 300));
    CHECK(app_state(app)->password.value[0] == '\0');
    CHECK(app_state(app)->password.len == 0);
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    CHECK(!log_has("SENTINEL-WRONG-42"));
    CHECK(!handoff_has_text(app_handoff(app), "SENTINEL-WRONG-42"));
    {
        char probe[WORKER_PASSWORD_MAX + 1];
        CHECK(worker_password_lookup(app_worker(app),
                                     "ux0:data/zipcrypto.zip", probe,
                                     sizeof(probe)) == 0);
    }

    /* The right value extracts, remembers, and never appears in the log. */
    fake_ime_queue_text("vitaftpshell");
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 300 && !fake_fs_exists("ux0:data/zipcrypto/secret.txt");
         ++i)
        (void)app_tick(app);
    CHECK(content_is("ux0:data/zipcrypto/secret.txt",
                     "aes secret payload\n"));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->password.value[0] == '\0');
    CHECK(!log_has("vitaftpshell"));
    CHECK(!handoff_has_text(app_handoff(app), "vitaftpshell"));
    char remembered[WORKER_PASSWORD_MAX + 1];
    CHECK(worker_password_lookup(app_worker(app), "ux0:data/zipcrypto.zip",
                                 remembered, sizeof(remembered)) == 1);
    CHECK(strcmp(remembered, "vitaftpshell") == 0);

    /* The remembered value is reused: no prompt on the next read. */
    remove_extracted_tree();
    app_begin_extract(app);
    int prompted = 0;
    for (int i = 0; i < 300 && !fake_fs_exists("ux0:data/zipcrypto/secret.txt");
         ++i) {
        (void)app_tick(app);
        if (app_state(app)->screen == UI_SCREEN_PASSWORD)
            prompted = 1;
    }
    CHECK(prompted == 0);
    CHECK(content_is("ux0:data/zipcrypto/secret.txt",
                     "aes secret payload\n"));

    /* A remembered value the reader rejects is cleared and reopens the card
     * with WRONG PASSWORD instead of failing the read silently. */
    worker_password_remember(app_worker(app), "ux0:data/zipcrypto.zip",
                             "bogus", 5);
    remove_extracted_tree();
    app_begin_extract(app);
    CHECK(app_wait_password_error(app, "WRONG PASSWORD", 300));
    {
        char probe[WORKER_PASSWORD_MAX + 1];
        CHECK(worker_password_lookup(app_worker(app),
                                     "ux0:data/zipcrypto.zip", probe,
                                     sizeof(probe)) == 0);
    }
    CHECK(!fake_fs_exists("ux0:data/zipcrypto"));
    press(app, INPUT_BIT(INPUT_CIRCLE));
    pump(app, NULL, 40);
    CHECK(worker_local_kind(app_worker(app)) == LOCAL_JOB_NONE);

    app_destroy(app);
}

/* R25/R27: a preview entry pauses on the same card, keeps the preview behind
 * it, resumes on the value, and a cancel leaves the required word on the
 * card. */
static void test_password_preview_flow(void)
{
    App *app = make_app();
    app_seed_archive("zipcrypto.zip", "ux0:data/zipcrypto.zip");
    open_view_path(app, UI_PANE_LOCAL, "ux0:data");

    app_begin_preview(app);
    for (int i = 0; i < 300; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT)
            break;
    }
    CHECK(app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT);
    CHECK(app_state(app)->preview.payload.entry_count >= 1);

    /* Cross on the encrypted entry asks for the value while the card stays
     * behind the prompt. */
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_wait_screen(app, UI_SCREEN_PASSWORD, 300));
    CHECK(app_state(app)->password.origin == UI_PASSWORD_ORIGIN_PREVIEW);
    CHECK(app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT);

    /* Circle cancels; the preview card stays open with the required word. */
    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    pump(app, NULL, 40);
    CHECK(app_state(app)->preview.state == UI_PREVIEW_FAILURE);
    CHECK(strcmp(app_state(app)->preview.reason, "PASSWORD REQUIRED") == 0);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    pump(app, NULL, 10);
    CHECK(app_state(app)->preview.state == UI_PREVIEW_CLOSED);

    /* Wrong then right: the entry body is the decrypted text. */
    app_begin_preview(app);
    for (int i = 0; i < 300; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT)
            break;
    }
    CHECK(app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_wait_screen(app, UI_SCREEN_PASSWORD, 300));
    fake_ime_queue_text("SENTINEL-PREVIEW-WRONG");
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_wait_password_error(app, "WRONG PASSWORD", 300));
    CHECK(!log_has("SENTINEL-PREVIEW-WRONG"));
    CHECK(!handoff_has_text(app_handoff(app), "SENTINEL-PREVIEW-WRONG"));

    fake_ime_queue_text("vitaftpshell");
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 300; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ENTRY)
            break;
    }
    CHECK(app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ENTRY);
    CHECK(app_state(app)->preview.payload.data != NULL);
    CHECK(app_state(app)->preview.payload.len > 0);
    if (app_state(app)->preview.payload.data != NULL) {
        char body[128];
        size_t n = app_state(app)->preview.payload.len;
        if (n >= sizeof(body))
            n = sizeof(body) - 1;
        memcpy(body, app_state(app)->preview.payload.data, n);
        body[n] = '\0';
        /* The decoder wraps at the card width; the wrap may drop the space
         * between two words, so the payload's own word is the assertion. */
        CHECK(strstr(body, "payload") != NULL);
    }
    CHECK(!log_has("vitaftpshell"));

    app_destroy(app);
}

/* D123: an AES ZIP may decrypt on the host libarchive (CommonCrypto) even
 * though the VitaSDK build cannot. The invariant the suite can prove on both
 * is that the prompt opens once and the job ends visibly; it never loops the
 * prompt. A console run is the evidence for the unsupported word. */
static void test_password_aes_one_prompt(void)
{
    App *app = make_app();
    app_seed_archive("aes256.zip", "ux0:data/aes256.zip");
    open_view_path(app, UI_PANE_LOCAL, "ux0:data");

    app_select_local(app, "aes256.zip");
    app_actions_choose(app, UI_ACTION_EXTRACT);
    CHECK(app_wait_screen(app, UI_SCREEN_PASSWORD, 300));
    fake_ime_queue_text("vitaftpshell");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 300);
    CHECK(app_state(app)->screen != UI_SCREEN_PASSWORD);
    CHECK(worker_local_kind(app_worker(app)) == LOCAL_JOB_NONE);
    if (app_state(app)->local_dock.state == UI_DOCK_FAILED) {
        CHECK(strstr(app_state(app)->local_dock.message, "UNSUPPORTED") !=
              NULL);
        CHECK(!fake_fs_exists("ux0:data/aes256"));
    } else {
        /* Host AES round-trip: the read completed and never re-prompted. */
        CHECK(content_is("ux0:data/aes256/secret.txt",
                         "aes secret payload\n"));
    }

    app_destroy(app);
}

/* R27/D123: an encrypted 7z is a format this build cannot decrypt. It refuses
 * with the visible unsupported word and never opens the password card. */
static void test_password_7z_refused(void)
{
    App *app = make_app();
    app_seed_archive("encrypted.7z", "ux0:data/encrypted.7z");
    open_view_path(app, UI_PANE_LOCAL, "ux0:data");

    app_select_local(app, "encrypted.7z");
    app_actions_choose(app, UI_ACTION_EXTRACT);
    pump(app, NULL, 300);
    CHECK(app_state(app)->screen != UI_SCREEN_PASSWORD);
    CHECK(app_state(app)->local_dock.state == UI_DOCK_FAILED);
    CHECK(strstr(app_state(app)->local_dock.message, "UNSUPPORTED") != NULL);
    CHECK(!fake_fs_exists("ux0:data/encrypted"));

    /* The preview card refuses the same entry without a card. */
    app_select_local(app, "encrypted.7z");
    app_actions_choose(app, UI_ACTION_PREVIEW);
    pump(app, NULL, 300);
    if (app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT) {
        press(app, INPUT_BIT(INPUT_CROSS));
        pump(app, NULL, 300);
    }
    CHECK(app_state(app)->screen != UI_SCREEN_PASSWORD);
    CHECK(app_state(app)->preview.state == UI_PREVIEW_FAILURE);
    /* D123 accepts either visible word: the job reader maps the unsupported
     * encryption result to ENCRYPTION UNAVAILABLE, while a container that
     * cannot even open names ENCRYPTED - UNSUPPORTED. */
    CHECK(strstr(app_state(app)->preview.reason, "UNSUPPORTED") != NULL ||
          strcmp(app_state(app)->preview.reason,
                 "ENCRYPTION UNAVAILABLE") == 0);

    app_destroy(app);
}

/* D127: the app initializes SceShellUtil events once before the worker can
 * take a hold. On b123 the adapter locked without this setup, so the lock was
 * inert and the power button suspended the whole process. */
static void test_power_init_on_start(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    CHECK(fake_power_inits() == 1);

    app_destroy(app);
}

/* D127: a refused shell-event setup disables the hold but must leave a
 * session-log fact; the auto-suspend tick still runs. */
static void test_power_init_failure_log(void)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_power_set_init_ok(0);

    App *app = start_app();
    if (app == NULL)
        return;

    CHECK(fake_power_inits() == 1);
    int logged = 0;
    for (unsigned i = 0; i < fake_log_count(); ++i) {
        if (strstr(fake_log_line(i), "power: shell events unavailable") != NULL)
            logged = 1;
    }
    CHECK(logged);
    CHECK(!fake_power_held());

    app_destroy(app);
}

/* U10/R13: a 550 refused delete on a folder with known facts clears the
 * delete bit and re-gates the row; a 552/553 would stay unknown. */
static void test_refused_write_stamp(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);
    /* Let the probe establish the worker's facts, then leave the ledger. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0; i < 160; ++i) {
        (void)app_tick(app);
        fake_peer_serve(peer);
        if (app_state(app)->panes[UI_PANE_REMOTE].perm_known)
            break;
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].perm_known == 1);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    fake_peer_set_delete_fail(peer, "/TEST.BIN");

    select_view_named(app, UI_PANE_REMOTE, "TEST.BIN");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    for (int i = 0;
         i < 12 && app_state(app)->actions.selected != UI_ACTION_DELETE; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DELETE);
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_CONFIRM);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 80);

    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           LISTING_PERM_DELETE) == 0);
    CHECK((app_state(app)->panes[UI_PANE_REMOTE].perm_mask &
           (LISTING_PERM_WRITE | LISTING_PERM_CREATE)) != 0);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->screen == UI_SCREEN_ACTIONS);
    CHECK(app_state(app)->actions.enabled[UI_ACTION_DELETE] == 0);
    CHECK(strcmp(app_state(app)->actions.reason[UI_ACTION_DELETE],
                 "READ ONLY") == 0);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* U11/R14: a bind failure keeps the red line and focuses the port; a
 * successful start clears it. */
static void test_server_bind_failure(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, PEER_ADDR, 0);
    fake_net_fail_listen_port(1337, 1);
    press(app, INPUT_BIT(INPUT_START));
    CHECK(app_state(app)->screen == UI_SCREEN_SERVER);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 100 && app_state(app)->server.error[0] == '\0'; ++i)
        (void)app_tick(app);
    CHECK(app_state(app)->server.run == UI_SERVER_OFF);
    CHECK(strstr(app_state(app)->server.error, "BUSY") != NULL);
    CHECK(app_state(app)->server.focus_start == 0);

    fake_net_fail_listen_port(1337, 0);
    press(app, INPUT_BIT(INPUT_UP)); /* the port focus is now on START */
    CHECK(app_state(app)->server.focus_start == 1);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < 100 && app_state(app)->server.run != UI_SERVER_ON; ++i)
        (void)app_tick(app);
    CHECK(app_state(app)->server.run == UI_SERVER_ON);
    CHECK(app_state(app)->server.error[0] == '\0');

    app_destroy(app);
}

/* U11/R45-R48: the server is a holder too, and its stop keeps the hold until
 * the machine reports OFF. */
static void test_power_hold_server(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_START_SERVER;
    CHECK(handoff_command_push(app_handoff(app), &command));

    for (int i = 0; i < 100 && !fake_power_held(); ++i)
        (void)app_tick(app);
    CHECK(fake_power_held());

    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_STOP_SERVER;
    CHECK(handoff_command_push(app_handoff(app), &command));
    for (int i = 0; i < 100 && fake_power_held(); ++i)
        (void)app_tick(app);
    CHECK(!fake_power_held());

    app_destroy(app);
}

/* U11/R46: the install terminal does not release while the server still
 * holds; the server stop is the last release. */
static void test_power_hold_shared(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    UiCommand command;
    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_START_SERVER;
    CHECK(handoff_command_push(app_handoff(app), &command));
    for (int i = 0; i < 100 && !fake_power_held(); ++i)
        (void)app_tick(app);
    CHECK(fake_power_held());

    unsigned char vpk[256 * 1024];
    size_t vpk_len = load_archive_fixture("install/sample.vpk", vpk,
                                          sizeof(vpk));
    CHECK(vpk_len > 0);
    fake_fs_seed_file("ux0:data/sample.vpk", vpk, vpk_len);
    InstallInfo info;
    char reason[160];
    reason[0] = '\0';
    CHECK(worker_install_preflight(app_worker(app), "ux0:data/sample.vpk",
                                   &info, reason, sizeof(reason)) == 1);
    const char *paths[1] = {"ux0:data/sample.vpk"};
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.count = 1;
    request.paths = paths;
    request.confirmed = &info;
    CHECK(worker_install_begin(app_worker(app), &request) == 1);

    for (int i = 0; i < 400 && worker_install_active(app_worker(app)); ++i) {
        PromoterPort *promoter = fake_promoter_port();
        if (promoter->state(promoter->ctx) == PROMOTER_RUNNING)
            fake_promoter_finish(0);
        (void)app_tick(app);
    }
    CHECK(!worker_install_active(app_worker(app)));
    CHECK(fake_power_held());

    memset(&command, 0, sizeof(command));
    command.type = UI_CMD_STOP_SERVER;
    CHECK(handoff_command_push(app_handoff(app), &command));
    for (int i = 0; i < 100 && fake_power_held(); ++i)
        (void)app_tick(app);
    CHECK(!fake_power_held());

    app_destroy(app);
}

/* U11/R45-R51: one hold covers the install and the server, the main loop
 * renews the tick, and the last holder releases. */
static void test_power_hold_install(void)
{
    App *app = make_app();
    if (app == NULL)
        return;

    unsigned char vpk[256 * 1024];
    size_t vpk_len = load_archive_fixture("install/sample.vpk", vpk,
                                          sizeof(vpk));
    CHECK(vpk_len > 0);
    fake_fs_seed_file("ux0:data/sample.vpk", vpk, vpk_len);

    InstallInfo info;
    char reason[160];
    reason[0] = '\0';
    CHECK(worker_install_preflight(app_worker(app), "ux0:data/sample.vpk",
                                   &info, reason, sizeof(reason)) == 1);

    const char *paths[1] = {"ux0:data/sample.vpk"};
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.count = 1;
    request.paths = paths;
    request.confirmed = &info;
    CHECK(worker_install_begin(app_worker(app), &request) == 1);

    (void)app_tick(app);
    CHECK(fake_power_held());
    unsigned ticks = fake_power_ticks();
    fake_clock_advance(APP_POWER_TICK_MS);
    (void)app_tick(app);
    CHECK(fake_power_ticks() == ticks + 1);
    fake_clock_advance(APP_POWER_TICK_MS / 2);
    (void)app_tick(app);
    CHECK(fake_power_ticks() == ticks + 1);
    fake_clock_advance(APP_POWER_TICK_MS / 2);
    (void)app_tick(app);
    CHECK(fake_power_ticks() == ticks + 2);

    /* Finish the promote, then let the terminal land. */
    for (int i = 0; i < 400 && worker_install_active(app_worker(app)); ++i) {
        PromoterPort *promoter = fake_promoter_port();
        if (promoter->state(promoter->ctx) == PROMOTER_RUNNING)
            fake_promoter_finish(0);
        (void)app_tick(app);
    }
    CHECK(!worker_install_active(app_worker(app)));
    CHECK(!fake_power_held());

    app_destroy(app);
}

/* --- U4: the local text editor job -------------------------------------- */

static void te_push(App *app, UiCommandType type, const char *path, int index,
                    int value, const char *text)
{
    UiCommand c;
    memset(&c, 0, sizeof(c));
    c.type = type;
    c.pane = UI_PANE_LOCAL;
    c.index = index;
    c.value = value;
    if (path != NULL)
        snprintf(c.path, sizeof(c.path), "%s", path);
    if (text != NULL)
        snprintf(c.text, sizeof(c.text), "%s", text);
    CHECK(handoff_command_push(app_handoff(app), &c) == 1);
}

static void te_ticks(App *app, int count)
{
    for (int i = 0; i < count; ++i)
        worker_step(app_worker(app));
}

static int te_wait(App *app, UiTextEditorState want, HandoffTextEditor *out,
                   int max)
{
    for (int i = 0; i < max; ++i) {
        worker_step(app_worker(app));
        if (handoff_texteditor_adopt(app_handoff(app), out) &&
            out->state == want) {
            handoff_texteditor_release(app_handoff(app));
            return 1;
        }
        handoff_texteditor_release(app_handoff(app));
    }
    return 0;
}

static int te_wait_saved(App *app, HandoffTextEditor *out, int max)
{
    for (int i = 0; i < max; ++i) {
        worker_step(app_worker(app));
        if (handoff_texteditor_adopt(app_handoff(app), out) &&
            out->state == UI_TEXTEDITOR_OPEN &&
            out->save == UI_TEXTEDITOR_SAVE_SAVED) {
            handoff_texteditor_release(app_handoff(app));
            return 1;
        }
        handoff_texteditor_release(app_handoff(app));
    }
    return 0;
}

static int te_wait_prompt(App *app, UiTextEditorPrompt prompt,
                          HandoffTextEditor *out, int max)
{
    for (int i = 0; i < max; ++i) {
        worker_step(app_worker(app));
        if (handoff_texteditor_adopt(app_handoff(app), out) &&
            out->prompt == prompt) {
            handoff_texteditor_release(app_handoff(app));
            return 1;
        }
        handoff_texteditor_release(app_handoff(app));
    }
    return 0;
}

static int te_has_error(App *app, const char *text)
{
    HandoffEvent event;
    int found = 0;
    while (handoff_event_pop(app_handoff(app), &event)) {
        if (event.kind == HANDOFF_EVT_ERROR &&
            strcmp(event.detail, text) == 0)
            found = 1;
    }
    return found;
}

static void test_texteditor_local(void)
{
    App *app = make_app_ex("ux0:data/note.txt", "one\ntwo\n", "ux0:data",
                           "ur0:tai/config.txt", "sys\n");
    CHECK(app != NULL);
    if (app == NULL)
        return;

    HandoffTextEditor ed;

    /* Open, edit, find, replace, save. */
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ux0:data/note.txt", 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 50));
    CHECK(worker_texteditor_active(app_worker(app)));
    CHECK(ed.line_count == 2);
    CHECK(ed.dirty == 0);
    CHECK(ed.cursor_line == 0);
    CHECK(strcmp(ed.lines[0].text, "one") == 0);

    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "ONE");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.dirty == 1);
    CHECK(strcmp(ed.lines[0].text, "ONE") == 0);

    te_push(app, UI_CMD_TEXTEDIT_FIND, NULL, 0, 0, "two");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.cursor_line == 1);
    CHECK(ed.cursor_column == 0);

    te_push(app, UI_CMD_TEXTEDIT_REPLACE, NULL, 0, 0, "TWO");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(strcmp(ed.lines[1].text, "TWO") == 0);

    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(ed.dirty == 0);
    {
        char body[64];
        size_t n = fake_fs_read_file("ux0:data/note.txt", body, sizeof(body));
        CHECK(n == 8);
        CHECK(memcmp(body, "ONE\nTWO\n", 8) == 0);
    }

    /* R30: a text change pushed after the save stream starts is refused,
     * so the file keeps the bytes the save captured and the change is not
     * reported saved. The stream starts at the transfer-started event. */
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 1, 0, "TWO2");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.dirty == 1);
    {
        HandoffEvent stale;
        while (handoff_event_pop(app_handoff(app), &stale)) {
        }
    }
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    {
        int started = 0;
        for (int i = 0; i < 20 && !started; ++i) {
            HandoffEvent ev;
            worker_step(app_worker(app));
            while (handoff_event_pop(app_handoff(app), &ev)) {
                if (ev.kind == HANDOFF_EVT_TRANSFER_STARTED)
                    started = 1;
            }
        }
        CHECK(started);
    }
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "RACE");
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(!ed.dirty);
    CHECK(strcmp(ed.lines[0].text, "ONE") == 0);
    CHECK(strcmp(ed.lines[1].text, "TWO2") == 0);
    {
        char body[64];
        size_t n = fake_fs_read_file("ux0:data/note.txt", body, sizeof(body));
        CHECK(n == 9);
        CHECK(memcmp(body, "ONE\nTWO2\n", 9) == 0);
    }

    /* Cursor and pan are separate from the buffer. */
    te_push(app, UI_CMD_TEXTEDIT_CURSOR, NULL, 1, 0, NULL);
    te_push(app, UI_CMD_TEXTEDIT_PAN, NULL, 1, 2, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.cursor_line == 1);
    CHECK(ed.first_line == 1);
    CHECK(ed.horizontal == 2);

    /* A local UNSAFE path gets its pre-edit copy at the first save. */
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ur0:tai/config.txt", 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 50));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "changed");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait_saved(app, &ed, 60));
    {
        char body[32];
        size_t n = fake_fs_read_file("ur0:tai/config.txt.vtps.bkp", body,
                                     sizeof(body));
        CHECK(n == 4);
        CHECK(memcmp(body, "sys\n", 4) == 0);
    }

    /* A second save in the same session keeps the first opening bytes. */
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "changed2");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait_saved(app, &ed, 60));
    {
        char body[32];
        size_t n = fake_fs_read_file("ur0:tai/config.txt.vtps.bkp", body,
                                     sizeof(body));
        CHECK(n == 4);
        CHECK(memcmp(body, "sys\n", 4) == 0);
    }

    /* A new session replaces the backup with that session's opening bytes. */
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ur0:tai/config.txt", 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 50));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "next");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait_saved(app, &ed, 60));
    {
        char body[32];
        size_t n = fake_fs_read_file("ur0:tai/config.txt.vtps.bkp", body,
                                     sizeof(body));
        CHECK(n == 9);
        CHECK(memcmp(body, "changed2\n", 9) == 0);
    }
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* A changed target asks before overwrite; the second SAVE accepts. */
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ux0:data/note.txt", 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 50));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "LOCAL");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    fake_fs_seed_file("ux0:data/note.txt", "external\n", 9);
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait_prompt(app, UI_TEXTEDITOR_PROMPT_FILE_CHANGED, &ed, 60));
    CHECK(ed.dirty == 1);
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 1, NULL);
    CHECK(te_wait_saved(app, &ed, 60));
    {
        char body[64];
        size_t n = fake_fs_read_file("ux0:data/note.txt", body, sizeof(body));
        CHECK(n == 11);
        CHECK(memcmp(body, "LOCAL\nTWO2\n", 11) == 0);
    }
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* Refusals stay on the origin: no editor job is created. */
    fake_fs_seed_file("ur0:tai/boot_config.txt", "x", 1);
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ur0:tai/boot_config.txt", 0, 0, NULL);
    te_ticks(app, 3);
    CHECK(!worker_texteditor_active(app_worker(app)));
    CHECK(te_has_error(app, "BOOT CONFIG DENIED"));

    {
        static const char binary[] = "a\0b";
        fake_fs_seed_file("ux0:data/bin.dat", binary, sizeof(binary) - 1);
    }
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ux0:data/bin.dat", 0, 0, NULL);
    te_ticks(app, 5);
    CHECK(!worker_texteditor_active(app_worker(app)));
    CHECK(te_has_error(app, "NOT A TEXT FILE"));

    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ux0:data/missing.txt", 0, 0, NULL);
    te_ticks(app, 3);
    CHECK(!worker_texteditor_active(app_worker(app)));
    CHECK(te_has_error(app, "NOT FOUND"));

    /* A line over the IME unit cap opens with the flag set; a line over the
     * carrier has no seed. */
    {
        char long_line[7001];
        memset(long_line, 'a', sizeof(long_line));
        long_line[sizeof(long_line) - 1] = '\0';
        fake_fs_seed_file("ux0:data/long.txt", long_line,
                          sizeof(long_line) - 1);
    }
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ux0:data/long.txt", 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 50));
    CHECK(ed.overlong == 1);
    CHECK(ed.current_len == 0);
    /* The pan stops at the longest line (7,000 bytes) and comes back. */
    te_push(app, UI_CMD_TEXTEDIT_PAN, NULL, 0, 100000, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.horizontal == 7000);
    te_push(app, UI_CMD_TEXTEDIT_PAN, NULL, 0, -4, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.horizontal == 6996);
    te_push(app, UI_CMD_TEXTEDIT_PAN, NULL, 0, -100000, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.horizontal == 0);
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* A failed backup refuses the save and keeps the target and buffer. */
    te_push(app, UI_CMD_TEXTEDIT_OPEN, "ur0:tai/config.txt", 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 50));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "backupfail");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    fake_fs_fail_op(FAKE_FS_OP_WRITE, FS_IO);
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait_prompt(app, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED, &ed, 60));
    CHECK(ed.dirty == 1);
    {
        char body[32];
        size_t n = fake_fs_read_file("ur0:tai/config.txt", body, sizeof(body));
        CHECK(n == 5);
        CHECK(memcmp(body, "next\n", 5) == 0);
    }
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    te_ticks(app, 3);

    app_destroy(app);
}

/* U9/R12: the new-file flow at the worker boundary. Nothing exists until the
 * first atomic save; the name normalization, overwrite question, failure
 * return, and Back-with-edits close are the state changes. */
static void test_texteditor_new_local(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data", NULL, NULL);
    CHECK(app != NULL);
    if (app == NULL)
        return;

    HandoffTextEditor ed;

    open_view_path(app, UI_PANE_LOCAL, "ux0:data");

    /* Open an untitled buffer: one empty line, no path, no file. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    CHECK(ed.path[0] == '\0');
    CHECK(ed.line_count == 1);
    CHECK(ed.dirty == 0);
    CHECK(!fake_fs_exists("ux0:data/notes.txt"));

    /* The first save appends `.txt` and creates the file only then. */
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "hello");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    CHECK(ed.dirty == 1);
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes");
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(strcmp(ed.path, "ux0:data/notes.txt") == 0);
    {
        char body[32];
        size_t n = fake_fs_read_file("ux0:data/notes.txt", body, sizeof(body));
        CHECK(n == 5);
        CHECK(memcmp(body, "hello", 5) == 0);
    }
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* The created file is in the folder listing the worker serves. */
    open_view_path(app, UI_PANE_LOCAL, "ux0:data");
    {
        UiPaneState *pane = &app_state(app)->panes[UI_PANE_LOCAL];
        int found = 0;
        for (int i = 0; i < pane->row_count; ++i) {
            if (strcmp(pane->rows[i].name, "notes.txt") == 0)
                found = 1;
        }
        CHECK(found);
    }

    /* A typed `.txt` keeps its one suffix. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "two");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "plain.txt");
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(strcmp(ed.path, "ux0:data/plain.txt") == 0);
    CHECK(fake_fs_exists("ux0:data/plain.txt"));
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* Another suffix gets `.txt` after it. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "md");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes.md");
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(strcmp(ed.path, "ux0:data/notes.md.txt") == 0);
    CHECK(fake_fs_exists("ux0:data/notes.md.txt"));
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* An existing name asks before replacing it; CANCEL returns to the
     * untitled buffer and the original bytes stay. */
    fake_fs_seed_file("ux0:data/notes.txt", "original\n", 9);
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "changed");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes");
    CHECK(te_wait_prompt(app, UI_TEXTEDITOR_PROMPT_FILE_CHANGED, &ed, 60));
    CHECK(ed.dirty == 1);
    {
        char body[32];
        size_t n = fake_fs_read_file("ux0:data/notes.txt", body, sizeof(body));
        CHECK(n == 9);
        CHECK(memcmp(body, "original\n", 9) == 0);
    }
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    CHECK(ed.path[0] == '\0');
    CHECK(ed.dirty == 1);

    /* The retry asks again, and the accepted answer writes the new bytes. */
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes");
    CHECK(te_wait_prompt(app, UI_TEXTEDITOR_PROMPT_FILE_CHANGED, &ed, 60));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 1, NULL);
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(strcmp(ed.path, "ux0:data/notes.txt") == 0);
    {
        char body[32];
        size_t n = fake_fs_read_file("ux0:data/notes.txt", body, sizeof(body));
        CHECK(n == 7);
        CHECK(memcmp(body, "changed", 7) == 0);
    }
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* A failed first save returns to the untitled buffer; the same name works
     * once the write succeeds. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "retry");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    fake_fs_fail_op(FAKE_FS_OP_WRITE, FS_IO);
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "retry");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 60));
    CHECK(ed.path[0] == '\0');
    CHECK(ed.save == UI_TEXTEDITOR_SAVE_FAILED);
    CHECK(ed.dirty == 1);
    fake_fs_fail_op(FAKE_FS_OP_WRITE, FS_OK);
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "retry");
    CHECK(te_wait_saved(app, &ed, 60));
    CHECK(strcmp(ed.path, "ux0:data/retry.txt") == 0);
    CHECK(fake_fs_exists("ux0:data/retry.txt"));
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));

    /* Back on an untouched buffer closes and creates nothing. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 10));
    CHECK(!fake_fs_exists("ux0:data/untitled.txt"));

    /* A save from Back-with-edits carries the close flag and closes after the
     * write. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "bye");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 1, "backed");
    CHECK(te_wait(app, UI_TEXTEDITOR_CLOSED, &ed, 60));
    {
        char body[32];
        size_t n = fake_fs_read_file("ux0:data/backed.txt", body, sizeof(body));
        CHECK(n == 3);
        CHECK(memcmp(body, "bye", 3) == 0);
    }
    CHECK(!worker_texteditor_active(app_worker(app)));

    /* A name the path table refuses keeps the buffer and writes nothing. */
    te_push(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    te_push(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "denied");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 10));
    te_push(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "../escape");
    CHECK(te_wait(app, UI_TEXTEDITOR_OPEN, &ed, 20));
    CHECK(ed.path[0] == '\0');
    CHECK(ed.save == UI_TEXTEDITOR_SAVE_FAILED);
    te_push(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    te_ticks(app, 3);

    app_destroy(app);
}

/* U9/R12: the action reaches the untitled buffer through the app, the dirty
 * Save asks for the name through the system dialog, and the created path keeps
 * the editor open; a Back-with-edits save closes after its write. */
static void test_texteditor_new_app(void)
{
    App *app = make_app_ex(NULL, NULL, "ux0:data", NULL, NULL);
    CHECK(app != NULL);
    if (app == NULL)
        return;

    open_view_path(app, UI_PANE_LOCAL, "ux0:data");
    app_actions_choose(app, UI_ACTION_NEW_TEXT);
    CHECK(app_wait_screen(app, UI_SCREEN_TEXT_EDITOR, 100));
    CHECK(app_state(app)->texteditor.new_file == 1);
    CHECK(app_state(app)->texteditor.view.path[0] == '\0');
    CHECK(app_state(app)->texteditor.view.line_count == 1);

    /* Type one line. */
    fake_ime_queue_text("hello");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 30);
    CHECK(app_state(app)->texteditor.dirty == 1);
    CHECK(app_state(app)->texteditor.view.current_len == 5);

    /* Save asks for the name; the answer creates `appnote.txt`. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    fake_ime_queue_text("appnote");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 120);
    CHECK(app_state(app)->screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(app_state(app)->texteditor.new_file == 0);
    CHECK(strcmp(app_state(app)->texteditor.view.path,
                 "ux0:data/appnote.txt") == 0);
    CHECK(content_is("ux0:data/appnote.txt", "hello"));
    CHECK(worker_texteditor_active(app_worker(app)) == 1);

    /* Back with edits asks; SAVE writes the open path and closes. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    fake_ime_queue_text("changed");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 30);
    CHECK(app_state(app)->texteditor.dirty == 1);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_TEXTEDIT_CLOSE);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 120);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->texteditor.state == UI_TEXTEDITOR_CLOSED);
    CHECK(worker_texteditor_active(app_worker(app)) == 0);
    CHECK(content_is("ux0:data/appnote.txt", "changed"));

    app_destroy(app);
}

/* U9/R12: a new remote file whose existence cannot be answered asks before
 * the atomic replace instead of overwriting the name (D161). */
static void test_texteditor_new_remote_unknown_stat(void)
{
    App *app = make_app();
    if (app == NULL)
        return;
    FakePeer *peer = peer_new();
    connect_site(app, peer);
    select_remote(app);
    fake_peer_set_mlst(peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(peer, 0);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    pump(app, peer, 80);
    for (int i = 0; i < 4; ++i)
        press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_NEW_TEXT);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 40);
    CHECK(app_state(app)->screen == UI_SCREEN_TEXT_EDITOR);
    CHECK(app_state(app)->texteditor.view.path[0] == '\0');

    fake_ime_queue_text("ghost");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 20);
    CHECK(app_state(app)->texteditor.dirty == 1);

    unsigned stor_before = fake_peer_stor_count(peer);
    unsigned rename_before = fake_peer_rename_count(peer);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    fake_ime_queue_text("ghost");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, peer, 160);
    CHECK(strstr(app_state(app)->texteditor.message,
                 "REMOTE STATUS UNKNOWN") != NULL);
    CHECK(fake_peer_stor_count(peer) == stor_before);
    CHECK(fake_peer_rename_count(peer) == rename_before);

    fake_peer_destroy(peer);
    app_destroy(app);
}

/* U7: the app's editor lane, IME routing, and power hold through app_tick. */
static void test_texteditor_app(void)
{
    App *app = make_app_ex("ux0:data/note.txt", "one\ntwo\n", "ux0:data", NULL,
                           NULL);
    CHECK(app != NULL);
    if (app == NULL)
        return;

    open_view_path(app, UI_PANE_LOCAL, "ux0:data");
    app_select_local(app, "note.txt");
    app_actions_choose(app, UI_ACTION_EDIT_TEXT);
    CHECK(app_wait_screen(app, UI_SCREEN_TEXT_EDITOR, 100));
    CHECK(app_state(app)->texteditor.dirty == 0);
    CHECK(app_state(app)->texteditor.view.line_count == 2);
    CHECK(strcmp(app_state(app)->texteditor.view.lines[0].text, "one") == 0);

    /* The line dialog is multiline with the 2,048-unit maximum, and its
     * result reaches the worker through the app-owned 6 KiB buffer. */
    fake_ime_queue_text("ONE");
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(fake_ime_last_multiline() == 1);
    pump(app, NULL, 30);
    CHECK(app_state(app)->texteditor.dirty == 1);
    CHECK(strcmp(app_state(app)->texteditor.view.lines[0].text, "ONE") == 0);
    CHECK(worker_power_held(app_worker(app)) == 1);

    /* A 2,048-unit result survives the 256-byte event carrier. */
    {
        char long_text[TEXTBUF_MAX_LINE_UNITS + 1];
        memset(long_text, 'a', sizeof(long_text) - 1);
        long_text[sizeof(long_text) - 1] = '\0';
        fake_ime_queue_text(long_text);
        press(app, INPUT_BIT(INPUT_CROSS));
        pump(app, NULL, 30);
        CHECK(app_state(app)->texteditor.view.current_len ==
              TEXTBUF_MAX_LINE_UNITS);
    }

    /* A truncated result is refused and the line stays at the cap. */
    fake_ime_queue_truncated(6000);
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 10);
    CHECK(app_state(app)->texteditor.view.current_len ==
          TEXTBUF_MAX_LINE_UNITS);
    CHECK(strcmp(app_state(app)->texteditor.message,
                 "TEXT ENTRY TRUNCATED") == 0);

    /* Restore a short dirty line, then the dirty-close card saves it. */
    fake_ime_queue_text("ONE");
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 30);
    CHECK(app_state(app)->texteditor.dirty == 1);
    CHECK(app_state(app)->texteditor.view.current_len == 3);
    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->confirm.kind == UI_CONFIRM_TEXTEDIT_CLOSE);
    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));
    pump(app, NULL, 100);
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(app_state(app)->texteditor.state == UI_TEXTEDITOR_CLOSED);
    CHECK(worker_texteditor_active(app_worker(app)) == 0);
    CHECK(worker_power_held(app_worker(app)) == 0);
    {
        char body[64];
        size_t n = fake_fs_read_file("ux0:data/note.txt", body, sizeof(body));
        CHECK(n == 8);
        CHECK(memcmp(body, "ONE\ntwo\n", 8) == 0);
    }

    app_destroy(app);
}

int main(void)
{
    test_download_destination_failure();
    test_download_read_only_destination();
    test_two_lanes_progress();
    test_two_cancel_presses();
    test_local_lane_waiting_plan();
    test_local_lane_archive_owner();
    test_local_lane_reload_tree();
    test_wait_resume_rechecks();
    test_connect_list_download();
    test_connect_from_sites_returns();
    test_reconnect_last_path();
    test_connect_success_after_leaving_sites();
    test_connect_failure_reasons();
    test_failed_connect_replaces_session();
    test_app_listing_slot_held();
    test_third_local_view_at_start();
    test_full_drive_list();
    test_power_init_on_start();
    test_power_init_failure_log();
    test_power_hold_server();
    test_server_bind_failure();
    test_refused_write_stamp();
    test_power_hold_shared();
    test_power_hold_install();
    test_texteditor_local();
    test_texteditor_new_local();
    test_texteditor_app();
    test_texteditor_new_app();
    test_texteditor_new_remote_unknown_stat();
    test_pch1000_drive_list();
    test_right_local_listing_keeps_left();
    test_right_local_error_on_right();
    test_cross_view_delete_reload();
    test_unaffected_local_view_stays();
    test_move_reloads_both_parents();
    test_copy_reloads_destination_only();
    test_rename_reloads_parent();
    test_download_reloads_both_local_views();
    test_local_view_falls_back_from_removed_mount();
    test_hidden_local_view_falls_back_when_shown();
    test_aside_debris_row();
    test_remote_navigation();
    test_remote_read_only_folder();
    test_remote_perm_unknown_enabled();
    test_remote_perm_from_cdir();
    test_remote_perm_navigation_clears();
    test_remote_write_refusal_never_marks();
    test_remote_mutations();
    test_remote_probe();
    test_remote_disconnect_and_reconnect();
    test_remote_unsafe_name();
    test_remote_volume_root_open();
    test_remote_refresh();
    test_upload_conflict();
    test_upload_preflight_unsupported();
    test_upload_preflight_size_fallback();
    test_upload_preflight_directory();
    test_upload_preflight_failure();
    test_upload_preflight_refresh_folder();
    test_upload_preflight_refresh_not_needed();
    test_upload_preflight_refresh_not_for_listed_file();
    test_upload_preflight_refresh_names_its_own_item();
    test_upload_preflight_refresh_parent_not_shown();
    test_upload_preflight_refresh_refuses_cancel();
    test_upload_preflight_refresh_failure();
    test_upload_preflight_refresh_once_per_item();
    test_download_conflict();
    test_download_final_reply_loses_queue();
    test_listing_cap();
    test_local_file_actions();
    test_local_new_folder_without_selection();
    test_clipboard_copy();
    test_clipboard_move();
    test_local_batch_terminal();
    test_local_conflict_prompt();
    test_local_duplicate_prompt();
    test_local_duplicate_single();
    test_local_mixed_batch();
    test_local_mixed_move();
    test_local_duplicate_prompt_fits();
    test_local_rename_conflict();
    test_local_rename_aside_notice();
    test_upload_preflight_size_folder();
    test_deferred_worker_confirmation();
    test_local_batch_preflight();
    test_local_batch_refused_item();
    test_delete_confirm_fresh();
    test_delete_inside_tai_and_protected();
    test_cancel();
    test_save_failure();
    test_log_never_contains_a_password();
    test_shutdown_cancels();
    test_quit_with_server();
    test_server_port_ceiling();
    test_server_port_editor();
    test_server_start_refused_port();
    test_walk_nested_tree();
    test_walk_refused_subfolder_continues();
    test_walk_listing_cap_keeps_first_rows();
    test_walk_rename_between_listings_is_refusal();
    test_walk_cancel_moves_nothing();
    test_walk_first_listing_failure_ends_walk();
    test_walk_later_listing_failure_skips_folder();
    test_walk_stream_failure_skips_folder();
    test_walk_begin_guards();
    test_folder_download_copy();
    test_folder_upload_copy();
    test_folder_marked_set_one_job();
    test_remote_clipboard_download();
    test_remote_clipboard_right_view();
    test_remote_clipboard_folder();
    test_remote_clipboard_conflict();
    test_remote_clipboard_read_only_destination();
    test_remote_clipboard_session_drop();
    test_paste_batch_one_folder_job();
    test_paste_move_folder_bridge();
    test_paste_move_file_bridge();
    test_paste_file_set_queues();
    test_remote_move_file_bridge();
    test_folder_conflict_skip();
    test_folder_move_confirm_cancel();
    test_folder_move_with_skip_keeps_sources();
    test_folder_download_move();
    test_folder_upload_move();
    test_folder_verify_unverified_keeps_sources();
    test_folder_verify_extra_rows();
    test_folder_verify_overflow();
    test_folder_delete_failure_keeps_copy();
    test_folder_upload_partial_cleanup();
    test_folder_cancel_scan();
    test_folder_cancel_copy();
    test_folder_cancel_verify();
    test_folder_cancel_delete();
    test_folder_session_loss_phases();
    test_folder_queue_and_second_folder();
    test_folder_refresh_waits();
    test_folder_protected_source();
    test_folder_over_file_skipped();
    test_folder_path_busy();
    test_folder_upload_read_only_destination();
    test_download_space_single_file();
    test_download_space_marked_set();
    test_download_space_folder();
    test_download_space_unknown_free();
    test_download_space_unknown_size();
    test_download_space_cache_invalidated();
    test_report_folder_with_skip();
    test_report_marked_set_one_report();
    test_report_partial_move_names_sources();
    test_report_move_leaves_report_in_parent();
    test_report_write_failure_keeps_outcome();
    test_report_free_name_after_transfer();
    test_archive_single_root_collapse();
    test_archive_collision_skip_and_overwrite();
    test_archive_traversal_skips();
    test_archive_corrupt_zip_skips();
    test_archive_corrupt_tar_stops();
    test_archive_duplicate_prompt();
    test_archive_cancel_mid_entry();
    test_archive_cancel_before_first();
    test_archive_cancel_scan();
    test_archive_stream_output();
    test_archive_stream_name_must_be_raw();
    test_archive_password_memory();
    test_password_extraction_flow();
    test_password_preview_flow();
    test_password_aes_one_prompt();
    test_password_7z_refused();
    test_archive_destroy_mid_job();
    test_archive_space_terminals();
    test_archive_type_mismatch();
    test_archive_case_collision();
    test_archive_many_collisions();
    test_archive_name_classifier();
    test_archive_begin_refusals();
    test_archive_card_selection();
    test_archive_name_in_use();
    test_archive_empty();
    test_create_single_file();
    test_create_folder_and_empty();
    test_create_marks_name();
    test_create_volume_root_and_source_collision();
    test_create_target_conflict();
    test_create_stale_aside_prompts();
    test_create_refusals();
    test_create_unreadable_entry();
    test_create_size_change();
    test_create_close_failure();
    test_create_cancel();
    test_create_password();
    test_create_destroy_mid_job();
    test_create_space();

    if (s_failures != 0) {
        fprintf(stderr, "test_integration: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_integration: OK\n");
    return 0;
}
