/* SPDX-License-Identifier: GPL-3.0-only */

#define _POSIX_C_SOURCE 200809L

/*
 * The real app with its worker on a pthread, driven through a download, the
 * SIZE-only refresh refusal, a cancel, and a server session. This is separate
 * from test_app_thread: the fakes are process-wide singletons and this binary
 * gives the scripted peer its own thread.
 *
 * With the stock fake clock the worker advances time by WORKER_TICK_MS on
 * every step, far faster than wall time: a deadline of a few seconds of fake
 * time can pass while one frame renders. A peer that answered only between
 * the app thread's frames could then miss a reply window the worker had
 * already closed. This binary gives the peer its own thread and feeds the app
 * a clock that advances with wall time, so the worker cannot outrun the peer
 * by more than the protocol's own margin. The app thread only ticks, reads
 * UiState, and presses keys; every wait is a bounded tick or spin loop, never
 * a sleep (KTD6).
 */

#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app/app.h"
#include "core/handoff.h"
#include "fake_clock.h"
#include "fake_ftp_client.h"
#include "fake_fs.h"
#include "fake_ime.h"
#include "fake_input.h"
#include "fake_log.h"
#include "fake_power.h"
#include "fake_promoter.h"
#include "fake_net.h"
#include "fake_peer.h"
#include "fake_ftpd.h"

static int s_failures;

/* Fixture bytes read once, before the app's filesystem singleton is reset. */
static unsigned char s_fixture[64 * 1024];
static size_t s_fixture_len;
/* A per-test hook that seeds the fake filesystem after reset and before the
 * workspace lists it. make_app consumes it once. */
static void (*s_seed)(void);

static int read_fixture(const char *name, unsigned char *out, size_t cap,
                        size_t *len)
{
    static const char *const dirs[] = {
        "tools/test/fixtures", "./fixtures", "../tools/test/fixtures"};
    char path[512];
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i) {
        snprintf(path, sizeof(path), "%s/%s", dirs[i], name);
        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;
        size_t got = fread(out, 1, cap, file);
        fclose(file);
        *len = got;
        return 1;
    }
    return 0;
}

/*
 * The worker's real cadence is 8 ms of fake time per step, but the host worker
 * runs as fast as the CPU allows: a deadline of a few seconds of fake time can
 * pass while one frame renders. The peer thread would then answer a command
 * whose reply window the worker had already closed. This binary therefore
 * feeds the app a clock that advances with wall time, so the worker cannot
 * outrun the peer by more than the protocol's own margin.
 */
static uint64_t s_clock_start_ns;

static uint64_t paced_now(void *ctx)
{
    (void)ctx;
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;
    uint64_t ns = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
    return ns > s_clock_start_ns ? (ns - s_clock_start_ns) / 1000000ull : 0;
}

static void paced_sleep(void *ctx, unsigned ms)
{
    (void)ctx;
    (void)ms;
}

static ClockPort s_clock = {NULL, paced_now, paced_sleep};

/*
 * A test-local filesystem over the fake one that gives the preview spool a
 * growable backing. The stock fake caps every file at 16 KiB, which cannot
 * hold the 600 KB image or the 5 MB ceiling the card contract names; the
 * spool is one fixed path, so only that path needs the larger store. Every
 * other call delegates to fake_fs.
 */
#define BIG_SPOOL_SLOTS 2
#define BIG_SPOOL_CHUNK 2048

typedef struct {
    int used;
    char path[512];
    unsigned char *data;
    size_t len;
    size_t cap;
    size_t pos;
} BigSpoolFile;

static BigSpoolFile s_big_slots[BIG_SPOOL_SLOTS];
static FsPort s_big_port;
static FsPort *s_big_base;
static FsPort *s_fs_override;
static int s_worker_thread = 1;
static int s_big_free_known = 1;
static uint64_t s_big_free_bytes = 64u * 1024u * 1024u;

static int big_path_equal(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = *a++;
        char cb = *b++;
        if (ca >= 'A' && ca <= 'Z')
            ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z')
            cb = (char)(cb - 'A' + 'a');
        if (ca != cb)
            return 0;
    }
    return *a == '\0' && *b == '\0';
}

static int big_is_spool(const char *path)
{
    const char *prefix = "ux0:data/vitaFTPShell/spool/";
    while (*prefix != '\0') {
        char ca = *path;
        char cb = *prefix;
        if (ca >= 'A' && ca <= 'Z')
            ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z')
            cb = (char)(cb - 'A' + 'a');
        if (ca != cb)
            return 0;
        path++;
        prefix++;
    }
    return 1;
}

static BigSpoolFile *big_find(const char *path, int create)
{
    for (int i = 0; i < BIG_SPOOL_SLOTS; ++i) {
        if (s_big_slots[i].used && big_path_equal(s_big_slots[i].path, path))
            return &s_big_slots[i];
    }
    if (!create)
        return NULL;
    for (int i = 0; i < BIG_SPOOL_SLOTS; ++i) {
        if (!s_big_slots[i].used) {
            s_big_slots[i].used = 1;
            snprintf(s_big_slots[i].path, sizeof(s_big_slots[i].path), "%s",
                     path);
            s_big_slots[i].data = NULL;
            s_big_slots[i].len = 0;
            s_big_slots[i].cap = 0;
            s_big_slots[i].pos = 0;
            return &s_big_slots[i];
        }
    }
    return NULL;
}

static int big_is_spool(const char *path);
static FsResult big_stat(void *ctx, const char *path, FsEntry *out);
static FsResult big_open(void *ctx, const char *path, FsOpenMode mode,
                         FsFile **out);
static FsResult big_read(void *ctx, FsFile *handle, void *buf, size_t cap,
                         size_t *got);
static FsResult big_read_at(void *ctx, FsFile *handle, uint64_t offset,
                            void *buf, size_t cap, size_t *got);
static FsResult big_write(void *ctx, FsFile *handle, const void *buf,
                          size_t len, size_t *written);
static FsResult big_sync(void *ctx, FsFile *handle);
static FsResult big_close(void *ctx, FsFile *handle);
static FsResult big_mkdir(void *ctx, const char *path);
static FsResult big_rmdir(void *ctx, const char *path);
static FsResult big_remove(void *ctx, const char *path);
static FsResult big_rename(void *ctx, const char *from, const char *to);
static FsResult big_free_space(void *ctx, const char *path, FsFreeSpace *out);
static int big_rename_replaces(void *ctx);

static void big_reset(void)
{
    for (int i = 0; i < BIG_SPOOL_SLOTS; ++i) {
        free(s_big_slots[i].data);
        memset(&s_big_slots[i], 0, sizeof(s_big_slots[i]));
    }
    s_big_free_known = 1;
    s_big_free_bytes = 64u * 1024u * 1024u;
    s_big_base = fake_fs_port();
    s_big_port = *s_big_base;
    s_big_port.open = big_open;
    s_big_port.read = big_read;
    s_big_port.read_at = big_read_at;
    s_big_port.write = big_write;
    s_big_port.sync = big_sync;
    s_big_port.close = big_close;
    s_big_port.stat = big_stat;
    s_big_port.mkdir = big_mkdir;
    s_big_port.rmdir = big_rmdir;
    s_big_port.rename = big_rename;
    s_big_port.remove = big_remove;
    s_big_port.free_space = big_free_space;
    s_big_port.rename_replaces = big_rename_replaces;
    s_fs_override = &s_big_port;
}

/* Only the spool handles in this array are ours; every other handle belongs
 * to fake_fs and must reach its own callbacks unchanged. */
static BigSpoolFile *big_handle(void *handle)
{
    BigSpoolFile *file = handle;
    if (file < &s_big_slots[0] || file >= &s_big_slots[BIG_SPOOL_SLOTS])
        return NULL;
    return file->used ? file : NULL;
}

static FsResult big_stat(void *ctx, const char *path, FsEntry *out)
{
    (void)ctx;
    if (big_path_equal(path, "ux0:data/vitaFTPShell/spool")) {
        memset(out, 0, sizeof(*out));
        snprintf(out->name, sizeof(out->name), "spool");
        out->type = FS_ENTRY_DIR;
        return FS_OK;
    }
    if (big_is_spool(path)) {
        BigSpoolFile *file = big_find(path, 0);
        if (file == NULL)
            return FS_NOT_FOUND;
        memset(out, 0, sizeof(*out));
        const char *leaf = strrchr(file->path, '/');
        snprintf(out->name, sizeof(out->name), "%s",
                 leaf != NULL ? leaf + 1 : file->path);
        out->type = FS_ENTRY_FILE;
        out->size = file->len;
        out->size_known = 1;
        return FS_OK;
    }
    return s_big_base->stat(s_big_base->ctx, path, out);
}

static FsResult big_open(void *ctx, const char *path, FsOpenMode mode,
                         FsFile **out)
{
    (void)ctx;
    if (!big_is_spool(path))
        return s_big_base->open(s_big_base->ctx, path, mode, out);
    BigSpoolFile *file = big_find(path, mode == FS_OPEN_WRITE_TRUNC);
    if (file == NULL)
        return FS_NOT_FOUND;
    if (mode == FS_OPEN_WRITE_TRUNC) {
        file->len = 0;
        file->pos = 0;
    } else {
        file->pos = 0;
    }
    *out = (FsFile *)file;
    return FS_OK;
}

