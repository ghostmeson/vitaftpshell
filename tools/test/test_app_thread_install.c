/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/worker.h"
#include "core/handoff.h"
#include "fake_clock.h"
#include "fake_fs.h"
#include "fake_log.h"
#include "fake_net.h"
#include "fake_power.h"
#include "fake_promoter.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static Handoff s_handoff;

static int load_fixture(const char *name, unsigned char *buf, size_t cap,
                        size_t *len)
{
    static const char *const DIRS[] = {
        "tools/test/fixtures/install", "./fixtures/install",
        "../tools/test/fixtures/install", "../../tools/test/fixtures/install"};

    for (size_t i = 0; i < sizeof(DIRS) / sizeof(DIRS[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", DIRS[i], name);
        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;
        size_t got = fread(buf, 1, cap, file);
        fclose(file);
        *len = got;
        return 1;
    }
    /* The encrypted ZIP predates the install fixtures and lives one level up. */
    for (size_t i = 0; i < sizeof(DIRS) / sizeof(DIRS[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/../%s", DIRS[i], name);
        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;
        size_t got = fread(buf, 1, cap, file);
        fclose(file);
        *len = got;
        return 1;
    }
    return 0;
}

static void seed_fixture(const char *path, const char *fixture)
{
    unsigned char buf[512 * 1024];
    size_t len = 0;
    CHECK(load_fixture(fixture, buf, sizeof(buf), &len));
    if (len > 0)
        fake_fs_seed_file(path, buf, len);
}

static Worker *make_worker(void)
{
    fake_net_reset();
    fake_fs_reset();
    fake_clock_reset();
    fake_log_reset();
    fake_power_reset();
    fake_promoter_reset();

    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_dir("ux0:app");

    memset(&s_handoff, 0, sizeof(s_handoff));
    handoff_init(&s_handoff);

    WorkerPorts ports;
    memset(&ports, 0, sizeof(ports));
    ports.net = fake_net_port();
    ports.fs = fake_fs_port();
    ports.clock = fake_clock_port();
    ports.log = fake_log_port();
    ports.power = fake_power_port();
    ports.promoter = fake_promoter_port();

    /* D127: the app initializes the power port before the worker starts;
     * this harness builds the worker directly, so it does the same. */
    CHECK(ports.power->init(ports.power->ctx) == 1);

    Worker *worker = worker_create(&ports, &s_handoff);
    CHECK(worker != NULL);
    if (worker == NULL)
        return NULL;
    worker_start(worker);
    worker_step(worker);
    return worker;
}

static int find_terminal(HandoffEvent *out)
{
    for (;;) {
        HandoffEvent event;
        if (!handoff_event_pop(&s_handoff, &event))
            return 0;
        if (event.direction == XFER_DIR_LOCAL_INSTALL &&
            (event.kind == HANDOFF_EVT_TRANSFER_DONE ||
             event.kind == HANDOFF_EVT_TRANSFER_CANCELLED)) {
            *out = event;
            return 1;
        }
    }
}

/* Drive the worker to the install's terminal, finishing each promoter start
 * with `result`. Returns the terminal event. */
static HandoffEvent run_install(Worker *worker, int result)
{
    HandoffEvent terminal;
    memset(&terminal, 0, sizeof(terminal));

    for (int i = 0; i < 4000; ++i) {
        worker_step(worker);
        PromoterPort *promoter = fake_promoter_port();
        if (promoter->state(promoter->ctx) == PROMOTER_RUNNING)
            fake_promoter_finish(result);
        if (!worker_install_active(worker))
            break;
    }
    CHECK(!worker_install_active(worker));
    CHECK(find_terminal(&terminal));
    return terminal;
}

static void pump_until_promote(Worker *worker)
{
    for (int i = 0; i < 400 && fake_promoter_starts() == 0 &&
                        worker_install_active(worker);
         ++i)
        worker_step(worker);
}

static InstallInfo preflight(Worker *worker, const char *path, int *ok)
{
    InstallInfo info;
    char reason[160];
    memset(&info, 0, sizeof(info));
    reason[0] = '\0';
    *ok = worker_install_preflight(worker, path, &info, reason,
                                   sizeof(reason));
    if (!*ok)
        fprintf(stderr, "preflight %s: %s\n", path, reason);
    return info;
}

static void start_single(Worker *worker, const char *path,
                         const InstallInfo *info)
{
    const char *paths[1] = {path};
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.batch = 0;
    request.count = 1;
    request.paths = paths;
    request.confirmed = info;
    CHECK(worker_install_begin(worker, &request) == 1);
}

static void test_single_install(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample.vpk", &ok);
    CHECK(ok);
    CHECK(strcmp(info.title_id, "HOMEBREW1") == 0);
    CHECK(strcmp(info.version, "01.00") == 0);
    CHECK(info.state == INSTALL_STATE_NEW);
    CHECK(info.permission == INSTALL_PERM_STANDARD);
    CHECK(info.unpacked_known == 1);

    start_single(worker, "ux0:data/sample.vpk", &info);
    worker_step(worker);
    CHECK(fake_power_held());
    pump_until_promote(worker);
    CHECK(fake_promoter_starts() == 1);
    char start_dir[PATH_MAX_LEN];
    fake_promoter_last_dir(start_dir, sizeof(start_dir));
    CHECK(strcmp(start_dir, "ux0:data/vitaFTPShell/install") == 0);

    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 1);
    CHECK(strcmp(terminal.detail, "INSTALLED") == 0);
    CHECK(terminal.item_index == 1);
    CHECK(terminal.item_total == 1);
    CHECK(!fake_power_held());
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));
    CHECK(fake_fs_exists("ux0:data/sample.vpk"));

    worker_destroy(worker);
}

static void test_update(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    fake_fs_add_dir("ux0:app/HOMEBREW1");
    fake_fs_add_dir("ux0:app/HOMEBREW1/sce_sys");
    seed_fixture("ux0:app/HOMEBREW1/sce_sys/param.sfo",
                 "installed-homebrew1.sfo");
    seed_fixture("ux0:data/sample-update.vpk", "sample-update.vpk");

    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample-update.vpk", &ok);
    CHECK(ok);
    CHECK(info.state == INSTALL_STATE_UPDATE);
    CHECK(info.installed_version_known == 1);
    CHECK(strcmp(info.installed_version, "01.00") == 0);
    CHECK(strcmp(info.version, "02.00") == 0);

    start_single(worker, "ux0:data/sample-update.vpk", &info);
    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 1);
    CHECK(strcmp(terminal.detail, "UPDATED") == 0);

    worker_destroy(worker);
}

