/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_APP_WORKER_H
#define VFTP_APP_WORKER_H

#include "core/ftp/client.h"
#include "core/ftp/server.h"
#include "core/handoff.h"
#include "core/settings.h"
#include "core/site.h"
#include "core/xfer.h"
#include "core/xfer_plan.h"
#include "platform/clock.h"
#include "platform/fs.h"
#include "platform/log.h"
#include "platform/net.h"

/* The worker's step cadence; it sleeps this long between worker_step calls. */
#define WORKER_TICK_MS 8
/* The recursive folder scan's fixed depth. The build gate reads this header,
 * so the constant and the check cannot drift (U8). */
#define WORKER_REMOTE_DEPTH 32

/*
 * The one worker (D38). It owns the FTP client, the FTP server, the transfer
 * queue, the local executor, the site book, the settings, and the log. It
 * reads commands from the handoff and publishes events and listing
 * generations. It never draws and never reads UiState.
 *
 * `worker_step` is public so the host integration test can drive the real
 * worker without a thread. The app's threaded mode calls the same function in
 * a loop.
 */

#define WORKER_LIST_CAP 2000
/* U2: the roots one walk may list. A folder transfer starts from one pane's
 * marked set, whose ceiling is the clipboard cap. */
#define WORKER_WALK_ROOTS UI_CLIP_MAX
/* KTD7/KTD8: the size gate that asks before a remote preview downloads, and
 * the ceiling an unknown-size file stops at. */
#define WORKER_PREVIEW_GATE_BYTES (5u * 1024u * 1024u)
/* The card's own entry sinks: a folder peek and one archive level. The worker
 * keeps them in its heap preview; the app copies them for the drawn payload. */
#define WORKER_PREVIEW_ENTRIES 512
/*
 * KTD10: the card's own lane word. A preview owns the network lane under
 * XFER_DIR_PREVIEW, reports 1 OF 1, and never enters the batch counters.
 *
 * HANDOFF_PREVIEW_STATE records carry the card's state word in `count` (a
 * UiPreviewState), the reason bytes in `data` for FAILURE/REFUSED, the body
 * bytes in `data` for FETCHING_TEXT and TRUNCATED, and the received-byte count
 * in `len` for FETCHING_IMAGE (data NULL). A HANDOFF_PREVIEW_ENTRIES record
 * carries the level's rows in `data`/`count`, its archive depth in `height`,
 * and 1 in `width` when the rows are an archive level (0 for a folder peek).
 */
/* KTD8: every view's listing arena must fit inside this named ceiling:
 * UI_PANE_COUNT * HANDOFF_LIST_GENS * WORKER_LIST_CAP * sizeof(UiRow). */
#define WORKER_LISTING_ARENA_BUDGET_BYTES (6u * 1024u * 1024u)
#define WORKER_FACTS_MAX 1024

typedef struct {
    NetPort *net;
    FsPort *fs;
    ClockPort *clock;
    LogPort *log;
    const char *store_dir; /* NULL means STORE_DIR */
} WorkerPorts;

/*
 * U7: the local lane's one owner (KTD7). FsOpRun and the plan waiting on a
 * reservation are internal; the archive jobs (U8/U9) take the lane through
 * worker_local_begin and release it through worker_local_end after their one
 * terminal. The busy gate and the dock cancel treat every kind but NONE as
 * occupied, while only a running kind zeroes the network tick wait.
 */
typedef enum {
    LOCAL_JOB_NONE = 0,
    LOCAL_JOB_RUN,     /* FsOpRun is stepping through its plan */
    LOCAL_JOB_WAIT,    /* the plan waits on a reservation prompt */
    LOCAL_JOB_EXTRACT, /* U8: archive extraction owns the lane */
    LOCAL_JOB_COMPRESS /* U9: ZIP creation owns the lane */
} LocalJobKind;

typedef struct Worker Worker;

Worker *worker_create(const WorkerPorts *ports, Handoff *handoff);
void worker_destroy(Worker *worker);

/* Load the book, settings, and local path; seed the example site if empty. */
void worker_start(Worker *worker);

/* One bounded slice: commands, engine ticks, queue pump, published facts. */
void worker_step(Worker *worker);

int worker_quit(const Worker *worker);

/*
 * U7: the local lane owner. `worker_local_begin` takes the lane for an archive
 * job and refuses while any local job kind occupies it. `owner` is the heap job
 * the job frees at its terminal; the lane never dereferences it.
 * `worker_local_end` releases the lane and every local reservation after the
 * job's one terminal, and is safe when the lane is already idle.
 *
 * `worker_local_cancel_pending` is the latch a dock cancel sets; the archive
 * pump reads it exactly like the FsOpRun executor reads its cancel callback.
 * `worker_local_net_wait_ms` is the tick wait: zero while a running local job
 * needs the worker's step, the normal network wait while a plan only waits on
 * a reservation. `worker_local_reload_tree` refreshes the views showing
 * `folder` or a folder inside it once, for an archive terminal that rewrote the
 * wrapper.
 */