static FsResult big_read(void *ctx, FsFile *handle, void *buf, size_t cap,
                         size_t *got)
{
    (void)ctx;
    BigSpoolFile *file = big_handle(handle);
    if (file == NULL)
        return s_big_base->read(s_big_base->ctx, handle, buf, cap, got);
    if (file->pos >= file->len) {
        *got = 0;
        return FS_END;
    }
    size_t n = file->len - file->pos;
    if (n > cap)
        n = cap;
    memcpy(buf, file->data + file->pos, n);
    file->pos += n;
    *got = n;
    return FS_OK;
}

static FsResult big_read_at(void *ctx, FsFile *handle, uint64_t offset,
                            void *buf, size_t cap, size_t *got)
{
    (void)ctx;
    BigSpoolFile *file = big_handle(handle);
    if (file == NULL)
        return s_big_base->read_at(s_big_base->ctx, handle, offset, buf, cap,
                                   got);
    *got = 0;
    if (offset >= file->len)
        return FS_END;
    size_t n = file->len - (size_t)offset;
    if (n > cap)
        n = cap;
    memcpy(buf, file->data + offset, n);
    *got = n;
    return FS_OK;
}

static FsResult big_write(void *ctx, FsFile *handle, const void *buf,
                          size_t len, size_t *written)
{
    (void)ctx;
    BigSpoolFile *file = big_handle(handle);
    if (file == NULL)
        return s_big_base->write(s_big_base->ctx, handle, buf, len, written);
    size_t need = file->pos + len;
    if (need > file->cap) {
        size_t cap = file->cap != 0 ? file->cap : BIG_SPOOL_CHUNK;
        while (cap < need)
            cap *= 2;
        unsigned char *grown = realloc(file->data, cap);
        if (grown == NULL)
            return FS_NO_SPACE;
        file->data = grown;
        file->cap = cap;
    }
    memcpy(file->data + file->pos, buf, len);
    file->pos += len;
    if (file->pos > file->len)
        file->len = file->pos;
    *written = len;
    return FS_OK;
}

static FsResult big_sync(void *ctx, FsFile *handle)
{
    (void)ctx;
    BigSpoolFile *file = big_handle(handle);
    if (file == NULL)
        return s_big_base->sync(s_big_base->ctx, handle);
    return FS_OK;
}

static FsResult big_close(void *ctx, FsFile *handle)
{
    (void)ctx;
    BigSpoolFile *file = big_handle(handle);
    if (file == NULL)
        return s_big_base->close(s_big_base->ctx, handle);
    return FS_OK;
}

static FsResult big_mkdir(void *ctx, const char *path)
{
    (void)ctx;
    if (big_path_equal(path, "ux0:data/vitaFTPShell/spool"))
        return s_big_base->mkdir(s_big_base->ctx, path);
    if (big_is_spool(path))
        return FS_INVALID;
    return s_big_base->mkdir(s_big_base->ctx, path);
}

static FsResult big_rmdir(void *ctx, const char *path)
{
    (void)ctx;
    if (big_path_equal(path, "ux0:data/vitaFTPShell/spool"))
        return FS_OK;
    return s_big_base->rmdir(s_big_base->ctx, path);
}

static FsResult big_remove(void *ctx, const char *path)
{
    (void)ctx;
    if (big_is_spool(path)) {
        BigSpoolFile *file = big_find(path, 0);
        if (file == NULL)
            return FS_NOT_FOUND;
        free(file->data);
        memset(file, 0, sizeof(*file));
        return FS_OK;
    }
    return s_big_base->remove(s_big_base->ctx, path);
}

static FsResult big_rename(void *ctx, const char *from, const char *to)
{
    (void)ctx;
    if (big_is_spool(from) && big_is_spool(to)) {
        BigSpoolFile *source = big_find(from, 0);
        if (source == NULL)
            return FS_NOT_FOUND;
        BigSpoolFile *target = big_find(to, 0);
        if (target != NULL && target != source) {
            free(target->data);
            memset(target, 0, sizeof(*target));
        }
        snprintf(source->path, sizeof(source->path), "%s", to);
        return FS_OK;
    }
    return s_big_base->rename(s_big_base->ctx, from, to);
}

static FsResult big_free_space(void *ctx, const char *path, FsFreeSpace *out)
{
    (void)ctx;
    if (big_is_spool(path) ||
        big_path_equal(path, "ux0:data/vitaFTPShell/spool")) {
        out->known = s_big_free_known;
        out->bytes = s_big_free_bytes;
        return FS_OK;
    }
    return s_big_base->free_space(s_big_base->ctx, path, out);
}

static int big_rename_replaces(void *ctx)
{
    (void)ctx;
    return 1;
}

static int big_spool_exists(const char *leaf)
{
    char path[512];
    snprintf(path, sizeof(path), "ux0:data/vitaFTPShell/spool/%s", leaf);
    return big_find(path, 0) != NULL;
}




#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

#define PEER_ADDR 0xC0A8012Au /* 192.168.1.42 */
#define PEER_PORT 21
#define SERVER_CONTROL_PORT 1337
#define SERVER_DATA_PORT 1338
#define TICK_LIMIT 4000
#define PEER_SPIN_LIMIT 5000000u

/*
 * The peer thread and its stop flag. The flag is the only value the two
 * threads share: the scripted peer and the fake sockets under it are touched
 * by this thread and by the app's worker, and fake_net's own mutex covers the
 * sockets both of them use.
 */
typedef struct {
    FakePeer *peer;
    int stop;
} PeerThread;

static void *peer_thread_main(void *arg)
{
    PeerThread *state = arg;
    while (!__atomic_load_n(&state->stop, __ATOMIC_ACQUIRE)) {
        if (fake_peer_control(state->peer) == NULL) {
            NetSocket *control = fake_net_last_connected();
            if (control != NULL)
                fake_peer_attach(state->peer, control);
        } else {
            fake_peer_serve(state->peer);
        }
        sched_yield();
    }
    return NULL;
}

static App *make_app(const char *seed_path, const char *seed_text)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_input_reset();
    fake_ime_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    struct timespec base;
    if (clock_gettime(CLOCK_MONOTONIC, &base) == 0)
        s_clock_start_ns =
            (uint64_t)base.tv_sec * 1000000000ull + (uint64_t)base.tv_nsec;
    else
        s_clock_start_ns = 0;

    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_dir("ur0:");
    fake_fs_add_dir("ur0:tai");
    fake_fs_add_dir("uma0:");
    fake_net_set_link(1, 1, PEER_ADDR, 0);
    if (s_seed != NULL) {
        void (*seed)(void) = s_seed;
        s_seed = NULL;
        seed();
    }
    if (seed_path != NULL && seed_text != NULL)
        fake_fs_seed_file(seed_path, seed_text, strlen(seed_text));

    AppPorts ports;
    ports.net = fake_net_port();
    ports.fs = s_fs_override != NULL ? s_fs_override : fake_fs_port();
    ports.input = fake_input_port();
    ports.ime = fake_ime_port();
    ports.clock = &s_clock;
    ports.log = fake_log_port();
    ports.power = fake_power_port();
    ports.promoter = fake_promoter_port();
    ports.install_alias = NULL;
    ports.font_ready = 1;

    App *app = app_create(&ports, s_worker_thread);
    s_worker_thread = 1;
    s_fs_override = NULL;
    CHECK(app != NULL);
    if (app != NULL)
        CHECK(app_start(app) == 1);
    return app;
}

static void press(App *app, uint32_t button)
{
    fake_input_set(button, 0, 0, 0, 0, 0);
    (void)app_tick(app);
}