static void test_batch(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    seed_fixture("ux0:data/sample-batch.vpk", "sample-batch.vpk");

    int ok1 = 0;
    int ok2 = 0;
    InstallInfo first = preflight(worker, "ux0:data/sample.vpk", &ok1);
    InstallInfo second = preflight(worker, "ux0:data/sample-batch.vpk", &ok2);
    CHECK(ok1 && ok2);

    const char *paths[2] = {"ux0:data/sample.vpk",
                            "ux0:data/sample-batch.vpk"};
    InstallInfo confirmed[2] = {first, second};
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.batch = 1;
    request.count = 2;
    request.paths = paths;
    request.confirmed = confirmed;
    CHECK(worker_install_begin(worker, &request) == 1);

    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 1);
    CHECK(strcmp(terminal.detail, "2 INSTALLED, 0 FAILED") == 0);
    CHECK(terminal.item_total == 2);
    CHECK(terminal.batch_failed == 0);
    CHECK(fake_promoter_starts() == 2);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));
    CHECK(fake_fs_exists("ux0:data/sample.vpk"));
    CHECK(fake_fs_exists("ux0:data/sample-batch.vpk"));

    worker_destroy(worker);
}

static void test_batch_self_update_last(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample-self.vpk", "sample-self.vpk");
    seed_fixture("ux0:data/sample.vpk", "sample.vpk");

    int ok1 = 0;
    int ok2 = 0;
    InstallInfo self = preflight(worker, "ux0:data/sample-self.vpk", &ok1);
    InstallInfo other = preflight(worker, "ux0:data/sample.vpk", &ok2);
    CHECK(ok1 && ok2);
    CHECK(self.restart_required == 1);
    CHECK(other.restart_required == 0);

    const char *paths[2] = {"ux0:data/sample-self.vpk", "ux0:data/sample.vpk"};
    InstallInfo confirmed[2] = {self, other};
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.batch = 1;
    request.count = 2;
    request.paths = paths;
    request.confirmed = confirmed;
    CHECK(worker_install_begin(worker, &request) == 1);

    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 1);
    CHECK(strcmp(terminal.detail, "2 INSTALLED, 0 FAILED") == 0);
    CHECK(terminal.notice == 1);

    worker_destroy(worker);
}