int worker_local_begin(Worker *worker, LocalJobKind kind, void *owner);
void worker_local_end(Worker *worker);
LocalJobKind worker_local_kind(const Worker *worker);
int worker_local_busy(const Worker *worker);
int worker_local_cancel_pending(const Worker *worker);
unsigned worker_local_net_wait_ms(const Worker *worker);
void worker_local_reload_tree(Worker *worker, const char *folder);

/*
 * U7/R33: the archive lane's dock direction and its one terminal log line. The
 * direction helper returns 0 when the lane is not an archive job. The log
 * helper writes LOGEV_LOG, never LOGEV_TRANSFER_DONE, so the archive terminal
 * stays out of the transfer-completion metric.
 */
int worker_local_archive_direction(const Worker *worker, XferDirection *out);
void worker_local_log_archive(Worker *worker, const char *path,
                              const char *detail);

/*
 * U2: a job's private remote walk (KTD3). The worker borrows the plan — the
 * caller creates, seeds, and frees it — and fills it from listings of its own:
 * no pane row, path, or generation is ever written. `roots` are the absolute
 * remote folders that the plan's first `root_count` root entries stand for, in
 * the same order, and both the array and the strings must stay valid until the
 * walk ends or is cancelled. A download plan is walked from its sources; an
 * upload plan needs the local side and is refused here until the job owns it
 * (U3).
 *
 * `begin` returns 1 when the walk owns the listing stream. It only prepares:
 * the first folder is listed from `worker_step` once the client is READY, so
 * a walk begun during a connect waits for it. A second begin refuses while one
 * is running. `done` is 1 only when the walk reached the end and
 * `xfer_plan_finalize` accepted the plan; a cancel or a lost session stops the
 * walk with the plan unfinished and `done` 0, for the caller to discard.
 * `worker_walk_plan` returns the plan last given to a begin, while the caller
 * still owns it. Nothing here publishes a pane row, a path, or a generation.
 */
int worker_walk_begin(Worker *worker, XferPlan *plan,
                      const char *const *roots, int root_count);
void worker_walk_cancel(Worker *worker);
int worker_walk_active(const Worker *worker);
int worker_walk_done(const Worker *worker);
XferPlan *worker_walk_plan(Worker *worker);
/* Folders the walk has listed to the end, for the dock's SCANNING line (R3). */
int worker_walk_folders(const Worker *worker);
/* The last refusal or stop reason, "" before one (for the job's terminal). */
const char *worker_walk_refusal(const Worker *worker);

/*
 * U3/U4: the one cross-pane folder job.
 *
 * A request names one marked set and one destination folder. `direction`
 * decides which side is remote: a download's sources are absolute remote paths
 * and its destination is a local folder; an upload's sources are local paths
 * and its destination is a remote folder. `types` and `sizes` are optional
 * per-root hints from the pane (UI_ROW_FILE or UI_ROW_DIR); an upload stats
 * each local source anyway. `move` verifies the copy and then deletes the
 * sources; `origin` is the view that issued the job, used for the report
 * folder when U7 writes it.
 *
 * `worker_folder_begin` claims the network lane and returns 0 with an error
 * event when the lane is busy, the session is not ready, or a job is already
 * running. One job owns the lane for its whole life; a second folder transfer
 * is refused while a file transfer still queues behind it.
 */
typedef struct {
    XferPlanDirection direction;
    int move;
    UiPane origin;
    const char *destination; /* local folder (download) or remote (upload) */
    int source_count;
    const char *const *sources;
    const int *types;
    const uint64_t *sizes;
    const int *size_known;
} WorkerFolderRequest;

int worker_folder_begin(Worker *worker, const WorkerFolderRequest *request);
int worker_folder_active(const Worker *worker);
/* XFER_PHASE_NONE when no job is running. */
XferPhase worker_folder_phase(const Worker *worker);
/* The one-terminal invariant: a job emits exactly one terminal, and a test can
 * count them to prove a session loss, a cancel, and a phase exit did not each
 * emit their own. */
unsigned worker_folder_terminal_count(const Worker *worker);
/* The last job's skipped-entry count, for the dock's honest partial report. */
int worker_folder_last_skipped(const Worker *worker);

/* Valid after worker_start and before the worker thread runs. The app copies
 * what it needs; nothing else reads these across threads. */
const Settings *worker_settings(const Worker *worker);
const SiteBook *worker_sites(const Worker *worker);

#endif