static void connect_site(App *app)
{
    fake_net_set_resolve(PEER_ADDR, 0);
    fake_net_set_link(1, 1, PEER_ADDR, 0);

    press(app, INPUT_BIT(INPUT_SELECT));
    CHECK(app_state(app)->screen == UI_SCREEN_SITES);
    press(app, INPUT_BIT(INPUT_CROSS));

    int ready = 0;
    for (int i = 0; i < TICK_LIMIT && !ready; ++i) {
        (void)app_tick(app);
        const UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
        if (remote->connected && !remote->loading && remote->row_count >= 2)
            ready = 1;
    }
    if (!ready) {
        const UiPaneState *remote = &app_state(app)->panes[UI_PANE_REMOTE];
        fprintf(stderr, "connect failed: connected=%d loading=%d rows=%d "
                        "err=[%s]\n",
                remote->connected, remote->loading, remote->row_count,
                remote->error);
    }
    CHECK(ready);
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

static void select_remote(App *app)
{
    /* A connect from SITES already activates the remote view. */
    if (app_state(app)->active_pane != UI_PANE_REMOTE)
        press(app, INPUT_BIT(INPUT_L1));
    CHECK(app_state(app)->active_pane == UI_PANE_REMOTE);
}

static void select_local(App *app)
{
    if (app_state(app)->active_pane != UI_PANE_LOCAL)
        press(app, INPUT_BIT(INPUT_L1));
    CHECK(app_state(app)->active_pane == UI_PANE_LOCAL);
}

static void select_local_named(App *app, const char *name)
{
    for (int i = 0; i < 8; ++i)
        press(app, INPUT_BIT(INPUT_UP));
    for (int i = 0; i < 8; ++i) {
        const UiPaneState *pane = &app_state(app)->panes[UI_PANE_LOCAL];
        if (pane->selected >= 0 && pane->selected < pane->row_count &&
            strcmp(pane->rows[pane->selected].name, name) == 0)
            return;
        press(app, INPUT_BIT(INPUT_DOWN));
    }
}

static void select_remote_named(App *app, const char *name)
{
    for (int i = 0; i < 10; ++i)
        press(app, INPUT_BIT(INPUT_UP));
    for (int i = 0; i < 10; ++i) {
        const UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
        if (pane->selected >= 0 && pane->selected < pane->row_count &&
            strcmp(pane->rows[pane->selected].name, name) == 0)
            return;
        press(app, INPUT_BIT(INPUT_DOWN));
    }
}

static void enter_ux0_data(App *app)
{
    for (int i = 0; i < 10; ++i)
        (void)app_tick(app);
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < TICK_LIMIT; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:") == 0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 1)
            break;
    }
    press(app, INPUT_BIT(INPUT_CROSS));
    for (int i = 0; i < TICK_LIMIT; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->panes[UI_PANE_LOCAL].path, "ux0:data") ==
                0 &&
            app_state(app)->panes[UI_PANE_LOCAL].row_count >= 2)
            break;
    }
    for (int i = 0; i < 5; ++i)
        (void)app_tick(app);
}

static int content_is(const char *path, const char *expected)
{
    char buf[64];
    size_t n = fake_fs_read_file(path, buf, sizeof(buf));
    return n == strlen(expected) && memcmp(buf, expected, n) == 0;
}

static int wait_dock_done(App *app)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        if (!app_tick(app))
            return 0;
        if (app_state(app)->dock.state == UI_DOCK_DONE)
            return 1;
    }
    return 0;
}

static int wait_status(App *app, const char *text)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        if (!app_tick(app))
            return 0;
        if (strstr(app_state(app)->status, text) != NULL)
            return 1;
    }
    return 0;
}

static int wait_server_on(App *app)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        if (!app_tick(app))
            return 0;
        if (app_state(app)->server.run == UI_SERVER_ON)
            return 1;
    }
    return 0;
}

static int wait_net_cancelled(App *app)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        if (!app_tick(app))
            return 0;
        /* R24: the cancel keeps a visible terminal, so DONE + cancelled is
         * the settled state; IDLE would hide what the job reported. */
        if (strcmp(app_state(app)->status, "NETWORK CANCELLED") == 0 &&
            app_state(app)->dock.state == UI_DOCK_DONE &&
            app_state(app)->dock.cancelled == 1)
            return 1;
    }
    return 0;
}

static int start_peer_thread(PeerThread *state, pthread_t *thread)
{
    state->stop = 0;
    return pthread_create(thread, NULL, peer_thread_main, state) == 0;
}

static void stop_peer_thread(PeerThread *state, pthread_t thread)
{
    __atomic_store_n(&state->stop, 1, __ATOMIC_RELEASE);
    CHECK(pthread_join(thread, NULL) == 0);
}

/*
 * A large RETR is fed from the test thread while the worker runs inline: one
 * 16 KiB chunk per frame, so the fake data socket's 256 KiB buffer never
 * overflows. The peer answers the control commands with no payload, sends its
 * own 150, and this path sends the final 226 after the last byte is queued.
 */
typedef struct {
    const unsigned char *data;
    size_t len;
    size_t sent;
    NetSocket *data_socket;
    int final_sent;
    int stopped;
} PayloadStream;

static void stream_serve(FakePeer *peer, PayloadStream *stream)
{
    if (stream->stopped || stream->final_sent)
        return;
    if (fake_peer_retr_count(peer) == 0)
        return;
    if (fake_peer_abort_count(peer) > 0) {
        stream->stopped = 1;
        return;
    }
    if (stream->data_socket == NULL) {
        NetSocket *last = fake_net_last_connected();
        NetSocket *control = fake_peer_control(peer);
        if (last != NULL && last != control)
            stream->data_socket = last;
    }
    if (stream->data_socket == NULL)
        return;
    if (stream->sent < stream->len) {
        size_t chunk = stream->len - stream->sent;
        if (chunk > 16384)
            chunk = 16384;
        fake_net_queue_rx(stream->data_socket, stream->data + stream->sent,
                          chunk);
        stream->sent += chunk;
        return;
    }
    fake_net_shutdown(stream->data_socket);
    FakeFtpd reply;
    fake_ftpd_init(&reply, fake_peer_control(peer));
    fake_ftpd_reply(&reply, 226, "Transfer complete.");
    stream->final_sent = 1;
}

/* Drive the app one frame and the scripted peer one pass, with the large
 * payload streamed while a RETR is open. */
static int stream_tick(App *app, FakePeer *peer, PayloadStream *stream,
                       UiPreviewState target)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        fake_peer_serve(peer);
        stream_serve(peer, stream);
        if (!app_tick(app))
            return 0;
        if (app_state(app)->preview.state == target)
            return 1;
        if (stream->stopped)
            return 0;
    }
    return 0;
}

static void make_bmp(unsigned char *bytes, size_t len, int width, int height)
{
    memset(bytes, 0, len);
    bytes[0] = 'B';
    bytes[1] = 'M';
    uint32_t size = (uint32_t)len;
    bytes[2] = (unsigned char)(size & 0xFF);
    bytes[3] = (unsigned char)((size >> 8) & 0xFF);
    bytes[4] = (unsigned char)((size >> 16) & 0xFF);
    bytes[5] = (unsigned char)((size >> 24) & 0xFF);
    uint32_t offset = 54;
    bytes[10] = (unsigned char)offset;
    bytes[14] = 40;
    bytes[18] = (unsigned char)(width & 0xFF);
    bytes[19] = (unsigned char)((width >> 8) & 0xFF);
    bytes[22] = (unsigned char)(height & 0xFF);
    bytes[23] = (unsigned char)((height >> 8) & 0xFF);
    bytes[26] = 1;
    bytes[28] = 24;
    for (size_t i = 54; i < len; ++i)
        bytes[i] = (unsigned char)(i * 13u);
}


/* A download completes: the destination bytes match and the dock says DONE. */
static void test_download_completes(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";

    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);

    /* Rows sort BIG.BIN, TEST.BIN; one DOWN reaches TEST.BIN. */
    press(app, INPUT_BIT(INPUT_DOWN));
    /* K2/K3: Cross is OPEN now; the transfer is the ACTIONS DOWNLOAD row. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    CHECK(wait_dock_done(app));
    CHECK(app_state(app)->dock.state == UI_DOCK_DONE);
    CHECK(app_state(app)->dock.active == 0);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_retr_count(script.peer) == 1);
    CHECK(fake_peer_abort_count(script.peer) == 0);
    fake_peer_destroy(script.peer);
    app_destroy(app);

    CHECK(content_is("ux0:data/TEST.BIN", "HELLO"));
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN.vftp.part"));
}

/* A SIZE-only peer with a folder destination: one refresh and the refusal. */
static void test_upload_refresh_refusal(void)
{
    App *app = make_app("ux0:data/UP.TXT", "HELLO");
    if (app == NULL)
        return;
    enter_ux0_data(app);
    select_local_named(app, "UP.TXT");

    static const char *listing =
        "type=file;size=5;modify=20240101000000; F.BIN\r\n"
        "type=file;size=5;modify=20240101000000; G.BIN\r\n";

    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_refresh_listing(script.peer,
                                  "type=dir;modify=20240101000000; UP.TXT\r\n");
    fake_peer_set_mlst(script.peer, FAKE_PEER_MLST_UNSUPPORTED);
    fake_peer_set_size_supported(script.peer, 1);
    fake_peer_set_exists_path(script.peer, "/UP.TXT");
    fake_peer_set_exists_size(script.peer, 5);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_local(app);

    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_DOWN));
    CHECK(app_state(app)->actions.selected == UI_ACTION_UPLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    CHECK(wait_status(app, "DESTINATION IS A FOLDER"));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    CHECK(strstr(app_state(app)->status, "DESTINATION IS A FOLDER") != NULL);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_size_count(script.peer) == 1);
    /* The open listing plus the one refresh; no listing loop after it. */
    CHECK(fake_peer_listing_count(script.peer) == 2);
    CHECK(fake_peer_stor_count(script.peer) == 0);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* A cancel on a stalled transfer: the cancelled terminal, no partial file. */