static void test_promote_failure(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample.vpk", &ok);
    CHECK(ok);
    start_single(worker, "ux0:data/sample.vpk", &info);

    HandoffEvent terminal = run_install(worker, -2);
    CHECK(terminal.ok == 0);
    CHECK(strncmp(terminal.detail, "PROMOTE FAILED", 14) == 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));
    CHECK(fake_fs_exists("ux0:data/sample.vpk"));

    worker_destroy(worker);
}

static void test_promote_start_failure(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample.vpk", &ok);
    CHECK(ok);
    start_single(worker, "ux0:data/sample.vpk", &info);
    fake_promoter_fail_start(-5);

    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 0);
    CHECK(strcmp(terminal.detail, "PROMOTE FAILED -5") == 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));

    worker_destroy(worker);
}

static void test_cancel(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample-cancel.vpk", "sample-cancel.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample-cancel.vpk", &ok);
    CHECK(ok);
    start_single(worker, "ux0:data/sample-cancel.vpk", &info);

    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(&s_handoff, &cancel));

    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.kind == HANDOFF_EVT_TRANSFER_CANCELLED);
    CHECK(terminal.ok == 0);
    CHECK(strcmp(terminal.detail, "CANCELLED") == 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));
    CHECK(fake_fs_exists("ux0:data/sample-cancel.vpk"));

    worker_destroy(worker);
}

static void test_package_changed(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample.vpk", &ok);
    CHECK(ok);

    /* Replace the confirmed package with different bytes before the job. */
    seed_fixture("ux0:data/sample.vpk", "sample-batch.vpk");
    start_single(worker, "ux0:data/sample.vpk", &info);

    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 0);
    CHECK(strcmp(terminal.detail, "PACKAGE CHANGED") == 0);
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));

    worker_destroy(worker);
}

static void test_free_space(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    fake_fs_set_free("ux0:", 1, 1);

    InstallInfo info;
    char reason[160];
    reason[0] = '\0';
    CHECK(worker_install_preflight(worker, "ux0:data/sample.vpk", &info,
                                   reason, sizeof(reason)) == 0);
    CHECK(strncmp(reason, "NOT ENOUGH SPACE", 16) == 0);
    CHECK(info.title_id[0] == '\0');

    worker_destroy(worker);
}

static void test_second_install_refused(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample-cancel.vpk", "sample-cancel.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "ux0:data/sample-cancel.vpk", &ok);
    CHECK(ok);
    start_single(worker, "ux0:data/sample-cancel.vpk", &info);

    const char *paths[1] = {"ux0:data/sample-cancel.vpk"};
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = UI_PANE_LOCAL;
    request.count = 1;
    request.paths = paths;
    request.confirmed = &info;
    CHECK(worker_install_begin(worker, &request) == 0);

    HandoffEvent event;
    int saw_error = 0;
    while (handoff_event_pop(&s_handoff, &event)) {
        if (event.kind == HANDOFF_EVT_ERROR &&
            strcmp(event.detail, "INSTALL IN PROGRESS") == 0)
            saw_error = 1;
    }
    CHECK(saw_error);

    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_CANCEL_LOCAL;
    CHECK(handoff_command_push(&s_handoff, &cancel));
    (void)run_install(worker, 0);
    worker_destroy(worker);
}

static void test_encrypted_refused(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/secret.vpk", "zipcrypto.zip");
    InstallInfo info;
    char reason[160];
    memset(&info, 0, sizeof(info));
    reason[0] = '\0';
    CHECK(worker_install_preflight(worker, "ux0:data/secret.vpk", &info,
                                   reason, sizeof(reason)) == 0);
    CHECK(strstr(reason, "ENCRYPTED") != NULL);
    CHECK(!worker_install_active(worker));
    worker_destroy(worker);
}

static void test_read_only_source(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    fake_fs_add_dir("app0:");
    seed_fixture("app0:sample.vpk", "sample.vpk");
    int ok = 0;
    InstallInfo info = preflight(worker, "app0:sample.vpk", &ok);
    CHECK(ok);
    CHECK(strcmp(info.title_id, "HOMEBREW1") == 0);

    start_single(worker, "app0:sample.vpk", &info);
    HandoffEvent terminal = run_install(worker, 0);
    CHECK(terminal.ok == 1);
    CHECK(fake_fs_exists("app0:sample.vpk"));
    CHECK(!fake_fs_exists("ux0:data/vitaFTPShell/install"));

    worker_destroy(worker);
}

static void test_remote_prompt_file(void)
{
    Worker *worker = make_worker();
    if (worker == NULL)
        return;

    seed_fixture("ux0:data/sample.vpk", "sample.vpk");
    CHECK(worker_install_prompt_file(worker, "ux0:data/sample.vpk") == 1);

    int batch = 0;
    int valid = 0;
    int count = 0;
    char detail[160];
    InstallInfo items[INSTALL_BATCH_MAX];
    detail[0] = '\0';
    CHECK(handoff_install_copy(&s_handoff, &batch, &valid, items, &count,
                               detail, sizeof(detail)) == 1);
    CHECK(valid == 1);
    CHECK(batch == 0);
    CHECK(count == 1);
    CHECK(strcmp(items[0].title_id, "HOMEBREW1") == 0);
    CHECK(strcmp(items[0].source, "ux0:data/sample.vpk") == 0);

    /* A second request while the card is pending is refused. */
    CHECK(worker_install_prompt_file(worker, "ux0:data/sample.vpk") == 0);
    HandoffEvent event;
    int saw_busy = 0;
    while (handoff_event_pop(&s_handoff, &event)) {
        if (event.kind == HANDOFF_EVT_ERROR &&
            strcmp(event.detail, "INSTALL IN PROGRESS") == 0)
            saw_busy = 1;
    }
    CHECK(saw_busy);

    /* Cancelling the card clears the pending snapshot. */
    UiCommand cancel;
    memset(&cancel, 0, sizeof(cancel));
    cancel.type = UI_CMD_INSTALL_CANCEL;
    CHECK(handoff_command_push(&s_handoff, &cancel));
    worker_step(worker);
    CHECK(worker_install_prompt_file(worker, "ux0:data/sample.vpk") == 1);

    worker_destroy(worker);
}

int main(void)
{
    test_single_install();
    test_update();
    test_batch();
    test_batch_self_update_last();
    test_promote_failure();
    test_promote_start_failure();
    test_cancel();
    test_package_changed();
    test_free_space();
    test_encrypted_refused();
    test_read_only_source();
    test_remote_prompt_file();
    test_second_install_refused();

    if (s_failures != 0) {
        fprintf(stderr, "test_app_thread_install: %d failure(s)\n",
                s_failures);
        return 1;
    }
    printf("test_app_thread_install: OK\n");
    return 0;
}