static void test_cancel_stalled_transfer(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=5;modify=20240101000000; TEST.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";

    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);

    press(app, INPUT_BIT(INPUT_DOWN));
    /* K2/K3: Cross is OPEN now; the transfer is the ACTIONS DOWNLOAD row. */
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1)
            active = 1;
    }
    CHECK(active);

    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);

    CHECK(wait_net_cancelled(app));
    CHECK(app_state(app)->dock.active == 0);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_retr_count(script.peer) == 1);
    CHECK(fake_peer_abort_count(script.peer) > 0);
    fake_peer_destroy(script.peer);
    app_destroy(app);

    CHECK(!fake_fs_exists("ux0:data/TEST.BIN"));
    CHECK(!fake_fs_exists("ux0:data/TEST.BIN.vftp.part"));
}

typedef struct {
    int done;
    int stop;
    int ok;
    int data_port_ok;
    int stage;
    char payload[64];
    size_t payload_len;
} ServerProbe;

static int probe_reply(FakeFtpClient *client, int expected, char *text,
                       size_t cap)
{
    for (unsigned i = 0; i < PEER_SPIN_LIMIT; ++i) {
        int code = 0;
        if (fake_ftp_client_read_reply(client, &code, text, cap))
            return code == expected;
        sched_yield();
    }
    return 0;
}

static int probe_command(FakeFtpClient *client, const char *command,
                         int expected, char *text, size_t cap)
{
    fake_ftp_client_send(client, command);
    return probe_reply(client, expected, text, cap);
}

static uint16_t probe_parse_227(const char *text)
{
    unsigned a = 0;
    unsigned b = 0;
    unsigned c = 0;
    unsigned d = 0;
    unsigned p1 = 0;
    unsigned p2 = 0;
    const char *open = strchr(text, '(');
    if (open == NULL ||
        sscanf(open, "(%u,%u,%u,%u,%u,%u)", &a, &b, &c, &d, &p1, &p2) != 6 ||
        p1 >= 256 || p2 >= 256)
        return 0;
    return (uint16_t)(p1 * 256 + p2);
}

static NetSocket *probe_listener_for(uint16_t port)
{
    for (unsigned i = 0; i < fake_net_listener_count(); ++i) {
        if (fake_net_listener_addr(i).port == port)
            return fake_net_listener_at(i);
    }
    return NULL;
}

/* A fake client logs in to the app's server, arms the session's own slot port,
 * and retrieves a file. */
static void *server_probe_main(void *arg)
{
    ServerProbe *probe = arg;
    NetSocket *listener = NULL;
    probe->stage = 1;
    for (unsigned i = 0; i < PEER_SPIN_LIMIT && listener == NULL &&
                    !__atomic_load_n(&probe->stop, __ATOMIC_ACQUIRE); ++i) {
        if (fake_net_listener_count() > 0)
            listener = probe_listener_for(SERVER_CONTROL_PORT);
        sched_yield();
    }
    if (listener == NULL)
        goto finish;

    probe->stage = 2;
    fake_net_queue_accept(listener, PEER_ADDR, PEER_PORT);
    NetSocket *control = NULL;
    for (unsigned i = 0; i < PEER_SPIN_LIMIT && control == NULL &&
                    !__atomic_load_n(&probe->stop, __ATOMIC_ACQUIRE); ++i) {
        if (fake_net_accept_count() > 0)
            control = fake_net_accepted_at(0);
        sched_yield();
    }
    if (control == NULL)
        goto finish;

    FakeFtpClient client;
    fake_ftp_client_init(&client, control);

    char text[512] = {0};
    probe->stage = 3;
    if (!probe_reply(&client, 220, text, sizeof(text)))
        goto finish;
    probe->stage = 4;
    if (!probe_command(&client, "USER anonymous", 331, text, sizeof(text)))
        goto finish;
    probe->stage = 5;
    if (!probe_command(&client, "PASS x", 230, text, sizeof(text)))
        goto finish;

    probe->stage = 6;
    fake_ftp_client_send(&client, "PASV");
    if (!probe_reply(&client, 227, text, sizeof(text)))
        goto finish;
    uint16_t data_port = probe_parse_227(text);
    probe->data_port_ok = data_port == SERVER_DATA_PORT;

    probe->stage = 7;
    NetSocket *data_listener = probe_listener_for(data_port);
    if (data_listener == NULL)
        goto finish;
    fake_net_queue_accept(data_listener, PEER_ADDR, PEER_PORT + 1);

    probe->stage = 8;
    unsigned before = fake_net_accept_count();
    fake_ftp_client_send(&client, "RETR /UX0:/DATA/SRV.TXT");
    if (!probe_reply(&client, 150, text, sizeof(text)))
        goto finish;

    probe->stage = 9;
    NetSocket *data = NULL;
    for (unsigned i = 0; i < PEER_SPIN_LIMIT && data == NULL &&
                    !__atomic_load_n(&probe->stop, __ATOMIC_ACQUIRE); ++i) {
        if (fake_net_accept_count() > before)
            data = fake_net_accepted_at(fake_net_accept_count() - 1);
        sched_yield();
    }
    if (data == NULL)
        goto finish;

    probe->stage = 10;
    if (!probe_reply(&client, 226, text, sizeof(text)))
        goto finish;

    probe->stage = 11;
    probe->payload_len = fake_net_read_tx(data, probe->payload,
                                          sizeof(probe->payload) - 1);
    probe->payload[probe->payload_len] = '\0';
    probe->ok = 1;

finish:
    __atomic_store_n(&probe->done, 1, __ATOMIC_RELEASE);
    return NULL;
}

static void test_server_session_retrieves(void)
{
    App *app = make_app("ux0:data/SRV.TXT", "SERVER");
    if (app == NULL)
        return;

    fake_net_set_link(1, 1, PEER_ADDR, 0);
    press(app, INPUT_BIT(INPUT_START));
    CHECK(app_state(app)->screen == UI_SCREEN_SERVER);
    press(app, INPUT_BIT(INPUT_CROSS));

    int on = wait_server_on(app);
    CHECK(on);
    if (!on) {
        app_destroy(app);
        return;
    }

    ServerProbe probe;
    memset(&probe, 0, sizeof(probe));
    pthread_t thread;
    int probe_started =
        pthread_create(&thread, NULL, server_probe_main, &probe) == 0;
    CHECK(probe_started);

    int done = 0;
    for (int i = 0; i < TICK_LIMIT && !done; ++i) {
        (void)app_tick(app);
        if (__atomic_load_n(&probe.done, __ATOMIC_ACQUIRE))
            done = 1;
    }
    CHECK(done);
    if (!done)
        __atomic_store_n(&probe.stop, 1, __ATOMIC_RELEASE);
    if (probe_started)
        CHECK(pthread_join(thread, NULL) == 0);

    CHECK(probe.ok);
    if (!probe.ok)
        fprintf(stderr, "server probe failed: stage=%d port_ok=%d len=%zu\n",
                probe.stage, probe.data_port_ok, probe.payload_len);
    CHECK(probe.data_port_ok);
    CHECK(probe.payload_len == 6);
    CHECK(strcmp(probe.payload, "SERVER") == 0);

    app_destroy(app);
}

static int wait_preview_state(App *app, UiPreviewState state)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        if (!app_tick(app))
            return 0;
        if (app_state(app)->preview.state == state)
            return 1;
    }
    return 0;
}

static int wait_preview_open(App *app)
{
    for (int i = 0; i < TICK_LIMIT; ++i) {
        if (!app_tick(app))
            return 0;
        if (app_state(app)->preview.state != UI_PREVIEW_CLOSED)
            return 1;
    }
    return 0;
}

static void seed_notes(void)
{
    static const char text[] = "ALPHA\nBRAVO\nCHARLIE\n";
    fake_fs_seed_file("ux0:data/NOTES.TXT", text, sizeof(text) - 1);
}

static void seed_photo(void)
{
    fake_fs_seed_file("ux0:data/PHOTO.JPG", s_fixture, s_fixture_len);
}

static void seed_bundle(void)
{
    fake_fs_seed_file("ux0:data/BUNDLE.ZIP", s_fixture, s_fixture_len);
}

static void seed_blob(void)
{
    unsigned char bytes[64];
    for (size_t i = 0; i < sizeof(bytes); ++i)
        bytes[i] = (unsigned char)(i == 0 ? 0 : i * 7u);
    fake_fs_seed_file("ux0:data/BLOB.BIN", bytes, sizeof(bytes));
}

static void seed_empty(void)
{
    fake_fs_seed_file("ux0:data/EMPTY.TXT", "", 0);
}

static void seed_stale_spool(void)
{
    fake_fs_add_dir("ux0:data/vitaFTPShell");
    fake_fs_add_dir("ux0:data/vitaFTPShell/spool");
    fake_fs_seed_file("ux0:data/vitaFTPShell/spool/preview.bin", "X", 1);
    fake_fs_seed_file("ux0:data/vitaFTPShell/spool/preview.bin.vftp.part", "Y",
                      1);
    fake_fs_seed_file("ux0:data/vitaFTPShell/spool/old.bin", "Z", 1);
}

/* U8: a local text file publishes its wrapped body and the app sets it. */
static void test_local_text_preview(void)
{
    s_seed = seed_notes;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;
    enter_ux0_data(app);
    select_local_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_TEXT);
    CHECK(ok);
    if (ok) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(preview->payload.data != NULL);
        CHECK(preview->payload.len > 0);
        CHECK(strstr((const char *)preview->payload.data, "BRAVO") != NULL);
        CHECK(strcmp(preview->name, "NOTES.TXT") == 0);
    }
    press(app, INPUT_BIT(INPUT_CIRCLE));
    (void)app_tick(app);
    CHECK(app_state(app)->preview.state == UI_PREVIEW_CLOSED);
    app_destroy(app);
}

/* U8: a local image decodes into the card-sized frame and the app uploads it. */
static void test_local_image_preview(void)
{
    CHECK(read_fixture("small.jpg", s_fixture, sizeof(s_fixture),
                       &s_fixture_len));
    s_seed = seed_photo;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;
    enter_ux0_data(app);
    select_local_named(app, "PHOTO.JPG");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_IMAGE);
    CHECK(ok);
    if (ok) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(preview->payload.width > 0);
        CHECK(preview->payload.height > 0);
        CHECK(preview->payload.data != NULL);
        CHECK(preview->payload.len ==
              (size_t)preview->payload.width * (size_t)preview->payload.height *
                  4u);
    }
    app_destroy(app);
}

/* U8: a local ZIP lists its root, descends one folder, and backs out. */
static void test_local_archive_preview(void)
{
    CHECK(read_fixture("preview.zip", s_fixture, sizeof(s_fixture),
                       &s_fixture_len));
    s_seed = seed_bundle;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;
    enter_ux0_data(app);
    select_local_named(app, "BUNDLE.ZIP");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_ARCHIVE_ROOT);
    CHECK(ok);
    if (ok) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(preview->entry_count == 3);
        CHECK(preview->payload.entry_count == 3);
        CHECK(preview->archive_depth == 0);
        CHECK(preview->payload.entries != NULL);

        press(app, INPUT_BIT(INPUT_CROSS));
        int descended = 0;
        for (int i = 0; i < TICK_LIMIT && !descended; ++i) {
            (void)app_tick(app);
            if (app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_SUB)
                descended = 1;
        }
        CHECK(descended);
        CHECK(app_state(app)->preview.archive_depth == 1);
        CHECK(app_state(app)->preview.entry_count == 1);

        press(app, INPUT_BIT(INPUT_CIRCLE));
        int backed = 0;
        for (int i = 0; i < TICK_LIMIT && !backed; ++i) {
            (void)app_tick(app);
            if (app_state(app)->preview.state == UI_PREVIEW_ARCHIVE_ROOT)
                backed = 1;
        }
        CHECK(backed);
        CHECK(app_state(app)->preview.archive_depth == 0);
    }
    app_destroy(app);
}

/* U8: a binary local file publishes the first 4096 bytes as hex. */
static void test_local_hex_preview(void)
{
    s_seed = seed_blob;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;
    enter_ux0_data(app);
    select_local_named(app, "BLOB.BIN");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_HEX);
    CHECK(ok);
    if (ok) {
        CHECK(app_state(app)->preview.payload.len == 64);
        CHECK(app_state(app)->preview.payload.data[0] == 0x00);
    }
    app_destroy(app);
}

/* U8: a zero-byte local file is the EMPTY state, not a decode failure. */
static void test_local_empty_preview(void)
{
    s_seed = seed_empty;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;
    enter_ux0_data(app);
    select_local_named(app, "EMPTY.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_EMPTY);
    CHECK(ok);
    app_destroy(app);
}

/* R16: a launch after a crash empty the spool folder before input. */
static void test_launch_empties_spool(void)
{
    /* The sweep runs in worker_start before any thread; run the worker inline
     * so the fake FS node table has one thread. */
    s_worker_thread = 0;
    s_seed = seed_stale_spool;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/old.bin"));
    app_destroy(app);
}

/* U8: a small remote text file spools, decodes after the commit rename, and
 * leaves no spool behind. */
static void test_remote_text_preview(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "ALPHA\nBRAVO\n");
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_TEXT);
    CHECK(ok);
    if (ok) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(preview->payload.data != NULL);
        CHECK(strstr((const char *)preview->payload.data, "BRAVO") != NULL);
    }
    CHECK(wait_dock_done(app));
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_retr_count(script.peer) == 1);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

static const UiRow *remote_row_named(App *app, const char *name)
{
    const UiPaneState *pane = &app_state(app)->panes[UI_PANE_REMOTE];
    for (int i = 0; i < pane->row_count; ++i) {
        if (strcmp(pane->rows[i].name, name) == 0)
            return &pane->rows[i];
    }
    return NULL;
}

/* U8/R11/KTD8: a symlink row's listing size is the link length, not the
 * target's; the row carries unknown size so the preview asks SIZE and opens
 * the real file instead of failing a size check. */
static void test_remote_symlink_preview(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=OS.unix=slink;size=12;modify=20240101000000; LINK.TXT\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    static char payload[6001];
    memset(payload, 'A', 6000);
    memcpy(payload, "BRAVO\n", 6);
    payload[6000] = '\0';
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, payload);
    fake_peer_set_size_supported(script.peer, 1);
    fake_peer_set_exists_path(script.peer, "/LINK.TXT");
    /* The link length is 12; the target is 6,000 bytes. The pre-fix code
     * confirms 12, downloads 6,000, and cancels as larger than confirmed. */
    fake_peer_set_exists_size(script.peer, 6000);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    const UiRow *row = remote_row_named(app, "LINK.TXT");
    CHECK(row != NULL);
    if (row != NULL) {
        CHECK(row->type == UI_ROW_FILE);
        CHECK(row->size_known == 0);
    }
    select_remote_named(app, "LINK.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_TEXT);
    CHECK(ok);
    if (ok) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(preview->payload.data != NULL);
        CHECK(strstr((const char *)preview->payload.data, "BRAVO") != NULL);
    }
    CHECK(wait_dock_done(app));

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_size_count(script.peer) >= 1);
    CHECK(fake_peer_retr_count(script.peer) == 1);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R12/KTD8: a binary remote file stops at 4096 bytes, publishes the HEX body,
 * and only then removes the spool. */
static void test_remote_hex_stops_at_probe(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=4096;modify=20240101000000; BLOB.BIN\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    static char payload[4097];
    memset(payload, 0xFF, 4096);
    payload[4096] = '\0';

    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, payload);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "BLOB.BIN");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_HEX);
    CHECK(ok);
    if (ok) {
        CHECK(app_state(app)->preview.payload.len == 4096);
        CHECK(app_state(app)->preview.payload.data[0] == 0xFF);
    }
    CHECK(wait_dock_done(app));
    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_abort_count(script.peer) > 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R14/KTD7: a 6 MB file asks first; CANCEL starts no RETR and leaves no
 * sidecar. */
static void test_remote_size_confirm_cancel(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=6291456;modify=20240101000000; BIG.BIN\r\n"
        "type=file;size=100;modify=20240101000000; SMALL.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    fake_peer_set_size_supported(script.peer, 1);
    fake_peer_set_exists_path(script.peer, "/BIG.BIN");
    fake_peer_set_exists_size(script.peer, 6u * 1024u * 1024u);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "BIG.BIN");
    press(app, INPUT_BIT(INPUT_CROSS));

    int asked = 0;
    for (int i = 0; i < TICK_LIMIT && !asked; ++i) {
        (void)app_tick(app);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM &&
            app_state(app)->confirm.kind == UI_CONFIRM_PREVIEW_SIZE)
            asked = 1;
    }
    CHECK(asked);
    CHECK(app_state(app)->confirm.choices[0] == UI_CHOICE_CANCEL);
    CHECK(app_state(app)->confirm.choices[1] == UI_CHOICE_PREVIEW);
    CHECK(app_state(app)->confirm.item_count == 1);
    CHECK(strcmp(app_state(app)->confirm.items[0].name, "BIG.BIN") == 0);
    CHECK(app_state(app)->confirm.items[0].size == 6u * 1024u * 1024u);

    /* The focused choice is CANCEL; one Cross refuses and starts nothing. */
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(app_state(app)->screen == UI_SCREEN_WORKSPACE);
    int settled = 0;
    for (int i = 0; i < TICK_LIMIT && !settled; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_FAILURE)
            settled = 1;
    }
    CHECK(settled);
    CHECK(strcmp(app_state(app)->preview.reason, "NOT PREVIEWED") == 0);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_retr_count(script.peer) == 0);
    CHECK(fake_peer_size_count(script.peer) == 1);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R17: a volume short of the confirmed size refuses before any sidecar. */
static void test_remote_short_volume(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=5000;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    fake_fs_set_free("ux0:", 100, 1);
    connect_site(app);
    select_remote(app);
    select_remote_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_FAILURE);
    CHECK(ok);
    if (ok)
        CHECK(strcmp(app_state(app)->preview.reason, "NOT ENOUGH SPACE") == 0);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_retr_count(script.peer) == 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* KTD7: the download's own SIZE is the authority; a reply above the confirmed
 * size cancels the transfer and keeps no partial. */
static void test_remote_size_overtaken(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=5000;modify=20240101000000; BIG.BIN\r\n"
        "type=file;size=100;modify=20240101000000; SMALL.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    fake_peer_set_size_supported(script.peer, 1);
    fake_peer_set_exists_path(script.peer, "/BIG.BIN");
    fake_peer_set_exists_size(script.peer, 6000);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "BIG.BIN");
    press(app, INPUT_BIT(INPUT_CROSS));

    int ok = wait_preview_state(app, UI_PREVIEW_FAILURE);
    CHECK(ok);
    if (ok)
        CHECK(strcmp(app_state(app)->preview.reason,
                     "FILE LARGER THAN CONFIRMED") == 0);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_abort_count(script.peer) > 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R15/KTD10: a preview behind an active download says it is waiting and starts
 * once the lane frees. It is 1 OF 1 and never shifts a user batch. */
static void test_preview_queues_behind_transfer(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; BUSY.BIN\r\n"
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "ALPHA\nBRAVO\n");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);

    /* A user download owns the lane and stays there. */
    select_remote_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));
    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1)
            active = 1;
    }
    CHECK(active);

    /* Open the card on the other file while the lane is busy. The pane cursor
     * sits on NOTES.TXT (row 1); Up moves to BUSY.BIN without touching the
     * dock. */
    press(app, INPUT_BIT(INPUT_UP));
    press(app, INPUT_BIT(INPUT_CROSS));
    int queued = 0;
    for (int i = 0; i < TICK_LIMIT && !queued; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_QUEUED)
            queued = 1;
    }
    CHECK(queued);
    CHECK(fake_peer_retr_count(script.peer) == 1);
    CHECK(app_state(app)->preview.state != UI_PREVIEW_CLOSED);

    /* Cancel the user item; the preview starts when the lane frees. */
    fake_peer_set_hold_data(script.peer, 0);
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_NETWORK;
    CHECK(handoff_command_push(app_handoff(app), &cancel) == 1);

    /* The preview passes through READING/FETCHING_TEXT before TEXT; wait for
     * the terminal text state instead of the first non-queued state. */
    CHECK(wait_preview_state(app, UI_PREVIEW_TEXT));
    CHECK(app_state(app)->preview.payload.data != NULL);
    CHECK(strstr((const char *)app_state(app)->preview.payload.data,
                 "BRAVO") != NULL);
    CHECK(app_state(app)->dock.item_index == 1);
    CHECK(app_state(app)->dock.item_total == 1);

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R20/KTD11: a remote folder peek while the lane is busy reports NETWORK BUSY
 * and starts no listing. */
static void test_remote_peek_refused(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=dir;modify=20240101000000; folder\r\n"
        "type=file;size=5;modify=20240101000000; BUSY.BIN\r\n";
    static const char *folder_listing =
        "type=file;size=3;modify=20240101000000; IN.TXT\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_path_listing(script.peer, "/folder", folder_listing);
    fake_peer_set_payload(script.peer, "HELLO");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);

    select_remote_named(app, "BUSY.BIN");
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    press(app, INPUT_BIT(INPUT_CROSS));
    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1)
            active = 1;
    }
    CHECK(active);
    unsigned listings_before = fake_peer_listing_count(script.peer);

    /* Open the busy file's card, then move to the folder row: the card peeks
     * the folder and the lane is still held. */
    select_remote_named(app, "BUSY.BIN");
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(wait_preview_open(app));
    press(app, INPUT_BIT(INPUT_UP));
    int refused = 0;
    for (int i = 0; i < TICK_LIMIT && !refused; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_REFUSED)
            refused = 1;
    }
    CHECK(refused);
    CHECK(fake_peer_listing_count(script.peer) == listings_before);

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R19: a network failure leaves the card open with its reason and no spool. */
static void test_remote_network_failure(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "ALPHA\nBRAVO\n");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1)
            active = 1;
    }
    CHECK(active);
    NetSocket *data = fake_net_last_connected();
    CHECK(data != NULL);
    fake_net_reset_peer(data);

    int failed = 0;
    for (int i = 0; i < TICK_LIMIT && !failed; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_FAILURE)
            failed = 1;
    }
    CHECK(failed);
    CHECK(app_state(app)->preview.state != UI_PREVIEW_CLOSED);
    CHECK(app_state(app)->preview.reason[0] != '\0');

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R4/R16: Circle during a fetch cancels and closes in one press. */
static void test_remote_circle_cancels(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "ALPHA\nBRAVO\n");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1)
            active = 1;
    }
    CHECK(active);

    press(app, INPUT_BIT(INPUT_CIRCLE));
    CHECK(app_state(app)->preview.state == UI_PREVIEW_CLOSED);
    int settled = 0;
    for (int i = 0; i < TICK_LIMIT && !settled; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 0)
            settled = 1;
    }
    CHECK(settled);

    if (peer_started)
        stop_peer_thread(&script, thread);
    CHECK(fake_peer_abort_count(script.peer) > 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));
    CHECK(!fake_fs_exists(
        "ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R13/KTD10: a 600 KB remote image spools through one PREVIEW lane item,
 * renders after the commit rename, and leaves the spool empty. */
static void test_remote_image_600k(void)
{
    s_worker_thread = 0;
    s_seed = big_reset;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    size_t width = 448;
    size_t height = 448;
    size_t row = ((width * 24u + 31u) / 32u) * 4u;
    size_t len = 54 + row * height;
    unsigned char *image = malloc(len);
    CHECK(image != NULL);
    if (image == NULL) {
        app_destroy(app);
        return;
    }
    make_bmp(image, len, (int)width, (int)height);

    char listing[512];
    snprintf(listing, sizeof(listing),
             "type=file;size=%llu;modify=20240101000000; PHOTO.BMP\r\n"
             "type=file;size=100;modify=20240101000000; OTHER.BIN\r\n",
             (unsigned long long)len);
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_size_supported(script.peer, 0);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "PHOTO.BMP");
    press(app, INPUT_BIT(INPUT_CROSS));

    PayloadStream stream;
    memset(&stream, 0, sizeof(stream));
    stream.data = image;
    stream.len = len;
    CHECK(stream_tick(app, script.peer, &stream, UI_PREVIEW_IMAGE));

    int ok = 0;
    for (int i = 0; i < TICK_LIMIT && !ok; ++i) {
        fake_peer_serve(script.peer);
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_IMAGE)
            ok = 1;
    }
    CHECK(ok);
    if (ok) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(preview->payload.width > 0);
        CHECK(preview->payload.height > 0);
        CHECK(preview->payload.data != NULL);
    }
    for (int i = 0; i < 50; ++i) {
        fake_peer_serve(script.peer);
        (void)app_tick(app);
    }
    CHECK(app_state(app)->dock.item_index == 1);
    CHECK(app_state(app)->dock.item_total == 1);
    CHECK(app_state(app)->dock.active == 0);

    press(app, INPUT_BIT(INPUT_CIRCLE));
    for (int i = 0; i < 20; ++i)
        (void)app_tick(app);
    CHECK(app_state(app)->preview.state == UI_PREVIEW_CLOSED);
    CHECK(!big_spool_exists("preview.bin"));
    CHECK(!big_spool_exists("preview.bin.vftp.part"));

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    free(image);
    app_destroy(app);
}

/* AE1/R14/KTD8: an unknown size confirms, then stops at the 5 MB ceiling with
 * the stated reason and keeps the card open. */
static void test_remote_unknown_size_truncates(void)
{
    s_worker_thread = 0;
    s_seed = big_reset;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    size_t len = (size_t)WORKER_PREVIEW_GATE_BYTES + 65536;
    unsigned char *image = malloc(len);
    CHECK(image != NULL);
    if (image == NULL) {
        app_destroy(app);
        return;
    }
    make_bmp(image, len, 4, 4);

    static const char *listing =
        "type=file;modify=20240101000000; HUGE.BMP\r\n"
        "type=file;size=100;modify=20240101000000; OTHER.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_size_supported(script.peer, 0);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "HUGE.BMP");
    press(app, INPUT_BIT(INPUT_CROSS));

    int asked = 0;
    for (int i = 0; i < TICK_LIMIT && !asked; ++i) {
        fake_peer_serve(script.peer);
        (void)app_tick(app);
        if (app_state(app)->screen == UI_SCREEN_CONFIRM &&
            app_state(app)->confirm.kind == UI_CONFIRM_PREVIEW_SIZE)
            asked = 1;
    }
    CHECK(asked);
    CHECK(app_state(app)->confirm.items[0].size_known == 0);

    press(app, INPUT_BIT(INPUT_RIGHT));
    press(app, INPUT_BIT(INPUT_CROSS));

    PayloadStream stream;
    memset(&stream, 0, sizeof(stream));
    stream.data = image;
    stream.len = len;
    CHECK(stream_tick(app, script.peer, &stream, UI_PREVIEW_TRUNCATED));
    CHECK(app_state(app)->preview.state == UI_PREVIEW_TRUNCATED);

    int settled = 0;
    for (int i = 0; i < TICK_LIMIT && !settled; ++i) {
        fake_peer_serve(script.peer);
        (void)app_tick(app);
        if (app_state(app)->dock.active == 0)
            settled = 1;
    }
    CHECK(settled);
    CHECK(strstr(app_state(app)->dock.message, "TRUNCATED AT 5 MB") != NULL);
    CHECK(!big_spool_exists("preview.bin"));
    CHECK(!big_spool_exists("preview.bin.vftp.part"));

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    free(image);
    app_destroy(app);
}

/* R16: moving the cursor during a fetch cancels it and removes the spool
 * before the next preview starts. */
static void test_remote_cursor_move_cancels(void)
{
    s_worker_thread = 0;
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=5;modify=20240101000000; BIG.BIN\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "NOTES.TXT");
    press(app, INPUT_BIT(INPUT_CROSS));

    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1)
            active = 1;
    }
    CHECK(active);
    CHECK(fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));

    /* Up rebinds the card to BIG.BIN: U2 cancels first, the worker aborts the
     * RETR, and only then does the new preview start. Let the peer observe the
     * released hold before the next RETR is scripted. */
    fake_peer_set_hold_data(script.peer, 0);
    for (int i = 0; i < 10; ++i)
        (void)app_tick(app);
    press(app, INPUT_BIT(INPUT_UP));
    int moved = 0;
    for (int i = 0; i < TICK_LIMIT && !moved; ++i) {
        (void)app_tick(app);
        if (strcmp(app_state(app)->preview.name, "BIG.BIN") == 0 &&
            (app_state(app)->preview.state == UI_PREVIEW_TEXT ||
             app_state(app)->preview.state == UI_PREVIEW_HEX))
            moved = 1;
    }
    CHECK(moved);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/spool/preview.bin"));

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* KTD10: a queued preview never shifts a user batch's n OF m. */
static void test_preview_keeps_batch_counter(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=5;modify=20240101000000; A.BIN\r\n"
        "type=file;size=5;modify=20240101000000; B.BIN\r\n"
        "type=file;size=5;modify=20240101000000; C.TXT\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, "HELLO");
    fake_peer_set_hold_data(script.peer, 1);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    select_remote_named(app, "A.BIN");
    press(app, INPUT_BIT(INPUT_SQUARE));
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_SQUARE));
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].mark_count == 2);
    press(app, INPUT_BIT(INPUT_TRIANGLE));
    CHECK(app_state(app)->actions.selected == UI_ACTION_DOWNLOAD);
    press(app, INPUT_BIT(INPUT_CROSS));

    int active = 0;
    for (int i = 0; i < TICK_LIMIT && !active; ++i) {
        (void)app_tick(app);
        if (app_state(app)->dock.active == 1 &&
            app_state(app)->dock.item_total == 2)
            active = 1;
    }
    CHECK(active);
    CHECK(app_state(app)->dock.item_index == 1);
    CHECK(app_state(app)->dock.item_total == 2);

    /* The cursor is on B.BIN; one Down reaches C.TXT without the dock. */
    press(app, INPUT_BIT(INPUT_DOWN));
    press(app, INPUT_BIT(INPUT_CROSS));
    int queued = 0;
    for (int i = 0; i < TICK_LIMIT && !queued; ++i) {
        (void)app_tick(app);
        if (app_state(app)->preview.state == UI_PREVIEW_QUEUED)
            queued = 1;
    }
    CHECK(queued);
    CHECK(app_state(app)->dock.item_index == 1);
    CHECK(app_state(app)->dock.item_total == 2);
    CHECK(app_state(app)->preview.state != UI_PREVIEW_CLOSED);

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* R20: a remote folder peek lists into its own sink and never touches the
 * pane's rows or path. */
static void test_remote_peek_lists(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=dir;modify=20240101000000; folder\r\n"
        "type=file;size=5;modify=20240101000000; FILE.BIN\r\n";
    static const char *folder_listing =
        "type=file;size=3;modify=20240101000000; IN.TXT\r\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_path_listing(script.peer, "/folder", folder_listing);
    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);

    connect_site(app);
    select_remote(app);
    int pane_rows = app_state(app)->panes[UI_PANE_REMOTE].row_count;

    select_remote_named(app, "FILE.BIN");
    press(app, INPUT_BIT(INPUT_CROSS));
    CHECK(wait_preview_open(app));
    press(app, INPUT_BIT(INPUT_UP));

    int peeked = 0;
    for (int i = 0; i < TICK_LIMIT && !peeked; ++i) {
        (void)app_tick(app);
        const UiPreview *preview = &app_state(app)->preview;
        if (preview->state == UI_PREVIEW_FOLDER &&
            preview->payload.entry_count == 1)
            peeked = 1;
    }
    CHECK(peeked);
    if (peeked) {
        const UiPreview *preview = &app_state(app)->preview;
        CHECK(strcmp(preview->name, "folder") == 0);
        CHECK(strcmp(preview->payload.entries[0].name, "IN.TXT") == 0);
        CHECK(preview->entry_count == 1);
    }
    CHECK(app_state(app)->panes[UI_PANE_REMOTE].row_count == pane_rows);
    CHECK(strcmp(app_state(app)->panes[UI_PANE_REMOTE].path, "/") == 0);
    CHECK(fake_peer_cwd(script.peer)[0] == '/');

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* U5: the remote editor opens, saves through a temp and RNTO, refuses a
 * rename, and asks before overwriting a changed remote file. */
static void push_editor(App *app, UiCommandType type, const char *path,
                        int index, int value, const char *text)
{
    UiCommand c;
    memset(&c, 0, sizeof(c));
    c.type = type;
    c.pane = UI_PANE_REMOTE;
    c.index = index;
    c.value = value;
    if (path != NULL)
        snprintf(c.path, sizeof(c.path), "%s", path);
    if (text != NULL)
        snprintf(c.text, sizeof(c.text), "%s", text);
    CHECK(handoff_command_push(app_handoff(app), &c) == 1);
}

static int wait_editor_state(App *app, UiTextEditorState want,
                             HandoffTextEditor *out, int limit)
{
    for (int i = 0; i < limit; ++i) {
        (void)app_tick(app);
        HandoffTextEditor ed;
        if (handoff_texteditor_adopt(app_handoff(app), &ed)) {
            if (ed.state == want) {
                if (out != NULL)
                    *out = ed;
                handoff_texteditor_release(app_handoff(app));
                return 1;
            }
            handoff_texteditor_release(app_handoff(app));
        }
    }
    return 0;
}

/* The peer thread appends the STOR bytes as it drains the data socket; the
 * editor's SAVED state can arrive before the test sees the last append. Wait
 * for the capture to settle instead of reading a partial one. */
static size_t wait_stor_bytes(FakePeer *peer, void *out, size_t cap,
                              size_t want)
{
    size_t n = 0;
    for (int i = 0; i < 100000; ++i) {
        n = fake_peer_stor_bytes(peer, out, cap);
        if (n >= want)
            return n;
        sched_yield();
    }
    return n;
}

static int wait_editor_saved(App *app, HandoffTextEditor *out, int limit)
{
    for (int i = 0; i < limit; ++i) {
        (void)app_tick(app);
        HandoffTextEditor ed;
        if (handoff_texteditor_adopt(app_handoff(app), &ed)) {
            if (ed.state == UI_TEXTEDITOR_OPEN &&
                ed.save == UI_TEXTEDITOR_SAVE_SAVED) {
                if (out != NULL)
                    *out = ed;
                handoff_texteditor_release(app_handoff(app));
                return 1;
            }
            handoff_texteditor_release(app_handoff(app));
        }
    }
    return 0;
}

static int wait_editor_prompt(App *app, UiTextEditorPrompt prompt,
                              HandoffTextEditor *out, int limit)
{
    for (int i = 0; i < limit; ++i) {
        (void)app_tick(app);
        HandoffTextEditor ed;
        if (handoff_texteditor_adopt(app_handoff(app), &ed)) {
            if (ed.prompt == prompt) {
                if (out != NULL)
                    *out = ed;
                handoff_texteditor_release(app_handoff(app));
                return 1;
            }
            handoff_texteditor_release(app_handoff(app));
        }
    }
    return 0;
}

static int wait_error_detail(App *app, const char *detail, int limit)
{
    for (int i = 0; i < limit; ++i) {
        (void)app_tick(app);
        HandoffEvent event;
        while (handoff_event_pop(app_handoff(app), &event)) {
            if (event.kind == HANDOFF_EVT_ERROR &&
                strcmp(event.detail, detail) == 0)
                return 1;
        }
    }
    return 0;
}

static void test_remote_editor(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=100;modify=20240101000000; BIG.BIN\r\n";
    static const char *payload = "ALPHA\nBRAVO\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    if (script.peer == NULL) {
        app_destroy(app);
        return;
    }
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, payload);
    fake_peer_set_exists_path(script.peer, "/NOTES.TXT");
    fake_peer_set_exists_size(script.peer, 12);
    fake_peer_set_mlst_mtime(script.peer, 1000u, 1);

    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);
    connect_site(app);

    push_editor(app, UI_CMD_TEXTEDIT_OPEN, "/NOTES.TXT", 0, 0, NULL);
    HandoffTextEditor ed;
    if (!wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 6000)) {
        HandoffTextEditor last;
        memset(&last, 0, sizeof(last));
        if (handoff_texteditor_adopt(app_handoff(app), &last)) {
            fprintf(stderr, "editor state=%d prompt=%d msg=[%s] path=[%s]\n",
                    (int)last.state, (int)last.prompt, last.message, last.path);
            handoff_texteditor_release(app_handoff(app));
        } else {
            fprintf(stderr, "editor lane empty\n");
        }
        HandoffEvent event;
        while (handoff_event_pop(app_handoff(app), &event))
            fprintf(stderr, "event kind=%d detail=[%s]\n", (int)event.kind,
                    event.detail);
        CHECK(0);
        if (peer_started)
            stop_peer_thread(&script, thread);
        fake_peer_destroy(script.peer);
        app_destroy(app);
        return;
    }
    CHECK(ed.line_count == 2);
    CHECK(ed.dirty == 0);
    CHECK(strcmp(ed.lines[0].text, "ALPHA") == 0);
    CHECK(strcmp(ed.lines[1].text, "BRAVO") == 0);

    /* A remote delete of the open path is refused while the claim is held. */
    {
        UiCommand del;
        memset(&del, 0, sizeof(del));
        del.type = UI_CMD_RUN_ACTION;
        del.pane = UI_PANE_REMOTE;
        del.action = UI_ACTION_DELETE;
        del.source_type = UI_ROW_FILE;
        snprintf(del.path, sizeof(del.path), "%s", "/NOTES.TXT");
        CHECK(handoff_command_push(app_handoff(app), &del) == 1);
        CHECK(wait_error_detail(app, "PATH BUSY", 2000));
    }

    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "ALPHA2");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    CHECK(ed.dirty == 1);

    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(wait_editor_saved(app, &ed, 6000));
    CHECK(!ed.dirty);
    CHECK(strcmp(fake_peer_last_stor(script.peer), "/NOTES.TXT.vtps.part") ==
          0);
    CHECK(fake_peer_rename_count(script.peer) >= 1);
    {
        char stored[64];
        size_t n = wait_stor_bytes(script.peer, stored, sizeof(stored), 13);
        CHECK(n == 13);
        CHECK(memcmp(stored, "ALPHA2\nBRAVO\n", 13) == 0);
    }
    fake_peer_set_exists_size(script.peer, 13);

    /* U6/U7/AE18: a save still queued before its upload cancels with
     * CANCEL_SAVE, leaves the editor dirty, and drops its save temp. */
    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "CANCELME");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    push_editor(app, UI_CMD_TEXTEDIT_CANCEL_SAVE, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 6000));
    CHECK(ed.save == UI_TEXTEDITOR_SAVE_NONE);
    CHECK(ed.queued_save == 0);
    CHECK(ed.dirty == 1);
    CHECK(strcmp(ed.message, "SAVE CANCELLED") == 0);
    CHECK(!fake_fs_exists(PATH_EDITOR_SPOOL_DIR "/save.bin"));

    /* A refused RNTO deletes the temp and leaves the editor dirty. */
    fake_peer_set_rename_fail(script.peer, 1);
    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "ALPHA3");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    {
        int saw = 0;
        for (int i = 0; i < 6000 && !saw; ++i) {
            (void)app_tick(app);
            HandoffTextEditor cur;
            if (handoff_texteditor_adopt(app_handoff(app), &cur)) {
                if (cur.state == UI_TEXTEDITOR_OPEN &&
                    strcmp(cur.message, "SERVER CANNOT REPLACE") == 0) {
                    ed = cur;
                    saw = 1;
                }
                handoff_texteditor_release(app_handoff(app));
            }
        }
        CHECK(saw);
        CHECK(ed.dirty == 1);
    }
    fake_peer_set_rename_fail(script.peer, 0);
    fake_peer_set_exists_size(script.peer, 13);

    /* A changed remote asks before overwrite; the second SAVE accepts. */
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(wait_editor_saved(app, &ed, 6000));
    fake_peer_set_exists_size(script.peer, 13);
    fake_peer_set_exists_size(script.peer, 14);
    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "ALPHA4");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(wait_editor_prompt(app, UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED, &ed,
                             6000));
    CHECK(ed.dirty == 1);
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 1, NULL);
    CHECK(wait_editor_saved(app, &ed, 6000));
    fake_peer_set_exists_size(script.peer, 13);

    /* The OVERWRITE answer does not latch: a later external change asks
     * again instead of overwriting silently (R26). */
    fake_peer_set_exists_size(script.peer, 15);
    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "ALPHA5");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(wait_editor_prompt(app, UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED, &ed,
                             6000));
    CHECK(ed.dirty == 1);
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 1, NULL);
    CHECK(wait_editor_saved(app, &ed, 6000));
    fake_peer_set_exists_size(script.peer, 13);

    push_editor(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_CLOSED, &ed, 2000));

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

/* U9/R12: a new remote text file uses the same editor-first flow; its first
 * save joins the current remote folder, normalizes `.txt`, and creates the
 * target through the temp-plus-rename. */
static void test_remote_editor_new(void)
{
    App *app = make_app(NULL, NULL);
    if (app == NULL)
        return;

    static const char *listing =
        "type=file;size=12;modify=20240101000000; NOTES.TXT\r\n"
        "type=file;size=9;modify=20240101000000; OTHER.TXT\r\n";
    static const char *payload = "ALPHA\nBRAVO\n";
    PeerThread script;
    memset(&script, 0, sizeof(script));
    script.peer = fake_peer_create();
    CHECK(script.peer != NULL);
    if (script.peer == NULL) {
        app_destroy(app);
        return;
    }
    fake_peer_set_listing(script.peer, listing);
    fake_peer_set_payload(script.peer, payload);

    pthread_t thread;
    int peer_started = start_peer_thread(&script, &thread);
    CHECK(peer_started);
    connect_site(app);

    HandoffTextEditor ed;

    push_editor(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 6000));
    CHECK(ed.path[0] == '\0');
    CHECK(ed.line_count == 1);
    CHECK(ed.dirty == 0);

    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "hello");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    CHECK(ed.dirty == 1);
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes");
    CHECK(wait_editor_saved(app, &ed, 6000));
    CHECK(strcmp(ed.path, "/notes.txt") == 0);
    CHECK(strcmp(fake_peer_last_stor(script.peer),
                 "/notes.txt.vtps.part") == 0);
    CHECK(fake_peer_rename_count(script.peer) >= 1);
    {
        char stored[64];
        size_t n = wait_stor_bytes(script.peer, stored, sizeof(stored), 5);
        CHECK(n == 5);
        CHECK(memcmp(stored, "hello", 5) == 0);
    }

    /* An existing remote name asks before replacing it; CANCEL returns to the
     * untitled buffer, and the accepted retry writes. */
    fake_peer_set_exists_path(script.peer, "/notes.txt");
    fake_peer_set_exists_size(script.peer, 5);
    push_editor(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_CLOSED, &ed, 2000));
    push_editor(app, UI_CMD_TEXTEDIT_NEW, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 6000));
    push_editor(app, UI_CMD_TEXTEDIT_EDIT, NULL, 0, 0, "second");
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 1000));
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes");
    CHECK(wait_editor_prompt(app, UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED, &ed,
                             6000));
    CHECK(ed.dirty == 1);
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_OPEN, &ed, 2000));
    CHECK(ed.path[0] == '\0');
    CHECK(ed.dirty == 1);

    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 0, "notes");
    CHECK(wait_editor_prompt(app, UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED, &ed,
                             6000));
    push_editor(app, UI_CMD_TEXTEDIT_SAVE, NULL, 0, 1, NULL);
    CHECK(wait_editor_saved(app, &ed, 6000));
    CHECK(strcmp(ed.path, "/notes.txt") == 0);

    push_editor(app, UI_CMD_TEXTEDIT_CLOSE, NULL, 0, 0, NULL);
    CHECK(wait_editor_state(app, UI_TEXTEDITOR_CLOSED, &ed, 2000));

    if (peer_started)
        stop_peer_thread(&script, thread);
    fake_peer_destroy(script.peer);
    app_destroy(app);
}

int main(void)
{
    test_download_completes();
    test_upload_refresh_refusal();
    test_cancel_stalled_transfer();
    test_server_session_retrieves();
    test_local_text_preview();
    test_local_image_preview();
    test_local_archive_preview();
    test_local_hex_preview();
    test_local_empty_preview();
    test_launch_empties_spool();
    test_remote_text_preview();
    test_remote_symlink_preview();
    test_remote_hex_stops_at_probe();
    test_remote_size_confirm_cancel();
    test_remote_short_volume();
    test_remote_size_overtaken();
    test_preview_queues_behind_transfer();
    test_remote_peek_refused();
    test_remote_network_failure();
    test_remote_circle_cancels();
    test_remote_image_600k();
    test_remote_unknown_size_truncates();
    test_remote_cursor_move_cancels();
    test_preview_keeps_batch_counter();
    test_remote_peek_lists();
    test_remote_editor();
    test_remote_editor_new();

    if (s_failures != 0) {
        fprintf(stderr, "test_app_thread_xfer: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_app_thread_xfer: OK\n");
    return 0;
}
