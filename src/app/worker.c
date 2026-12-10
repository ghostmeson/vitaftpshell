/* SPDX-License-Identifier: GPL-3.0-only */

#include "app/worker.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/cause.h"
#include "core/editplan.h"
#include "core/fileicon.h"
#include "core/fmt.h"
#include "core/ftp/ftp.h"
#include "core/install.h"
#include "core/pkg_header.h"
#include "core/sha1.h"
#include "core/ftp/limits.h"
#include "core/archive_plan.h"
#include "core/fsop_plan.h"
#include "core/fsop_run.h"
#include "core/logev.h"
#include "core/path.h"
#include "core/previewfmt.h"
#include "core/report.h"
#include "core/reserve.h"
#include "core/store.h"
#include "core/textbuf.h"
#include "decode/archive.h"
#include "decode/archive_write.h"
#include "decode/decode.h"
#include "gfx/draw.h"
#include "gfx/layout.h"
#include "gfx/type.h"
#include "ui/preview.h"

#ifndef VFTPSHELL_VERSION
#define VFTPSHELL_VERSION "dev"
#endif
#ifndef VFTPSHELL_BUILD
#define VFTPSHELL_BUILD 0
#endif

#define WORKER_CMD_BUDGET 8
/* A batch terminal waits this long for any last item to land before it books
 * the remainder as failed. */
#define WORKER_BATCH_IDLE_MS 250
/* One local slice per worker step; the network engine ticks before it. */
#define WORKER_NET_WAIT_MS 50
#define WORKER_LOCAL_BYTES_PER_STEP (64u * 1024u)
#define WORKER_LOCAL_SLICE_MS 6
#define WORKER_LOCAL_STEPS_MAX 16
#define WORKER_CONFIRM_ITEMS HANDOFF_CONFIRM_ITEMS
/* KTD7: one local item changes at most two parent folders, and one clipboard
 * batch carries UI_CLIP_MAX items, so the deduped set cannot overflow. */
#define WORKER_CHANGED_DIRS_MAX (UI_CLIP_MAX * 2)
#define WORKER_FOLDER_GONE_TEXT "FOLDER GONE"
/* U10/R13: the lazy read-only probe's remote name and local empty source. */
#define WORKER_PROBE_NAME ".vtps.probe"
#define WORKER_PROBE_LOCAL PATH_EDITOR_SPOOL_DIR "/probe.bin"
typedef enum {
    PROBE_STAGE_NONE = 0,
    PROBE_STAGE_CHECK,
    PROBE_STAGE_MKD,
    PROBE_STAGE_RMD,
    PROBE_STAGE_STOR,
    PROBE_STAGE_DELE
} ProbeStage;
/* The editor and the start path share the server's own range, so a port the
 * user can enter is a port the server can bind. */
#define WORKER_SERVER_PORT_MIN FTP_SERVER_PORT_MIN
#define WORKER_SERVER_PORT_MAX FTP_SERVER_PORT_MAX

/* Which prompt owns the answer. A bare int let the local-action arm vanish
 * without a compiler warning; the enum makes a missing case loud. */
typedef enum {
    PENDING_NONE = 0,
    PENDING_TRANSFER,
    PENDING_LOCAL_CONFLICT,
    PENDING_BATCH_CONFLICT,
    PENDING_BUSY,
    PENDING_REMOTE_WAIT,
    PENDING_FOLDER_CONFLICT,
    PENDING_FOLDER_MOVE,
    PENDING_FOLDER_BUSY,
    PENDING_ARCHIVE_CONFLICT,
    /* U9: the creation job's target question is answered by kind, so a stale
     * card cannot answer another prompt. */
    PENDING_CREATE_TARGET
} PendingKind;

/* What a preflight parent-listing refresh did. The caller must tell them apart:
 * a held command slot is retried, a started listing owns the lane until it
 * ends, and an uncollected listing leaves the destination untyped (KTD5). */
typedef enum {
    UPLOAD_REFRESH_UNTYPED = 0,
    UPLOAD_REFRESH_BUSY,
    UPLOAD_REFRESH_STARTED,
    UPLOAD_REFRESH_UNCOLLECTED
} UploadRefresh;

typedef struct {
    int valid;
    PendingKind kind;
    unsigned prompt_id;
    UiCommand command;
    XferItem item;
    FsOpConflict conflict;
} PendingWork;

typedef struct {
    int active;
    unsigned id;
    unsigned dropped_id;
    int total;
    int index;
    int done;
    int skipped;
    int failed;
    int cancelled;
    XferDirection direction;
    uint64_t started_ms;
    uint64_t last_ms;
    uint64_t bytes_done;
    uint64_t bytes_total;
    int total_known;
} LocalBatch;

/* One row of a local confirm. A batch names its real replacements first and
 * then the items already in the destination, which stay (R19, KTD6). */
typedef struct {
    Path path;
    uint64_t size;
    int size_known;
    int stays;
} PromptItem;

/*
 * U2: the private remote walk (KTD3). It borrows the caller's plan and root
 * paths and fills plan entries from listings it starts itself; the pane's
 * rows, path, and generation are never written. `request` is the walk's own
 * listing in flight: `token` identifies the walk, and the pair keeps a user
 * listing of the same path from entering the plan. Everything is reset by the
 * next begin, so a cancelled walk leaves only its unfinished plan behind.
 */
typedef struct {
    int active;      /* folders are still being listed */
    int done;        /* the walk finalized the plan and it may run */
    int cancel;      /* a cancel latched before the walk stopped */
    int abort;       /* the plan refused a row; stop at the next pump */
    XferPlan *plan;  /* borrowed; the caller frees it */
    unsigned token;  /* this walk's identity, moved on by begin and cancel */
    unsigned request; /* the token of the listing the walk started, else 0 */
    char roots[WORKER_WALK_ROOTS][PATH_MAX_LEN]; /* normalized remote roots */
    int root_count;
    char path[PATH_MAX_LEN]; /* the folder the current listing fills */
    int dir;                 /* the plan entry the current listing fills */
    int retry_dir;           /* a popped folder whose request must be retried */
    int folders;             /* folders listed to the end */
    int rows;                /* rows collected for the current folder */
    int overflow;            /* rows past WORKER_LIST_CAP in the folder */
    char refusal[128];       /* the last refusal or stop reason */
} Walk;

/*
 * U3/U4: the one cross-pane folder job (KTD1). It is heap-owned because it
 * carries the plan, and its local steps run inside its own pump rather than as
 * a local-lane batch. One phase machine; every exit goes through
 * folder_job_end, which emits exactly one terminal.
 */
typedef enum {
    FOLDER_STAGE_SCAN = 0,
    FOLDER_STAGE_CONFLICT,
    FOLDER_STAGE_MOVE_CONFIRM,
    FOLDER_STAGE_COPY,
    FOLDER_STAGE_VERIFY,
    FOLDER_STAGE_DELETE,
    FOLDER_STAGE_TERMINAL
} FolderStage;

/* What the job's private listing currently fills. Neither kind ever publishes
 * a pane row, path, or generation (the visible pane must not move). */
typedef enum {
    FOLDER_LIST_NONE = 0,
    FOLDER_LIST_DEST,   /* an upload's existing destination folder */
    FOLDER_LIST_VERIFY  /* a destination folder during verification */
} FolderListKind;

typedef struct {
    XferPlan *plan;
    FolderStage stage;
    int move;
    UiPane origin;
    /* R21's folder is resolved at the start, not at the terminal. */
    char report_folder[PATH_MAX_LEN];
    char dest_folder[PATH_MAX_LEN];

    char roots[WORKER_WALK_ROOTS][PATH_MAX_LEN];
    int root_count;

    int conflict_asked;
    int move_asked;
    int conflict_skip;

    /* KTD11: the local tree root reservations, taken one root at a time so a
     * held path can ask WAIT/SKIP/CANCEL before the scan starts. */
    int reserve_index;
    int walk_started;
    int busy_root;
    int busy_wait;
    int busy_prompt;

    /* SCAN, upload side: the local walk and the destination listings. */
    int local_walk_done;
    int dest_root_listed;
    int dest_scan_index;
    int dest_retry;
    int dest_retry_parent;
    char dest_retry_path[PATH_MAX_LEN];
    uint8_t dest_present[XFER_PLAN_ENTRY_MAX];

    /* The job's own listing request; shared by the upload scan and verify. */
    FolderListKind listing_kind;
    int listing_active;
    int listing_parent;
    char listing_path[PATH_MAX_LEN];
    int listing_rows;
    int listing_overflow;

    /* COPY: one entry at a time, the next only after OP_DONE. */
    int copy_started;
    int copy_index;
    int current;   /* the entry in flight, or -1 */
    int awaiting;  /* a client operation for this job is in flight */
    int awaiting_op;
    int store_started; /* the STOR was accepted: a remote partial may exist */
    int cleanup;   /* deleting a failed upload's remote partial */
    int cleanup_pending;
    char cleanup_path[PATH_MAX_LEN];
    uint64_t done_bytes;
    int entries_done;
    int entry_total;
    int cancel;
    int skips;
    int progress_entries;
    int progress_folders;

    /* VERIFY: one destination folder at a time, local or remote, then the
     * MLST/SIZE (or stat) fallback when the listing overflowed the collector. */
    int verify_index;
    int verify_local;
    int verify_probe_parent;
    int verify_probe_index;
    int verify_probing;
    int verify_probe_entry;
    int verify_probe_mlst;
    int verify_force_size;
    int verify_overflow;
    int verify_retry;
    int verify_retry_parent;
    char verify_retry_path[PATH_MAX_LEN];

    /* DELETE: bottom-up over the plan's delete list. */
    int delete_checked;
    int delete_started;
    int delete_index;
    int delete_total;
    int deleted;

    uint64_t start_ms;
    int terminal;
    OpCause cause;
    OpStage stage_reason;
    char detail[160];
} FolderJob;

/*
 * U8: the one preview job (KTD6-KTD11). Heap-owned beside the Worker because
 * the mirror and the entry sinks are large. One job exists at a time; a
 * cancel drains before the next begin starts.
 */
typedef enum {
    PREVIEW_STAGE_IDLE = 0,
    PREVIEW_STAGE_START,     /* the job is bound and wants the lane */
    PREVIEW_STAGE_PREFLIGHT, /* our SIZE query is in flight */
    PREVIEW_STAGE_CONFIRM,   /* the size confirm is open */
    PREVIEW_STAGE_QUEUED,    /* the lane is busy; the card says so */
    PREVIEW_STAGE_DOWNLOAD,  /* RETR is running into the spool */
    PREVIEW_STAGE_CANCEL_WAIT, /* the client is aborting; clean on terminal */
    PREVIEW_STAGE_PEEK,      /* our own remote listing is running */
    PREVIEW_STAGE_DONE,      /* the card's content is published */
    PREVIEW_STAGE_PASSWORD   /* U11: an encrypted entry waits for a value */
} PreviewStage;

/* Snapshot buffers published to the lane. The writer may free one only when
 * neither slot references it, so a slow reader never draws freed bytes. */
#define PREVIEW_SNAPSHOT_MAX 4
/* Fallbacks only when the settled layout is unavailable; a zero width would
 * erase the wrapped text. The live values come from layout_card_body. */
#define PREVIEW_FALLBACK_BODY_W 880
#define PREVIEW_FALLBACK_CONTENT_H 205
#define PREVIEW_FALLBACK_VISIBLE_LINES 7
#define PREVIEW_SWEEP_BATCH 16
#define PREVIEW_SWEEP_PASSES 4

typedef struct {
    PreviewStage stage;
    int active; /* a bound card job exists */
    int mute;   /* a user cancel: publish nothing more */
    int remote;
    UiPane pane;
    char path[PATH_MAX_LEN]; /* the bound row, as the card names it */
    char name[PATH_NAME_MAX];
    uint64_t hint_size;
    int hint_known;
    uint64_t confirmed;
    int confirmed_known;
    uint64_t received;
    uint64_t start_ms;
    int need_preflight;
    int queued_published;
    int oversize;
    int hex_stop;
    int ceiling;
    char reason[128];
    PreviewKind kind;
    int classified;
    int download_active;
    int lane_started; /* the PREVIEW started event owns a dock item */
    /* A begin that arrived while the previous transfer was still aborting. */
    int begin_pending;
    UiPane pending_pane;
    char pending_path[PATH_MAX_LEN];
    uint8_t pending_type;
    uint64_t pending_size;
    int pending_size_known;
    /* The local file's bytes, and the probe of either source. */
    unsigned char *mirror; /* PREVIEW_MIRROR_BYTES, heap */
    unsigned char *scratch; /* PREVIEW_PROBE_BYTES, heap */
    /* The ISO volume-descriptor sector, read once at PREVIEW_ISO_PROBE_OFFSET
     * for a local `.iso` candidate (KTD13). */
    unsigned char *sector; /* PREVIEW_PROBE_BYTES, heap */
    size_t mirror_len;
    /* The remote folder peek's own sink (KTD11). */
    int peek_outstanding;
    int peek_discard;
    int peek_waiting; /* a rebind peek waits for the client to settle */
    UiPreviewEntry *peek_rows;
    int peek_count;
    /* One archive reader and its flat listing. The level rows keep the paths
     * the archive stores so the renderer derives the breadcrumb. */
    int archive_open;
    FsFile *archive_file;
    ArchiveReader *archive;
    uint64_t archive_size;
    ArchiveEntry *archive_rows;
    int archive_row_count;
    char archive_dir[PATH_MAX_LEN];
    int archive_depth;
    UiPreviewEntry *level_rows;
    int *level_map;
    int level_count;
    /* U11/R25: the paused encrypted entry. `password_flat` is the archive's
     * flat row index from the level map; the token ties the answer to this
     * request, and a wrong value re-requests under a new token. */
    int awaiting_password;
    unsigned password_token;
    int password_flat;
    /* The published snapshots the writer still owns. */
    const void *snapshots[PREVIEW_SNAPSHOT_MAX];
    int snapshot_count;
} Preview;

/*
 * U7: the local lane's one owner (KTD7). The union makes the single-owner rule
 * a compile-time shape: a running FsOpRun, a plan waiting on a reservation, and
 * the archive job (U8/U9) can never occupy the lane together. The kind says
 * which pointer is live, so a cancel or a terminal never frees the wrong one.
 */
typedef struct {
    LocalJobKind kind;
    union {
        FsOpRun *run;
        FsOpPlan *waiting;
        void *job;
    } owner;
} LocalLane;

/* U8: the extraction job is defined beside its pump, after the local lane's
 * helpers. The Worker only holds the pointer. */
typedef struct ArchiveJob ArchiveJob;
typedef struct InstallJob InstallJob;
/* U9: the creation job is heap-owned for the same reason: its selection, DFS
 * frames, and writer state are too large for the worker thread's stack. */
typedef struct CreateJob CreateJob;
/* U4: the long-lived editor job. It is not a LOCAL_JOB_* lane occupant; only
 * its open and save transfers borrow a lane. */
typedef struct TextEditorJob TextEditorJob;

/* KTD6/R25: one remembered archive password. `value` keeps its NUL so the
 * archive reader's setter can take it as a C string; `len` excludes it. A
 * local key is stored canonical and compared case-insensitively; a remote
 * preview's site-plus-path key is stored verbatim and compared exactly. */
typedef struct {
    int used;
    int folded;
    char path[PATH_MAX_LEN];
    unsigned char value[WORKER_PASSWORD_MAX + 1];
    size_t len;
} WorkerPassword;

struct Worker {
    WorkerPorts ports;
    Handoff *handoff;
    FtpClient *client;
    FtpServer *server;
    XferQueue queue;
    SiteBook book;
    Settings settings;

    int ready;
    int done;
    int save_unavailable;
    int site_dirty;
    int settings_dirty;
    uint32_t site_generation;

    char local_path[UI_PANE_COUNT][PATH_MAX_LEN];
    char remote_path[PATH_MAX_LEN];
    char store_dir[PATH_MAX_LEN];
    /* KTD7: the exact parent folders the running local batch has changed.
     * The terminal reloads only the local views that show one of them. */
    Path changed_dirs[WORKER_CHANGED_DIRS_MAX];
    int changed_dir_count;

    /* Free space is a device property. Query it once per volume (and refresh
     * at the volume root), not on every subfolder; ur0:/uma0: stay unknown. */
    uint64_t volume_free_bytes[VOLUME_COUNT];
    int volume_free_valid[VOLUME_COUNT];

    Site connecting_site;
    int connecting_valid;
    int last_site_index;
    int connected;
    int initial_list;
    /* A completed remote command cannot start its listing from inside the
     * client event (the operation slot is still held). Set this and let the
     * next worker step refresh once the engine is idle. */
    int refresh_remote;
    int remote_action_count;
    UiCommand remote_actions[UI_CONFIRM_MAX];

    UiRow *rows; /* [pane][generation][WORKER_LIST_CAP] */

    int collecting;
    UiPane collect_pane;
    UiPane listing_pane; /* the view that asked for the running remote list */
    int collect_slot;
    int collect_count;
    int remote_row_count;
    int collect_truncated;
    /* R18: the current remote folder's write-capability facts, learned from an
     * MLSD cdir/pdir row or an MLST after connect, navigation, and refresh.
     * The folder walk will stamp destination folders from the same listing
     * mask (KTD7). */
    int remote_perm_known;
    int remote_perm_mask;
    int remote_perm_pending;
    int remote_perm_active;
    /* U10/R13: the lazy write probe's stage, observed bits, and path. */
    int probe_active;
    int probe_pending;
    int probe_wait_step;
    ProbeStage probe_stage;
    int probe_mask;
    int probe_retry; /* one bounded retry for a failed RMD or DELE */
    int probe_file_written;
    char probe_path[PATH_MAX_LEN];

    FsOpFact facts[WORKER_FACTS_MAX];
    char fact_paths[WORKER_FACTS_MAX][PATH_MAX_LEN];
    int fact_count;
    int facts_truncated;

    PendingWork pending;
    int pending_command_count;
    UiCommand pending_commands[64];
    /* D77: the command the step loop is handling. It lives here so
     * worker_step's frame does not carry a full UiCommand (the stack gate
     * measured the copy at 66,656 B before this moved). */
    UiCommand step_command;
    /* U10/R13: the UI sends one COMPRESS command per source in one batch; the
     * job begins once the last arrives. The paths are copied because the
     * command slot is transient and U9 takes a source array. */
    int compress_count;
    unsigned compress_batch_id;
    char compress_sources[UI_CLIP_MAX][PATH_MAX_LEN];
    const char *compress_ptrs[UI_CLIP_MAX];
    /* U5: one marked set's transfer commands, gathered until its last mark.
     * A set with a folder becomes one folder job; a pure file set keeps one
     * queue item per command. */
    UiCommand transfer_batch[UI_CLIP_MAX];
    int transfer_batch_count;
    unsigned transfer_batch_id;
    int batch_conflict_decided;
    XferConflict batch_conflict;
    int batch_total;
    int batch_done;
    int batch_skipped;
    int batch_failed;
    XferDirection batch_direction;
    FsOpConflict local_conflict;
    int local_conflict_set;
    int local_cancel_seen;
    /* The resumable local job (U25): the run, its owned plan, and the command
     * that started it survive across worker steps. */
    LocalLane local_lane;
    FsOpPlan *local_plan;
    UiCommand local_run_command;
    uint64_t local_run_started_ms;
    uint64_t local_run_last_bytes;
    int local_cancel_requested;
    unsigned event_lost_seen;
    int local_batch_cancel_requested;
    /* U26: reservations between the lanes, and the item waiting on one. */
    Reserve *reserve;
    UiCommand busy_command;
    char busy_blocker[PATH_MAX_LEN];
    int busy_waiting;
    unsigned prompt_seq;
    /* The network item is held by a local path and retries head-of-line. */
    int network_waiting;
    LocalBatch local_batch;
    UiCommand batch_preflight[UI_CLIP_MAX];
    /* The one local prompt a batch may ask. Kept in the heap-owned Worker: a
     * PromptItem is large, and sixteen on handle_action's stack would blow the
     * worker budget (b40 crash, D77). Replacements come first; the items
     * already in the destination follow and stay (R19, KTD6). */
    PromptItem prompt_items[WORKER_CONFIRM_ITEMS];
    int prompt_count;
    int batch_preflight_count;
    unsigned batch_preflight_id;
    int batch_executing;
    int batch_execute_index;
    int transfer_active;
    int transfer_cancelled;
    uint64_t transfer_start_ms;
    uint64_t transfer_last_bytes;
    int upload_stat_active;
    int upload_stat_ready;
    int upload_stat_failed;
    OpCause upload_stat_cause;
    OpStage upload_stat_stage;
    int upload_stat_exists;
    int upload_stat_is_dir;
    int upload_stat_unsupported;
    /* The preflight has used SIZE for this session (MLST was refused). */
    int upload_stat_used_size;
    /* Neither MLST nor SIZE is available; the session goes straight to STOR. */
    int upload_stat_disabled;
    /* KTD3: the answer belongs to the item it was asked for, so the item is
     * named by a token rather than by its path. `batch_reset` and every new
     * preflight move the token on, and the request records the value it was
     * asked under; an answer that outlives its item therefore matches nothing,
     * even when the next batch reuses the same destination path. */
    unsigned upload_stat_token;
    unsigned upload_stat_answer_token;
    /* The destination the pending answer describes. Identity is the token; the
     * path only says which destination the answer is about. */
    char upload_stat_path[PATH_MAX_LEN];
    /* R9: one parent refresh per item, the latch that owns the network lane
     * while that listing runs, and the flag that hands the decision back to
     * pump_queue once the listing ends. */
    int upload_stat_refresh_used;
    int upload_stat_refresh_active;
    int upload_stat_refresh_done;

    int server_transfer_active;
    XferDirection server_direction;
    char server_name[PATH_NAME_MAX];
    uint64_t server_transfer_start_ms;

    Walk walk; /* U2: one folder transfer's scan, or all-zero when idle */
    FolderJob *folder_job;
    unsigned folder_terminals;
    int folder_last_skipped;

    Preview *preview; /* U8: the one card job, NULL before create */
    TextEditorJob *texteditor; /* U4: the one editor job, NULL when idle */
    HandoffTextEditor texteditor_publish; /* the one publish frame, heap-owned */
    ArchiveJob *archive_job; /* U8: the one extraction job, NULL when idle */
    CreateJob *create_job;   /* U9: the one creation job, NULL when idle */
    InstallJob *install_job; /* U5: the one install job, NULL when idle */
    int power_held;          /* U5/KTD7: the port's current hold */
    /* U6: the card's confirmed snapshot and the confirm's batch accumulator.
     * Both live in the heap worker; handle_action never holds 32 of them. */
    InstallInfo install_card[INSTALL_BATCH_MAX];
    int install_card_count;
    int install_card_batch;
    InstallInfo install_confirm[INSTALL_BATCH_MAX];
    int install_confirm_count;
    unsigned install_batch_id;

    WorkerPassword passwords[WORKER_PASSWORD_SLOTS];
    int password_next;
    /* U11/R25: the token source for the one-field prompt and whether an
     * extraction is paused on it (the local lane owns a job that needs no
     * worker step until an answer arrives). */
    unsigned password_seq;
    int archive_password_wait;

    char last_error[160];
    unsigned log_lost_seen;
};

static void handle_action(Worker *worker, const UiCommand *command);
static void handle_transfer(Worker *worker, const UiCommand *command);
static void log_error(Worker *worker, UiPane pane, const char *text,
                      OpCause cause, OpStage stage);
static void log_detail(Worker *worker, LogEvent kind, const char *detail);
static void enqueue_transfer(Worker *worker, const UiCommand *command);
static void transfer_batch_flush(Worker *worker) __attribute__((noinline));
static void pump_queue(Worker *worker);
static void upload_preflight_clear(Worker *worker);
static void start_transfer_item(Worker *worker, const XferItem *item);
static void pump_remote_actions(Worker *worker);
static void worker_list_local(Worker *worker, UiPane pane, const char *path);
static void worker_list_root(Worker *worker, UiPane pane);
static UiPane local_view(const UiCommand *command);
static int source_in_folder(const char *source, const char *folder);
static const char *last_name(const char *path);
static int source_in_folder(const char *source, const char *folder);
static void queue_pending_action(Worker *worker, const UiCommand *command);
static void local_batch_advance(Worker *worker);
static void local_batch_complete(Worker *worker);
static void changed_dir_add(Worker *worker, const char *dir);
static void changed_dir_add_parent(Worker *worker, const char *path);
static void reload_views_showing(Worker *worker, const char *folder);
static int run_plan_begin(Worker *worker, const UiCommand *command,
                          FsOpPlan *plan);
static void execute_action(Worker *worker, const UiCommand *command,
                           FsOpConflict conflict);
/* The stack gate measures this frame inside the linked worker chain (D77).
 * Keep it a separate symbol so -O2 cannot fold it into worker_step and leave
 * the gate unable to find the frame it checks. */
static void folder_job_pump(Worker *worker) __attribute__((noinline));
static void folder_job_end(Worker *worker, int ok, int cancelled,
                           const char *detail, OpCause cause, OpStage stage,
                           XferPhase phase);
/* U8: the extraction job's one pump and its heap release. The pump runs from
 * worker_step before the queue, and the terminal frees the job after its one
 * event. Both are separate symbols so the stack gate can measure them (U12). */
static void archive_job_pump(Worker *worker) __attribute__((noinline));
static void archive_job_terminal(Worker *worker, ArchiveJob *job, int ok,
                                 int cancelled, const char *detail,
                                 OpCause cause, OpStage stage)
    __attribute__((noinline));
static void archive_job_free(Worker *worker, ArchiveJob *job);
static void archive_job_request_password(Worker *worker, ArchiveJob *job,
                                         int wrong);
/* U9: the creation job's pump and terminal. The pump runs from worker_step
 * before the queue, like the extraction pump; the terminal frees the job
 * after its one event. Both stay separate symbols for the stack gate (U12). */
static void create_job_pump(Worker *worker) __attribute__((noinline));
static void create_job_terminal(Worker *worker, CreateJob *job, int ok,
                                int cancelled, const char *detail,
                                OpCause cause, OpStage stage)
    __attribute__((noinline));
static void create_job_free(Worker *worker, CreateJob *job);
/* U5: the install job's pump and terminal. The pump runs from worker_step
 * before the queue; the terminal releases the lane and the power claim. */
static void worker_power_sync(Worker *worker);
static void install_job_pump(Worker *worker) __attribute__((noinline));
static void install_job_terminal(Worker *worker, InstallJob *job, int ok,
                                 int cancelled, const char *detail,
                                 OpCause cause, OpStage stage)
    __attribute__((noinline));
static void install_job_free(Worker *worker, InstallJob *job);
/* U8: the card job. The pump runs from worker_step, and the client event
 * handlers claim their own events before the pane collectors. */
static void preview_pump(Worker *worker) __attribute__((noinline));static void preview_command(Worker *worker, const UiCommand *command);
/* U4: the editor pump runs before the preview and the queue. */
static void texteditor_pump(Worker *worker) __attribute__((noinline));
static int texteditor_power_busy(const Worker *worker);
static void texteditor_job_free(Worker *worker, TextEditorJob *job);
static int texteditor_reconnect(Worker *worker, TextEditorJob *job);
static int texteditor_client_done(Worker *worker, const FtpClientEvent *event);
static int texteditor_remote_progress(Worker *worker,
                                      const FtpClientEvent *event);
static void texteditor_session_lost(Worker *worker);
static int texteditor_remote_busy(const Worker *worker);
static int texteditor_owns_lane(const Worker *worker);
static int texteditor_remote_blocks(Worker *worker, const char *path);
static void preview_abort(Worker *worker);
static int preview_owns_lane(const Worker *worker);
static int preview_body_rect(LayoutRect *body);
static size_t preview_body_width(void);
static void preview_image_bounds(int *width, int *height);
static int preview_visible_lines(void);
static int preview_listing_begin(Worker *worker, const FtpClientEvent *event);
static int preview_listing_row(Worker *worker, const FtpClientEvent *event);
static int preview_listing_end(Worker *worker, const FtpClientEvent *event);
static int preview_client_done(Worker *worker, const FtpClientEvent *event);
static void preview_client_progress(Worker *worker,
                                    const FtpClientEvent *event);
static void preview_emit_progress(Worker *worker);
static void preview_spool_sweep(Worker *worker);
static void preview_drop_spool(Worker *worker);
static void folder_job_cancel(Worker *worker);
static int folder_job_listing_begin(Worker *worker,
                                    const FtpClientEvent *event);
static int folder_job_listing_row(Worker *worker, const FtpClientEvent *event);
static int folder_job_listing_end(Worker *worker, const FtpClientEvent *event);
static int folder_job_client_done(Worker *worker,
                                  const FtpClientEvent *event);

static uint64_t now_ms(Worker *worker)
{
    return worker->ports.clock->now_ms(worker->ports.clock->ctx);
}

/* U7: one predicate for "the local lane is occupied" and one for "a running
 * local job zeroes the network wait". The kind is the only truth; no call site
 * tests the owner pointers directly. */
static int local_lane_busy(const Worker *worker)
{
    return worker != NULL && worker->local_lane.kind != LOCAL_JOB_NONE;
}

static int local_lane_running(const Worker *worker)
{
    if (worker == NULL)
        return 0;
    switch (worker->local_lane.kind) {
    case LOCAL_JOB_RUN:
    case LOCAL_JOB_EXTRACT:
    case LOCAL_JOB_COMPRESS:
    case LOCAL_JOB_INSTALL:
        return 1;
    case LOCAL_JOB_NONE:
    case LOCAL_JOB_WAIT:
    default:
        return 0;
    }
}

static void local_lane_clear(Worker *worker)
{
    worker->local_lane.kind = LOCAL_JOB_NONE;
    worker->local_lane.owner.job = NULL;
}

/* Drop a plan that is only waiting on a reservation. The union means this must
 * never run while the lane's owner is the FsOpRun or an archive job. */
static void local_wait_drop(Worker *worker)
{
    if (worker->local_lane.kind != LOCAL_JOB_WAIT)
        return;
    FsOpPlan *plan = worker->local_lane.owner.waiting;
    local_lane_clear(worker);
    worker->busy_waiting = 0;
    free(plan);
}

LocalJobKind worker_local_kind(const Worker *worker)
{
    return worker != NULL ? worker->local_lane.kind : LOCAL_JOB_NONE;
}

int worker_local_busy(const Worker *worker)
{
    return local_lane_busy(worker);
}

int worker_local_cancel_pending(const Worker *worker)
{
    return worker != NULL && worker->local_cancel_requested != 0;
}

unsigned worker_local_net_wait_ms(const Worker *worker)
{
    /* A paused extraction is waiting for a person, not for a local slice;
     * sleeping the normal network tick keeps the worker from spinning. */
    if (worker != NULL && worker->archive_password_wait)
        return (unsigned)WORKER_NET_WAIT_MS;
    return local_lane_running(worker) ? 0u : (unsigned)WORKER_NET_WAIT_MS;
}

int worker_local_archive_direction(const Worker *worker, XferDirection *out)
{
    if (worker == NULL || out == NULL)
        return 0;
    switch (worker->local_lane.kind) {
    case LOCAL_JOB_EXTRACT:
        *out = XFER_DIR_LOCAL_EXTRACT;
        return 1;
    case LOCAL_JOB_COMPRESS:
        *out = XFER_DIR_LOCAL_COMPRESS;
        return 1;
    case LOCAL_JOB_INSTALL:
        *out = XFER_DIR_LOCAL_INSTALL;
        return 1;
    default:
        return 0;
    }
}

/*
 * R20/KTD10: free space is cached per volume. A miss reads the platform once;
 * a value the platform cannot report stays unknown, so the preflight is
 * skipped and the dock renders `--` instead of a guess.
 */
static int volume_free_get(Worker *worker, const char *path, uint64_t *out)
{
    Volume volume;
    if (!path_volume(path, &volume))
        return 0;
    int index = (int)volume;
    if (index < 0 || index >= VOLUME_COUNT)
        return 0;

    if (!worker->volume_free_valid[index]) {
        FsFreeSpace space;
        memset(&space, 0, sizeof(space));
        if (worker->ports.fs->free_space(worker->ports.fs->ctx, path, &space) !=
                FS_OK ||
            !space.known)
            return 0;
        worker->volume_free_bytes[index] = space.bytes;
        worker->volume_free_valid[index] = 1;
    }
    *out = worker->volume_free_bytes[index];
    return 1;
}

/* A write to the volume makes the cached value a claim about the past. */
static void volume_free_invalidate(Worker *worker, const char *path)
{
    Volume volume;
    if (path == NULL || !path_volume(path, &volume))
        return;
    int index = (int)volume;
    if (index >= 0 && index < VOLUME_COUNT)
        worker->volume_free_valid[index] = 0;
}

/*
 * R20: `bytes` sums only known sizes, so the check is a lower bound. An unknown
 * free space skips the check; a known shortfall fills `reason` and refuses the
 * request before its first byte.
 */
static int download_space_ok(Worker *worker, const char *destination,
                             uint64_t bytes, char *reason, size_t cap)
{
    uint64_t free_bytes = 0;
    if (!volume_free_get(worker, destination, &free_bytes) ||
        bytes <= free_bytes)
        return 1;

    char shortfall[32];
    fmt_size(shortfall, sizeof(shortfall), bytes - free_bytes, 1);
    snprintf(reason, cap, "NOT ENOUGH SPACE - %s SHORT", shortfall);
    return 0;
}

/* U26: the FTP server asks the reservation table before a data or mutating
 * command. CHECK refuses a held path; HOLD claims the transfer's path;
 * RELEASE drops the server lane when the transfer ends. */
static int server_path_guard(void *ctx, FtpGuardAction action,
                             const char *path, int write, int tree)
{
    Worker *worker = ctx;
    if (worker == NULL)
        return 0;

    if (action == FTP_GUARD_RELEASE) {
        reserve_release(worker->reserve, RESERVE_LANE_SERVER);
        return 0;
    }
    if (path == NULL)
        return 0;

    ReserveKind kind =
        tree ? RESERVE_TREE : (write ? RESERVE_WRITE : RESERVE_READ);
    if (action == FTP_GUARD_HOLD) {
        return reserve_add(worker->reserve, RESERVE_LANE_SERVER, kind, path)
                   ? 0
                   : 1;
    }

    char blocker[PATH_MAX_LEN];
    return reserve_conflict(worker->reserve, kind, path, blocker,
                            sizeof(blocker));
}

static UiRow *rows_for(Worker *worker, UiPane pane, int slot)
{
    return &worker->rows[((int)pane * HANDOFF_LIST_GENS + slot) *
                          WORKER_LIST_CAP];
}

/* A local command names the view that issued it; an old or partial command
 * falls back to the left local view. */
static UiPane local_view(const UiCommand *command)
{
    if (command == NULL)
        return UI_PANE_LOCAL;
    return ui_pane_is_local(command->pane) ? command->pane : UI_PANE_LOCAL;
}

/* Iterate the local views by role instead of repeating the filter-and-skip
 * rule at every call site (KTD1). */
static int local_view_count(void)
{
    int count = 0;
    for (int i = 0; i < UI_PANE_COUNT; ++i) {
        if (ui_pane_is_local((UiPane)i))
            count++;
    }
    return count;
}

static UiPane local_view_at(int index)
{
    int seen = 0;
    for (int i = 0; i < UI_PANE_COUNT; ++i) {
        if (!ui_pane_is_local((UiPane)i))
            continue;
        if (seen == index)
            return (UiPane)i;
        seen++;
    }
    return UI_PANE_LOCAL;
}

static int local_index(UiPane pane)
{
    return ui_pane_is_local(pane) ? (int)pane : (int)UI_PANE_LOCAL;
}

static void event_init(HandoffEvent *event, HandoffEventKind kind)
{
    memset(event, 0, sizeof(*event));
    event->kind = kind;
}

static void emit(Worker *worker, const HandoffEvent *event)
{
    handoff_event_push(worker->handoff, event);
    unsigned lost = handoff_event_lost(worker->handoff);
    if (lost > worker->event_lost_seen) {
        worker->event_lost_seen = lost;
        log_detail(worker, LOGEV_ERROR, "event ring lost a record");
    }
}

/* Every worker prompt gets one identity; the answer must echo it so a local
 * dialog can never consume a deferred transfer prompt. */
static void confirm_request(Worker *worker, HandoffConfirm *request)
{
    request->id = ++worker->prompt_seq;
    worker->pending.prompt_id = request->id;
    handoff_confirm_request(worker->handoff, request);
}

static void emit_error(Worker *worker, UiPane pane, const char *text,
                       OpCause cause, OpStage stage)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_ERROR);
    event.pane = pane;
    event.cause = cause;
    event.stage = stage;
    event.ok = 0;
    fmt_copy(event.detail, sizeof(event.detail), text != NULL ? text : "ERROR");
    emit(worker, &event);
    fmt_copy(worker->last_error, sizeof(worker->last_error), event.detail);
    log_error(worker, pane, event.detail, cause, stage);
}

static XferDirection action_direction(UiAction action)
{
    switch (action) {
    case UI_ACTION_MOVE:
        return XFER_DIR_LOCAL_MOVE;
    case UI_ACTION_DELETE:
        return XFER_DIR_LOCAL_DELETE;
    case UI_ACTION_RENAME:
        return XFER_DIR_LOCAL_RENAME;
    case UI_ACTION_NEW_FOLDER:
        return XFER_DIR_LOCAL_MKDIR;
    default:
        return XFER_DIR_LOCAL_COPY;
    }
}

static void local_batch_begin(Worker *worker, const UiCommand *command,
                              XferDirection direction)
{
    unsigned id = command->batch_id;
    int total = command->batch_total > 0 ? command->batch_total : 1;

    if (id != 0 && id == worker->local_batch.dropped_id)
        return;
    if (worker->local_batch.active && worker->local_batch.id == id) {
        worker->local_batch.index = command->batch_index;
        worker->local_batch.last_ms = now_ms(worker);
        return;
    }

    memset(&worker->local_batch, 0, sizeof(worker->local_batch));
    worker->local_batch.active = 1;
    worker->local_batch.id = id;
    worker->local_batch.total = total;
    worker->local_batch.index = command->batch_index;
    worker->local_batch.direction = direction;
    worker->local_conflict = FSOP_CONFLICT_ASK;
    worker->local_conflict_set = 0;
    worker->batch_executing = 0;
    worker->batch_execute_index = 0;
    worker->batch_preflight_count = 0;
    worker->batch_preflight_id = 0;
    worker->local_batch.started_ms = now_ms(worker);
    worker->local_batch.last_ms = worker->local_batch.started_ms;
    worker->local_batch.total_known = 1;
    worker->changed_dir_count = 0;
}

static void local_batch_emit_done(Worker *worker)
{
    LocalBatch *batch = &worker->local_batch;
    if (!batch->active)
        return;

    HandoffEvent done;
    event_init(&done, HANDOFF_EVT_BATCH_DONE);
    done.ok = batch->failed == 0 && batch->cancelled == 0;
    done.direction = batch->direction;
    done.item_index = batch->done;
    done.item_total = batch->total;
    done.batch_id = batch->id;
    done.batch_skipped = batch->skipped;
    done.batch_failed = batch->failed;
    done.batch_cancelled = batch->cancelled;
    done.bytes = batch->bytes_done;
    done.total = batch->bytes_total;
    done.total_known = batch->total_known;
    uint64_t elapsed = now_ms(worker) - batch->started_ms;
    fmt_copy(done.detail, sizeof(done.detail), worker->last_error);
    done.elapsed_ms = elapsed;
    done.elapsed_known = elapsed > 0;
    if (elapsed > 0 && batch->bytes_done > 0) {
        done.rate = batch->bytes_done * 1000u / elapsed;
        done.rate_known = 1;
    }
    emit(worker, &done);

    unsigned dropped = batch->id;
    memset(batch, 0, sizeof(*batch));
    batch->dropped_id = dropped;
    worker->batch_executing = 0;
    worker->batch_execute_index = 0;
    worker->batch_preflight_count = 0;
    worker->batch_preflight_id = 0;
}

/* KTD7: command paths are already canonical, so recording a parent never walks
 * or widens the set: an operation inside ux0:data changes ux0:data, never
 * ux0:. The candidate is stored in the next slot; commit keeps the set unique
 * and counts it only when it is new. */
static void changed_dir_commit(Worker *worker)
{
    const Path *candidate = &worker->changed_dirs[worker->changed_dir_count];
    /* The local write changed the volume's free space (R20). */
    volume_free_invalidate(worker, candidate->text);
    for (int i = 0; i < worker->changed_dir_count; ++i) {
        if (path_ci_equal(worker->changed_dirs[i].text, candidate->text))
            return;
    }
    worker->changed_dir_count++;
}

/* The folder itself changed (a copy or move destination). */
static void changed_dir_add(Worker *worker, const char *dir)
{
    if (dir == NULL || dir[0] == '\0' || strcmp(dir, "*") == 0)
        return;
    if (worker->changed_dir_count >= WORKER_CHANGED_DIRS_MAX)
        return;
    Path *slot = &worker->changed_dirs[worker->changed_dir_count];
    if (path_canonicalize(dir, slot) != PATH_OK)
        return;
    changed_dir_commit(worker);
}

/* The parent of a changed path (a delete, mkdir, or rename operand). */
static void changed_dir_add_parent(Worker *worker, const char *path)
{
    if (path == NULL || path[0] == '\0' || strcmp(path, "*") == 0)
        return;
    if (worker->changed_dir_count >= WORKER_CHANGED_DIRS_MAX)
        return;
    Path *slot = &worker->changed_dirs[worker->changed_dir_count];
    if (path_parent(path, slot) != PATH_OK)
        return;
    changed_dir_commit(worker);
}

/* Reload every local view whose current folder is exactly this folder. */
static void reload_views_showing(Worker *worker, const char *folder)
{
    for (int n = 0; n < local_view_count(); ++n) {
        UiPane view = local_view_at(n);
        const char *path = worker->local_path[view];
        if (strcmp(path, "*") == 0)
            continue;
        if (path_ci_equal(path, folder))
            worker_list_local(worker, view, path);
    }
}

/* U8/U9: an archive terminal rewrote the whole wrapper, so a view showing the
 * wrapper and every view inside it are stale. A view showing the parent is not:
 * only the wrapper's own row changed there, and the caller names that folder
 * separately. FsOpRun keeps its exact-folder reload above. */
static void reload_views_under(Worker *worker, const char *folder)
{
    for (int n = 0; n < local_view_count(); ++n) {
        UiPane view = local_view_at(n);
        const char *path = worker->local_path[view];
        if (strcmp(path, "*") == 0)
            continue;
        if (path_ci_equal(path, folder) || path_is_ancestor(folder, path))
            worker_list_local(worker, view, path);
    }
}

void worker_local_reload_tree(Worker *worker, const char *folder)
{
    if (worker == NULL || folder == NULL || folder[0] == '\0')
        return;
    Path canonical;
    if (path_canonicalize(folder, &canonical) != PATH_OK)
        return;
    reload_views_under(worker, canonical.text);
}

/* One terminal, then one reload for each affected view and none for the rest
 * (R9, KTD7). A view is reloaded at most once because the view loop owns the
 * outer pass. */
static void local_batch_complete(Worker *worker)
{
    if (!worker->local_batch.active)
        return;
    local_batch_emit_done(worker);
    for (int n = 0; n < local_view_count(); ++n) {
        UiPane view = local_view_at(n);
        const char *path = worker->local_path[view];
        if (strcmp(path, "*") == 0)
            continue;
        for (int c = 0; c < worker->changed_dir_count; ++c) {
            if (path_ci_equal(path, worker->changed_dirs[c].text)) {
                worker_list_local(worker, view, path);
                break;
            }
        }
    }
    worker->changed_dir_count = 0;
}

static void local_batch_record(Worker *worker, FsOpRunResult result,
                               const FsOpPlan *plan,
                               const FsOpProgress *progress)
{
    LocalBatch *batch = &worker->local_batch;
    if (!batch->active || progress == NULL)
        return;

    if (result == FSOP_RUN_OK) {
        if (plan != NULL && plan->step_count == 0 &&
            plan->skipped_count > 0)
            batch->skipped++;
        else
            batch->done++;
    } else if (result == FSOP_RUN_CANCELLED) {
        batch->cancelled++;
    } else {
        batch->failed++;
    }
    batch->bytes_done += progress->bytes_done;
    batch->bytes_total += progress->bytes_total;
    if (!progress->total_known)
        batch->total_known = 0;
    batch->last_ms = now_ms(worker);
}

static void local_batch_skip_item(Worker *worker, const UiCommand *command)
{
    LocalBatch *batch = &worker->local_batch;
    if (!batch->active)
        return;
    batch->skipped++;
    batch->last_ms = now_ms(worker);
    if (command->batch_last || batch->index + 1 >= batch->total)
        local_batch_complete(worker);
}

static void local_batch_cancel(Worker *worker)
{
    LocalBatch *batch = &worker->local_batch;
    if (!batch->active)
        return;
    int missing = batch->total - batch->done - batch->skipped -
                  batch->failed - batch->cancelled;
    if (missing > 0)
        batch->cancelled += missing;
    local_batch_complete(worker);
    worker->pending_command_count = 0;
    worker->batch_execute_index = 0;
    worker->batch_preflight_count = 0;
    worker->batch_executing = 0;
    local_wait_drop(worker);
}

static void local_batch_flush(Worker *worker)
{
    LocalBatch *batch = &worker->local_batch;
    if (!batch->active || worker->pending.valid ||
        worker->pending_command_count > 0 || worker->batch_executing ||
        local_lane_busy(worker))
        return;
    if (now_ms(worker) - batch->last_ms < WORKER_BATCH_IDLE_MS)
        return;
    int missing = batch->total - batch->done - batch->skipped -
                  batch->failed - batch->cancelled;
    if (missing > 0)
        batch->failed += missing;
    local_batch_complete(worker);
}

static int local_cancel_requested(void *ctx)
{
    Worker *worker = ctx;
    if (worker == NULL)
        return 0;
    if (worker->local_cancel_requested) {
        worker->local_cancel_seen = 1;
        return 1;
    }
    if (worker->handoff == NULL)
        return 0;
    int type = handoff_cancel_type(worker->handoff, HANDOFF_CANCEL_LOCAL);
    if (type != UI_CMD_CANCEL_TRANSFER && type != UI_CMD_CANCEL_LOCAL)
        return 0;
    worker->local_cancel_seen = 1;
    /* Consume the press the executor just observed, so it cannot be replayed
     * against another lane or another run. */
    handoff_cancel_consume(worker->handoff, HANDOFF_CANCEL_LOCAL);
    return 1;
}

static int preflight_dest(const UiCommand *command, Path *dest)
{
    if (command->action != UI_ACTION_COPY &&
        command->action != UI_ACTION_MOVE)
        return 0;
    /* A same-folder item resolves to its own path; it is not a replacement,
     * but the preflight must still see it so the batch can ask once (R16). */
    const char *name = last_name(command->path);
    if (!path_name_is_safe(name))
        return 0;
    return path_join(command->path2, name, dest) == PATH_OK;
}

static void prompt_item_add(Worker *worker, const char *path, uint64_t size,
                            int size_known, int stays)
{
    if (worker->prompt_count >= WORKER_CONFIRM_ITEMS)
        return;
    PromptItem *item = &worker->prompt_items[worker->prompt_count++];
    fmt_copy(item->path.text, sizeof(item->path.text), path);
    item->size = size;
    item->size_known = size_known;
    item->stays = stays;
}

/* One request builder for both local questions, so the duplicate and the
 * mixed conflict carry the same item record (KTD6). A prompt never names more
 * items than its view holds: a 64-item paste must not claim 64 in a 16-item
 * list (R16, R19). `total` is the true count the capped list stands for; it is
 * never smaller than the number of names. */
static void request_prompt(Worker *worker, UiConfirmKind kind, UiPane pane,
                           const char *context, int count, int total,
                           int existing_count)
{
    HandoffConfirm request;
    memset(&request, 0, sizeof(request));
    request.kind = kind;
    request.valid = 1;
    request.pane = pane;
    fmt_copy(request.context, sizeof(request.context),
             context != NULL ? context : "");
    if (count > WORKER_CONFIRM_ITEMS)
        count = WORKER_CONFIRM_ITEMS;
    if (total < count)
        total = count;
    if (existing_count > count)
        existing_count = count;
    request.item_count = count;
    request.item_total = total;
    request.existing_count = existing_count;
    for (int i = 0; i < count; ++i) {
        request.items[i].size = worker->prompt_items[i].size;
        request.items[i].size_known = worker->prompt_items[i].size_known;
        request.items[i].stays = worker->prompt_items[i].stays;
        fmt_copy(request.items[i].name, sizeof(request.items[i].name),
                 worker->prompt_items[i].path.text);
    }
    confirm_request(worker, &request);
}

static void local_batch_execute(Worker *worker)
{
    /* Hand the preflighted items to worker_step. Each runs from the step frame;
     * nesting a second handle_action frame is what overflowed the worker stack
     * in b40 (D77). */
    worker->batch_executing = 1;
    worker->batch_execute_index = 0;
}

/* Run one preflighted item per worker step, from the step frame rather than
 * from inside another handle_action call. */
static void local_batch_advance(Worker *worker)
{
    LocalBatch *batch = &worker->local_batch;
    if (!batch->active || !worker->batch_executing)
        return;
    if (local_lane_busy(worker))
        return;
    if (worker->pending.valid || worker->pending_command_count > 0)
        return;
    if (worker->batch_execute_index >= worker->batch_preflight_count) {
        worker->batch_executing = 0;
        worker->batch_execute_index = 0;
        worker->batch_preflight_count = 0;
        /* A refused item never reaches run_plan and therefore never records
         * itself; flush the batch here instead of waiting for the idle timer. */
        if (batch->active)
            local_batch_complete(worker);
        return;
    }

    int before = batch->done + batch->skipped + batch->failed + batch->cancelled;
    UiCommand command = worker->batch_preflight[worker->batch_execute_index++];
    handle_action(worker, &command);

    /* No plan ran and no prompt is waiting: the item was refused before it
     * could execute (busy slot, bad name, plan refused). Count it so the
     * terminal reports the batch honestly. A pending prompt records the item
     * when it is answered. */
    if (worker->local_lane.kind == LOCAL_JOB_RUN)
        return;
    if (batch->active && !worker->pending.valid &&
        before == batch->done + batch->skipped + batch->failed +
                      batch->cancelled)
        batch->failed++;
}

static void local_batch_preflight(Worker *worker)
{
    UiPane pane = local_view(&worker->batch_preflight[0]);
    const char *destination = worker->batch_preflight[0].path2;
    worker->prompt_count = 0;

    /* The destinations that would actually be replaced come first. A folder
     * destination is not a replacement: the planner merges into it. */
    for (int i = 0; i < worker->batch_preflight_count; ++i) {
        const UiCommand *pre = &worker->batch_preflight[i];
        Path dest;
        if (!preflight_dest(pre, &dest))
            continue;
        if (source_in_folder(pre->path, pre->path2))
            continue;
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        if (worker->ports.fs->stat(worker->ports.fs->ctx, dest.text,
                                   &entry) != FS_OK ||
            entry.type == FS_ENTRY_DIR)
            continue;
        int duplicate = 0;
        for (int j = 0; j < worker->prompt_count; ++j) {
            if (path_ci_equal(worker->prompt_items[j].path.text, dest.text)) {
                duplicate = 1;
                break;
            }
        }
        if (!duplicate)
            prompt_item_add(worker, dest.text, entry.size, entry.size_known,
                            0);
    }
    int existing_count = worker->prompt_count;

    /* Every collision already lives here and the action is a copy: the
     * duplicate question, not the overwrite question (R16). A MOVE has no
     * duplicate answer; its already-here item is skipped by the plan (R18). */
    if (existing_count == 0 &&
        worker->batch_preflight[0].action == UI_ACTION_COPY) {
        for (int i = 0; i < worker->batch_preflight_count; ++i) {
            const UiCommand *pre = &worker->batch_preflight[i];
            Path dest;
            if (!preflight_dest(pre, &dest))
                continue;
            if (!source_in_folder(pre->path, pre->path2))
                continue;
            FsEntry entry;
            memset(&entry, 0, sizeof(entry));
            int stat_ok = worker->ports.fs->stat(worker->ports.fs->ctx,
                                                 dest.text, &entry) == FS_OK;
            prompt_item_add(worker, dest.text, stat_ok ? entry.size : 0,
                            stat_ok ? entry.size_known : 0, 0);
        }
        if (worker->prompt_count > 0) {
            request_prompt(worker, UI_CONFIRM_DUPLICATE, pane, destination,
                           worker->prompt_count, worker->prompt_count, 0);
            worker->pending.valid = 1;
            worker->pending.kind = PENDING_BATCH_CONFLICT;
            worker->pending.conflict = FSOP_CONFLICT_DUPLICATE;
            return;
        }
    }

    if (existing_count == 0) {
        local_batch_execute(worker);
        return;
    }

    /* A mixed batch: the replacements were counted above; the items already
     * here are appended and named as staying, so the prompt never claims to
     * replace them (R19, AE5). */
    for (int i = 0; i < worker->batch_preflight_count; ++i) {
        const UiCommand *pre = &worker->batch_preflight[i];
        Path dest;
        if (!preflight_dest(pre, &dest))
            continue;
        if (!source_in_folder(pre->path, pre->path2))
            continue;
        prompt_item_add(worker, dest.text, 0, 0, 1);
    }

    request_prompt(worker, UI_CONFIRM_CONFLICT, pane,
                   ui_action_context(worker->batch_preflight[0].action),
                   worker->prompt_count, worker->prompt_count,
                   existing_count);

    worker->pending.valid = 1;
    worker->pending.kind = PENDING_BATCH_CONFLICT;
    worker->pending.conflict = FSOP_CONFLICT_ASK;
}

static void emit_session(Worker *worker, int connected, const char *detail)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_SESSION);
    event.connected = connected;
    event.ok = connected;
    event.pane = UI_PANE_REMOTE;
    if (connected && worker->connecting_valid) {
        fmt_copy(event.detail, sizeof(event.detail), worker->connecting_site.name);
        fmt_copy(event.path, sizeof(event.path), worker->connecting_site.host);
        event.port = worker->connecting_site.port;
    } else if (detail != NULL) {
        fmt_copy(event.detail, sizeof(event.detail), detail);
    }
    emit(worker, &event);
}

static void format_ip(uint32_t addr, char *out, size_t cap)
{
    out[0] = '\0';
    if (addr == 0)
        return;
    snprintf(out, cap, "%u.%u.%u.%u",
             (unsigned)((addr >> 24) & 0xFF),
             (unsigned)((addr >> 16) & 0xFF),
             (unsigned)((addr >> 8) & 0xFF),
             (unsigned)(addr & 0xFF));
}

static void emit_server_state_full(Worker *worker, UiServerRun run,
                                   int clients, const char *error,
                                   UiServerFocus focus)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_SERVER_STATE);
    event.server_run = run;
    event.clients = clients;
    event.value = (int)run;
    event.focus = focus;
    event.port = worker->settings.server_port;
    if (error != NULL)
        fmt_copy(event.detail, sizeof(event.detail), error);

    NetAddress lan = ftp_server_lan_address(worker->server);
    if (run == UI_SERVER_ON && lan.addr != 0) {
        format_ip(lan.addr, event.address, sizeof(event.address));
        event.address_known = event.address[0] != '\0';
    } else {
        event.address[0] = '\0';
        event.address_known = 0;
    }

    handoff_latch_server(worker->handoff, run, clients);
    emit(worker, &event);
}

static void emit_server_state(Worker *worker, UiServerRun run, int clients)
{
    emit_server_state_full(worker, run, clients, NULL, UI_SERVER_FOCUS_KEEP);
}

static void emit_listing_begin(Worker *worker, UiPane pane, const char *path)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_LISTING_BEGIN);
    event.pane = pane;
    fmt_copy(event.path, sizeof(event.path), path != NULL ? path : "");
    emit(worker, &event);
}

static void emit_listing_end(Worker *worker, UiPane pane, const char *path,
                             int ok, int truncated, uint64_t free_bytes,
                             int free_known, const char *detail)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_LISTING_END);
    event.pane = pane;
    event.ok = ok;
    event.truncated = truncated;
    event.free_bytes = free_bytes;
    event.free_known = free_known;
    fmt_copy(event.path, sizeof(event.path), path != NULL ? path : "");
    fmt_copy(event.detail, sizeof(event.detail),
             detail != NULL ? detail : (ok ? "" : "LISTING FAILED"));
    emit(worker, &event);
}

static const char *fs_result_text(FsResult result)
{
    switch (result) {
    case FS_NOT_FOUND:
        return "NOT FOUND";
    case FS_DENIED:
        return "DENIED";
    case FS_EXISTS:
        return "EXISTS";
    case FS_NOT_EMPTY:
        return "NOT EMPTY";
    case FS_NO_SPACE:
        return "NO SPACE";
    case FS_BUSY:
        return "BUSY";
    case FS_INVALID:
        return "INVALID PATH";
    case FS_UNSUPPORTED:
        return "UNSUPPORTED";
    case FS_IO:
        return "IO ERROR";
    default:
        return "LISTING FAILED";
    }
}

/* A finished download changes its destination folder, and a kept file changes
 * it too. Reload every local view that shows that exact folder and leave the
 * others alone (R9, KTD7). */
static void refresh_local_after_download(Worker *worker,
                                         const XferItem *item)
{
    Path parent;
    if (path_parent(item->destination.text, &parent) == PATH_OK)
        reload_views_showing(worker, parent.text);
}

static void emit_transfer_done(Worker *worker, XferDirection direction,
                               const char *name, int ok, int file_kept,
                               uint64_t bytes, uint64_t total, int total_known,
                               OpCause cause, OpStage stage, uint64_t start_ms,
                               const char *detail)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TRANSFER_DONE);
    event.ok = ok;
    event.file_kept = file_kept;
    event.direction = direction;
    event.direction_known = 1;
    event.bytes = bytes;
    event.total = total;
    event.total_known = total_known;
    event.cause = cause;
    event.stage = stage;
    event.item_index = worker->batch_done > 0 ? worker->batch_done : 1;
    event.item_total = worker->batch_total > 0 ? worker->batch_total : 1;
    event.batch_id = worker->transfer_batch_id;
    event.rate_known = 0;
    if (start_ms != 0) {
        uint64_t elapsed = now_ms(worker) - start_ms;
        event.elapsed_ms = elapsed;
        event.elapsed_known = elapsed > 0;
        if (elapsed > 0) {
            event.rate = bytes * 1000u / elapsed;
            event.rate_known = 1;
        }
    }
    fmt_copy(event.path, sizeof(event.path), name != NULL ? name : "");
    if (detail != NULL)
        fmt_copy(event.detail, sizeof(event.detail), detail);
    emit(worker, &event);
}

/* --- paths ------------------------------------------------------------- */

static const char *last_name(const char *path)
{
    return path_leaf(path);
}

/* A remote listing supplies one name; it may not smuggle a local path. R44. */

static const char *remote_last_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/')
            name = p + 1;
    }
    return name;
}

static int remote_join(const char *dir, const char *name, char *out,
                       size_t cap)
{
    int n;
    if (strcmp(dir, "/") == 0)
        n = snprintf(out, cap, "/%s", name);
    else
        n = snprintf(out, cap, "%s/%s", dir, name);
    return n > 0 && (size_t)n < cap;
}

static int remote_parent(const char *path, char *out, size_t cap)
{
    if (strcmp(path, "/") == 0) {
        snprintf(out, cap, "/");
        return 0;
    }
    const char *slash = NULL;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/')
            slash = p;
    }
    if (slash == NULL || slash == path) {
        snprintf(out, cap, "/");
        return 1;
    }
    size_t len = (size_t)(slash - path);
    if (len >= cap)
        return 0;
    memcpy(out, path, len);
    out[len] = '\0';
    return 1;
}

static void format_peer(NetAddress address, char *out, size_t cap)
{
    snprintf(out, cap, "%u.%u.%u.%u", (unsigned)((address.addr >> 24) & 0xFF),
             (unsigned)((address.addr >> 16) & 0xFF),
             (unsigned)((address.addr >> 8) & 0xFF),
             (unsigned)(address.addr & 0xFF));
}

/* --- logging ----------------------------------------------------------- */

static void log_event(Worker *worker, LogEvent kind, const char *site,
                      const char *host, const char *path, const char *stage,
                      const char *cls, uint64_t bytes, uint64_t total)
{
    if (worker->ports.log == NULL)
        return;
    LogRecord record;
    logev_init(&record, kind);
    record.site = site;
    record.host = host;
    record.path = path;
    record.stage = stage;
    record.cls = cls;
    record.bytes = bytes;
    record.total = total;
    record.port = -1;
    record.clients = -1;
    (void)logev_emit(worker->ports.log, now_ms(worker), &record);
}

static void log_detail(Worker *worker, LogEvent kind, const char *detail)
{
    if (worker->ports.log == NULL)
        return;
    LogRecord record;
    logev_init(&record, kind);
    record.detail = detail;
    (void)logev_emit(worker->ports.log, now_ms(worker), &record);
}

/*
 * R33: an archive terminal is a local job, not a transfer. This is its one log
 * record; it is never LOGEV_TRANSFER_DONE, so the completion metric (built from
 * that record) does not count it. U8/U9 call this once at their terminal.
 */
void worker_local_log_archive(Worker *worker, const char *path,
                              const char *detail)
{
    if (worker == NULL || worker->ports.log == NULL)
        return;
    LogRecord record;
    logev_init(&record, LOGEV_LOG);
    record.path = path;
    record.detail = detail != NULL ? detail : "archive done";
    record.cls = "app";
    (void)logev_emit(worker->ports.log, now_ms(worker), &record);
}

static void log_error(Worker *worker, UiPane pane, const char *text,
                      OpCause cause, OpStage stage)
{
    if (worker->ports.log == NULL)
        return;
    LogRecord record;
    logev_init(&record, LOGEV_ERROR);
    record.stage = op_stage_name(stage);
    record.cls = op_cause_name(cause);
    record.detail = cause == OP_CAUSE_SERVER ? "server reply withheld" : text;
    record.value = (int)pane;
    (void)logev_emit(worker->ports.log, now_ms(worker), &record);
}

static void log_command_received(Worker *worker, const UiCommand *command)
{
    if (worker->ports.log == NULL)
        return;
    LogRecord record;
    logev_init(&record, LOGEV_COMMAND);
    record.detail = "worker";
    record.command = ui_command_name(command->type);
    record.path = command->path[0] != '\0' ? command->path : NULL;
    record.value = command->value;
    (void)logev_emit(worker->ports.log, now_ms(worker), &record);
}

static void drain_ui_log(Worker *worker)
{
    HandoffLogRecord entry;
    while (handoff_log_pop(worker->handoff, &entry)) {
        LogEvent event = LOGEV_SCREEN;
        switch (entry.kind) {
        case HANDOFF_LOG_KEY:
            event = LOGEV_KEY;
            break;
        case HANDOFF_LOG_COMMAND:
            event = LOGEV_COMMAND;
            break;
        case HANDOFF_LOG_IME:
            event = LOGEV_IME;
            break;
        case HANDOFF_LOG_SCREEN:
        default:
            event = LOGEV_SCREEN;
            break;
        }

        LogRecord record;
        logev_init(&record, event);
        record.screen = entry.screen[0] != '\0' ? entry.screen : NULL;
        record.key = entry.key[0] != '\0' ? entry.key : NULL;
        record.command = entry.command[0] != '\0' ? entry.command : NULL;
        record.path = entry.path[0] != '\0' ? entry.path : NULL;
        record.detail = entry.detail[0] != '\0' ? entry.detail : NULL;
        record.repeat = entry.repeat;
        record.masked = entry.masked;
        if (entry.value_set)
            record.value = entry.value;
        (void)logev_emit(worker->ports.log, now_ms(worker), &record);
    }

    unsigned lost = handoff_log_lost(worker->handoff);
    if (lost != worker->log_lost_seen) {
        LogRecord record;
        logev_init(&record, LOGEV_LOG);
        record.detail = "ui log entries lost";
        record.value = (int)(lost - worker->log_lost_seen);
        (void)logev_emit(worker->ports.log, now_ms(worker), &record);
        worker->log_lost_seen = lost;
    }
}

/* --- local listing ----------------------------------------------------- */

static char lower_char(char c)
{
    if (c >= 'A' && c <= 'Z')
        return (char)(c - 'A' + 'a');
    return c;
}

static int row_compare(const void *a, const void *b)
{
    const UiRow *ra = a;
    const UiRow *rb = b;
    int da = ra->type == UI_ROW_DIR;
    int db = rb->type == UI_ROW_DIR;
    if (da != db)
        return da ? -1 : 1;
    const char *pa = ra->name;
    const char *pb = rb->name;
    while (*pa != '\0' && *pb != '\0') {
        char ca = lower_char(*pa);
        char cb = lower_char(*pb);
        if (ca != cb)
            return ca < cb ? -1 : 1;
        pa++;
        pb++;
    }
    return *pa == '\0' ? (*pb == '\0' ? 0 : -1) : 1;
}

static void sort_rows(UiRow *rows, int count, int start)
{
    if (count - start > 1)
        qsort(rows + start, (size_t)(count - start), sizeof(UiRow),
              row_compare);
}

static int row_risk(const char *dir, const char *name)
{
    Path joined;
    if (path_join(dir, name, &joined) != PATH_OK)
        return 0;
    return path_is_high_risk(joined.text) ? PATH_RISK_HIGH : PATH_RISK_NORMAL;
}

static void worker_list_root(Worker *worker, UiPane pane)
{
    emit_listing_begin(worker, pane, "*");
    /* The virtual root is the view's folder even when the listing itself
     * cannot start, so a fallback is never overwritten by a later failure. */
    fmt_copy(worker->local_path[local_index(pane)],
             sizeof(worker->local_path[local_index(pane)]), "*");
    log_event(worker, LOGEV_LIST, NULL, NULL, "*", "begin", "app", 0, 0);
    int slot = handoff_listing_begin(worker->handoff, pane);
    if (slot < 0) {
        emit_listing_end(worker, pane, "*", 0, 0, 0, 0, "LISTING BUSY");
        return;
    }

    UiRow *rows = rows_for(worker, pane, slot);
    int count = 0;
    for (int v = 0; v < VOLUME_COUNT; ++v) {
        const char *name = path_volume_name((Volume)v);
        FsEntry entry;
        if (worker->ports.fs->stat(worker->ports.fs->ctx, name, &entry) !=
                FS_OK ||
            entry.type != FS_ENTRY_DIR)
            continue;
        UiRow *row = &rows[count++];
        memset(row, 0, sizeof(*row));
        fmt_copy(row->name, sizeof(row->name), name);
        row->type = UI_ROW_VOLUME;
        row->readonly = (uint8_t)path_volume_is_read_only((Volume)v);
    }

    handoff_listing_publish(worker->handoff, pane, slot, rows, count);
    log_event(worker, LOGEV_LIST, NULL, NULL, "*", "end", "app",
              (uint64_t)count, 0);
    emit_listing_end(worker, pane, "*", 1, 0, 0, 0, "");
}

static void worker_list_local(Worker *worker, UiPane pane, const char *path)
{
    int index = local_index(pane);
    if (path == NULL)
        path = worker->local_path[index];
    if (path != NULL && strcmp(path, "*") == 0) {
        worker_list_root(worker, pane);
        return;
    }

    Path canonical;
    if (path == NULL || path_canonicalize(path, &canonical) != PATH_OK) {
        emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return;
    }

    fmt_copy(worker->local_path[index], sizeof(worker->local_path[index]),
             canonical.text);
    emit_listing_begin(worker, pane, canonical.text);
    log_event(worker, LOGEV_LIST, NULL, NULL, canonical.text, "begin", "app",
              0, 0);

    int slot = handoff_listing_begin(worker->handoff, pane);
    if (slot < 0) {
        emit_listing_end(worker, pane, canonical.text, 0, 0, 0, 0,
                         "LISTING BUSY");
        return;
    }

    UiRow *rows = rows_for(worker, pane, slot);
    int count = 0;
    int truncated = 0;

    if (!path_is_volume_root(canonical.text)) {
        memset(&rows[count], 0, sizeof(rows[count]));
        snprintf(rows[count].name, sizeof(rows[count].name), "..");
        rows[count].type = UI_ROW_UP;
        count++;
    }

    FsDir *dir = NULL;
    FsResult result = worker->ports.fs->list_open(
        worker->ports.fs->ctx, canonical.text, &dir);
    if (result != FS_OK) {
        handoff_listing_publish(worker->handoff, pane, slot, rows, count);
        log_event(worker, LOGEV_LIST, NULL, NULL, canonical.text, "open",
                  "storage", count, 0);
        if (result == FS_NOT_FOUND) {
            /* The view's folder is gone: a removed mount or a deleted folder.
             * ALL DRIVES is the only honest view, and the reset is per view so
             * a hidden local view is fixed too. The failed listing gets no END:
             * both listings happen in one worker step, and an END for the dead
             * generation would clear the root rows the app applies from the
             * newer one. The reason is reported once, after the root listing,
             * so no LISTING FAILED stays on a dead path (R9, AE14). */
            worker_list_root(worker, pane);
            emit_error(worker, pane, WORKER_FOLDER_GONE_TEXT,
                       OP_CAUSE_STORAGE, OP_STAGE_COMMAND);
            return;
        }
        emit_listing_end(worker, pane, canonical.text, 0, 0, 0, 0,
                         fs_result_text(result));
        return;
    }

    FsResult next = FS_END;
    int stopped_at_cap = 0;
    FsEntry entry;
    while ((next = worker->ports.fs->list_next(worker->ports.fs->ctx, dir,
                                               &entry)) == FS_OK) {
        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0)
            continue;
        /* A partial write is never a user file; a finished aside stays
         * visible so a kept copy is reachable (D81). */
        if (path_sidecar_kind(entry.name) == PATH_SIDECAR_PART)
            continue;
        if (count >= WORKER_LIST_CAP) {
            truncated = 1;
            stopped_at_cap = 1;
            break;
        }
        UiRow *row = &rows[count++];
        memset(row, 0, sizeof(*row));
        fmt_copy(row->name, sizeof(row->name), entry.name);
        row->type = entry.type == FS_ENTRY_DIR
                        ? UI_ROW_DIR
                        : (entry.type == FS_ENTRY_FILE ? UI_ROW_FILE
                                                       : UI_ROW_FILE);
        row->size = entry.size;
        row->size_known = entry.size_known;
        row->debris =
            (uint8_t)(path_sidecar_kind(entry.name) == PATH_SIDECAR_OLD ||
                      path_sidecar_kind(entry.name) ==
                          PATH_SIDECAR_EDITOR_OLD);
        row->risk = (uint8_t)row_risk(canonical.text, entry.name);
    }
    worker->ports.fs->list_close(worker->ports.fs->ctx, dir);

    int start = count > 0 && rows[0].type == UI_ROW_UP ? 1 : 0;
    sort_rows(rows, count, start);

    handoff_listing_publish(worker->handoff, pane, slot, rows, count);

    int free_known = 0;
    uint64_t free_bytes = 0;
    Volume volume;
    if (path_volume(canonical.text, &volume)) {
        int idx = (int)volume;
        if (idx >= 0 && idx < VOLUME_COUNT) {
            int at_root = path_is_volume_root(canonical.text);
            if (at_root || !worker->volume_free_valid[idx]) {
                FsFreeSpace space;
                memset(&space, 0, sizeof(space));
                if (worker->ports.fs->free_space(
                        worker->ports.fs->ctx, canonical.text, &space) ==
                        FS_OK &&
                    space.known) {
                    worker->volume_free_bytes[idx] = space.bytes;
                    worker->volume_free_valid[idx] = 1;
                }
            }
            if (worker->volume_free_valid[idx]) {
                free_bytes = worker->volume_free_bytes[idx];
                free_known = 1;
            }
        }
    }

    /* A folder that stops at the cap is a complete, truncated listing, not a
     * read error. Only a real list_next failure is a failed listing. */
    int ok = stopped_at_cap || next == FS_END;
    log_event(worker, LOGEV_LIST, NULL, NULL, canonical.text,
              ok ? "end" : "read", ok ? "app" : "storage", count, 0);
    emit_listing_end(worker, pane, canonical.text, ok, truncated,
                     free_bytes, free_known,
                     ok ? "" : fs_result_text(next));
    if (pane == UI_PANE_LOCAL) {
        worker->settings_dirty = 1;
        fmt_copy(worker->settings.last_local,
                 sizeof(worker->settings.last_local), canonical.text);
    }
}

/* --- remote listing ---------------------------------------------------- */

static void remote_listing_begin(Worker *worker, UiPane pane,
                                 const char *path)
{
    log_event(worker, LOGEV_LIST, NULL, NULL, path, "begin", "app", 0, 0);
    /* A begin that cannot take a slot must not leave an earlier collection's
     * flag set: the preflight reads `collecting` right after starting its
     * refresh, and a stale flag would make it wait for a listing that never
     * publishes (KTD5). */
    worker->collecting = 0;
    int slot = handoff_listing_begin(worker->handoff, pane);
    if (slot < 0) {
        emit_listing_end(worker, pane, path, 0, 0, 0, 0, "LISTING BUSY");
        return;
    }
    worker->collecting = 1;
    worker->collect_pane = pane;
    worker->collect_slot = slot;
    worker->collect_count = 0;
    worker->remote_row_count = 0;
    worker->collect_truncated = 0;
    fmt_copy(worker->remote_path, sizeof(worker->remote_path), path != NULL ? path : "/");
    emit_listing_begin(worker, pane, worker->remote_path);
}

static void remote_listing_row(Worker *worker, const ListingEntry *entry)
{
    if (!worker->collecting || entry == NULL)
        return;
    /* The editor's own remote save temp is not a user file (R27, M82). */
    if (editplan_remote_temp_is(entry->name))
        return;
    if (worker->collect_count >= WORKER_LIST_CAP) {
        worker->collect_truncated = 1;
        return;
    }
    UiRow *rows = rows_for(worker, worker->collect_pane, worker->collect_slot);
    UiRow *row = &rows[worker->collect_count++];
    memset(row, 0, sizeof(*row));
    fmt_copy(row->name, sizeof(row->name), entry->name);
    row->type = entry->type == LISTING_DIR
                    ? UI_ROW_DIR
                    : (entry->type == LISTING_FILE ? UI_ROW_FILE : UI_ROW_FILE);
    row->size = entry->size;
    /* U8/KTD8: a symlink's listing size is the link target's name length, not
     * the file's; carry unknown so the preview preflight asks SIZE and checks
     * the real size. */
    row->size_known =
        entry->type == LISTING_OTHER ? 0 : entry->size_known;
    row->debris =
        (uint8_t)(path_sidecar_kind(entry->name) == PATH_SIDECAR_OLD ||
                  path_sidecar_kind(entry->name) ==
                      PATH_SIDECAR_EDITOR_OLD);
    row->unsafe = (uint8_t)!path_name_is_safe(entry->name);
}

static void remote_listing_end(Worker *worker, int ok)
{
    if (!worker->collecting)
        return;

    UiPane pane = worker->collect_pane;
    UiRow *rows = rows_for(worker, pane, worker->collect_slot);
    int count = worker->collect_count;
    int start = 0;
    /* The client already skips `.` and `..`; add the local UP row unless the
     * remote path is the root. */
    if (strcmp(worker->remote_path, "/") != 0) {
        if (count < WORKER_LIST_CAP) {
            memmove(&rows[1], &rows[0], (size_t)count * sizeof(UiRow));
            count++;
            memset(&rows[0], 0, sizeof(rows[0]));
            snprintf(rows[0].name, sizeof(rows[0].name), "..");
            rows[0].type = UI_ROW_UP;
            start = 1;
        } else {
            worker->collect_truncated = 1;
        }
    }

    sort_rows(rows, count, start);
    worker->remote_row_count = count;
    handoff_listing_publish(worker->handoff, pane,
                            worker->collect_slot, rows, count);
    log_event(worker, LOGEV_LIST, NULL, NULL, worker->remote_path,
              ok ? "end" : "read", ok ? "app" : "server",
              (uint64_t)count, 0);
    emit_listing_end(worker, pane, worker->remote_path, ok,
                     worker->collect_truncated, 0, 0,
                     ok ? "" : "REMOTE LISTING FAILED");
    worker->collecting = 0;
    worker->collect_count = 0;
}

/* SIZE cannot report a type. Only the rows published for the destination's
 * own parent can type it: rows left from another folder would type a name that
 * merely shares its last segment. Returns the row type, or -1 when no row for
 * the name belongs to the listed folder, so the caller can tell "a file" from
 * "the listing does not show it" (R7). */
static int remote_listing_type(Worker *worker, const char *destination)
{
    if (worker->remote_row_count <= 0)
        return -1;
    char parent[PATH_MAX_LEN];
    if (!remote_parent(destination, parent, sizeof(parent)) ||
        strcmp(worker->remote_path, parent) != 0)
        return -1;
    const char *name = last_name(destination);
    const UiRow *rows =
        rows_for(worker, worker->collect_pane, worker->collect_slot);
    for (int i = 0; i < worker->remote_row_count; ++i) {
        if (strcmp(rows[i].name, name) == 0)
            return rows[i].type;
    }
    return -1;
}

/* Release a reserved listing generation when the session dies mid-listing.
 * The UI already has the session-lost state; publishing the partial rows keeps
 * the arena from leaking a held slot for the rest of the session. */
static void remote_listing_abort(Worker *worker)
{
    if (!worker->collecting)
        return;
    UiPane pane = worker->collect_pane;
    UiRow *rows = rows_for(worker, pane, worker->collect_slot);
    handoff_listing_publish(worker->handoff, pane,
                            worker->collect_slot, rows, worker->collect_count);
    worker->collecting = 0;
    worker->collect_count = 0;
}

/* --- U2: private remote walk ------------------------------------------- */

static void walk_note(Walk *walk, const char *reason)
{
    fmt_copy(walk->refusal, sizeof(walk->refusal), reason);
}

/* The absolute path one folder entry is listed under. A root uses the caller's
 * own root string; a child composes from the plan's source. */
static int walk_dir_path(Worker *worker, int dir, char *out, size_t cap)
{
    Walk *walk = &worker->walk;
    const char *path = dir >= 0 && dir < walk->root_count
                           ? walk->roots[dir]
                           : xfer_plan_source(walk->plan, dir);
    if (path == NULL || path[0] != '/')
        return 0;
    return ftp_remote_normalize(NULL, path, out, cap);
}

/* One skipped entry stands for a whole subtree (R5). The folder's own entry
 * stays planned, so a download still creates the empty destination folder and
 * a move never deletes the skipped source. */
static void walk_add_skip(Worker *worker, int dir, XferSkipReason reason)
{
    Walk *walk = &worker->walk;
    const char *source = xfer_plan_source(walk->plan, dir);
    const char *dest = xfer_plan_dest(walk->plan, dir);
    (void)xfer_plan_add_skip(walk->plan, dir,
                             source[0] != '\0' ? source : NULL,
                             dest[0] != '\0' ? dest : NULL, XFER_ENTRY_DIR,
                             reason);
}

/* Stop an unfinished walk. The plan is deliberately left un-finalized: it is
 * the caller's to discard, and no partial plan may run (KTD2). A NULL reason
 * keeps the refusal the caller already recorded. */
static void walk_stop(Worker *worker, const char *reason)
{
    Walk *walk = &worker->walk;
    if (!walk->active)
        return;
    walk->active = 0;
    walk->done = 0;
    walk->request = 0;
    walk->retry_dir = XFER_PLAN_NO_INDEX;
    if (reason != NULL)
        walk_note(walk, reason);
}

int worker_walk_begin(Worker *worker, XferPlan *plan,
                      const char *const *roots, int root_count)
{
    if (worker == NULL || plan == NULL || roots == NULL || root_count <= 0)
        return 0;

    Walk *walk = &worker->walk;
    if (walk->active)
        return 0;

    walk->active = 0;
    walk->done = 0;
    walk->cancel = 0;
    walk->abort = 0;
    walk->request = 0;
    walk->plan = plan;
    walk->root_count = 0;
    walk->path[0] = '\0';
    walk->dir = XFER_PLAN_NO_INDEX;
    walk->retry_dir = XFER_PLAN_NO_INDEX;
    walk->folders = 0;
    walk->rows = 0;
    walk->overflow = 0;
    walk_note(walk, "");

    if (!plan->ok) {
        walk_note(walk, plan->reason);
        return 0;
    }
    if (plan->direction != XFER_PLAN_DOWNLOAD) {
        /* The upload walk also lists the local tree and each remote destination
         * folder; that half belongs to the job (U3), so it is refused rather
         * than half-built here. */
        walk_note(walk, "UPLOAD WALK NOT BUILT");
        return 0;
    }
    if (root_count > WORKER_WALK_ROOTS || root_count > plan->entry_count) {
        walk_note(walk, "TOO MANY ROOTS");
        return 0;
    }
    for (int i = 0; i < root_count; ++i) {
        if (roots[i] == NULL || roots[i][0] != '/' ||
            xfer_plan_parent(plan, i) != -1 ||
            !ftp_remote_normalize(NULL, roots[i], walk->roots[i],
                                  sizeof(walk->roots[i]))) {
            walk_note(walk, "INVALID ROOT");
            return 0;
        }
    }

    walk->root_count = root_count;
    walk->token++;
    if (walk->token == 0)
        walk->token = 1;
    walk->active = 1;
    return 1;
}

void worker_walk_cancel(Worker *worker)
{
    if (worker == NULL)
        return;
    Walk *walk = &worker->walk;
    if (!walk->active)
        return;
    /* Latch it: the pump owns the client call, so a cancel never re-enters the
     * client from inside a listing callback. The plan is left unfinished for
     * the caller to discard. */
    walk->cancel = 1;
    walk->done = 0;
}

int worker_walk_active(const Worker *worker)
{
    return worker != NULL && worker->walk.active;
}

int worker_walk_done(const Worker *worker)
{
    return worker != NULL && worker->walk.done;
}

XferPlan *worker_walk_plan(Worker *worker)
{
    return worker != NULL ? worker->walk.plan : NULL;
}

int worker_walk_folders(const Worker *worker)
{
    return worker != NULL ? worker->walk.folders : 0;
}

const char *worker_walk_refusal(const Worker *worker)
{
    return worker != NULL ? worker->walk.refusal : "";
}

/* The walk's own listing: the token was set before the request, so a user
 * listing of the same path (the walk's request slot is 0 then) never enters
 * the plan. */
static int walk_owns_listing(const Walk *walk, const FtpClientEvent *event)
{
    return walk->active && walk->request != 0 && event->path != NULL &&
           strcmp(event->path, walk->path) == 0;
}

static int walk_listing_begin(Worker *worker, const FtpClientEvent *event)
{
    Walk *walk = &worker->walk;
    if (!walk_owns_listing(walk, event))
        return 0;
    fmt_copy(walk->path, sizeof(walk->path), event->path);
    walk->rows = 0;
    walk->overflow = 0;
    return 1;
}

static int walk_listing_row(Worker *worker, const FtpClientEvent *event)
{
    Walk *walk = &worker->walk;
    if (!walk_owns_listing(walk, event) || event->row == NULL)
        return 0;
    if (walk->rows >= WORKER_LIST_CAP) {
        /* The client streams the whole listing. The first 2,000 rows transfer
         * and the rest become one missing entry (R5), never a silent loss. */
        walk->overflow++;
        return 1;
    }
    const ListingEntry *row = event->row;
    XferEntryType type =
        row->type == LISTING_DIR ? XFER_ENTRY_DIR : XFER_ENTRY_FILE;
    if (xfer_plan_add_child(walk->plan, walk->dir, row->name, type, row->size,
                            row->size_known) < 0) {
        /* The plan refused (too large, or a path that cannot be stored). Stop
         * at the next pump, outside the client's callback. */
        walk->abort = 1;
        return 1;
    }
    walk->rows++;
    return 1;
}

/* A listing can fail in two ways that look alike at LISTING_END. A refused or
 * failed command has already left the client READY, so one folder is lost and
 * the session survives. A terminal state - a timeout, a lost control
 * connection, or a closed session - means the walk cannot continue. A data
 * stream that dies is still LISTING at the event and becomes READY right after
 * the operation-done event, so only the terminal states end the walk. */
static int walk_session_closed(const Worker *worker)
{
    switch (ftp_client_state(worker->client)) {
    case FTP_CLIENT_IDLE:
    case FTP_CLIENT_LOST:
    case FTP_CLIENT_FAILED:
    case FTP_CLIENT_STALLED:
        return 1;
    default:
        return 0;
    }
}

static int walk_listing_end(Worker *worker, const FtpClientEvent *event)
{
    Walk *walk = &worker->walk;
    if (!walk_owns_listing(walk, event))
        return 0;

    walk->request = 0;
    if (event->ok) {
        if (walk->overflow > 0)
            walk_add_skip(worker, walk->dir, XFER_SKIP_LIST_CAP);
        walk->folders++;
        return 1;
    }

    walk_note(walk, event->detail != NULL ? event->detail : "LISTING FAILED");
    if (walk_session_closed(worker)) {
        walk_stop(worker, NULL);
        return 1;
    }
    walk_add_skip(worker, walk->dir, XFER_SKIP_LIST_REFUSED);
    return 1;
}

static void worker_walk_pump(Worker *worker)
{
    Walk *walk = &worker->walk;
    if (!walk->active)
        return;

    if (walk->cancel) {
        int listing = walk->request != 0;
        /* The request belongs to the cancelled walk, so its own END is ignored
         * instead of filling the next walk's plan. */
        walk->request = 0;
        walk->retry_dir = XFER_PLAN_NO_INDEX;
        walk->token++;
        walk_note(walk, "CANCELLED");
        walk_stop(worker, NULL);
        if (listing)
            (void)ftp_client_cancel(worker->client);
        return;
    }

    if (walk->abort) {
        walk->abort = 0;
        int listing = walk->request != 0;
        walk->request = 0;
        if (listing)
            (void)ftp_client_cancel(worker->client);
        walk_stop(worker, walk->plan->reason);
        return;
    }

    if (walk->request != 0)
        return;
    /* A connect in progress owns the slot and the walk simply waits for it: a
     * walk begun during a connect either starts when the session is READY or
     * stops when that connect fails. */
    if (ftp_client_busy(worker->client))
        return;
    if (ftp_client_state(worker->client) != FTP_CLIENT_READY) {
        walk_stop(worker, "SESSION LOST");
        return;
    }

    int guard = walk->plan->entry_count + 1;
    while (walk->active && walk->request == 0 && guard-- > 0) {
        /* The client slot is the only thing that can hold a folder back. The
         * check precedes the pop, so the slot never loses a worklist item. */
        if (ftp_client_busy(worker->client))
            return;
        if (ftp_client_state(worker->client) != FTP_CLIENT_READY) {
            walk_stop(worker, "SESSION LOST");
            return;
        }

        int dir;
        if (walk->retry_dir != XFER_PLAN_NO_INDEX) {
            dir = walk->retry_dir;
            walk->retry_dir = XFER_PLAN_NO_INDEX;
        } else {
            dir = xfer_plan_next_dir(walk->plan);
        }
        if (dir < 0) {
            walk->active = 0;
            walk->done = xfer_plan_finalize(walk->plan);
            if (!walk->done)
                walk_note(walk, walk->plan->reason);
            return;
        }

        char path[PATH_MAX_LEN];
        if (!walk_dir_path(worker, dir, path, sizeof(path))) {
            walk_add_skip(worker, dir, XFER_SKIP_LIST_REFUSED);
            continue;
        }

        walk->dir = dir;
        fmt_copy(walk->path, sizeof(walk->path), path);
        walk->rows = 0;
        walk->overflow = 0;
        /* The request token goes down before the call: ftp_client_list emits
         * LISTING_BEGIN from inside it. */
        walk->request = walk->token;
        FtpClientResult result = ftp_client_list(worker->client, walk->path);
        if (result == FTP_CLIENT_OK)
            return; /* LISTING_END advances the worklist */
        walk->request = 0;
        if (result == FTP_CLIENT_BUSY) {
            walk->retry_dir = dir;
            return;
        }
        if (result == FTP_CLIENT_INVALID) {
            walk_add_skip(worker, dir, XFER_SKIP_LIST_REFUSED);
            continue;
        }
        walk_stop(worker, "SESSION LOST");
        return;
    }
    /* Each pass either starts a listing or consumes one worklist entry, so the
     * bound is the plan's own size; reaching it means the worklist is lying. */
    if (walk->active && walk->request == 0)
        walk_stop(worker, "WALK LOOP");
}

/* --- U3/U4: the cross-pane folder job ---------------------------------- */

static XferPhase folder_phase_for_stage(FolderStage stage)
{
    switch (stage) {
    case FOLDER_STAGE_SCAN:
        return XFER_PHASE_SCAN;
    case FOLDER_STAGE_COPY:
        return XFER_PHASE_COPY;
    case FOLDER_STAGE_VERIFY:
        return XFER_PHASE_VERIFY;
    case FOLDER_STAGE_DELETE:
        return XFER_PHASE_DELETE;
    default:
        return XFER_PHASE_NONE;
    }
}

static const char *folder_path_reason(PathResult result)
{
    switch (result) {
    case PATH_READ_ONLY:
        return "READ-ONLY MOUNT";
    case PATH_PROTECTED:
        return "PROTECTED PATH";
    case PATH_DENIED:
        return "DENIED PATH";
    case PATH_INVALID:
    default:
        return "INVALID PATH";
    }
}

static void folder_job_clear_pending(Worker *worker)
{
    if (!worker->pending.valid)
        return;
    if (worker->pending.kind == PENDING_FOLDER_CONFLICT ||
        worker->pending.kind == PENDING_FOLDER_MOVE ||
        worker->pending.kind == PENDING_FOLDER_BUSY)
        worker->pending.valid = 0;
}

static void folder_job_emit_started(Worker *worker, XferPhase phase)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL || job->plan == NULL)
        return;
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TRANSFER_STARTED);
    event.direction = job->plan->direction == XFER_PLAN_DOWNLOAD
                          ? XFER_DIR_DOWNLOAD
                          : XFER_DIR_UPLOAD;
    event.direction_known = 1;
    event.phase = phase;
    event.phase_known = 1;
    event.move = job->move;
    event.total = job->plan->total_bytes;
    event.total_known = job->plan->bytes_known;
    event.item_index = phase == XFER_PHASE_COPY ? 1 : 0;
    event.item_total = job->entry_total;
    if (job->plan->entry_count > 0) {
        fmt_copy(event.detail, sizeof(event.detail),
                 last_name(xfer_plan_source(job->plan, 0)));
        fmt_copy(event.path, sizeof(event.path),
                 xfer_plan_source(job->plan, 0));
    } else {
        fmt_copy(event.detail, sizeof(event.detail), "FOLDER");
    }
    emit(worker, &event);
}

static void folder_job_emit_progress(Worker *worker, XferPhase phase,
                                     uint64_t bytes, uint64_t total,
                                     int total_known, int item_index,
                                     int item_total)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL)
        return;
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PROGRESS);
    event.direction = job->plan->direction == XFER_PLAN_DOWNLOAD
                          ? XFER_DIR_DOWNLOAD
                          : XFER_DIR_UPLOAD;
    event.direction_known = 1;
    event.phase = phase;
    event.phase_known = 1;
    event.move = job->move;
    event.bytes = bytes;
    event.total = total;
    event.total_known = total_known;
    event.item_index = item_index;
    event.item_total = item_total;
    /* DESIGN: SCANNING and DELETING report their own count, never a byte
     * figure. The byte fields stay zero so the dock can never invent one. */
    if (phase == XFER_PHASE_SCAN || phase == XFER_PHASE_DELETE) {
        event.phase_count = item_index;
        event.phase_count_known = 1;
        event.bytes = 0;
        event.total = 0;
        event.total_known = 0;
    }
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    event.elapsed_ms = elapsed;
    event.elapsed_known = elapsed > 0;
    if (elapsed > 0) {
        event.rate = bytes * 1000u / elapsed;
        event.rate_known = 1;
    }
    emit(worker, &event);
}

/* The SCAN line names the entries found so far (R3). One event per change,
 * not one per row. */
static void folder_job_scan_progress(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL || job->plan == NULL)
        return;
    int count = job->plan->entry_count;
    int folders = job->local_walk_done ? job->plan->dir_count
                                       : worker_walk_folders(worker);
    if (count < 0)
        count = 0;
    if (count == job->progress_entries && folders == job->progress_folders)
        return;
    job->progress_entries = count;
    job->progress_folders = folders;
    folder_job_emit_progress(worker, XFER_PHASE_SCAN, (uint64_t)count, 0, 0,
                             folders, 0);
}

static int folder_child_named(const XferPlan *plan, int parent,
                              const char *name)
{
    if (name == NULL || name[0] == '\0')
        return XFER_PLAN_NO_INDEX;
    for (int i = 0; i < plan->entry_count; ++i) {
        if (xfer_plan_parent(plan, i) != parent)
            continue;
        /* R4/R13: the destination filesystem folds case, so a listing row that
         * differs only in case is the same file the conflict question and the
         * verifier must both see. A byte comparison here silently rewrote it. */
        if (path_ci_equal(last_name(xfer_plan_dest(plan, i)), name))
            return i;
    }
    return XFER_PLAN_NO_INDEX;
}

static void folder_job_request_conflict(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    worker->prompt_count = 0;
    int named = plan->conflicts.named;
    if (named > WORKER_CONFIRM_ITEMS)
        named = WORKER_CONFIRM_ITEMS;
    for (int i = 0; i < named; ++i)
        prompt_item_add(worker, plan->conflicts.names[i].text, 0, 0, 0);

    char context[128];
    snprintf(context, sizeof(context), "%d EXISTING", plan->conflicts.count);
    request_prompt(worker, UI_CONFIRM_CONFLICT, job->origin, context, named,
                   named, named);
    job->conflict_asked = 1;
    job->stage = FOLDER_STAGE_CONFLICT;
    worker->pending.valid = 1;
    worker->pending.kind = PENDING_FOLDER_CONFLICT;
}

static void folder_job_request_move(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    worker->prompt_count = 0;
    int named = plan->root_count;
    if (named > WORKER_CONFIRM_ITEMS)
        named = WORKER_CONFIRM_ITEMS;
    for (int i = 0; i < named; ++i) {
        const char *source = xfer_plan_source(plan, i);
        prompt_item_add(worker, last_name(source), 0, 0, 0);
    }
    char context[128];
    snprintf(context, sizeof(context), "%d ENTRIES", job->entry_total);
    request_prompt(worker, UI_CONFIRM_MOVE, job->origin, context, named, named,
                   0);
    job->move_asked = 1;
    job->stage = FOLDER_STAGE_MOVE_CONFIRM;
    worker->pending.valid = 1;
    worker->pending.kind = PENDING_FOLDER_MOVE;
}

static void folder_job_copy_begin(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    job->stage = FOLDER_STAGE_COPY;
    job->copy_index = 0;
    job->copy_started = 1;
    job->progress_entries = 0;
    job->progress_folders = 0;
    folder_job_emit_started(worker, XFER_PHASE_COPY);
    folder_job_emit_progress(worker, XFER_PHASE_COPY, 0,
                             job->plan->total_bytes, job->plan->bytes_known, 1,
                             job->entry_total > 0 ? job->entry_total : 1);
}

static void folder_job_after_conflict(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job->move && !job->move_asked) {
        folder_job_request_move(worker);
        return;
    }
    folder_job_copy_begin(worker);
}

static void folder_job_after_scan(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (!xfer_plan_finalize(job->plan)) {
        folder_job_end(worker, 0, 0,
                       job->plan->reason[0] != '\0' ? job->plan->reason
                                                    : "PLAN REFUSED",
                       OP_CAUSE_APP, OP_STAGE_PLAN, XFER_PHASE_SCAN);
        return;
    }
    job->entry_total = job->plan->file_count + job->plan->dir_count;
    job->skips = job->plan->skipped_count;
    /* R20: the walk has just made the whole sum knowable and no byte has
     * moved, so a known shortfall refuses the one request here. */
    if (job->plan->direction == XFER_PLAN_DOWNLOAD &&
        job->plan->total_bytes > 0) {
        char reason[64];
        if (!download_space_ok(worker, job->dest_folder,
                               job->plan->total_bytes, reason,
                               sizeof(reason))) {
            folder_job_end(worker, 0, 0, reason, OP_CAUSE_STORAGE,
                           OP_STAGE_PLAN, XFER_PHASE_SCAN);
            return;
        }
    }
    if (job->plan->conflicts.count > 0 && !job->conflict_asked) {
        folder_job_request_conflict(worker);
        return;
    }
    folder_job_after_conflict(worker);
}

/* --- U3: the scan ------------------------------------------------------- */

/* KTD11: take each local root as a tree reservation before any byte. A root
 * the other lane holds asks the one question; WAIT retries silently, SKIP
 * records the root as a miss, CANCEL ends the job. */
static int folder_job_reserve_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    while (job->reserve_index < job->root_count) {
        int entry = job->reserve_index;
        const char *local = plan->direction == XFER_PLAN_DOWNLOAD
                                ? xfer_plan_dest(plan, entry)
                                : xfer_plan_source(plan, entry);
        if (local[0] == '\0' ||
            plan->entries[entry].status == XFER_STATUS_SKIPPED) {
            job->reserve_index++;
            continue;
        }
        char blocker[PATH_MAX_LEN];
        if (reserve_conflict(worker->reserve, RESERVE_TREE, local, blocker,
                             sizeof(blocker))) {
            if (job->busy_wait)
                return 0; /* WAIT: retry the same root on the next step */
            if (!job->busy_prompt) {
                worker->prompt_count = 0;
                /* The WAIT answer marks the lane that is held, not the pane
                 * that issued the job: a download is the network lane even
                 * when the paste started in a local view (D108). */
                UiPane prompt_pane =
                    job->plan->direction == XFER_PLAN_DOWNLOAD
                        ? ui_pane_remote_view()
                        : job->origin;
                request_prompt(worker, UI_CONFIRM_PATH_BUSY, prompt_pane,
                               blocker, 0, 0, 0);
                worker->pending.valid = 1;
                worker->pending.kind = PENDING_FOLDER_BUSY;
                job->busy_prompt = 1;
                job->busy_root = entry;
            }
            return 0;
        }
        if (!reserve_add(worker->reserve, RESERVE_LANE_NETWORK, RESERVE_TREE,
                         local)) {
            folder_job_end(worker, 0, 0, "TOO MANY PATHS", OP_CAUSE_APP,
                           OP_STAGE_PLAN, XFER_PHASE_SCAN);
            return 0;
        }
        job->busy_wait = 0;
        job->reserve_index++;
    }
    return 1;
}

static void folder_job_local_list(Worker *worker, int dir)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    const char *source = xfer_plan_source(plan, dir);
    const char *dest = xfer_plan_dest(plan, dir);

    FsDir *handle = NULL;
    FsResult result = worker->ports.fs->list_open(worker->ports.fs->ctx, source,
                                                  &handle);
    if (result != FS_OK) {
        /* R5: the folder cannot be read, so its whole subtree is one skip. */
        xfer_plan_skip_entry(plan, dir, XFER_SKIP_LOCAL_UNREADABLE);
        return;
    }

    int rows = 0;
    int overflow = 0;
    for (;;) {
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        result = worker->ports.fs->list_next(worker->ports.fs->ctx, handle,
                                             &entry);
        if (result == FS_END)
            break;
        if (result != FS_OK) {
            worker->ports.fs->list_close(worker->ports.fs->ctx, handle);
            xfer_plan_skip_entry(plan, dir, XFER_SKIP_LOCAL_UNREADABLE);
            return;
        }
        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0)
            continue;
        if (rows >= WORKER_LIST_CAP) {
            /* Every later row is discarded, so stop reading: draining a huge
             * directory here holds the worker step and starves the client. */
            overflow = 1;
            break;
        }
        XferEntryType type =
            entry.type == FS_ENTRY_DIR ? XFER_ENTRY_DIR : XFER_ENTRY_FILE;
        if (xfer_plan_add_child(plan, dir, entry.name, type, entry.size,
                                entry.size_known) < 0) {
            worker->ports.fs->list_close(worker->ports.fs->ctx, handle);
            folder_job_end(worker, 0, 0,
                           plan->reason[0] != '\0' ? plan->reason
                                                   : "PLAN REFUSED",
                           OP_CAUSE_APP, OP_STAGE_PLAN, XFER_PHASE_SCAN);
            return;
        }
        rows++;
    }
    worker->ports.fs->list_close(worker->ports.fs->ctx, handle);
    if (overflow)
        (void)xfer_plan_add_skip(plan, dir, source, dest, XFER_ENTRY_DIR,
                                 XFER_SKIP_LIST_CAP);
}

/* One destination listing already told the plan which names exist; a row that
 * matches a planned folder opens that folder for its own listing, a file row
 * marks the one conflict, and a type mismatch skips the subtree (R4, R5). */
static void folder_job_dest_row(Worker *worker, int parent,
                                const ListingEntry *row)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    int child = folder_child_named(plan, parent, row->name);
    if (child == XFER_PLAN_NO_INDEX)
        return; /* an extra destination row is not a conflict */
    if (plan->entries[child].status == XFER_STATUS_SKIPPED)
        return;

    int row_is_dir = row->type == LISTING_DIR;
    if (plan->entries[child].type == XFER_ENTRY_DIR) {
        if (row_is_dir)
            job->dest_present[child] = 1;
        else
            xfer_plan_skip_entry(plan, child, XFER_SKIP_DEST_IS_FILE);
        return;
    }

    if (row_is_dir)
        xfer_plan_skip_entry(plan, child, XFER_SKIP_DEST_IS_DIR);
    else
        xfer_plan_note_dest_exists(plan, child);
}

static void folder_job_dest_listing_started(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    job->listing_kind = FOLDER_LIST_DEST;
    job->listing_active = 1;
    job->listing_rows = 0;
    job->listing_overflow = 0;
}

/* Start one destination folder's listing. The index is advanced only when the
 * request was accepted, so a BUSY slot is retried rather than skipped. */
static int folder_job_list_dest(Worker *worker, int parent, const char *path)
{
    FolderJob *job = worker->folder_job;
    job->listing_parent = parent;
    fmt_copy(job->listing_path, sizeof(job->listing_path), path);
    folder_job_dest_listing_started(worker);
    FtpClientResult result = ftp_client_list(worker->client, path);
    if (result == FTP_CLIENT_OK)
        return 1;
    job->listing_active = 0;
    if (result == FTP_CLIENT_BUSY)
        return 0;
    folder_job_end(worker, 0, 0,
                   result == FTP_CLIENT_NOT_CONNECTED
                       ? "SESSION LOST"
                       : "DESTINATION LISTING FAILED",
                   OP_CAUSE_APP,
                   result == FTP_CLIENT_NOT_CONNECTED ? OP_STAGE_CONNECT
                                                      : OP_STAGE_COMMAND,
                   XFER_PHASE_SCAN);
    return 0;
}

static void folder_job_dest_scan_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job->listing_active)
        return;
    if (ftp_client_busy(worker->client))
        return;

    if (!job->dest_root_listed) {
        if (folder_job_list_dest(worker, XFER_PLAN_NO_INDEX,
                                 job->dest_folder))
            return;
        if (worker->folder_job == NULL)
            return;
        /* BUSY: retry on the next step. */
        return;
    }

    XferPlan *plan = job->plan;
    if (job->dest_retry) {
        job->dest_retry = 0;
        if (folder_job_list_dest(worker, job->dest_retry_parent,
                                 job->dest_retry_path))
            return;
        if (worker->folder_job == NULL)
            return;
        job->dest_retry = 1;
        return;
    }
    while (job->dest_scan_index < plan->entry_count) {
        int entry = job->dest_scan_index;
        if (plan->entries[entry].type != XFER_ENTRY_DIR ||
            plan->entries[entry].status == XFER_STATUS_SKIPPED ||
            !job->dest_present[entry]) {
            job->dest_scan_index++;
            continue; /* an absent destination folder has no conflicts */
        }
        const char *path = xfer_plan_dest(plan, entry);
        if (folder_job_list_dest(worker, entry, path)) {
            job->dest_scan_index++;
            return;
        }
        if (worker->folder_job == NULL)
            return;
        /* BUSY: keep the entry for the next step. */
        job->dest_retry = 1;
        job->dest_retry_parent = entry;
        fmt_copy(job->dest_retry_path, sizeof(job->dest_retry_path), path);
        return;
    }

    folder_job_after_scan(worker);
}

static void folder_job_scan_download_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (worker_walk_active(worker)) {
        folder_job_scan_progress(worker);
        return;
    }
    if (!worker_walk_done(worker)) {
        const char *why = worker_walk_refusal(worker);
        folder_job_end(worker, 0, 0,
                       why[0] != '\0' ? why : "SCAN FAILED", OP_CAUSE_APP,
                       OP_STAGE_PLAN, XFER_PHASE_SCAN);
        return;
    }

    XferPlan *plan = job->plan;
    for (int i = 0; i < plan->entry_count; ++i) {
        if (plan->entries[i].status == XFER_STATUS_SKIPPED)
            continue;
        const char *dest = xfer_plan_dest(plan, i);
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx, dest,
                                                &entry);
        if (found != FS_OK)
            continue;
        if (plan->entries[i].type == XFER_ENTRY_DIR) {
            if (entry.type == FS_ENTRY_DIR)
                job->dest_present[i] = 1;
            else
                xfer_plan_skip_entry(plan, i, XFER_SKIP_DEST_IS_FILE);
        } else if (entry.type == FS_ENTRY_DIR) {
            xfer_plan_skip_entry(plan, i, XFER_SKIP_DEST_IS_DIR);
        } else {
            xfer_plan_note_dest_exists(plan, i);
        }
    }
    folder_job_after_scan(worker);
}

/* An upload's destination folders are listed breadth-first, and only the
 * folders the previous listing proved exist. An absent folder therefore
 * contributes no conflicts and is never requested (R2). */
static void folder_job_scan_upload_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;

    if (!job->local_walk_done) {
        int dir = xfer_plan_next_dir(plan);
        if (dir >= 0) {
            folder_job_local_list(worker, dir);
            if (worker->folder_job == NULL)
                return;
            folder_job_scan_progress(worker);
            return;
        }
        job->local_walk_done = 1;
        folder_job_scan_progress(worker);
        return;
    }

    folder_job_dest_scan_pump(worker);
}

static void folder_job_scan_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (!folder_job_reserve_pump(worker))
        return;
    if (job->plan->direction == XFER_PLAN_DOWNLOAD) {
        if (!job->walk_started) {
            const char *roots[WORKER_WALK_ROOTS];
            for (int i = 0; i < job->root_count; ++i)
                roots[i] = job->roots[i];
            if (!worker_walk_begin(worker, job->plan, roots,
                                   job->root_count)) {
                const char *why = worker_walk_refusal(worker);
                folder_job_end(worker, 0, 0,
                               why[0] != '\0' ? why : "SCAN REFUSED",
                               OP_CAUSE_APP, OP_STAGE_PLAN, XFER_PHASE_SCAN);
                return;
            }
            job->walk_started = 1;
        }
        folder_job_scan_download_pump(worker);
    } else {
        folder_job_scan_upload_pump(worker);
    }
}

/* --- U3: the copy ------------------------------------------------------- */

/* Remember the failure and, for an upload whose STOR started, arrange the
 * remote partial's removal on the next pump. The client's own operation slot
 * is still held when this is called from its callback, so the delete cannot be
 * started here. */
static void folder_job_transfer_failed(Worker *worker, const char *detail,
                                       OpCause cause, OpStage stage)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL)
        return;
    fmt_copy(job->detail, sizeof(job->detail),
             detail != NULL ? detail : "TRANSFER FAILED");
    /* D33: the cause class is the operation's, not the worker's. Only a
     * policy refusal the job itself detects is an app failure. */
    job->cause = cause == OP_CAUSE_APP && stage == OP_STAGE_NONE
                     ? OP_CAUSE_APP
                     : cause;
    job->stage_reason = stage != OP_STAGE_NONE ? stage : OP_STAGE_TRANSFER;
    if (job->plan->direction == XFER_PLAN_UPLOAD && !job->cancel &&
        job->current >= 0 && job->store_started) {
        /* R8: the STOR started, so its remote partial must not be left. */
        const char *dest = xfer_plan_dest(job->plan, job->current);
        if (dest[0] != '\0') {
            fmt_copy(job->cleanup_path, sizeof(job->cleanup_path), dest);
            job->cleanup_pending = 1;
            return;
        }
    }
    folder_job_end(worker, 0, 0, job->detail, job->cause, job->stage_reason,
                   XFER_PHASE_COPY);
}

static void folder_job_copy_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    if (job->awaiting)
        return;
    if (ftp_client_busy(worker->client))
        return;

    while (job->copy_index < plan->entry_count) {
        int entry = job->copy_index++;
        if (plan->entries[entry].status == XFER_STATUS_SKIPPED)
            continue;

        if (job->conflict_skip && plan->entries[entry].type == XFER_ENTRY_FILE &&
            plan->entries[entry].dest_existed) {
            (void)xfer_plan_skip_entry(plan, entry, XFER_SKIP_EXISTING);
            continue;
        }

        if (plan->entries[entry].type == XFER_ENTRY_DIR) {
            const char *dest = xfer_plan_dest(plan, entry);
            if (dest[0] == '\0') {
                folder_job_transfer_failed(worker, "INVALID PATH",
                                           OP_CAUSE_APP, OP_STAGE_PLAN);
                return;
            }
            if (job->dest_present[entry]) {
                job->entries_done++;
                continue;
            }
            if (plan->direction == XFER_PLAN_DOWNLOAD) {
                FsResult result = worker->ports.fs->mkdir(
                    worker->ports.fs->ctx, dest);
                if (result != FS_OK && result != FS_EXISTS) {
                    folder_job_transfer_failed(worker,
                                               fs_result_text(result),
                                               OP_CAUSE_STORAGE,
                                               OP_STAGE_TRANSFER);
                    return;
                }
            } else {
                FtpClientResult result =
                    ftp_client_mkdir(worker->client, dest);
                if (result == FTP_CLIENT_BUSY) {
                    job->copy_index = entry;
                    return;
                }
                if (result != FTP_CLIENT_OK) {
                    folder_job_transfer_failed(
                        worker,
                        result == FTP_CLIENT_NOT_CONNECTED ? "SESSION LOST"
                                                           : "MKDIR FAILED",
                        result == FTP_CLIENT_NOT_CONNECTED ? OP_CAUSE_NETWORK
                                                           : OP_CAUSE_SERVER,
                        result == FTP_CLIENT_NOT_CONNECTED ? OP_STAGE_CONNECT
                                                           : OP_STAGE_COMMAND);
                    return;
                }
                job->current = entry;
                job->awaiting = 1;
                job->awaiting_op = FTP_CLIENT_OP_MKDIR;
                return;
            }
            job->entries_done++;
            continue;
        }

        FtpClientTransfer transfer;
        memset(&transfer, 0, sizeof(transfer));
        transfer.remote_path = plan->direction == XFER_PLAN_DOWNLOAD
                                   ? xfer_plan_source(plan, entry)
                                   : xfer_plan_dest(plan, entry);
        transfer.local_path = plan->direction == XFER_PLAN_DOWNLOAD
                                  ? xfer_plan_dest(plan, entry)
                                  : xfer_plan_source(plan, entry);
        transfer.total = plan->entries[entry].size;
        transfer.total_known = plan->entries[entry].size_known;

        job->current = entry;
        job->store_started = 0;
        FtpClientResult result;
        if (plan->direction == XFER_PLAN_DOWNLOAD)
            result = ftp_client_download(worker->client, &transfer, NULL);
        else
            result = ftp_client_upload(worker->client, &transfer);
        if (result == FTP_CLIENT_BUSY) {
            job->current = -1;
            job->copy_index = entry;
            return;
        }
        if (result != FTP_CLIENT_OK) {
            const char *detail =
                result == FTP_CLIENT_LOCAL_FAILED
                    ? ftp_client_last_detail(worker->client)
                    : (result == FTP_CLIENT_DENIED ? "DENIED PATH"
                      : result == FTP_CLIENT_NOT_CONNECTED ? "SESSION LOST"
                                                           : "TRANSFER REFUSED");
            OpCause cause = result == FTP_CLIENT_LOCAL_FAILED
                                ? OP_CAUSE_STORAGE
                                : (result == FTP_CLIENT_NOT_CONNECTED
                                       ? OP_CAUSE_NETWORK
                                       : OP_CAUSE_SERVER);
            OpStage stage = result == FTP_CLIENT_NOT_CONNECTED
                                ? OP_STAGE_CONNECT
                                : OP_STAGE_TRANSFER;
            folder_job_transfer_failed(worker, detail, cause, stage);
            return;
        }
        job->awaiting = 1;
        job->awaiting_op = plan->direction == XFER_PLAN_DOWNLOAD
                               ? FTP_CLIENT_OP_DOWNLOAD
                               : FTP_CLIENT_OP_UPLOAD;
        return;
    }

    /* Every entry started and finished. A copy ends here; a move verifies
     * before it may delete anything (KTD4). */
    if (job->copy_started && job->entries_done == job->entry_total) {
        if (!job->move) {
            char detail[64];
            if (job->plan->skipped_count > 0) {
                snprintf(detail, sizeof(detail), "%d SKIPPED",
                         job->plan->skipped_count);
                folder_job_end(worker, 1, 0, detail, OP_CAUSE_APP,
                               OP_STAGE_TRANSFER, XFER_PHASE_COPY);
            } else {
                folder_job_end(worker, 1, 0, NULL, OP_CAUSE_APP,
                               OP_STAGE_TRANSFER, XFER_PHASE_COPY);
            }
            return;
        }
        job->stage = FOLDER_STAGE_VERIFY;
        job->verify_index = 0;
        job->verify_local = plan->direction == XFER_PLAN_DOWNLOAD;
        job->verify_overflow = 0;
        folder_job_emit_progress(worker, XFER_PHASE_VERIFY, job->done_bytes,
                                 plan->total_bytes, plan->bytes_known,
                                 job->entries_done,
                                 job->entry_total > 0 ? job->entry_total : 1);
    }
}

/* --- U4: verification --------------------------------------------------- */

static int folder_job_next_verify(Worker *worker, int *parent, char *path,
                                  size_t cap)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    for (int i = job->verify_index; i < plan->entry_count; ++i) {
        const XferPlanEntry *entry = &plan->entries[i];
        if (entry->status == XFER_STATUS_SKIPPED)
            continue;
        if (entry->type == XFER_ENTRY_DIR) {
            const char *dest = xfer_plan_dest(plan, i);
            if (dest[0] == '\0')
                continue;
            *parent = i;
            fmt_copy(path, cap, dest);
            job->verify_index = i + 1;
            return 1;
        }
        if (xfer_plan_parent(plan, i) != XFER_PLAN_NO_INDEX)
            continue; /* a file inside a planned folder is listed with it */

        /* A root file's parent folder is not a plan entry; list it once. */
        char folder[PATH_MAX_LEN];
        int found;
        if (job->verify_local) {
            Path parent_path;
            found = path_parent(xfer_plan_dest(plan, i), &parent_path) ==
                    PATH_OK;
            if (found)
                fmt_copy(folder, sizeof(folder), parent_path.text);
        } else {
            found = remote_parent(xfer_plan_dest(plan, i), folder,
                                  sizeof(folder));
        }
        if (!found)
            continue;
        int seen = 0;
        for (int j = 0; j < i; ++j) {
            if (xfer_plan_parent(plan, j) != XFER_PLAN_NO_INDEX ||
                plan->entries[j].type != XFER_ENTRY_FILE ||
                plan->entries[j].status == XFER_STATUS_SKIPPED)
                continue;
            char other[PATH_MAX_LEN];
            int other_ok;
            if (job->verify_local) {
                Path other_path;
                other_ok = path_parent(xfer_plan_dest(plan, j), &other_path) ==
                           PATH_OK;
                if (other_ok)
                    fmt_copy(other, sizeof(other), other_path.text);
            } else {
                other_ok = remote_parent(xfer_plan_dest(plan, j), other,
                                         sizeof(other));
            }
            if (other_ok && path_ci_equal(other, folder)) {
                seen = 1;
                break;
            }
        }
        if (seen)
            continue;
        *parent = XFER_PLAN_NO_INDEX;
        fmt_copy(path, cap, folder);
        job->verify_index = i + 1;
        return 1;
    }
    return 0;
}

static void folder_job_verify_local_pump(Worker *worker, int parent,
                                         const char *path)
{
    FolderJob *job = worker->folder_job;
    FsDir *handle = NULL;
    FsResult result = worker->ports.fs->list_open(worker->ports.fs->ctx, path,
                                                  &handle);
    if (result != FS_OK) {
        xfer_plan_verify_folder_failed(job->plan, parent);
        return;
    }

    int rows = 0;
    int overflow = 0;
    for (;;) {
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        result = worker->ports.fs->list_next(worker->ports.fs->ctx, handle,
                                             &entry);
        if (result == FS_END)
            break;
        if (result != FS_OK) {
            worker->ports.fs->list_close(worker->ports.fs->ctx, handle);
            xfer_plan_verify_folder_failed(job->plan, parent);
            return;
        }
        rows++;
        if (rows > WORKER_LIST_CAP) {
            overflow = 1;
            continue; /* the planner's entries are checked by stat below */
        }
        XferEntryType type =
            entry.type == FS_ENTRY_DIR ? XFER_ENTRY_DIR : XFER_ENTRY_FILE;
        (void)xfer_plan_verify_row(job->plan, parent, entry.name, type,
                                   entry.size, entry.size_known);
    }
    worker->ports.fs->list_close(worker->ports.fs->ctx, handle);

    if (!overflow) {
        xfer_plan_verify_folder_end(job->plan, parent);
        return;
    }
    /* R13: a destination larger than the collector falls back to a per-entry
     * check instead of calling every unmatched row a truncation. */
    job->verify_overflow = 1;
    job->verify_probe_parent = parent;
    job->verify_probe_index = 0;
}

/* Record one planned entry's probe answer through the same matcher, so the
 * exact-name, type, and moved-bytes rules live in one place (KTD4). */
static void folder_job_probe_answer(Worker *worker, int entry, int exists,
                                    int is_dir, uint64_t size,
                                    int size_known)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    int parent = xfer_plan_parent(plan, entry);
    XferEntryType type;
    if (!exists) {
        /* The opposite type is how an absent entry reaches the matcher as
         * unverified: a planned folder is probed as a file and a planned file
         * with an unknown size. */
        type = XFER_ENTRY_FILE;
        size_known = 0;
    } else {
        type = is_dir ? XFER_ENTRY_DIR : XFER_ENTRY_FILE;
    }
    (void)xfer_plan_verify_row(plan, parent, last_name(xfer_plan_dest(plan,
                                                                     entry)),
                               type, size, size_known);
}

static void folder_job_local_probe_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    while (job->verify_probe_index < plan->entry_count) {
        int entry = job->verify_probe_index++;
        if (xfer_plan_parent(plan, entry) != job->verify_probe_parent)
            continue;
        if (plan->entries[entry].status == XFER_STATUS_SKIPPED ||
            plan->entries[entry].status == XFER_STATUS_VERIFIED ||
            plan->entries[entry].status == XFER_STATUS_UNVERIFIED)
            continue;
        FsEntry found;
        memset(&found, 0, sizeof(found));
        int exists = worker->ports.fs->stat(worker->ports.fs->ctx,
                                            xfer_plan_dest(plan, entry),
                                            &found) == FS_OK;
        folder_job_probe_answer(worker, entry, exists,
                                exists && found.type == FS_ENTRY_DIR,
                                found.size, found.size_known);
    }
    xfer_plan_verify_folder_end(plan, job->verify_probe_parent);
    job->verify_overflow = 0;
    job->verify_probe_parent = XFER_PLAN_NO_INDEX;
    job->verify_probing = 0;
}

static void folder_job_remote_probe_next(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    while (job->verify_probe_index < plan->entry_count) {
        int entry = job->verify_probe_index++;
        if (xfer_plan_parent(plan, entry) != job->verify_probe_parent)
            continue;
        if (plan->entries[entry].status == XFER_STATUS_SKIPPED ||
            plan->entries[entry].status == XFER_STATUS_VERIFIED ||
            plan->entries[entry].status == XFER_STATUS_UNVERIFIED)
            continue;

        int is_file = plan->entries[entry].type == XFER_ENTRY_FILE;
        int use_size = is_file &&
                       (!ftp_client_has_mlsd(worker->client) ||
                        job->verify_force_size);
        const char *dest = xfer_plan_dest(plan, entry);
        FtpClientResult result =
            use_size ? ftp_client_size(worker->client, dest)
                     : ftp_client_mlst(worker->client, dest);
        if (result == FTP_CLIENT_BUSY) {
            job->verify_probe_index = entry; /* retry this entry */
            return;
        }
        if (result != FTP_CLIENT_OK) {
            folder_job_probe_answer(worker, entry, 0, 0, 0, 0);
            continue;
        }
        job->verify_probe_entry = entry;
        job->verify_probe_mlst = !use_size;
        job->verify_probing = 1;
        job->awaiting = 1;
        job->awaiting_op = FTP_CLIENT_OP_STAT;
        return;
    }
    xfer_plan_verify_folder_end(plan, job->verify_probe_parent);
    job->verify_overflow = 0;
    job->verify_probe_parent = XFER_PLAN_NO_INDEX;
    job->verify_probing = 0;
}

static void folder_job_verify_probe_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job->verify_probing)
        return;
    if (job->verify_local)
        folder_job_local_probe_pump(worker);
    else
        folder_job_remote_probe_next(worker);
}

static void folder_job_verify_start(Worker *worker, int parent,
                                    const char *path)
{
    FolderJob *job = worker->folder_job;
    if (job->verify_local) {
        folder_job_verify_local_pump(worker, parent, path);
        return;
    }

    job->listing_kind = FOLDER_LIST_VERIFY;
    job->listing_parent = parent;
    fmt_copy(job->listing_path, sizeof(job->listing_path), path);
    job->listing_active = 1;
    job->listing_rows = 0;
    job->listing_overflow = 0;
    FtpClientResult result = ftp_client_list(worker->client, path);
    if (result == FTP_CLIENT_OK) {
        job->verify_retry = 0;
        return;
    }
    job->listing_active = 0;
    if (result == FTP_CLIENT_BUSY) {
        job->verify_retry = 1;
        job->verify_retry_parent = parent;
        fmt_copy(job->verify_retry_path, sizeof(job->verify_retry_path), path);
        return;
    }
    xfer_plan_verify_folder_failed(job->plan, parent);
    if (result == FTP_CLIENT_NOT_CONNECTED) {
        folder_job_end(worker, 0, 0, "SESSION LOST", OP_CAUSE_NETWORK,
                       OP_STAGE_CONNECT, XFER_PHASE_VERIFY);
    }
}

static void folder_job_verify_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job->listing_active)
        return;
    if (job->verify_overflow) {
        folder_job_verify_probe_pump(worker);
        return;
    }
    if (ftp_client_busy(worker->client))
        return;

    int parent;
    char path[PATH_MAX_LEN];
    if (job->verify_retry) {
        parent = job->verify_retry_parent;
        fmt_copy(path, sizeof(path), job->verify_retry_path);
        job->verify_retry = 0;
        folder_job_verify_start(worker, parent, path);
        return;
    }
    if (folder_job_next_verify(worker, &parent, path, sizeof(path))) {
        folder_job_verify_start(worker, parent, path);
        return;
    }

    /* R14: any skip makes the move incomplete, even when every transferred
     * entry verified. The copies stay; every source stays with them. */
    if (xfer_plan_move_ready(job->plan) && job->plan->skipped_count == 0) {
        job->stage = FOLDER_STAGE_DELETE;
        job->delete_started = 1;
        job->delete_index = 0;
        job->delete_checked = 0;
        job->deleted = 0;
        job->delete_total = xfer_plan_list_count(job->plan, XFER_LIST_DELETE);
        folder_job_emit_progress(worker, XFER_PHASE_DELETE, 0,
                                 (uint64_t)job->delete_total, 1, 0,
                                 job->delete_total);
        return;
    }

    if (job->cancel) {
        folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                       OP_STAGE_TRANSFER, XFER_PHASE_VERIFY);
        return;
    }
    folder_job_end(worker, 0, 0,
                   job->plan->skipped_count > 0 ? "COPY INCOMPLETE"
                                                : "COPY UNVERIFIED",
                   OP_CAUSE_APP, OP_STAGE_TRANSFER, XFER_PHASE_VERIFY);
}

/* --- U4: delete --------------------------------------------------------- */

static int folder_job_delete_ready(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    if (job->delete_checked)
        return 1;
    if (plan->direction == XFER_PLAN_UPLOAD) {
        /* KTD8: every source root is checked before the first remove, so a
         * protected, denied, or read-only source refuses the move and keeps
         * every copy. */
        for (int i = 0; i < plan->entry_count; ++i) {
            if (xfer_plan_parent(plan, i) != XFER_PLAN_NO_INDEX ||
                plan->entries[i].status == XFER_STATUS_SKIPPED)
                continue;
            PathResult result = path_check_delete(xfer_plan_source(plan, i), 0,
                                                  NULL);
            if (result != PATH_OK) {
                folder_job_end(worker, 0, 0, folder_path_reason(result),
                               OP_CAUSE_APP, OP_STAGE_COMMAND,
                               XFER_PHASE_DELETE);
                return 0;
            }
        }
    }
    job->delete_checked = 1;
    return 1;
}

static void folder_job_delete_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    XferPlan *plan = job->plan;
    if (job->awaiting)
        return;
    if (!folder_job_delete_ready(worker))
        return;

    if (job->cancel) {
        folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                       OP_STAGE_COMMAND, XFER_PHASE_DELETE);
        return;
    }

    int entry = xfer_plan_list_at(plan, XFER_LIST_DELETE, job->delete_index);
    if (entry == XFER_PLAN_NO_INDEX) {
        folder_job_end(worker, 1, 0, NULL, OP_CAUSE_APP, OP_STAGE_COMMAND,
                       XFER_PHASE_DELETE);
        return;
    }

    int is_dir = plan->entries[entry].type == XFER_ENTRY_DIR;
    const char *source = xfer_plan_source(plan, entry);
    if (plan->direction == XFER_PLAN_UPLOAD) {
        /* The index advances only when the remove is actually issued: a busy
         * guard that returns early must not consume an entry. */
        job->delete_index++;
        FsResult result = is_dir
                              ? worker->ports.fs->rmdir(worker->ports.fs->ctx,
                                                        source)
                              : worker->ports.fs->remove(worker->ports.fs->ctx,
                                                         source);
        if (result != FS_OK && result != FS_NOT_FOUND) {
            folder_job_end(worker, 0, 0, "DELETE FAILED", OP_CAUSE_STORAGE,
                           OP_STAGE_COMMAND, XFER_PHASE_DELETE);
            return;
        }
        job->deleted++;
        /* A local delete returns space to the volume, so its cached free
         * value cannot stand (R20). */
        volume_free_invalidate(worker, source);
        folder_job_emit_progress(worker, XFER_PHASE_DELETE,
                                 (uint64_t)job->deleted,
                                 (uint64_t)job->delete_total, 1,
                                 job->deleted, job->delete_total);
        return;
    }

    if (ftp_client_busy(worker->client))
        return;
    job->delete_index++;
    FtpClientResult result =
        is_dir ? ftp_client_rmdir(worker->client, source)
               : ftp_client_delete(worker->client, source);
    if (result == FTP_CLIENT_BUSY) {
        job->delete_index--;
        return;
    }
    if (result != FTP_CLIENT_OK) {
        folder_job_end(worker, 0, 0,
                       result == FTP_CLIENT_NOT_CONNECTED ? "SESSION LOST"
                                                          : "DELETE FAILED",
                       OP_CAUSE_APP, OP_STAGE_COMMAND, XFER_PHASE_DELETE);
        return;
    }
    job->awaiting = 1;
    job->awaiting_op = is_dir ? FTP_CLIENT_OP_RMDIR : FTP_CLIENT_OP_DELETE;
}

/* --- U3: the job lifecycle --------------------------------------------- */

static void folder_job_start_cleanup(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL || !job->cleanup_pending)
        return;
    if (ftp_client_state(worker->client) == FTP_CLIENT_READY &&
        !ftp_client_busy(worker->client) &&
        ftp_client_delete(worker->client, job->cleanup_path) == FTP_CLIENT_OK) {
        job->cleanup_pending = 0;
        job->cleanup = 1;
        job->awaiting = 1;
        job->awaiting_op = FTP_CLIENT_OP_DELETE;
        return;
    }
    job->cleanup_pending = 0;
    if (job->cancel)
        folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                       OP_STAGE_TRANSFER, XFER_PHASE_COPY);
    else
        folder_job_end(worker, 0, 0,
                       job->detail[0] != '\0' ? job->detail
                                              : "TRANSFER FAILED",
                       job->cause, job->stage_reason, XFER_PHASE_COPY);
}

static void folder_job_pump(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL || job->terminal)
        return;

    if (job->cleanup_pending) {
        if (ftp_client_busy(worker->client))
            return; /* the failed operation's slot is still held */
        folder_job_start_cleanup(worker);
        return;
    }

    if (job->cancel) {
        if (job->cleanup || job->awaiting)
            return; /* the command settles before the one terminal */
        if (worker_walk_active(worker)) {
            worker_walk_cancel(worker);
            return;
        }
        if (job->listing_active) {
            (void)ftp_client_cancel(worker->client);
            return;
        }
        folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                       OP_STAGE_TRANSFER, folder_phase_for_stage(job->stage));
        return;
    }

    if (worker->pending.valid)
        return;
    if (ftp_server_busy(worker->server))
        return;

    switch (job->stage) {
    case FOLDER_STAGE_SCAN:
        folder_job_scan_pump(worker);
        break;
    case FOLDER_STAGE_CONFLICT:
    case FOLDER_STAGE_MOVE_CONFIRM:
        break; /* waiting on the one prompt */
    case FOLDER_STAGE_COPY:
        folder_job_copy_pump(worker);
        break;
    case FOLDER_STAGE_VERIFY:
        folder_job_verify_pump(worker);
        break;
    case FOLDER_STAGE_DELETE:
        folder_job_delete_pump(worker);
        break;
    case FOLDER_STAGE_TERMINAL:
    default:
        break;
    }
}

static void folder_job_cancel(Worker *worker)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL || job->terminal)
        return;
    job->cancel = 1;
    /* A listing or a transfer can be interrupted; a simple command and a
     * delete are allowed to settle so the remote state is known. */
    if (job->listing_active)
        (void)ftp_client_cancel(worker->client);
    else if (job->awaiting &&
             (job->awaiting_op == FTP_CLIENT_OP_DOWNLOAD ||
              job->awaiting_op == FTP_CLIENT_OP_UPLOAD))
        (void)ftp_client_cancel(worker->client);
}

/* R21: the header names the direction's both roots. A marked set names its
 * first root and the extra count; one root names itself. */
static void folder_job_report_roots(const FolderJob *job, char *out, size_t cap)
{
    const XferPlan *plan = job->plan;
    const char *first =
        plan != NULL && plan->root_count > 0 ? xfer_plan_source(plan, 0) : "";
    if (job->root_count > 1)
        snprintf(out, cap, "%s (+%d MORE) -> %s", first,
                 job->root_count - 1, job->dest_folder);
    else
        snprintf(out, cap, "%s -> %s", first, job->dest_folder);
}

static void folder_job_end(Worker *worker, int ok, int cancelled,
                           const char *detail, OpCause cause, OpStage stage,
                           XferPhase phase)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL || job->terminal)
        return;
    job->terminal = 1;
    job->stage = FOLDER_STAGE_TERMINAL;
    worker->folder_terminals++;
    folder_job_clear_pending(worker);

    XferPlan *plan = job->plan;
    int move = job->move;
    int skipped = plan != NULL ? plan->skipped_count : job->skips;
    int entries_done = job->entries_done;
    int entry_total = job->entry_total;
    uint64_t done_bytes = job->done_bytes;
    uint64_t total_bytes = plan != NULL ? plan->total_bytes : 0;
    int total_known = plan != NULL ? plan->bytes_known : 0;
    XferDirection direction = plan != NULL && plan->direction == XFER_PLAN_UPLOAD
                                  ? XFER_DIR_UPLOAD
                                  : XFER_DIR_DOWNLOAD;
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    int copy_started = job->copy_started;
    int deleted_sources = job->deleted > 0;
    char report_folder[PATH_MAX_LEN];
    char dest_folder[PATH_MAX_LEN];
    fmt_copy(report_folder, sizeof(report_folder), job->report_folder);
    fmt_copy(dest_folder, sizeof(dest_folder), job->dest_folder);

    if (worker_walk_active(worker))
        walk_stop(worker, cancelled ? "CANCELLED" : "JOB ENDED");
    if (job->listing_active) {
        job->listing_active = 0;
        job->listing_kind = FOLDER_LIST_NONE;
    }
    worker->transfer_active = 0;
    worker->folder_job = NULL;
    worker->folder_last_skipped = skipped;
    reserve_release(worker->reserve, RESERVE_LANE_NETWORK);

    /*
     * R21/R22: one report for every job that reached its copy phase. A job
     * that stopped before the first byte (a cancelled walk, conflict, or move
     * confirm) writes nothing and leaves any previous report in place. A
     * failed or cancelled transfer lists every entry it did not complete. The
     * report is written before the terminal refresh so a download's new file
     * appears with the copies.
     */
    int report_failed = 0;
    int report_saved = 0;
    char chosen[PATH_MAX_LEN];
    chosen[0] = '\0';
    if (copy_started && plan != NULL) {
        char roots[PATH_MAX_LEN * 2];
        folder_job_report_roots(job, roots, sizeof(roots));

        XferReportRequest request;
        memset(&request, 0, sizeof(request));
        request.direction =
            plan->direction == XFER_PLAN_UPLOAD ? "UPLOAD" : "DOWNLOAD";
        request.roots = roots;
        request.move = move;
        request.complete = !cancelled && ok;
        /* A move that verified its copies but never reached the delete phase
         * keeps every source; the report must name them rather than claim
         * `missing: 0` for an empty delete list (R14, R21). */
        int verified_move =
            move && (phase == XFER_PHASE_VERIFY || phase == XFER_PHASE_DELETE);
        request.deleted = job->delete_started
                              ? job->deleted
                              : (verified_move ? 0 : -1);
        request.pending_reason =
            cancelled ? "CANCELLED"
                      : (detail != NULL ? detail : "NOT ATTEMPTED");

        XferReportResult result =
            xfer_report_write(worker->ports.fs, report_folder, plan, &request,
                              chosen, sizeof(chosen));
        report_saved = result == XFER_REPORT_OK;
        report_failed = !report_saved;
        if (report_saved) {
            log_event(worker, LOGEV_LOG, NULL, NULL, chosen, "report", "app",
                      0, 0);
        } else {
            log_detail(worker, LOGEV_LOG,
                       result == XFER_REPORT_REFUSED ? "report refused"
                                                     : "report failed");
        }
    }

    /* The copies (and the report above) changed the destination volume, so its
     * cached free space is a claim about the past (R20). */
    if (copy_started && direction == XFER_DIR_DOWNLOAD)
        volume_free_invalidate(worker, dest_folder);

    /* One terminal reason: the failure or the skip count, then the report
     * notice on the same line. */
    char terminal[192];
    terminal[0] = '\0';
    int notice = 0;
    if (detail != NULL)
        fmt_copy(terminal, sizeof(terminal), detail);
    /* R24: a partial keeps the verb in yellow and names the reason. A skip is
     * a partial whether or not the job also had a detail to report. */
    if (!cancelled && skipped > 0) {
        size_t used = strlen(terminal);
        if (used == 0)
            snprintf(terminal, sizeof(terminal), "%d SKIPPED", skipped);
        else
            snprintf(terminal + used, sizeof(terminal) - used,
                     " - %d SKIPPED", skipped);
        notice = 1;
    }
    if (report_failed) {
        size_t used = strlen(terminal);
        if (used > 0)
            snprintf(terminal + used, sizeof(terminal) - used,
                     " - REPORT NOT SAVED");
        else
            snprintf(terminal, sizeof(terminal), "REPORT NOT SAVED");
        if (!cancelled)
            notice = 1;
    } else if (report_saved) {
        /* R22: the transfer owned the base name, so the report took the free
         * one; the dock names the file the user will actually find. */
        const char *leaf = last_name(chosen);
        if (strcmp(leaf, XFER_REPORT_NAME) != 0) {
            size_t used = strlen(terminal);
            if (used > 0)
                snprintf(terminal + used, sizeof(terminal) - used,
                         " - REPORT: %s", leaf);
            else
                snprintf(terminal, sizeof(terminal), "REPORT: %s", leaf);
            if (!cancelled)
                notice = 1;
        }
    }
    const char *terminal_text = terminal[0] != '\0' ? terminal : NULL;

    /* R9: the views that changed refresh once, at the terminal. A move that
     * deleted its sources also refreshes the side they came from. */
    if (copy_started || deleted_sources) {
        if (direction == XFER_DIR_DOWNLOAD) {
            reload_views_showing(worker, dest_folder);
            if (move && deleted_sources && worker->connected)
                worker->refresh_remote = 1;
        } else {
            if (move && deleted_sources)
                reload_views_showing(worker, report_folder);
            if (worker->connected)
                worker->refresh_remote = 1;
        }
    }

    HandoffEvent event;
    if (cancelled) {
        event_init(&event, HANDOFF_EVT_TRANSFER_CANCELLED);
        event.ok = 0;
        event.direction = direction;
        event.direction_known = 1;
        event.phase = phase;
        event.phase_known = 1;
        event.move = move;
        /* R24: `CANCELLED n OF m` needs the counts on the cancel too. */
        event.item_index = entries_done > 0 ? entries_done : 1;
        event.item_total = entry_total > 0 ? entry_total : 1;
        if (terminal_text != NULL)
            fmt_copy(event.detail, sizeof(event.detail), terminal_text);
    } else {
        event_init(&event, HANDOFF_EVT_TRANSFER_DONE);
        event.ok = ok;
        event.direction = direction;
        event.direction_known = 1;
        event.phase = phase;
        event.phase_known = 1;
        event.move = move;
        event.bytes = done_bytes;
        event.total = total_bytes;
        event.total_known = total_known;
        event.item_index = entries_done > 0 ? entries_done : 1;
        event.item_total = entry_total > 0 ? entry_total : 1;
        event.cause = cause;
        event.stage = stage;
        if (terminal_text != NULL)
            fmt_copy(event.detail, sizeof(event.detail), terminal_text);
        if (notice)
            event.notice = 1;
        if (elapsed > 0) {
            event.elapsed_ms = elapsed;
            event.elapsed_known = 1;
            event.rate = done_bytes * 1000u / elapsed;
            event.rate_known = 1;
        }
    }
    /* R24/DESIGN: the folder terminal carries the batch counts the done and
     * failed docks already render (n SKIPPED, a partial verb), so a copy that
     * skipped entries is never drawn as a clean success. */
    event.batch_skipped = skipped;
    event.batch_failed = (!ok && !cancelled) ? 1 : 0;
    emit(worker, &event);

    free(job);
    xfer_plan_free(plan);
}

static int folder_job_listing_matches(Worker *worker,
                                      const FtpClientEvent *event)
{
    FolderJob *job = worker->folder_job;
    return job != NULL && job->listing_active && event->path != NULL &&
           strcmp(event->path, job->listing_path) == 0;
}

static int folder_job_listing_begin(Worker *worker,
                                    const FtpClientEvent *event)
{
    if (!folder_job_listing_matches(worker, event))
        return 0;
    FolderJob *job = worker->folder_job;
    job->listing_rows = 0;
    job->listing_overflow = 0;
    return 1;
}

static int folder_job_listing_row(Worker *worker, const FtpClientEvent *event)
{
    if (!folder_job_listing_matches(worker, event))
        return 0;
    FolderJob *job = worker->folder_job;
    if (event->row == NULL)
        return 1;
    job->listing_rows++;
    if (job->listing_rows > WORKER_LIST_CAP) {
        job->listing_overflow = 1;
        return 1;
    }
    if (job->listing_kind == FOLDER_LIST_DEST)
        folder_job_dest_row(worker, job->listing_parent, event->row);
    else if (job->listing_kind == FOLDER_LIST_VERIFY) {
        XferEntryType type =
            event->row->type == LISTING_DIR ? XFER_ENTRY_DIR : XFER_ENTRY_FILE;
        (void)xfer_plan_verify_row(job->plan, job->listing_parent,
                                   event->row->name, type, event->row->size,
                                   event->row->size_known);
    }
    return 1;
}

static int folder_job_listing_end(Worker *worker, const FtpClientEvent *event)
{
    if (!folder_job_listing_matches(worker, event))
        return 0;
    FolderJob *job = worker->folder_job;
    int kind = job->listing_kind;
    int parent = job->listing_parent;
    int overflow = job->listing_overflow;
    job->listing_active = 0;
    job->listing_kind = FOLDER_LIST_NONE;

    if (kind == FOLDER_LIST_DEST) {
        if (job->cancel) {
            folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                           OP_STAGE_TRANSFER, XFER_PHASE_SCAN);
            return 1;
        }
        if (!event->ok) {
            folder_job_end(worker, 0, 0, "DESTINATION LISTING FAILED",
                           OP_CAUSE_APP, OP_STAGE_COMMAND, XFER_PHASE_SCAN);
            return 1;
        }
        if (overflow) {
            folder_job_end(worker, 0, 0, "DESTINATION LISTING LIMIT",
                           OP_CAUSE_APP, OP_STAGE_COMMAND, XFER_PHASE_SCAN);
            return 1;
        }
        /* R5: a read-only destination folder skips its whole subtree. The
         * upload root is the pane's current folder, so its U6 perm fact is
         * authoritative when the listing itself carried no cdir row. */
        int perm_known = event->perm_known;
        int perm_mask = event->perm_mask;
        if (!perm_known && parent == XFER_PLAN_NO_INDEX &&
            worker->remote_perm_known) {
            perm_known = 1;
            perm_mask = worker->remote_perm_mask;
        }
        if (perm_known && (perm_mask & LISTING_PERM_WRITES) == 0) {
            if (parent == XFER_PLAN_NO_INDEX) {
                for (int i = 0; i < job->plan->entry_count; ++i) {
                    if (xfer_plan_parent(job->plan, i) ==
                        XFER_PLAN_NO_INDEX)
                        (void)xfer_plan_skip_entry(job->plan, i,
                                                   XFER_SKIP_READ_ONLY);
                }
            } else {
                (void)xfer_plan_skip_entry(job->plan, parent,
                                           XFER_SKIP_READ_ONLY);
            }
        }
        if (parent == XFER_PLAN_NO_INDEX)
            job->dest_root_listed = 1;
        return 1;
    }

    if (kind == FOLDER_LIST_VERIFY) {
        if (job->cancel) {
            folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                           OP_STAGE_TRANSFER, XFER_PHASE_VERIFY);
            return 1;
        }
        if (!event->ok) {
            xfer_plan_verify_folder_failed(job->plan, parent);
            return 1;
        }
        if (overflow) {
            job->verify_overflow = 1;
            job->verify_probe_parent = parent;
            job->verify_probe_index = 0;
            return 1;
        }
        xfer_plan_verify_folder_end(job->plan, parent);
        return 1;
    }
    return 1;
}

static int folder_job_client_done(Worker *worker,
                                  const FtpClientEvent *event)
{
    FolderJob *job = worker->folder_job;
    if (job == NULL)
        return 0;

    if (job->cleanup) {
        if (event->operation != FTP_CLIENT_OP_DELETE)
            return 0;
        job->cleanup = 0;
        job->awaiting = 0;
        if (job->cancel)
            folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                           OP_STAGE_TRANSFER, XFER_PHASE_COPY);
        else
            folder_job_end(worker, 0, 0,
                           job->detail[0] != '\0' ? job->detail
                                                  : "TRANSFER FAILED",
                           job->cause, job->stage_reason, XFER_PHASE_COPY);
        return 1;
    }

    if (job->verify_probing && event->operation == FTP_CLIENT_OP_STAT) {
        int entry = job->verify_probe_entry;
        job->verify_probing = 0;
        job->awaiting = 0;

        if (!event->ok) {
            folder_job_probe_answer(worker, entry, 0, 0, 0, 0);
        } else if (!event->exists) {
            folder_job_probe_answer(worker, entry, 0, 0, 0, 0);
        } else if (event->unsupported && job->verify_probe_mlst) {
            /* MLST is unavailable; a file can still be checked with SIZE,
             * which is the other half of KTD4's fallback. */
            if (job->plan->entries[entry].type == XFER_ENTRY_FILE) {
                job->verify_probe_index = entry; /* retry this entry as SIZE */
                job->verify_probe_mlst = 0;
                job->verify_force_size = 1;
                job->verify_overflow = 1;
                job->verify_probe_parent =
                    xfer_plan_parent(job->plan, entry);
                return 1;
            }
            folder_job_probe_answer(worker, entry, 0, 0, 0, 0);
        } else {
            folder_job_probe_answer(worker, entry, 1, event->is_dir,
                                    event->file_size, event->file_size_known);
        }
        return 1;
    }

    if (!job->awaiting)
        return 0;
    if ((int)event->operation != job->awaiting_op)
        return 0;
    job->awaiting = 0;

    switch (event->operation) {
    case FTP_CLIENT_OP_MKDIR:
        job->current = -1;
        if (job->cancel) {
            folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                           OP_STAGE_TRANSFER, XFER_PHASE_COPY);
        } else if (!event->ok) {
            folder_job_end(worker, 0, 0,
                           event->detail != NULL ? event->detail
                                                 : "MKDIR FAILED",
                           event->cause, event->stage, XFER_PHASE_COPY);
        } else {
            job->entries_done++;
        }
        return 1;

    case FTP_CLIENT_OP_DOWNLOAD:
    case FTP_CLIENT_OP_UPLOAD:
        if (event->ok) {
            int entry = job->current;
            if (entry >= 0) {
                (void)xfer_plan_mark_moved(job->plan, entry, event->bytes);
                job->done_bytes += event->bytes;
                job->entries_done++;
            }
            job->current = -1;
            job->store_started = 0;
            if (job->cancel)
                folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                               OP_STAGE_TRANSFER, XFER_PHASE_COPY);
            return 1;
        }
        if (job->cancel) {
            if (job->plan->direction == XFER_PLAN_UPLOAD &&
                job->current >= 0 && job->store_started) {
                const char *dest = xfer_plan_dest(job->plan, job->current);
                if (dest[0] != '\0') {
                    fmt_copy(job->cleanup_path, sizeof(job->cleanup_path),
                             dest);
                    job->store_started = 0;
                    job->cleanup_pending = 1;
                    return 1;
                }
            }
            folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                           OP_STAGE_TRANSFER, XFER_PHASE_COPY);
            return 1;
        }
        folder_job_transfer_failed(
            worker, event->detail != NULL ? event->detail : "TRANSFER FAILED",
            event->cause, event->stage);
        return 1;

    case FTP_CLIENT_OP_DELETE:
    case FTP_CLIENT_OP_RMDIR:
        if (job->cancel) {
            folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                           OP_STAGE_COMMAND, XFER_PHASE_DELETE);
            return 1;
        }
        if (!event->ok) {
            folder_job_end(worker, 0, 0,
                           event->detail != NULL ? event->detail
                                                 : "DELETE FAILED",
                           event->cause, event->stage, XFER_PHASE_DELETE);
            return 1;
        }
        job->deleted++;
        folder_job_emit_progress(worker, XFER_PHASE_DELETE,
                                 (uint64_t)job->deleted,
                                 (uint64_t)job->delete_total, 1, job->deleted,
                                 job->delete_total);
        return 1;

    default:
        return 1;
    }
}

int worker_folder_begin(Worker *worker, const WorkerFolderRequest *request)
{
    if (worker == NULL || request == NULL || request->sources == NULL ||
        request->source_count <= 0 ||
        request->source_count > WORKER_WALK_ROOTS)
        return 0;

    /* KTD3: a refusal reports on the pane that issued the job. A folder paste
     * from a local view is the pane the user is standing in, even when the
     * transfer itself is a download. */
    UiPane error_pane = ui_pane_is_local((UiPane)request->origin)
                            ? (UiPane)request->origin
                            : ui_pane_remote_view();

    if (worker->folder_job != NULL) {
        emit_error(worker, error_pane, "TRANSFER IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    if (!worker->connected || worker->client == NULL ||
        ftp_client_state(worker->client) != FTP_CLIENT_READY) {
        emit_error(worker, error_pane, "NOT CONNECTED", OP_CAUSE_APP,
                   OP_STAGE_CONNECT);
        return 0;
    }
    if (worker->transfer_active || xfer_busy(&worker->queue) ||
        worker->remote_action_count > 0 || ftp_server_busy(worker->server)) {
        /* R2/KTD1: a queued remote rename or delete would run after the job and
         * act on a path the job may have changed, so the job waits for it. */
        emit_error(worker, error_pane, "TRANSFER IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    /* A folder job may start behind the connect's perm probe: its walk waits
     * for the client. Any other operation means the pane's own listing is
     * still running, and the job would interleave with it. */
    if (ftp_client_busy(worker->client) && !worker->remote_perm_active) {
        emit_error(worker, error_pane, "TRANSFER IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    char dest_folder[PATH_MAX_LEN];
    if (request->destination == NULL || request->destination[0] == '\0') {
        emit_error(worker, error_pane, "NO DESTINATION", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (request->direction == XFER_PLAN_DOWNLOAD) {
        Path canonical;
        if (path_canonicalize(request->destination, &canonical) != PATH_OK) {
            emit_error(worker, error_pane, "INVALID DESTINATION",
                       OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
        fmt_copy(dest_folder, sizeof(dest_folder), canonical.text);
    } else {
        if (!ftp_remote_normalize(ftp_client_cwd_text(worker->client),
                                  request->destination, dest_folder,
                                  sizeof(dest_folder))) {
            emit_error(worker, error_pane, "INVALID DESTINATION",
                       OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
    }

    FolderJob *job = calloc(1, sizeof(*job));
    if (job == NULL) {
        emit_error(worker, error_pane, "OUT OF MEMORY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    job->stage = FOLDER_STAGE_SCAN;
    job->move = request->move ? 1 : 0;
    job->origin = request->origin;
    job->current = -1;
    job->start_ms = now_ms(worker);
    fmt_copy(job->dest_folder, sizeof(job->dest_folder), dest_folder);
    if (request->direction == XFER_PLAN_DOWNLOAD) {
        fmt_copy(job->report_folder, sizeof(job->report_folder), dest_folder);
    } else {
        UiPane origin = ui_pane_is_local(request->origin) ? request->origin
                                                          : UI_PANE_LOCAL;
        fmt_copy(job->report_folder, sizeof(job->report_folder),
                 worker->local_path[local_index(origin)]);
    }

    job->plan = xfer_plan_create(request->direction);
    if (job->plan == NULL) {
        free(job);
        emit_error(worker, error_pane, "OUT OF MEMORY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }

    for (int i = 0; i < request->source_count; ++i) {
        const char *source = request->sources[i];
        if (source == NULL || source[0] == '\0')
            continue;

        if (request->direction == XFER_PLAN_DOWNLOAD) {
            char remote[PATH_MAX_LEN];
            if (!ftp_remote_normalize(NULL, source, remote, sizeof(remote))) {
                emit_error(worker, error_pane, "INVALID SOURCE",
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            const char *name = remote_last_name(remote);
            if (!path_name_is_safe(name)) {
                emit_error(worker, error_pane, "UNSAFE REMOTE NAME",
                           OP_CAUSE_SERVER, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            Path dest;
            if (path_join(dest_folder, name, &dest) != PATH_OK) {
                emit_error(worker, error_pane, "LOCAL PATH TOO LONG",
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            PathResult writable = path_check_write(dest.text, 0, NULL);
            if (writable != PATH_OK) {
                emit_error(worker, error_pane, folder_path_reason(writable),
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            int type = request->types != NULL ? request->types[i] : -1;
            XferEntryType entry_type =
                type == UI_ROW_DIR ? XFER_ENTRY_DIR : XFER_ENTRY_FILE;
            uint64_t size = request->sizes != NULL ? request->sizes[i] : 0;
            int size_known =
                request->size_known != NULL ? request->size_known[i] : 0;
            if (xfer_plan_add_root(job->plan, remote, dest.text, entry_type,
                                   size, size_known) < 0) {
                emit_error(worker, error_pane, job->plan->reason,
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            fmt_copy(job->roots[job->root_count],
                     sizeof(job->roots[job->root_count]), remote);
            job->root_count++;
        } else {
            Path canonical;
            if (path_canonicalize(source, &canonical) != PATH_OK) {
                emit_error(worker, error_pane, "INVALID SOURCE",
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            const char *name = last_name(canonical.text);
            if (!path_name_is_safe(name)) {
                emit_error(worker, error_pane, "UNSAFE NAME", OP_CAUSE_APP,
                           OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            if (job->move) {
                Volume volume;
                if (path_volume(canonical.text, &volume) &&
                    path_volume_is_read_only(volume)) {
                    emit_error(worker, error_pane, "READ-ONLY MOUNT",
                               OP_CAUSE_APP, OP_STAGE_PLAN);
                    xfer_plan_free(job->plan);
                    free(job);
                    return 0;
                }
            }
            char remote[PATH_MAX_LEN];
            if (!remote_join(dest_folder, name, remote, sizeof(remote))) {
                emit_error(worker, error_pane, "REMOTE PATH TOO LONG",
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            FsEntry entry;
            memset(&entry, 0, sizeof(entry));
            int stat_ok = worker->ports.fs->stat(worker->ports.fs->ctx,
                                                 canonical.text, &entry) ==
                          FS_OK;
            XferEntryType type = stat_ok && entry.type == FS_ENTRY_DIR
                                     ? XFER_ENTRY_DIR
                                     : XFER_ENTRY_FILE;
            int root = xfer_plan_add_root(job->plan, canonical.text, remote,
                                          type, stat_ok ? entry.size : 0,
                                          stat_ok ? entry.size_known : 0);
            if (root < 0) {
                emit_error(worker, error_pane, job->plan->reason,
                           OP_CAUSE_APP, OP_STAGE_PLAN);
                xfer_plan_free(job->plan);
                free(job);
                return 0;
            }
            if (!stat_ok || entry.type == FS_ENTRY_OTHER)
                (void)xfer_plan_skip_entry(job->plan, root,
                                           XFER_SKIP_LOCAL_UNREADABLE);
            job->root_count++;
        }
    }

    if (job->root_count == 0) {
        emit_error(worker, error_pane, "NO SOURCE", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        xfer_plan_free(job->plan);
        free(job);
        return 0;
    }

    /* R21: an upload's report belongs in the local folder that holds its
     * root. When the pane sat at ALL DRIVES there is no current folder, so
     * the first root's parent is the one honest answer. */
    if (request->direction == XFER_PLAN_UPLOAD &&
        (job->report_folder[0] == '\0' ||
         strcmp(job->report_folder, "*") == 0) &&
        job->plan->entry_count > 0) {
        Path parent;
        if (path_parent(xfer_plan_source(job->plan, 0), &parent) == PATH_OK)
            fmt_copy(job->report_folder, sizeof(job->report_folder),
                     parent.text);
    }

    worker->folder_job = job;
    worker->transfer_active = 1;
    folder_job_emit_started(worker, XFER_PHASE_SCAN);
    /* The first scan pump takes the root reservations and, for a download,
     * starts the walk once they are held (KTD11). */
    return 1;
}

int worker_folder_active(const Worker *worker)
{
    return worker != NULL && worker->folder_job != NULL;
}

XferPhase worker_folder_phase(const Worker *worker)
{
    if (worker == NULL || worker->folder_job == NULL)
        return XFER_PHASE_NONE;
    return folder_phase_for_stage(worker->folder_job->stage);
}

unsigned worker_folder_terminal_count(const Worker *worker)
{
    return worker != NULL ? worker->folder_terminals : 0;
}

int worker_folder_last_skipped(const Worker *worker)
{
    return worker != NULL ? worker->folder_last_skipped : 0;
}

static FtpClientResult remote_list(Worker *worker, UiPane pane)
{
    if (worker->client == NULL ||
        ftp_client_state(worker->client) != FTP_CLIENT_READY)
        return FTP_CLIENT_NOT_CONNECTED;
    /* The walk's listing stream is private (KTD3): a pane refresh waits for
     * the walk to end instead of interleaving a user listing with it. */
    if (worker_walk_active(worker))
        return FTP_CLIENT_BUSY;
    worker->listing_pane = pane;
    return ftp_client_list(worker->client,
                           ftp_client_cwd_text(worker->client));
}

/* --- remote write capability (R18) ------------------------------------- */

/* The UI learns the current folder's write facts from this event, never from
 * a guess: an unknown folder stays enabled. */
static void remote_perm_emit(Worker *worker)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_REMOTE_PERM);
    event.pane = ui_pane_remote_view();
    event.perm_known = worker->remote_perm_known;
    event.perm_mask = worker->remote_perm_mask;
    emit(worker, &event);
}

/* A new folder or a new session starts unknown, so the old folder's mark can
 * never dim the new one. */
static void remote_perm_clear(Worker *worker, int announce)
{
    worker->remote_perm_known = 0;
    worker->remote_perm_mask = 0;
    if (announce)
        remote_perm_emit(worker);
}

static void remote_perm_set(Worker *worker, uint8_t mask)
{
    int masked = (int)(mask & LISTING_PERM_WRITES);
    if (worker->remote_perm_known && worker->remote_perm_mask == masked)
        return;
    worker->remote_perm_known = 1;
    worker->remote_perm_mask = masked;
    remote_perm_emit(worker);
}

/* MLST the folder the user is in. A 550, an unsupported MLST, or a server
 * that reports no perm fact leaves the fact as it is (R18). */
static void remote_perm_pump(Worker *worker)
{
    if (!worker->remote_perm_pending || !worker->connected)
        return;
    if (worker->folder_job != NULL)
        return;
    if (worker->transfer_active || xfer_busy(&worker->queue) ||
        ftp_server_busy(worker->server) || ftp_client_busy(worker->client))
        return;

    worker->remote_perm_pending = 0;
    FtpClientResult result =
        ftp_client_mlst(worker->client, ftp_client_cwd_text(worker->client));
    if (result == FTP_CLIENT_OK)
        worker->remote_perm_active = 1;
    else if (result == FTP_CLIENT_BUSY)
        worker->remote_perm_pending = 1;
}

/* --- lazy write probe (U10/R13) ---------------------------------------- */

/* A 55x answer other than 552/553 is a permission-class refusal: the server
 * understood the write and refused the path. */
static int probe_refusal(const FtpClientEvent *event)
{
    int code = event != NULL ? event->reply_code : 0;
    return code >= 550 && code <= 559 && code != 552 && code != 553;
}

static void probe_finish(Worker *worker, int known)
{
    worker->probe_active = 0;
    worker->probe_pending = 0;
    worker->probe_stage = PROBE_STAGE_NONE;
    if (worker->probe_file_written) {
        if (worker->ports.fs->remove(worker->ports.fs->ctx,
                                     WORKER_PROBE_LOCAL) != FS_OK)
            log_detail(worker, LOGEV_LOG, "probe source left");
        worker->probe_file_written = 0;
    }
    if (known)
        remote_perm_set(worker, (uint8_t)worker->probe_mask);
    else
        remote_perm_clear(worker, 1);
}

/* The file half of the probe: an empty local file uploaded as .vtps.probe.
 * The upload is issued from the worker step, never inside an op-done. */
static void probe_send_stor(Worker *worker)
{
    if (editplan_ensure_dirs(worker->ports.fs) != FS_OK ||
        editplan_write_file(worker->ports.fs, WORKER_PROBE_LOCAL, "", 0) !=
            FS_OK) {
        probe_finish(worker, 0);
        return;
    }
    worker->probe_file_written = 1;
    worker->probe_stage = PROBE_STAGE_STOR;
    FtpClientTransfer transfer;
    memset(&transfer, 0, sizeof(transfer));
    transfer.remote_path = worker->probe_path;
    transfer.local_path = WORKER_PROBE_LOCAL;
    FtpClientResult result = ftp_client_upload(worker->client, &transfer);
    if (result == FTP_CLIENT_BUSY)
        return;
    if (result != FTP_CLIENT_OK)
        probe_finish(worker, 0);
}

static void probe_start(Worker *worker)
{
    if (worker == NULL || worker->probe_active || !worker->connected)
        return;
    if (ftp_client_busy(worker->client) || worker->transfer_active ||
        xfer_busy(&worker->queue) || ftp_server_busy(worker->server) ||
        worker->folder_job != NULL || worker_walk_active(worker) ||
        worker->pending.valid) {
        worker->probe_pending = 1;
        return;
    }
    const char *cwd = ftp_client_cwd_text(worker->client);
    if (cwd == NULL || cwd[0] == '\0' ||
        !remote_join(cwd, WORKER_PROBE_NAME, worker->probe_path,
                     sizeof(worker->probe_path))) {
        /* No buildable probe path: stay unknown until the next ACTIONS open
         * instead of retrying the same no-op every step. */
        worker->probe_pending = 0;
        worker->probe_wait_step = 0;
        return;
    }
    worker->probe_pending = 0;
    worker->probe_active = 1;
    worker->probe_stage = PROBE_STAGE_CHECK;
    worker->probe_mask = 0;
    worker->probe_retry = 0;
    worker->probe_file_written = 0;
}

/* One probe operation per worker step: the client's op-done is still inside
 * the client when the handler runs, so the next command is issued here. */
static void probe_pump(Worker *worker)
{
    if (worker == NULL || !worker->probe_active ||
        ftp_client_busy(worker->client))
        return;
    switch (worker->probe_stage) {
    case PROBE_STAGE_CHECK:
        if (ftp_client_mlst(worker->client, worker->probe_path) !=
            FTP_CLIENT_OK)
            probe_finish(worker, 0);
        break;
    case PROBE_STAGE_MKD:
        if (ftp_client_mkdir(worker->client, worker->probe_path) !=
            FTP_CLIENT_OK)
            probe_finish(worker, 0);
        break;
    case PROBE_STAGE_RMD:
        if (ftp_client_rmdir(worker->client, worker->probe_path) !=
            FTP_CLIENT_OK)
            probe_finish(worker, 0);
        break;
    case PROBE_STAGE_STOR:
        probe_send_stor(worker);
        break;
    case PROBE_STAGE_DELE:
        if (ftp_client_delete(worker->client, worker->probe_path) !=
            FTP_CLIENT_OK)
            probe_finish(worker, 0);
        break;
    default:
        break;
    }
}

static void probe_op_done(Worker *worker, const FtpClientEvent *event)
{
    switch (worker->probe_stage) {
    case PROBE_STAGE_CHECK:
        if (event->unsupported) {
            /* No stat support: go on; the MKD answer is the only fact. */
            worker->probe_stage = PROBE_STAGE_MKD;
        } else if (event->ok && event->exists) {
            emit_error(worker, UI_PANE_REMOTE, "PROBE FILE EXISTS",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
            probe_finish(worker, 0);
        } else if (event->ok) {
            worker->probe_stage = PROBE_STAGE_MKD;
        } else {
            probe_finish(worker, 0);
        }
        break;
    case PROBE_STAGE_MKD:
        if (event->ok) {
            worker->probe_mask |= LISTING_PERM_MKDIR;
            worker->probe_stage = PROBE_STAGE_RMD;
        } else if (probe_refusal(event)) {
            /* No directory was created; the file half still answers. */
            worker->probe_stage = PROBE_STAGE_STOR;
        } else {
            probe_finish(worker, 0);
        }
        break;
    case PROBE_STAGE_RMD:
        if (event->ok) {
            worker->probe_mask |= LISTING_PERM_DELETE;
            worker->probe_stage = PROBE_STAGE_STOR;
        } else if (worker->probe_retry == 0) {
            worker->probe_retry = 1;
        } else {
            emit_error(worker, UI_PANE_REMOTE, "PROBE NOT REMOVED",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
            probe_finish(worker, 0);
        }
        break;
    case PROBE_STAGE_STOR:
        if (event->ok) {
            worker->probe_mask |= LISTING_PERM_WRITE | LISTING_PERM_CREATE;
            worker->probe_stage = PROBE_STAGE_DELE;
        } else if (probe_refusal(event)) {
            /* The server refused the STOR before writing; nothing to remove. */
            probe_finish(worker, 1);
        } else {
            /* The upload died in flight; the empty file may exist. Try the
             * removal path so a leftover is reported rather than hidden. */
            worker->probe_stage = PROBE_STAGE_DELE;
            worker->probe_retry = 0;
        }
        break;
    case PROBE_STAGE_DELE:
        if (event->ok) {
            worker->probe_mask |= LISTING_PERM_DELETE;
            probe_finish(worker, 1);
        } else if (worker->probe_retry == 0) {
            /* One bounded retry; the file was written, so a failure is a
             * leftover either way. */
            worker->probe_retry = 1;
        } else {
            emit_error(worker, UI_PANE_REMOTE, "PROBE NOT REMOVED",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
            probe_finish(worker, 0);
        }
        break;
    default:
        break;
    }
}

static int probe_handles(FtpClientOperation op)
{
    return op == FTP_CLIENT_OP_STAT || op == FTP_CLIENT_OP_MKDIR ||
           op == FTP_CLIENT_OP_RMDIR || op == FTP_CLIENT_OP_DELETE ||
           op == FTP_CLIENT_OP_UPLOAD;
}

/* A refused real write stamps its own bit on a folder that already has facts;
 * an unknown folder stays unknown until the next probe. */
static void remote_perm_stamp(Worker *worker, int absent)
{
    if (worker == NULL || absent == 0)
        return;
    if (worker->remote_perm_known) {
        remote_perm_set(worker,
                        (uint8_t)(worker->remote_perm_mask & ~absent));
    } else {
        remote_perm_clear(worker, 1);
    }
}

/* --- site book and settings -------------------------------------------- */

static void fill_snapshot(const Worker *worker, UiSiteSnapshot *snapshot)
{
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->count = (int)site_book_count(&worker->book);
    if (snapshot->count > UI_SITES_MAX)
        snapshot->count = UI_SITES_MAX;
    snapshot->save_unavailable = worker->save_unavailable;
    for (int i = 0; i < snapshot->count; ++i) {
        const Site *site = site_book_at(&worker->book, (unsigned)i);
        UiSiteRow *row = &snapshot->rows[i];
        fmt_copy(row->name, sizeof(row->name), site->name);
        fmt_copy(row->host, sizeof(row->host), site->host);
        row->port = site->port;
        row->anonymous = site->anonymous;
        row->password_set = site->password[0] != '\0';
        fmt_copy(row->username, sizeof(row->username), site->username);
    }
}

static void publish_site_book(Worker *worker)
{
    if (!worker->site_dirty)
        return;
    UiSiteSnapshot snapshot;
    fill_snapshot(worker, &snapshot);
    if (handoff_bulk_write(worker->handoff, &snapshot, sizeof(snapshot),
                           ++worker->site_generation)) {
        worker->site_dirty = 0;
        HandoffEvent event;
        event_init(&event, HANDOFF_EVT_SITE_BOOK);
        emit(worker, &event);
    }
}

static int save_sites(Worker *worker)
{
    StoreResult result = store_save_sites(worker->ports.fs,
                                          worker->store_dir, &worker->book);
    worker->save_unavailable = result != STORE_OK;

    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_SITE_BOOK);
    event.ok = result == STORE_OK;
    fmt_copy(event.detail, sizeof(event.detail), result == STORE_OK ? "SAVED" : "SAVE UNAVAILABLE");
    emit(worker, &event);
    worker->site_dirty = 1;
    log_event(worker, LOGEV_SAVE, NULL, NULL, result == STORE_OK ? "sites" : NULL,
              result == STORE_OK ? "done" : "failed",
              result == STORE_OK ? "app" : "storage", 0, 0);
    return result == STORE_OK;
}

static void save_settings(Worker *worker)
{
    if (!worker->settings_dirty)
        return;
    StoreResult result = store_save_settings(worker->ports.fs,
                                             worker->store_dir,
                                             &worker->settings);
    if (result == STORE_OK) {
        worker->settings_dirty = 0;
    } else {
        log_detail(worker, LOGEV_SETTINGS, "save failed");
    }
}

/* --- confirmations ----------------------------------------------------- */

static void request_local_conflict(Worker *worker, const UiCommand *command,
                                   const FsOpPlan *plan)
{
    worker->prompt_count = 0;
    int named = plan->existing.named;
    if (named > WORKER_CONFIRM_ITEMS)
        named = WORKER_CONFIRM_ITEMS;
    for (int i = 0; i < named; ++i)
        prompt_item_add(worker, fsop_plan_existing_dest(plan, i), 0, 0, 0);

    /* The count is the number of names the prompt can show, so a folder full
     * of collisions never claims more than its 16-item view (R19, KTD6). */
    request_prompt(worker, UI_CONFIRM_CONFLICT, local_view(command),
                   ui_action_context(command->action), named, named, named);

    worker->pending.valid = 1;
    worker->pending.kind = PENDING_LOCAL_CONFLICT;
    worker->pending.command = *command;
    worker->pending.conflict = FSOP_CONFLICT_ASK;
}

static void request_transfer_conflict(Worker *worker, const XferItem *item)
{
    HandoffConfirm request;
    memset(&request, 0, sizeof(request));
    request.kind = UI_CONFIRM_CONFLICT;
    request.valid = 1;
    snprintf(request.context, sizeof(request.context), "TRANSFER");
    request.item_count = 1;
    request.existing_count = 1;
    fmt_copy(request.items[0].name, sizeof(request.items[0].name), last_name(item->destination.text));
    request.items[0].size = item->total;
    request.items[0].size_known = item->total_known;
    confirm_request(worker, &request);

    worker->pending.valid = 1;
    worker->pending.kind = PENDING_TRANSFER;
}

/* --- local action execution -------------------------------------------- */

static void facts_reset(Worker *worker)
{
    worker->fact_count = 0;
    worker->facts_truncated = 0;
}

static int fact_add(Worker *worker, const char *path, int exists,
                    FsEntryType type, uint64_t size, int size_known)
{
    if (worker->fact_count >= WORKER_FACTS_MAX) {
        worker->facts_truncated = 1;
        return 0;
    }
    FsOpFact *fact = &worker->facts[worker->fact_count];
    char *storage = worker->fact_paths[worker->fact_count];
    snprintf(storage, PATH_MAX_LEN, "%s", path);
    fact->path = storage;
    fact->exists = exists;
    fact->type = type;
    fact->size = size;
    fact->size_known = size_known;
    worker->fact_count++;
    return 1;
}

static void fact_stat(Worker *worker, const char *path)
{
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult result =
        worker->ports.fs->stat(worker->ports.fs->ctx, path, &entry);
    fact_add(worker, path, result == FS_OK,
             result == FS_OK ? entry.type : FS_ENTRY_FILE,
             result == FS_OK ? entry.size : 0,
             result == FS_OK ? entry.size_known : 0);
}

/* The planner compares canonical paths, so a one-off fact must be stored under
 * the same form the plan will build. */
static void fact_stat_canonical(Worker *worker, const char *path)
{
    if (path == NULL)
        return;
    Path canon;
    if (path_canonicalize(path, &canon) == PATH_OK)
        fact_stat(worker, canon.text);
    else
        fact_stat(worker, path);
}

static void fact_tree(Worker *worker, const char *path, int depth)
{
    if (depth > WORKER_REMOTE_DEPTH || worker->fact_count >= WORKER_FACTS_MAX) {
        worker->facts_truncated = 1;
        return;
    }

    FsEntry entry;
    if (worker->ports.fs->stat(worker->ports.fs->ctx, path, &entry) != FS_OK) {
        fact_add(worker, path, 0, FS_ENTRY_FILE, 0, 0);
        return;
    }
    fact_add(worker, path, 1, entry.type, entry.size, entry.size_known);
    if (entry.type != FS_ENTRY_DIR)
        return;

    FsDir *dir = NULL;
    if (worker->ports.fs->list_open(worker->ports.fs->ctx, path, &dir) !=
        FS_OK)
        return;

    FsEntry child;
    while (worker->ports.fs->list_next(worker->ports.fs->ctx, dir, &child) ==
           FS_OK) {
        if (strcmp(child.name, ".") == 0 || strcmp(child.name, "..") == 0)
            continue;
        Path full;
        if (path_join(path, child.name, &full) != PATH_OK)
            continue;
        fact_tree(worker, full.text, depth + 1);
        if (worker->fact_count >= WORKER_FACTS_MAX) {
            worker->facts_truncated = 1;
            break;
        }
    }
    worker->ports.fs->list_close(worker->ports.fs->ctx, dir);
}

static int build_dest_facts(Worker *worker, const char *source,
                            const char *destination, int source_is_dir)
{
    Path dest_root;
    char name[PATH_NAME_MAX];
    fmt_copy(name, sizeof(name), last_name(source));
    if (path_join(destination, name, &dest_root) != PATH_OK)
        return 0;
    fact_stat(worker, dest_root.text);

    if (!source_is_dir)
        return 1;

    size_t source_len = strlen(source);
    int start = worker->fact_count;
    for (int i = 0; i < start; ++i) {
        const char *path = worker->facts[i].path;
        if (strncmp(path, source, source_len) != 0 ||
            (path[source_len] != '\0' && path[source_len] != '/'))
            continue;
        const char *relative = path + source_len;
        while (*relative == '/')
            relative++;
        if (*relative == '\0')
            continue;
        Path target;
        if (path_join(dest_root.text, relative, &target) != PATH_OK)
            return 0;
        fact_stat(worker, target.text);
    }
    return 1;
}

static void release_local_reservations(Worker *worker)
{
    reserve_release(worker->reserve, RESERVE_LANE_LOCAL);
}

/*
 * U7: the archive jobs' lane entry. FsOpRun and the waiting plan take the lane
 * from inside the worker; this is the only way in for U8/U9. The caller claims
 * its source trees and target after the lane is held, so a second job cannot
 * interleave a claim with this job's.
 */
int worker_local_begin(Worker *worker, LocalJobKind kind, void *owner)
{
    if (worker == NULL)
        return 0;
    if (kind != LOCAL_JOB_EXTRACT && kind != LOCAL_JOB_COMPRESS &&
        kind != LOCAL_JOB_INSTALL)
        return 0;
    if (local_lane_busy(worker))
        return 0;

    worker->local_lane.kind = kind;
    worker->local_lane.owner.job = owner;
    worker->local_cancel_requested = 0;
    worker->local_cancel_seen = 0;
    worker->local_batch_cancel_requested = 0;
    return 1;
}

/*
 * U7: one terminal releases the lane and every claim it took. Safe when the
 * lane is already idle, so a shutdown path can call it unconditionally. The
 * owner pointer is the job's to free; the lane never dereferences it.
 */
void worker_local_end(Worker *worker)
{
    if (worker == NULL || worker->local_lane.kind == LOCAL_JOB_NONE)
        return;
    release_local_reservations(worker);
    local_lane_clear(worker);
    worker->local_cancel_requested = 0;
    worker->local_cancel_seen = 0;
    worker->local_batch_cancel_requested = 0;
}

static ReserveKind step_source_kind(FsOpStepKind kind)
{
    switch (kind) {
    case FSOP_STEP_RENAME:
    case FSOP_STEP_DELETE_FILE:
    case FSOP_STEP_DELETE_DIR:
        return RESERVE_TREE;
    default:
        return RESERVE_READ;
    }
}

static ReserveKind step_dest_kind(FsOpStepKind kind)
{
    return kind == FSOP_STEP_RENAME ? RESERVE_TREE : RESERVE_WRITE;
}

/* Reserve every path the plan will touch against the other lanes. 1 when the
 * plan holds the paths, 0 when a blocker was found, -1 when the table filled. */
static int reserve_local_plan(Worker *worker, const FsOpPlan *plan,
                              char *blocker, size_t cap)
{
    release_local_reservations(worker);

    for (int i = 0; i < plan->step_count; ++i) {
        const FsOpStep *step = &plan->steps[i];
        FsOpStepKind kind = (FsOpStepKind)step->kind;
        if (kind != FSOP_STEP_MKDIR) {
            const char *src = fsop_plan_step_source(plan, i);
            if (src[0] != '\0' &&
                reserve_conflict(worker->reserve, step_source_kind(kind), src,
                                 blocker, cap))
                return 0;
        }
        if (kind != FSOP_STEP_DELETE_FILE && kind != FSOP_STEP_DELETE_DIR) {
            const char *dst = fsop_plan_step_dest(plan, i);
            if (dst[0] != '\0' &&
                reserve_conflict(worker->reserve, step_dest_kind(kind), dst,
                                 blocker, cap))
                return 0;
        }
    }

    for (int i = 0; i < plan->step_count; ++i) {
        const FsOpStep *step = &plan->steps[i];
        FsOpStepKind kind = (FsOpStepKind)step->kind;
        if (kind != FSOP_STEP_MKDIR) {
            const char *src = fsop_plan_step_source(plan, i);
            if (src[0] != '\0' &&
                !reserve_add(worker->reserve, RESERVE_LANE_LOCAL,
                             step_source_kind(kind), src)) {
                release_local_reservations(worker);
                return -1;
            }
        }
        if (kind != FSOP_STEP_DELETE_FILE && kind != FSOP_STEP_DELETE_DIR) {
            const char *dst = fsop_plan_step_dest(plan, i);
            if (dst[0] != '\0' &&
                !reserve_add(worker->reserve, RESERVE_LANE_LOCAL,
                             step_dest_kind(kind), dst)) {
                release_local_reservations(worker);
                return -1;
            }
        }
    }
    return 1;
}

static void request_path_busy(Worker *worker, const UiCommand *command,
                              FsOpPlan *plan, const char *blocker)
{
    HandoffConfirm request;
    memset(&request, 0, sizeof(request));
    request.kind = UI_CONFIRM_PATH_BUSY;
    request.valid = 1;
    fmt_copy(request.context, sizeof(request.context), "PATH IN USE");
    request.item_count = 1;
    fmt_copy(request.items[0].name, sizeof(request.items[0].name), blocker);
    request.pane = local_view(command);
    confirm_request(worker, &request);
    worker->busy_command = *command;
    worker->local_lane.kind = LOCAL_JOB_WAIT;
    worker->local_lane.owner.waiting = plan;
    fmt_copy(worker->busy_blocker, sizeof(worker->busy_blocker), blocker);
    worker->busy_waiting = 0;
    worker->pending.valid = 1;
    worker->pending.kind = PENDING_BUSY;
}

/* The network lane reuses the PATH BUSY prompt. The item stays claimed and
 * head-of-line; WAIT retries, SKIP drops it, CANCEL clears the queue. */
static void request_network_path_busy(Worker *worker, const XferItem *item,
                                      const char *blocker)
{
    HandoffConfirm request;
    memset(&request, 0, sizeof(request));
    request.kind = UI_CONFIRM_PATH_BUSY;
    request.pane = UI_PANE_REMOTE;
    request.valid = 1;
    fmt_copy(request.context, sizeof(request.context), "PATH IN USE");
    request.item_count = 1;
    fmt_copy(request.items[0].name, sizeof(request.items[0].name), blocker);
    confirm_request(worker, &request);

    worker->network_waiting = 0;
    worker->pending.valid = 1;
    worker->pending.kind = PENDING_REMOTE_WAIT;
    worker->pending.item = *item;
}

static void emit_local_progress(Worker *worker)
{
    const FsOpProgress *progress =
        fsop_run_progress(worker->local_lane.owner.run);
    if (progress == NULL || progress->bytes_done == worker->local_run_last_bytes)
        return;
    worker->local_run_last_bytes = progress->bytes_done;

    uint64_t elapsed = now_ms(worker) - worker->local_run_started_ms;
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PROGRESS);
    event.direction = action_direction(worker->local_run_command.action);
    event.bytes = progress->bytes_done;
    event.total = progress->bytes_total;
    event.total_known = progress->total_known;
    event.item_index = worker->local_run_command.batch_index + 1;
    event.item_total = worker->local_run_command.batch_total > 0
                           ? worker->local_run_command.batch_total
                           : 1;
    event.elapsed_ms = elapsed;
    event.elapsed_known = elapsed > 0;
    if (elapsed > 0) {
        event.rate = progress->bytes_done * 1000u / elapsed;
        event.rate_known = 1;
    }
    emit(worker, &event);
}

/* Did the run leave a changed path behind? A success did. A delete that
 * stopped part way did, because deletes are never rolled back. A copied or
 * moved item that rolled back cleanly did not; one whose rollback failed did
 * and reports the rollback stage (KTD7). */
static int run_changed_paths(FsOpRunResult result, FsOpKind kind,
                             const FsOpProgress *progress)
{
    if (result == FSOP_RUN_OK)
        return 1;
    if (progress->stage == OP_STAGE_ROLLBACK)
        return 1;
    return kind == FSOP_DELETE && progress->files_done > 0;
}

/* KTD7: name the exact parent folders this item changed. A copy and a move
 * change the destination folder; a mkdir and a rename change the parent of
 * their target; a delete changes the removed path's parent. Ancestors (and
 * descendants) are not part of the set. */
static void record_local_changes(Worker *worker, const UiCommand *command,
                                 FsOpRunResult result,
                                 const FsOpProgress *progress)
{
    if (command == NULL || progress == NULL)
        return;

    FsOpKind kind;
    switch (command->action) {
    case UI_ACTION_COPY:
        kind = FSOP_COPY;
        break;
    case UI_ACTION_MOVE:
        kind = FSOP_MOVE;
        break;
    case UI_ACTION_DELETE:
        kind = FSOP_DELETE;
        break;
    case UI_ACTION_NEW_FOLDER:
        kind = FSOP_MKDIR;
        break;
    case UI_ACTION_RENAME:
        kind = FSOP_RENAME;
        break;
    default:
        return;
    }
    if (!run_changed_paths(result, kind, progress))
        return;

    switch (kind) {
    case FSOP_COPY:
        changed_dir_add(worker, command->path2);
        break;
    case FSOP_MOVE:
        changed_dir_add_parent(worker, command->path);
        changed_dir_add(worker, command->path2);
        break;
    case FSOP_DELETE:
        changed_dir_add_parent(worker, command->path);
        break;
    case FSOP_MKDIR:
        changed_dir_add_parent(worker, command->path2);
        break;
    case FSOP_RENAME:
        changed_dir_add_parent(worker, command->path);
        changed_dir_add_parent(worker, command->path2);
        break;
    }
}

/* Emit the terminal exactly once and release the run, the plan, and the
 * command. Mirrors the blocking tail the old run_plan had. */
static void finish_local_run(Worker *worker, FsOpRunResult result)
{
    const FsOpProgress *live =
        fsop_run_progress(worker->local_lane.owner.run);
    FsOpProgress progress = *live;
    UiCommand command = worker->local_run_command;
    FsOpPlan *plan = worker->local_plan;
    XferDirection direction = action_direction(command.action);
    LocalBatch *batch = &worker->local_batch;
    UiPane issuing = local_view(&command);
    int item_index = batch->active ? batch->index + 1 : 1;
    int item_total = batch->active ? batch->total : 1;

    if (progress.sync_skipped)
        log_detail(worker, LOGEV_LOG, "sync skipped");
    record_local_changes(worker, &command, result, &progress);
    local_batch_record(worker, result, plan, &progress);

    if (result == FSOP_RUN_OK) {
        log_event(worker, LOGEV_TRANSFER_DONE, NULL, NULL, command.path,
                  "done", "app", progress.bytes_done, progress.bytes_total);
    } else {
        emit_error(worker, issuing, progress.message, progress.cause,
                   progress.stage);
        log_event(worker, LOGEV_TRANSFER_FAIL, NULL, NULL, command.path,
                  op_stage_name(progress.stage), op_cause_name(progress.cause),
                  progress.bytes_done, progress.bytes_total);
    }

    HandoffEvent done;
    event_init(&done, HANDOFF_EVT_TRANSFER_DONE);
    done.ok = result == FSOP_RUN_OK;
    done.bytes = progress.bytes_done;
    done.total = progress.bytes_total;
    done.total_known = progress.total_known;
    done.cause = progress.cause;
    done.stage = progress.stage;
    done.item_index = item_index;
    done.item_total = item_total;
    done.batch_id = batch->id;
    done.direction = direction;
    fmt_copy(done.path, sizeof(done.path), command.path);
    if (progress.notice[0] != '\0') {
        log_detail(worker, LOGEV_LOG, progress.notice);
        fmt_copy(done.detail, sizeof(done.detail), progress.notice);
        done.notice = 1;
    }
    emit(worker, &done);

    if (worker->local_batch_cancel_requested) {
        worker->local_batch_cancel_requested = 0;
        local_batch_cancel(worker);
    } else if (command.batch_last || !batch->active ||
               batch->index + 1 >= batch->total) {
        local_batch_complete(worker);
    }

    FsOpRun *run = worker->local_lane.owner.run;
    worker_local_end(worker);
    fsop_run_destroy(run);
    worker->local_plan = NULL;
    free(plan);
}

/* Advance the local job for this worker step, then let the client, server, and
 * queue tick again on the next frame. */
static void local_run_pump(Worker *worker)
{
    if (worker->local_lane.kind != LOCAL_JOB_RUN)
        return;

    FsOpRun *run = worker->local_lane.owner.run;
    uint64_t start = now_ms(worker);
    FsOpRunResult result = FSOP_RUN_FAILED;
    for (int i = 0; i < WORKER_LOCAL_STEPS_MAX; ++i) {
        result = fsop_run_step(run, worker->ports.fs,
                               WORKER_LOCAL_BYTES_PER_STEP,
                               local_cancel_requested, worker);
        if (fsop_run_finished(run))
            break;
        if (now_ms(worker) - start >= WORKER_LOCAL_SLICE_MS)
            break;
    }

    if (fsop_run_finished(run)) {
        finish_local_run(worker, result);
        return;
    }
    emit_local_progress(worker);
}

/* --- extraction job (U8) ------------------------------------------------ */

/*
 * KTD2: one heap-owned streaming job. The scan index is bounded (KTD11); a
 * header past the index is skipped and reported as INDEX FULL rather than
 * written without duplicate and collision knowledge. The 8 KiB chunk is the
 * unit of cancel latency: the dock cancel is observed between chunks, and the
 * 64 KiB step budget matches creation, so a long entry cannot spend the whole
 * frame in one pass while a queued cancel waits. The fake filesystem's 256 KiB
 * file ceiling lets a host test cancel inside a long entry across two worker
 * steps.
 */
#define WORKER_ARCHIVE_ENTRIES_MAX 4096
#define WORKER_ARCHIVE_SCAN_PER_STEP 64
#define WORKER_ARCHIVE_CHUNK_BYTES (8u * 1024u)
#define WORKER_ARCHIVE_BYTES_PER_STEP (64u * 1024u)
#define WORKER_ARCHIVE_SPACE_CHECK_BYTES (256u * 1024u)
#define WORKER_ARCHIVE_SPACE_MARGIN (256u * 1024u)
#define WORKER_ARCHIVE_REPORT_MAX (PATH_MAX_LEN * 2 + 8)

typedef enum {
    ARCHIVE_STAGE_OPEN = 0,
    ARCHIVE_STAGE_SCAN,
    ARCHIVE_STAGE_PROMPT,
    ARCHIVE_STAGE_WRITE,
    ARCHIVE_STAGE_REPORT,
    ARCHIVE_STAGE_TERMINAL,
    /* U11/R25: an encrypted entry paused the scan before the wrapper exists.
     * The answer arrives as a command carrying this job's token. */
    ARCHIVE_STAGE_WAIT_PASSWORD
} ArchiveStage;

struct ArchiveJob {
    ArchiveStage stage;
    FsPort *fs;
    UiPane pane;
    char archive[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char wrapper[PATH_MAX_LEN];
    int stream;
    int whole;
    int row_index;
    int depth;

    char *passphrase;
    size_t passphrase_len;
    int password_checked;
    /* U11/R25: a paused scan and the token the UI's answer must echo. A value
     * supplied by the UI is re-requested when wrong; one supplied by the
     * direct host hook still terminals, so the test entry point keeps its
     * one-shot contract. */
    int awaiting_password;
    unsigned password_token;
    /* The direct host hook supplies one value and expects a wrong one to
     * terminal; a remembered value or the card's value re-requests instead. */
    int password_direct;

    FsFile *src;
    uint64_t src_size;
    ArchiveScan *scan;
    int scan_done;
    int scan_partial;
    int validating;

    ArchiveScanEntry *entries;
    char (*paths)[PATH_MAX_LEN];
    int entry_count;
    int entry_cap;
    int scan_recorded;
    int scan_overflow;
    unsigned char *duplicate;
    ArchiveScanSummary summary;
    int single_root;
    char select_prefix[PATH_MAX_LEN];
    size_t select_prefix_len;
    int select_is_dir;
    int selection_done;

    int total;
    int attempted;
    int completed;
    uint64_t bytes_done;
    uint64_t bytes_total;
    int bytes_known;

    /* The true replacement total and the stat'd bytes it replaces, uncapped;
     * the prompt's 16-row list stores only the first WORKER_CONFIRM_ITEMS
     * names (R5). */
    int replace_count;
    uint64_t replace_bytes;
    int skip_all;
    int overwrite_all;
    int wrapper_created;
    int wrapper_merged;
    int target_claimed;
    int write_started;
    int prepared;
    ArchiveScan *wscan;
    int write_ordinal;
    FtpTempWrite temp;
    int in_entry;
    uint64_t entry_size;
    int entry_size_known;
    uint64_t entry_written;
    uint64_t entry_next_space;
    char entry_path[PATH_MAX_LEN];
    char entry_target[PATH_MAX_LEN];
    int entry_encrypted;

    ArchiveSkipList skips;
    int report_done;
    char report_path[PATH_MAX_LEN];

    unsigned char *chunk;

    int report_ok;
    int report_cancelled;
    char detail[160];
    OpCause cause;
    OpStage stage_reason;
    uint64_t start_ms;

    int terminal;
};

static void worker_zero(void *data, size_t len)
{
    volatile unsigned char *p = data;
    while (len > 0) {
        *p++ = 0;
        len--;
    }
}

/* --- session password memory (KTD6/R25-R28) ----------------------------- */

/* A local archive is keyed by its canonical path and folds case like the
 * console. A remote preview passes its own site-plus-path key, which is kept
 * verbatim: a remote namespace is case-sensitive and must not collide. */
static int password_key(const char *input, char *out, size_t cap, int *folded)
{
    if (input == NULL || out == NULL || cap == 0 || folded == NULL)
        return 0;
    Path canonical;
    if (path_canonicalize(input, &canonical) == PATH_OK) {
        fmt_copy(out, cap, canonical.text);
        *folded = 1;
        return 1;
    }
    size_t len = strlen(input);
    if (len == 0 || len >= cap)
        return 0;
    memcpy(out, input, len + 1);
    *folded = 0;
    return 1;
}

static int password_find(Worker *worker, const char *key, int folded)
{
    for (int i = 0; i < WORKER_PASSWORD_SLOTS; ++i) {
        if (!worker->passwords[i].used ||
            worker->passwords[i].folded != folded)
            continue;
        if (folded ? path_ci_equal(worker->passwords[i].path, key)
                   : strcmp(worker->passwords[i].path, key) == 0)
            return i;
    }
    return -1;
}

int worker_password_lookup(Worker *worker, const char *archive_path, char *out,
                           size_t cap)
{
    if (out != NULL && cap > 0)
        out[0] = '\0';
    if (worker == NULL || archive_path == NULL || out == NULL || cap == 0)
        return 0;

    char key[PATH_MAX_LEN];
    int folded = 0;
    if (!password_key(archive_path, key, sizeof(key), &folded))
        return 0;
    int slot = password_find(worker, key, folded);
    if (slot < 0)
        return 0;
    WorkerPassword *entry = &worker->passwords[slot];
    if (entry->len + 1 > cap)
        return 0;
    memcpy(out, entry->value, entry->len);
    out[entry->len] = '\0';
    return 1;
}

void worker_password_remember(Worker *worker, const char *archive_path,
                              const char *password, size_t len)
{
    if (worker == NULL || archive_path == NULL || password == NULL ||
        len == 0 || len > WORKER_PASSWORD_MAX)
        return;

    char key[PATH_MAX_LEN];
    int folded = 0;
    if (!password_key(archive_path, key, sizeof(key), &folded))
        return;

    int slot = password_find(worker, key, folded);
    if (slot < 0) {
        for (int i = 0; i < WORKER_PASSWORD_SLOTS && slot < 0; ++i) {
            if (!worker->passwords[i].used)
                slot = i;
        }
    }
    if (slot < 0) {
        slot = worker->password_next % WORKER_PASSWORD_SLOTS;
        worker->password_next++;
    }

    WorkerPassword *entry = &worker->passwords[slot];
    worker_zero(entry, sizeof(*entry));
    entry->used = 1;
    entry->folded = folded;
    fmt_copy(entry->path, sizeof(entry->path), key);
    memcpy(entry->value, password, len);
    entry->value[len] = '\0';
    entry->len = len;
}

void worker_password_clear(Worker *worker, const char *archive_path)
{
    if (worker == NULL || archive_path == NULL)
        return;
    char key[PATH_MAX_LEN];
    int folded = 0;
    if (!password_key(archive_path, key, sizeof(key), &folded))
        return;
    int slot = password_find(worker, key, folded);
    if (slot < 0)
        return;
    worker_zero(&worker->passwords[slot], sizeof(worker->passwords[slot]));
}

void worker_password_clear_all(Worker *worker)
{
    if (worker == NULL)
        return;
    for (int i = 0; i < WORKER_PASSWORD_SLOTS; ++i)
        worker_zero(&worker->passwords[i], sizeof(worker->passwords[i]));
    worker->password_next = 0;
}

/* --- extraction helpers ------------------------------------------------- */

/* The job must see a cancel the app queued while a long chunk is running, so
 * it peeks the local cancel lane as well as reading the latch the executor
 * uses. Consuming the press is the executor's own rule: a cancel belongs to
 * the live local job and cannot replay against the next one. */
static int archive_job_cancelled(Worker *worker)
{
    if (worker == NULL)
        return 0;
    if (worker_local_cancel_pending(worker))
        return 1;
    if (local_cancel_requested(worker)) {
        /* The executor consumes the press once. Latch it so a scan read that
         * already saw the callback cannot turn the same cancel into a corrupt
         * entry, and the next chunk check still sees it. */
        worker->local_cancel_requested = 1;
        return 1;
    }
    return 0;
}

/* The scan callback has a void context; the job passes the Worker it began
 * under, so the scan sees the same dock cancel the pump does. */
static int archive_job_scan_cancelled(void *ctx)
{
    return archive_job_cancelled(ctx);
}

static int archive_job_read_at(void *ctx, uint64_t offset, void *buf,
                               size_t cap, size_t *got)
{
    ArchiveJob *job = ctx;
    if (job == NULL || job->fs == NULL || job->src == NULL || got == NULL)
        return -1;
    *got = 0;
    FsResult result =
        job->fs->read_at(job->fs->ctx, job->src, offset, buf, cap, got);
    if (result == FS_OK || result == FS_END)
        return 0;
    return -1;
}

static int archive_job_scan_open(Worker *worker, ArchiveJob *job,
                                 ArchiveScan **out)
{
    ArchiveIo io;
    memset(&io, 0, sizeof(io));
    io.ctx = job;
    io.read_at = archive_job_read_at;
    io.size = job->src_size;

    const char *reason = NULL;
    ArchiveScan *scan = NULL;
    ArchiveResult result = archive_scan_open(
        &io, archive_job_scan_cancelled, worker, &scan, &reason);
    if (result != ARCHIVE_OK) {
        (void)reason;
        /* R27/D123: an encrypted container this build cannot decrypt names
         * that fact, never the generic corrupt-archive word. */
        if (result == ARCHIVE_ENCRYPTION_UNSUPPORTED) {
            fmt_copy(job->detail, sizeof(job->detail),
                     "ENCRYPTED - UNSUPPORTED");
            job->cause = OP_CAUSE_APP;
            job->stage_reason = OP_STAGE_DATA;
            return 0;
        }
        /* R1's word for a file the reader cannot open as an archive. */
        fmt_copy(job->detail, sizeof(job->detail),
                 result == ARCHIVE_UNSUPPORTED ? "NOT AN ARCHIVE"
                                               : "CORRUPT ARCHIVE");
        job->cause = result == ARCHIVE_UNSUPPORTED ? OP_CAUSE_APP
                                                   : OP_CAUSE_STORAGE;
        job->stage_reason = OP_STAGE_DATA;
        return 0;
    }
    if (job->passphrase != NULL) {
        result = archive_scan_set_passphrase(scan, job->passphrase, &reason);
        if (result != ARCHIVE_OK) {
            archive_scan_close(scan);
            fmt_copy(job->detail, sizeof(job->detail), "CORRUPT ARCHIVE");
            job->cause = OP_CAUSE_STORAGE;
            job->stage_reason = OP_STAGE_DATA;
            return 0;
        }
    }
    *out = scan;
    return 1;
}

static void archive_job_skip(ArchiveJob *job, const char *path,
                             const char *reason)
{
    archive_skip_list_add(&job->skips, path, reason);
}

static int archive_job_ci_prefix(const char *text, const char *prefix,
                                 size_t len)
{
    for (size_t i = 0; i < len; ++i) {
        if (lower_char(text[i]) != lower_char(prefix[i]))
            return 0;
    }
    return 1;
}

/* The card level says how many components the focused row's parent has; the
 * stored path must therefore have depth + 1. This is what makes a stale flat
 * index a refusal instead of a silent extraction of another row. */
static int archive_job_path_depth(const char *path, size_t len)
{
    int depth = 0;
    int in_component = 0;
    for (size_t i = 0; i < len; ++i) {
        if (path[i] == '/') {
            in_component = 0;
        } else if (!in_component) {
            in_component = 1;
            depth++;
        }
    }
    return depth;
}

/* The single-root prefix is stripped before the join (R4). The root dir's own
 * header becomes the wrapper, so its relative path is empty and it is never
 * counted as an attempted directory. */
static void archive_job_relative(const ArchiveJob *job, const char *path,
                                 size_t len, const char **out, size_t *out_len)
{
    *out = path;
    *out_len = len;
    if (!job->single_root || job->summary.root_len == 0)
        return;
    size_t root = job->summary.root_len;
    if (len <= root || path[root] != '/')
        return;
    if (!archive_job_ci_prefix(path, job->summary.root, root))
        return;
    *out = path + root + 1;
    *out_len = len - root - 1;
}

static int archive_job_selected(const ArchiveJob *job, const char *path,
                                size_t len)
{
    if (job->stream || job->whole || !job->selection_done)
        return 1;
    if (!job->select_is_dir)
        return len == job->select_prefix_len &&
               memcmp(path, job->select_prefix, len) == 0;
    if (len < job->select_prefix_len)
        return 0;
    if (memcmp(path, job->select_prefix, job->select_prefix_len) != 0)
        return 0;
    return len == job->select_prefix_len || path[job->select_prefix_len] == '/';
}

static int archive_job_eligible(const ArchiveJob *job, const char *path,
                                size_t len, ArchiveEntryKind kind)
{
    if (kind != ARCHIVE_ENTRY_FILE && kind != ARCHIVE_ENTRY_DIR)
        return 0;
    /* R4: a stream's output is the stem file, so the stored name is metadata
     * and cannot disqualify the one output. */
    if (job->stream)
        return 1;
    if (!archive_job_selected(job, path, len))
        return 0;
    if (archive_path_screen(path, len) != ARCHIVE_PATH_OK)
        return 0;
    const char *relative = NULL;
    size_t relative_len = 0;
    archive_job_relative(job, path, len, &relative, &relative_len);
    return relative_len > 0;
}

static int archive_job_free_bytes(Worker *worker, const char *path,
                                  uint64_t *out)
{
    FsFreeSpace space;
    memset(&space, 0, sizeof(space));
    if (worker->ports.fs->free_space(worker->ports.fs->ctx, path, &space) !=
            FS_OK ||
        !space.known)
        return 0;
    *out = space.bytes;
    return 1;
}

static int archive_job_mkdir_one(Worker *worker, const char *dir)
{
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx, dir, &entry);
    if (found == FS_OK)
        return entry.type == FS_ENTRY_DIR;
    if (found != FS_NOT_FOUND)
        return 0;

    FsResult made = worker->ports.fs->mkdir(worker->ports.fs->ctx, dir);
    if (made == FS_OK)
        return 1;
    if (made != FS_EXISTS)
        return 0;
    memset(&entry, 0, sizeof(entry));
    return worker->ports.fs->stat(worker->ports.fs->ctx, dir, &entry) == FS_OK &&
           entry.type == FS_ENTRY_DIR;
}

/* Create every component between the wrapper and `dir`, in order. An archive
 * may store a child before its directory header, so a file's parent cannot
 * assume the header already made it. */
static int archive_job_ensure_dir(Worker *worker, const char *dir)
{
    ArchiveJob *job = worker->archive_job;
    if (job == NULL || dir == NULL)
        return 0;
    if (path_ci_equal(dir, job->wrapper))
        return 1;
    if (!path_is_ancestor(job->wrapper, dir))
        return 0;

    char work[PATH_MAX_LEN];
    fmt_copy(work, sizeof(work), dir);
    size_t base = strlen(job->wrapper);
    for (size_t i = base; work[i] != '\0'; ++i) {
        if (work[i] != '/')
            continue;
        work[i] = '\0';
        int ok = archive_job_mkdir_one(worker, work);
        work[i] = '/';
        if (!ok)
            return 0;
    }
    return archive_job_mkdir_one(worker, work);
}

static void archive_job_emit_progress(Worker *worker, ArchiveJob *job)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PROGRESS);
    event.direction = XFER_DIR_LOCAL_EXTRACT;
    event.direction_known = 1;
    event.bytes = job->bytes_done;
    event.total = job->bytes_total;
    event.total_known = job->bytes_known;
    event.item_index = job->attempted;
    event.item_total = job->total;
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    event.elapsed_ms = elapsed;
    event.elapsed_known = elapsed > 0;
    if (elapsed > 0) {
        event.rate = job->bytes_done * 1000u / elapsed;
        event.rate_known = 1;
    }
    fmt_copy(event.path, sizeof(event.path), job->archive);
    emit(worker, &event);
}

static void archive_job_free(Worker *worker, ArchiveJob *job)
{
    if (job == NULL)
        return;
    if (job->wscan != NULL)
        archive_scan_close(job->wscan);
    if (job->scan != NULL)
        archive_scan_close(job->scan);
    if (job->temp.open)
        ftp_temp_abort(job->fs, &job->temp);
    else if (job->temp.file != NULL)
        job->fs->close(job->fs->ctx, job->temp.file);
    if (job->src != NULL)
        job->fs->close(job->fs->ctx, job->src);
    if (job->passphrase != NULL) {
        worker_zero(job->passphrase, job->passphrase_len + 1);
        free(job->passphrase);
    }
    free(job->entries);
    free(job->paths);
    free(job->duplicate);
    free(job->chunk);
    archive_skip_list_free(&job->skips);

    if (worker != NULL) {
        if (worker->archive_job == job) {
            worker->archive_job = NULL;
            worker->archive_password_wait = 0;
        }
        if (worker->pending.valid &&
            worker->pending.kind == PENDING_ARCHIVE_CONFLICT) {
            worker->pending.valid = 0;
            worker->pending.kind = PENDING_NONE;
        }
    }
    memset(job, 0, sizeof(*job));
    free(job);
}

static void archive_job_terminal(Worker *worker, ArchiveJob *job, int ok,
                                 int cancelled, const char *detail,
                                 OpCause cause, OpStage stage)
{
    if (job == NULL || job->terminal)
        return;
    job->terminal = 1;
    job->stage = ARCHIVE_STAGE_TERMINAL;

    /* R6: the cancel terminal names its counts, and the app's dock already
     * draws a cancel from the CANCELLED event; a failure and a success keep
     * the transfer-done event. */
    char cancel_text[64];
    if (cancelled) {
        snprintf(cancel_text, sizeof(cancel_text), "CANCELLED %d OF %d",
                 job->attempted, job->total);
        detail = cancel_text;
    }
    if (detail != NULL && detail != job->detail)
        fmt_copy(job->detail, sizeof(job->detail), detail);

    HandoffEvent done;
    event_init(&done, cancelled ? HANDOFF_EVT_TRANSFER_CANCELLED
                                : HANDOFF_EVT_TRANSFER_DONE);
    done.ok = ok && !cancelled;
    done.direction = XFER_DIR_LOCAL_EXTRACT;
    done.direction_known = 1;
    done.cause = cause;
    done.stage = stage;
    done.item_index = job->attempted;
    done.item_total = job->total;
    done.batch_id = 0; /* extraction reads the cursor archive, not marks */
    done.bytes = job->bytes_done;
    done.total = job->bytes_total;
    done.total_known = job->bytes_known;
    done.batch_skipped = job->skips.total;
    done.batch_cancelled = cancelled ? 1 : 0;
    done.batch_failed = ok || cancelled ? 0 : 1;
    done.notice = job->skips.total > 0;
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    done.elapsed_ms = elapsed;
    done.elapsed_known = elapsed > 0;
    if (elapsed > 0) {
        done.rate = job->bytes_done * 1000u / elapsed;
        done.rate_known = 1;
    }
    fmt_copy(done.path, sizeof(done.path), job->archive);
    fmt_copy(done.detail, sizeof(done.detail), job->detail);
    emit(worker, &done);

    worker_local_log_archive(worker, job->archive, job->detail);
    if (job->folder[0] != '\0') {
        /* R20: the writes changed the volume, so the pane's free readout is a
         * claim about the past. */
        volume_free_invalidate(worker, job->folder);
        worker_local_reload_tree(worker, job->folder);
    }
    worker_local_end(worker);
    archive_job_free(worker, job);
}

/* A completed write pass (success, cancel, or a storage stop) writes the skip
 * report before its terminal. A stream has no report, and a refusal before
 * the wrapper existed reports nothing: there was nothing to list. */
static void archive_job_finish(Worker *worker, ArchiveJob *job, int ok,
                               int cancelled, const char *detail,
                               OpCause cause, OpStage stage)
{
    if (job == NULL || job->terminal)
        return;
    if (!job->write_started || job->stream) {
        archive_job_terminal(worker, job, ok, cancelled, detail, cause, stage);
        return;
    }
    job->report_ok = ok;
    job->report_cancelled = cancelled;
    if (detail != NULL && detail != job->detail)
        fmt_copy(job->detail, sizeof(job->detail), detail);
    job->cause = cause;
    job->stage_reason = stage;
    job->stage = ARCHIVE_STAGE_REPORT;
    job->report_done = 0;
}

/* --- the scan pass ------------------------------------------------------ */

static void archive_job_open_step(Worker *worker, ArchiveJob *job)
{
    if (archive_job_cancelled(worker)) {
        archive_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                             OP_STAGE_COMMAND);
        return;
    }

    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found =
        worker->ports.fs->stat(worker->ports.fs->ctx, job->archive, &entry);
    if (found != FS_OK || entry.type != FS_ENTRY_FILE || !entry.size_known ||
        entry.size == 0) {
        archive_job_terminal(worker, job, 0, 0, "NOT AN ARCHIVE",
                             OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }

    FsFile *file = NULL;
    found = worker->ports.fs->open(worker->ports.fs->ctx, job->archive,
                                   FS_OPEN_READ, &file);
    if (found != FS_OK || file == NULL) {
        archive_job_terminal(worker, job, 0, 0,
                             found == FS_DENIED ? "DENIED" : "NOT AN ARCHIVE",
                             OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }
    job->src = file;
    job->src_size = entry.size;

    if (!archive_job_scan_open(worker, job, &job->scan)) {
        if (archive_job_cancelled(worker))
            archive_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                                 OP_STAGE_COMMAND);
        else
            archive_job_terminal(worker, job, 0, 0, job->detail, job->cause,
                                 job->stage_reason);
        return;
    }
    job->stage = ARCHIVE_STAGE_SCAN;
}

/* The one mapping from the reader's password results. A scan or validation
 * may ask again while the UI owns the value; the write pass and the direct
 * host hook only terminal, so a value accepted by the scan is never silently
 * re-requested mid-tree (R25-R27). The terminal detail is left in the job for
 * the caller's own terminal, which keeps the scan and write tails distinct. */
typedef enum {
    ARCHIVE_PASSWORD_OTHER = 0,
    ARCHIVE_PASSWORD_ASKED,
    ARCHIVE_PASSWORD_TERMINAL
} ArchivePasswordOutcome;

static ArchivePasswordOutcome archive_job_password_outcome(
    Worker *worker, ArchiveJob *job, ArchiveResult result, int may_ask)
{
    int wrong = result == ARCHIVE_PASSWORD_WRONG;
    if (result == ARCHIVE_PASSWORD_REQUIRED || wrong) {
        if (archive_name_classify(job->archive) ==
            ARCHIVE_NAME_UNDECRYPTABLE) {
            fmt_copy(job->detail, sizeof(job->detail),
                     "ENCRYPTED - UNSUPPORTED");
            job->cause = OP_CAUSE_APP;
            job->stage_reason = OP_STAGE_DATA;
            return ARCHIVE_PASSWORD_TERMINAL;
        }
        if (may_ask) {
            /* A remembered value that the reader still calls required is as
             * wrong as an explicit rejection; the card says so either way. */
            archive_job_request_password(worker, job,
                                         wrong || job->passphrase != NULL);
            return ARCHIVE_PASSWORD_ASKED;
        }
        worker_password_clear(worker, job->archive);
        fmt_copy(job->detail, sizeof(job->detail),
                 wrong ? "WRONG PASSWORD" : "PASSWORD REQUIRED");
        job->cause = OP_CAUSE_APP;
        job->stage_reason = OP_STAGE_DATA;
        return ARCHIVE_PASSWORD_TERMINAL;
    }
    if (result == ARCHIVE_ENCRYPTION_UNSUPPORTED) {
        fmt_copy(job->detail, sizeof(job->detail), "ENCRYPTED - UNSUPPORTED");
        job->cause = OP_CAUSE_APP;
        job->stage_reason = OP_STAGE_DATA;
        return ARCHIVE_PASSWORD_TERMINAL;
    }
    return ARCHIVE_PASSWORD_OTHER;
}

/* One encrypted entry is read to the discard buffer before the wrapper exists
 * (R26). A wrong or missing passphrase therefore leaves no tree. */
static int archive_job_validate_chunk(Worker *worker, ArchiveJob *job)
{
    size_t got = 0;
    ArchiveResult result = archive_scan_read(
        job->scan, job->chunk, WORKER_ARCHIVE_CHUNK_BYTES, &got, NULL);
    if (result == ARCHIVE_OK && got > 0)
        return 1;
    if (result == ARCHIVE_OK) {
        job->password_checked = 1;
        job->validating = 0;
        if (job->passphrase != NULL)
            worker_password_remember(worker, job->archive, job->passphrase,
                                     job->passphrase_len);
        return 1;
    }
    job->validating = 0;
    if (archive_job_cancelled(worker)) {
        archive_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                             OP_STAGE_COMMAND);
        return 0;
    }
    ArchivePasswordOutcome password = archive_job_password_outcome(
        worker, job, result, !job->password_direct);
    if (password == ARCHIVE_PASSWORD_TERMINAL) {
        archive_job_terminal(worker, job, 0, 0, job->detail, job->cause,
                             job->stage_reason);
        return 0;
    }
    if (password == ARCHIVE_PASSWORD_ASKED)
        return 0;
    /* A corrupt encrypted body cannot prove the password; the write pass will
     * report the entry. Do not remember a value that was never accepted. */
    job->password_checked = 1;
    job->scan_partial = 1;
    return 1;
}

/* Resolve a file entry to the target the write pass would use, or 0 when the
 * entry is not one the collision probe considers. */
static int archive_job_collision_target(ArchiveJob *job, int index, Path *out)
{
    const ArchiveScanEntry *entry = &job->entries[index];
    if (entry->kind != ARCHIVE_ENTRY_FILE)
        return 0;
    if (archive_path_screen(entry->path, entry->path_len) != ARCHIVE_PATH_OK)
        return 0;

    const char *relative = NULL;
    size_t relative_len = 0;
    archive_job_relative(job, entry->path, entry->path_len, &relative,
                         &relative_len);
    if (relative_len == 0)
        return 0;
    return archive_path_target(job->wrapper, relative, relative_len, out) ==
           ARCHIVE_PATH_OK;
}

/* The first file header for a stored path owns its target. A duplicate mark
 * can also follow a directory header of the same name, which never owns a
 * file target; that file still needs its own look at the disk. */
static int archive_job_earlier_file_copy(const ArchiveJob *job, int index)
{
    for (int j = 0; j < index; ++j) {
        if (job->entries[j].kind != ARCHIVE_ENTRY_FILE)
            continue;
        if (archive_collision_same(job->entries[j].path,
                                   job->entries[j].path_len,
                                   job->entries[index].path,
                                   job->entries[index].path_len))
            return 1;
    }
    return 0;
}

/* A later file header for the same stored path replaces the first copy with
 * its own bytes even when nothing exists on disk yet. */
static int archive_job_later_file_copy(const ArchiveJob *job, int index)
{
    for (int j = index + 1; j < job->entry_count; ++j) {
        if (job->duplicate == NULL || !job->duplicate[j] ||
            job->entries[j].kind != ARCHIVE_ENTRY_FILE)
            continue;
        if (archive_collision_same(job->entries[index].path,
                                   job->entries[index].path_len,
                                   job->entries[j].path,
                                   job->entries[j].path_len))
            return 1;
    }
    return 0;
}

/* Count one unique replacement while storing at most the prompt's 16 names. */
static void archive_job_note_replacement(Worker *worker, ArchiveJob *job,
                                         const Path *target, uint64_t size,
                                         int size_known)
{
    for (int i = 0; i < worker->prompt_count; ++i) {
        if (path_ci_equal(worker->prompt_items[i].path.text, target->text))
            return;
    }
    job->replace_count++;
    if (size_known) {
        if (UINT64_MAX - job->replace_bytes < size)
            job->replace_bytes = UINT64_MAX;
        else
            job->replace_bytes += size;
    }
    if (job->replace_count <= WORKER_CONFIRM_ITEMS)
        prompt_item_add(worker, target->text, size, size_known, 0);
}

static void archive_job_scan_step(Worker *worker, ArchiveJob *job)
{
    if (job->awaiting_password)
        return;
    if (job->validating) {
        (void)archive_job_validate_chunk(worker, job);
        return;
    }

    for (int i = 0; i < WORKER_ARCHIVE_SCAN_PER_STEP; ++i) {
        if (archive_job_cancelled(worker)) {
            archive_job_terminal(worker, job, 0, 1, "CANCELLED",
                                 OP_CAUSE_USER, OP_STAGE_COMMAND);
            return;
        }

        ArchiveStreamEntry entry;
        ArchiveResult result = archive_scan_next(job->scan, &entry, NULL);
        if (result == ARCHIVE_END) {
            job->scan_done = 1;
            break;
        }
        if (result != ARCHIVE_OK) {
            if (archive_job_cancelled(worker)) {
                archive_job_terminal(worker, job, 0, 1, "CANCELLED",
                                     OP_CAUSE_USER, OP_STAGE_COMMAND);
                return;
            }
            ArchivePasswordOutcome password = archive_job_password_outcome(
                worker, job, result, !job->password_direct);
            if (password == ARCHIVE_PASSWORD_TERMINAL) {
                archive_job_terminal(worker, job, 0, 0, job->detail,
                                     job->cause, job->stage_reason);
                return;
            }
            if (password == ARCHIVE_PASSWORD_ASKED)
                return;
            if (result == ARCHIVE_UNSUPPORTED) {
                archive_job_terminal(worker, job, 0, 0,
                                     "UNSUPPORTED COMPRESSION", OP_CAUSE_APP,
                                     OP_STAGE_DATA);
                return;
            }
            /* A stream that cannot resynchronise, or a header failure after
             * some entries: keep what was read and let the write pass decide.
             * The entries already returned are still usable. */
            job->scan_partial = 1;
            job->scan_done = 1;
            break;
        }

        if (job->entry_count < job->entry_cap) {
            ArchiveScanEntry *copy = &job->entries[job->entry_count];
            size_t len = entry.path_len;
            if (len >= PATH_MAX_LEN)
                len = PATH_MAX_LEN - 1;
            memcpy(job->paths[job->entry_count], entry.path, len);
            job->paths[job->entry_count][len] = '\0';
            copy->path = job->paths[job->entry_count];
            copy->path_len = entry.path_len;
            switch (entry.kind) {
            case ARCHIVE_STREAM_FILE:
                copy->kind = ARCHIVE_ENTRY_FILE;
                break;
            case ARCHIVE_STREAM_DIR:
                copy->kind = ARCHIVE_ENTRY_DIR;
                break;
            case ARCHIVE_STREAM_LINK:
                copy->kind = ARCHIVE_ENTRY_LINK;
                break;
            case ARCHIVE_STREAM_OTHER:
            default:
                copy->kind = ARCHIVE_ENTRY_OTHER;
                break;
            }
            copy->size = entry.size;
            copy->size_known = entry.size_known;
            copy->encrypted = entry.encrypted;
            job->entry_count++;
        } else {
            job->scan_overflow = 1;
        }

        if (entry.encrypted && !job->password_checked) {
            if (job->passphrase == NULL) {
                /* R27: an encrypted 7z/RAR is refused without a prompt. R25:
                 * a ZIP pauses instead of failing; the wrapper does not exist
                 * yet. */
                if (archive_name_classify(job->archive) ==
                    ARCHIVE_NAME_UNDECRYPTABLE) {
                    archive_job_terminal(worker, job, 0, 0,
                                         "ENCRYPTED - UNSUPPORTED",
                                         OP_CAUSE_APP, OP_STAGE_DATA);
                    return;
                }
                archive_job_request_password(worker, job, 0);
                return;
            }
            job->validating = 1;
            return;
        }
    }

    if (!job->scan_done)
        return;

    archive_scan_close(job->scan);
    job->scan = NULL;
    job->scan_recorded = job->entry_count;

    if (archive_job_cancelled(worker)) {
        archive_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                             OP_STAGE_COMMAND);
        return;
    }
    if (job->scan_partial && job->entry_count == 0) {
        archive_job_terminal(worker, job, 0, 0, "CORRUPT ARCHIVE",
                             OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }
    if (job->entry_count == 0 && !job->scan_overflow) {
        archive_job_terminal(worker, job, 0, 0, "EMPTY ARCHIVE", OP_CAUSE_APP,
                             OP_STAGE_PLAN);
        return;
    }

    /* The stream/stem decision comes before the card selection: a stream's
     * output is the stem file and its stored name never names a path (R4). */
    Path destination;
    ArchiveContainerKind container = ARCHIVE_CONTAINER_WRAPPER;
    ArchiveStemResult stem =
        archive_destination(job->archive, &destination, &container);
    if (stem != ARCHIVE_STEM_OK) {
        archive_job_terminal(worker, job, 0, 0, archive_stem_reason(stem),
                             OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }
    job->stream = container == ARCHIVE_CONTAINER_STREAM;
    fmt_copy(job->wrapper, sizeof(job->wrapper), destination.text);

    /* The scan enables libarchive's raw format, so a single-file compressor
     * arrives as a lone `data` entry with no declared size. The suffix alone
     * is not proof: a ZIP renamed `.gz` lists its own entries, and accepting
     * the first one as the stream output would extract one entry and call it
     * success (R4). A plain file is not an archive, and a compressed tar that
     * fell back to raw is corrupt. A recognised container's own `data` entry
     * is untouched. */
    int raw_data_entry = job->entry_count == 1 &&
                         job->entries[0].kind == ARCHIVE_ENTRY_FILE &&
                         job->entries[0].path_len == 4 &&
                         memcmp(job->entries[0].path, "data", 4) == 0 &&
                         !job->entries[0].size_known;
    if (job->stream && !raw_data_entry) {
        int tar =
            archive_name_classify(job->archive) == ARCHIVE_NAME_COMPRESSED_TAR;
        archive_job_terminal(worker, job, 0, 0,
                             tar ? "CORRUPT ARCHIVE" : "NOT AN ARCHIVE",
                             tar ? OP_CAUSE_STORAGE : OP_CAUSE_APP,
                             tar ? OP_STAGE_DATA : OP_STAGE_PLAN);
        return;
    }
    if (!job->stream && raw_data_entry) {
        FileIcon icon = file_icon_for(last_name(job->archive), UI_ROW_FILE, 0);
        if (archive_name_classify(job->archive) ==
            ARCHIVE_NAME_COMPRESSED_TAR) {
            archive_job_terminal(worker, job, 0, 0, "CORRUPT ARCHIVE",
                                 OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }
        if (icon != FILE_ICON_ARCHIVE && icon != FILE_ICON_PACKAGE &&
            icon != FILE_ICON_DISC) {
            archive_job_terminal(worker, job, 0, 0, "NOT AN ARCHIVE",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
    }

    /* KTD8: the card's flat index resolves to a full stored path here, before
     * the index is compacted to the selection. A stale index refuses instead
     * of silently extracting another row. */
    if (!job->whole && !job->stream) {
        if (job->row_index < 0 || job->row_index >= job->entry_count) {
            archive_job_terminal(worker, job, 0, 0, "ENTRY NOT FOUND",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        const ArchiveScanEntry *selected = &job->entries[job->row_index];
        if (archive_path_screen(selected->path, selected->path_len) !=
                ARCHIVE_PATH_OK ||
            archive_job_path_depth(selected->path, selected->path_len) !=
                job->depth + 1) {
            archive_job_terminal(worker, job, 0, 0, "ENTRY NOT FOUND",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        size_t len = selected->path_len;
        if (len >= sizeof(job->select_prefix))
            len = sizeof(job->select_prefix) - 1;
        memcpy(job->select_prefix, selected->path, len);
        job->select_prefix[len] = '\0';
        while (len > 0 && job->select_prefix[len - 1] == '/')
            job->select_prefix[--len] = '\0';
        job->select_prefix_len = len;
        job->select_is_dir = selected->kind == ARCHIVE_ENTRY_DIR;
        job->selection_done = 1;
    }

    if (job->selection_done) {
        int kept = 0;
        for (int i = 0; i < job->entry_count; ++i) {
            if (archive_job_selected(job, job->entries[i].path,
                                     job->entries[i].path_len))
                job->entries[kept++] = job->entries[i];
        }
        job->entry_count = kept;
        if (job->entry_count == 0) {
            archive_job_terminal(worker, job, 0, 0, "ENTRY NOT FOUND",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
    }

    archive_scan_summary(job->entries, job->entry_count, &job->summary);
    job->single_root = !job->stream &&
                       job->summary.layout == ARCHIVE_LAYOUT_SINGLE_ROOT;

    /* This one stat is also the collision preflight's first answer. When the
     * wrapper is not an existing directory no child target can exist, so the
     * per-entry probe below is skipped entirely (a fresh extraction asks no
     * question it already knows the answer to). */
    FsEntry wrapper_entry;
    memset(&wrapper_entry, 0, sizeof(wrapper_entry));
    FsResult wrapper_found = worker->ports.fs->stat(
        worker->ports.fs->ctx, job->wrapper, &wrapper_entry);
    int wrapper_is_dir = !job->stream && wrapper_found == FS_OK &&
                         wrapper_entry.type == FS_ENTRY_DIR;
    if (!job->stream && wrapper_found == FS_OK &&
        wrapper_entry.type != FS_ENTRY_DIR) {
        archive_job_terminal(worker, job, 0, 0, "NAME IN USE",
                             OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }

    job->total = 0;
    for (int i = 0; i < job->entry_count; ++i) {
        if (archive_job_eligible(job, job->entries[i].path,
                                 job->entries[i].path_len,
                                 job->entries[i].kind))
            job->total++;
    }
    job->bytes_total = job->summary.declared_bytes;
    job->bytes_known = !job->summary.any_unknown;

    free(job->duplicate);
    job->duplicate = NULL;
    if (job->entry_count > 0) {
        job->duplicate = calloc((size_t)job->entry_count, 1);
        if (job->duplicate != NULL)
            (void)archive_scan_duplicate_marks(job->entries, job->entry_count,
                                               job->duplicate);
    }
    int duplicate_any = 0;
    for (int i = 0; job->duplicate != NULL && i < job->entry_count; ++i) {
        if (job->duplicate[i]) {
            duplicate_any = 1;
            break;
        }
    }

    /* The one collision answer (R5). Only a regular file replacing a regular
     * file is a replacement; a type mismatch is skipped by the write pass.
     * Every unique target is counted while only the first WORKER_CONFIRM_ITEMS
     * names are stored, so a 16-row list never claims to be the whole truth
     * (R5, R19). The later copy of a duplicate stored path is skipped here:
     * the first copy already owns that target and decides whether it counts. */
    worker->prompt_count = 0;
    job->replace_count = 0;
    job->replace_bytes = 0;
    if (job->stream) {
        if (wrapper_found == FS_OK &&
            wrapper_entry.type == FS_ENTRY_FILE) {
            job->replace_count = 1;
            if (wrapper_entry.size_known)
                job->replace_bytes = wrapper_entry.size;
            prompt_item_add(worker, job->wrapper, wrapper_entry.size,
                            wrapper_entry.size_known, 0);
        }
    } else if (wrapper_is_dir) {
        for (int i = 0; i < job->entry_count; ++i) {
            if (job->duplicate != NULL && job->duplicate[i] &&
                archive_job_earlier_file_copy(job, i))
                continue;
            Path target;
            if (!archive_job_collision_target(job, i, &target))
                continue;

            FsEntry existing;
            memset(&existing, 0, sizeof(existing));
            FsResult found = worker->ports.fs->stat(
                worker->ports.fs->ctx, target.text, &existing);
            int replace = found == FS_OK &&
                          existing.type == FS_ENTRY_FILE;
            if (!replace && duplicate_any)
                replace = archive_job_later_file_copy(job, i);
            if (!replace)
                continue;
            archive_job_note_replacement(worker, job, &target, existing.size,
                                         found == FS_OK &&
                                             existing.size_known);
        }
    } else if (duplicate_any) {
        /* The wrapper cannot hold a child, so nothing on disk can be replaced
         * here; only the archive's own later copy can replace a file this job
         * creates. No stat is needed for that answer. */
        for (int i = 0; i < job->entry_count; ++i) {
            if (job->duplicate[i] && archive_job_earlier_file_copy(job, i))
                continue;
            Path target;
            if (!archive_job_collision_target(job, i, &target))
                continue;
            if (!archive_job_later_file_copy(job, i))
                continue;
            archive_job_note_replacement(worker, job, &target, 0, 0);
        }
    }

    archive_job_emit_progress(worker, job);
    if (job->replace_count > 0) {
        request_prompt(worker, UI_CONFIRM_ARCHIVE_CONFLICT, job->pane,
                       last_name(job->wrapper), worker->prompt_count,
                       job->replace_count, 0);
        worker->pending.valid = 1;
        worker->pending.kind = PENDING_ARCHIVE_CONFLICT;
        job->stage = ARCHIVE_STAGE_PROMPT;
        return;
    }
    job->stage = ARCHIVE_STAGE_WRITE;
}

/* --- the write pass ----------------------------------------------------- */

static void archive_job_prepare(Worker *worker, ArchiveJob *job)
{
    if (job->prepared)
        return;
    if (archive_job_cancelled(worker)) {
        archive_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                             OP_STAGE_COMMAND);
        return;
    }

    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx,
                                            job->wrapper, &entry);
    if (job->stream) {
        if (found == FS_OK && entry.type == FS_ENTRY_DIR) {
            archive_job_terminal(worker, job, 0, 0, "NAME IN USE",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
    } else if (found == FS_OK && entry.type != FS_ENTRY_DIR) {
        archive_job_terminal(worker, job, 0, 0, "NAME IN USE", OP_CAUSE_APP,
                             OP_STAGE_PLAN);
        return;
    }

    if (!job->target_claimed) {
        char blocker[PATH_MAX_LEN];
        int claimed = job->stream
                          ? reserve_claim_target(worker->reserve,
                                                 RESERVE_LANE_LOCAL,
                                                 job->wrapper, blocker,
                                                 sizeof(blocker))
                          : reserve_claim_tree(worker->reserve,
                                               RESERVE_LANE_LOCAL, RESERVE_TREE,
                                               job->wrapper, blocker,
                                               sizeof(blocker));
        if (!claimed) {
            log_detail(worker, LOGEV_LOG, "extract target held");
            archive_job_terminal(worker, job, 0, 0, "PATH IN USE",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        job->target_claimed = 1;
    }

    /* R9: the declared sum is a lower bound when any size is unknown. The
     * replaced files' stat'd sizes are added because the preflight is about
     * the bytes this job can consume, not the bytes it frees. The sum is the
     * scan's true total, not the 16 names the prompt could show. */
    uint64_t need = job->summary.declared_bytes;
    if (need > UINT64_MAX - WORKER_ARCHIVE_SPACE_MARGIN)
        need = UINT64_MAX;
    else
        need += WORKER_ARCHIVE_SPACE_MARGIN;
    if (!job->skip_all && job->replace_bytes > 0) {
        if (need > UINT64_MAX - job->replace_bytes)
            need = UINT64_MAX;
        else
            need += job->replace_bytes;
    }

    uint64_t free_bytes = 0;
    if (archive_job_free_bytes(worker, job->wrapper, &free_bytes) &&
        need > free_bytes) {
        char shortfall[32];
        fmt_size(shortfall, sizeof(shortfall), need - free_bytes, 1);
        char text[96];
        snprintf(text, sizeof(text), "NOT ENOUGH SPACE - %s SHORT", shortfall);
        archive_job_terminal(worker, job, 0, 0, text, OP_CAUSE_STORAGE,
                             OP_STAGE_PLAN);
        return;
    }

    if (!job->stream) {
        found = worker->ports.fs->stat(worker->ports.fs->ctx, job->wrapper,
                                       &entry);
        if (found == FS_OK && entry.type == FS_ENTRY_DIR) {
            job->wrapper_merged = 1;
        } else if (found == FS_OK) {
            archive_job_terminal(worker, job, 0, 0, "NAME IN USE",
                                 OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        } else {
            FsResult made = worker->ports.fs->mkdir(worker->ports.fs->ctx,
                                                    job->wrapper);
            if (made == FS_OK) {
                job->wrapper_created = 1;
            } else if (made == FS_EXISTS) {
                memset(&entry, 0, sizeof(entry));
                if (worker->ports.fs->stat(worker->ports.fs->ctx, job->wrapper,
                                           &entry) == FS_OK &&
                    entry.type == FS_ENTRY_DIR) {
                    job->wrapper_merged = 1;
                } else {
                    archive_job_terminal(worker, job, 0, 0, "NAME IN USE",
                                         OP_CAUSE_APP, OP_STAGE_PLAN);
                    return;
                }
            } else {
                archive_job_terminal(worker, job, 0, 0, "STORAGE ERROR",
                                     OP_CAUSE_STORAGE, OP_STAGE_WRITE);
                return;
            }
        }
    }

    /* From here the wrapper may exist because this job made it: a later
     * failure must take the REPORT tail, which removes an empty wrapper and
     * writes the skip report beside the archive (R6). */
    job->write_started = 1;

    if (!archive_job_scan_open(worker, job, &job->wscan)) {
        if (archive_job_cancelled(worker))
            archive_job_finish(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                               OP_STAGE_COMMAND);
        else
            archive_job_finish(worker, job, 0, 0, job->detail, job->cause,
                               job->stage_reason);
        return;
    }

    job->prepared = 1;
    archive_job_emit_progress(worker, job);
}

static void archive_job_entry_abort(ArchiveJob *job)
{
    if (job->temp.open)
        ftp_temp_abort(job->fs, &job->temp);
    if (job->entry_written <= job->bytes_done)
        job->bytes_done -= job->entry_written;
    job->entry_written = 0;
    job->in_entry = 0;
}

static void archive_job_entry_finish(Worker *worker, ArchiveJob *job)
{
    if (job->entry_size_known && job->entry_written != job->entry_size) {
        char path[PATH_MAX_LEN];
        fmt_copy(path, sizeof(path), job->entry_path);
        archive_job_entry_abort(job);
        if (archive_name_classify(job->archive) == ARCHIVE_NAME_ZIP) {
            archive_job_skip(job, path, "SHORT READ");
            return;
        }
        archive_job_finish(worker, job, 0, 0, "CORRUPT ENTRY",
                           OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    FsEntry existing;
    memset(&existing, 0, sizeof(existing));
    int exists = job->fs->stat(job->fs->ctx, job->entry_target, &existing) ==
                 FS_OK;
    if (exists && existing.type == FS_ENTRY_DIR) {
        archive_job_entry_abort(job);
        archive_job_skip(job, job->entry_path, "TYPE MISMATCH");
        return;
    }
    if (exists && (job->skip_all || !job->overwrite_all)) {
        archive_job_entry_abort(job);
        archive_job_skip(job, job->entry_path, "EXISTS");
        return;
    }

    FtpCommitStep step = FTP_COMMIT_OK;
    FsResult committed = ftp_temp_finish(job->fs, &job->temp, &step);
    if (committed != FS_OK) {
        if (job->entry_written <= job->bytes_done)
            job->bytes_done -= job->entry_written;
        job->entry_written = 0;
        job->in_entry = 0;
        archive_job_finish(worker, job, 0, 0, "WRITE FAILED",
                           OP_CAUSE_STORAGE, OP_STAGE_COMMIT);
        return;
    }
    if (job->temp.sync_failed)
        log_detail(worker, LOGEV_LOG, "extract sync skipped");
    job->completed++;
    job->entry_written = 0;
    job->in_entry = 0;
    archive_job_emit_progress(worker, job);
}

static void archive_job_entry_error(Worker *worker, ArchiveJob *job,
                                    ArchiveResult result, const char *reason)
{
    char path[PATH_MAX_LEN];
    fmt_copy(path, sizeof(path), job->entry_path);
    archive_job_entry_abort(job);

    if (archive_job_cancelled(worker)) {
        archive_job_finish(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                           OP_STAGE_COMMAND);
        return;
    }
    /* R25/R26: a wrong value after the tree exists never reopens the prompt;
     * the job stops with the reason the reader gave. */
    ArchivePasswordOutcome password =
        archive_job_password_outcome(worker, job, result, 0);
    if (password == ARCHIVE_PASSWORD_TERMINAL) {
        archive_job_finish(worker, job, 0, 0, job->detail, job->cause,
                           job->stage_reason);
        return;
    }
    if (result == ARCHIVE_UNSUPPORTED) {
        if (archive_name_classify(job->archive) == ARCHIVE_NAME_ZIP)
            archive_job_skip(job, path, "UNSUPPORTED COMPRESSION");
        else
            archive_job_finish(worker, job, 0, 0, "UNSUPPORTED COMPRESSION",
                               OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }

    /* An encrypted entry that could not be decrypted is not a corrupt entry;
     * skipping it would present a silently incomplete extraction (R25/R26).
     * The AES stop condition keeps this terminal on the Vita. */
    if (job->entry_encrypted) {
        archive_job_finish(worker, job, 0, 0, "ENCRYPTED - UNSUPPORTED",
                           OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }

    /* A ZIP can resynchronise at the next header, so one bad entry is a skip.
     * A stream-compressed tar cannot, and the job stops with what completed. */
    if (archive_name_classify(job->archive) == ARCHIVE_NAME_ZIP) {
        archive_job_skip(job, path, "CORRUPT ENTRY");
        return;
    }
    (void)reason;
    archive_job_finish(worker, job, 0, 0, "CORRUPT ENTRY", OP_CAUSE_STORAGE,
                       OP_STAGE_DATA);
}

static void archive_job_entry_chunk(Worker *worker, ArchiveJob *job)
{
    if (archive_job_cancelled(worker)) {
        archive_job_entry_abort(job);
        archive_job_finish(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                           OP_STAGE_COMMAND);
        return;
    }

    if (job->entry_size_known &&
        job->entry_written >= job->entry_next_space) {
        uint64_t free_bytes = 0;
        if (archive_job_free_bytes(worker, job->wrapper, &free_bytes) &&
            job->entry_size > job->entry_written &&
            free_bytes < job->entry_size - job->entry_written) {
            archive_job_entry_abort(job);
            archive_job_finish(worker, job, 0, 0, "NO SPACE",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
            return;
        }
        job->entry_next_space += WORKER_ARCHIVE_SPACE_CHECK_BYTES;
    }

    const char *reason = NULL;
    size_t got = 0;
    ArchiveResult result = archive_scan_read(
        job->wscan, job->chunk, WORKER_ARCHIVE_CHUNK_BYTES, &got, &reason);
    if (result != ARCHIVE_OK) {
        archive_job_entry_error(worker, job, result, reason);
        return;
    }    if (got == 0) {
        archive_job_entry_finish(worker, job);
        return;
    }

    size_t offset = 0;
    while (offset < got) {
        if (archive_job_cancelled(worker)) {
            archive_job_entry_abort(job);
            archive_job_finish(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                               OP_STAGE_COMMAND);
            return;
        }
        size_t written = 0;
        FsResult wrote = job->fs->write(job->fs->ctx, job->temp.file,
                                        job->chunk + offset, got - offset,
                                        &written);
        if (wrote == FS_NO_SPACE) {
            archive_job_entry_abort(job);
            archive_job_finish(worker, job, 0, 0, "NO SPACE",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
            return;
        }
        if (wrote != FS_OK || written == 0) {
            archive_job_entry_abort(job);
            archive_job_finish(worker, job, 0, 0, "WRITE FAILED",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
            return;
        }
        offset += written;
        job->entry_written += written;
        job->bytes_done += written;
    }
    archive_job_emit_progress(worker, job);
}

static void archive_job_dir_entry(Worker *worker, ArchiveJob *job,
                                  const char *relative, size_t relative_len)
{
    Path target;
    if (archive_path_target(job->wrapper, relative, relative_len, &target) !=
        ARCHIVE_PATH_OK) {
        archive_job_skip(job, relative, "INVALID PATH");
        return;
    }

    job->attempted++;
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found =
        worker->ports.fs->stat(worker->ports.fs->ctx, target.text, &entry);
    if (found == FS_OK) {
        if (entry.type == FS_ENTRY_DIR) {
            job->completed++;
        } else {
            archive_job_skip(job, relative, "TYPE MISMATCH");
        }
        archive_job_emit_progress(worker, job);
        return;
    }

    Path parent;
    if (path_parent(target.text, &parent) == PATH_OK &&
        !archive_job_ensure_dir(worker, parent.text)) {
        archive_job_skip(job, relative, "TYPE MISMATCH");
        archive_job_emit_progress(worker, job);
        return;
    }

    FsResult made = worker->ports.fs->mkdir(worker->ports.fs->ctx, target.text);
    if (made == FS_OK) {
        job->completed++;
    } else if (made == FS_EXISTS) {
        memset(&entry, 0, sizeof(entry));
        if (worker->ports.fs->stat(worker->ports.fs->ctx, target.text,
                                   &entry) == FS_OK &&
            entry.type == FS_ENTRY_DIR)
            job->completed++;
        else
            archive_job_skip(job, relative, "TYPE MISMATCH");
    } else {
        archive_job_skip(job, relative, "MKDIR FAILED");
    }
    archive_job_emit_progress(worker, job);
}

/* Write one entry until it commits or the step's byte budget is spent. Each
 * 8 KiB chunk checks the queued dock cancel, so a long entry cannot hide one
 * behind a whole-file pass (R6); small entries cost one step. */
static void archive_job_entry_run(Worker *worker, ArchiveJob *job)
{
    uint64_t budget = 0;
    while (job->in_entry && budget < WORKER_ARCHIVE_BYTES_PER_STEP) {
        uint64_t before = job->entry_written;
        archive_job_entry_chunk(worker, job);
        if (worker->archive_job != job)
            return; /* the terminal freed the job */
        if (!job->in_entry)
            return;
        if (job->entry_written <= before)
            return; /* no progress: do not spin on the same chunk */
        budget += job->entry_written - before;
    }
}

static void archive_job_write_step(Worker *worker, ArchiveJob *job)
{
    if (!job->prepared) {
        archive_job_prepare(worker, job);
        return;
    }
    if (job->in_entry) {
        archive_job_entry_run(worker, job);
        return;
    }
    if (archive_job_cancelled(worker)) {
        archive_job_finish(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                           OP_STAGE_COMMAND);
        return;
    }

    ArchiveStreamEntry entry;
    ArchiveResult result = archive_scan_next(job->wscan, &entry, NULL);
    if (result == ARCHIVE_END) {
        archive_scan_close(job->wscan);
        job->wscan = NULL;
        char detail[64];
        snprintf(detail, sizeof(detail), "EXTRACTED %d OF %d", job->attempted,
                 job->total);
        archive_job_finish(worker, job, 1, 0, detail, OP_CAUSE_APP,
                           OP_STAGE_COMMIT);
        return;
    }
    if (result != ARCHIVE_OK) {
        if (archive_job_cancelled(worker)) {
            archive_job_finish(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                               OP_STAGE_COMMAND);
            return;
        }
        ArchivePasswordOutcome password =
            archive_job_password_outcome(worker, job, result, 0);
        if (password == ARCHIVE_PASSWORD_TERMINAL) {
            archive_job_finish(worker, job, 0, 0, job->detail, job->cause,
                               job->stage_reason);
            return;
        }
        if (result == ARCHIVE_UNSUPPORTED) {
            archive_job_finish(worker, job, 0, 0, "UNSUPPORTED COMPRESSION",
                               OP_CAUSE_APP, OP_STAGE_DATA);
            return;
        }
        archive_job_finish(worker, job, 0, 0, "CORRUPT ARCHIVE",
                           OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    job->write_ordinal++;
    if (job->scan_overflow && job->write_ordinal > job->scan_recorded) {
        archive_job_skip(job, entry.path, "INDEX FULL");
        return;
    }
    if (!archive_job_selected(job, entry.path, entry.path_len))
        return;

    if (!job->stream) {
        ArchivePathResult screen =
            archive_path_screen(entry.path, entry.path_len);
        if (screen != ARCHIVE_PATH_OK) {
            archive_job_skip(job, entry.path, archive_path_reason(screen));
            return;
        }
    }
    if (entry.kind == ARCHIVE_STREAM_LINK) {
        archive_job_skip(job, entry.path, "LINK");
        return;
    }
    if (entry.kind == ARCHIVE_STREAM_OTHER) {
        archive_job_skip(job, entry.path, "UNSUPPORTED TYPE");
        return;
    }
    if (job->stream && entry.kind == ARCHIVE_STREAM_DIR) {
        archive_job_skip(job, entry.path, "UNSUPPORTED TYPE");
        return;
    }

    Path target;
    if (job->stream) {
        /* R4: the stream's output is the archive's stem, never the stored
         * name; the name is metadata for a single-file decompressor. */
        fmt_copy(target.text, sizeof(target.text), job->wrapper);
    } else {
        const char *relative = NULL;
        size_t relative_len = 0;
        archive_job_relative(job, entry.path, entry.path_len, &relative,
                             &relative_len);
        if (relative_len == 0) {
            /* The collapsed root directory is the wrapper itself. */
            return;
        }
        if (entry.kind == ARCHIVE_STREAM_DIR) {
            archive_job_dir_entry(worker, job, relative, relative_len);
            return;
        }
        if (archive_path_target(job->wrapper, relative, relative_len,
                                &target) != ARCHIVE_PATH_OK) {
            archive_job_skip(job, entry.path, "INVALID PATH");
            return;
        }
    }

    job->attempted++;
    FsEntry existing;
    memset(&existing, 0, sizeof(existing));
    int exists =
        worker->ports.fs->stat(worker->ports.fs->ctx, target.text, &existing) ==
        FS_OK;
    if (exists && existing.type == FS_ENTRY_DIR) {
        archive_job_skip(job, entry.path, "TYPE MISMATCH");
        return;
    }
    if (exists && (job->skip_all || !job->overwrite_all)) {
        archive_job_skip(job, entry.path, "EXISTS");
        return;
    }

    /* A wrapper target's parent must exist under the wrapper; a stream's
     * target is a file in the archive's own folder, whose parent already
     * exists and is deliberately outside the wrapper. */
    Path parent;
    if (!job->stream && path_parent(target.text, &parent) == PATH_OK &&
        !path_ci_equal(parent.text, job->wrapper) &&
        !archive_job_ensure_dir(worker, parent.text)) {
        archive_job_skip(job, entry.path, "TYPE MISMATCH");
        return;
    }

    /* R9: re-check at the entry boundary against this entry's declared size.
     * Unknown free space and unknown size both skip the check; the write's
     * NO SPACE return is the bound. */
    if (entry.size_known) {
        uint64_t free_bytes = 0;
        if (archive_job_free_bytes(worker, job->wrapper, &free_bytes) &&
            entry.size > free_bytes) {
            archive_job_finish(worker, job, 0, 0, "NO SPACE",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
            return;
        }
    }

    FsResult opened =
        ftp_temp_open(job->fs, target.text, &job->temp);
    if (opened != FS_OK) {
        if (opened == FS_NO_SPACE) {
            archive_job_finish(worker, job, 0, 0, "NO SPACE",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
        } else if (opened == FS_INVALID) {
            archive_job_skip(job, entry.path, "TYPE MISMATCH");
        } else if (opened == FS_DENIED) {
            archive_job_finish(worker, job, 0, 0, "DENIED",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
        } else {
            archive_job_finish(worker, job, 0, 0, "WRITE FAILED",
                               OP_CAUSE_STORAGE, OP_STAGE_WRITE);
        }
        return;
    }

    fmt_copy(job->entry_path, sizeof(job->entry_path), entry.path);
    fmt_copy(job->entry_target, sizeof(job->entry_target), target.text);
    job->entry_size = entry.size;
    job->entry_size_known = entry.size_known;
    job->entry_encrypted = entry.encrypted;
    job->entry_written = 0;
    job->entry_next_space = WORKER_ARCHIVE_SPACE_CHECK_BYTES;
    job->in_entry = 1;
    archive_job_emit_progress(worker, job);

    /* A step starts at most one entry. Small entries finish inside the byte
     * budget; a long one stops at the budget so the dock cancel is observed
     * before another chunk (R6). */
    archive_job_entry_run(worker, job);
}

/* --- the report tail ---------------------------------------------------- */

static void archive_job_report_step(Worker *worker, ArchiveJob *job)
{
    if (job->report_done) {
        archive_job_terminal(worker, job, job->report_ok,
                             job->report_cancelled, job->detail, job->cause,
                             job->stage_reason);
        return;
    }

    char folder[PATH_MAX_LEN];
    fmt_copy(folder, sizeof(folder), job->folder);
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    int wrapper_exists = worker->ports.fs->stat(
                             worker->ports.fs->ctx, job->wrapper, &entry) ==
                             FS_OK &&
                         entry.type == FS_ENTRY_DIR;
    if (job->wrapper_created && job->completed == 0 && wrapper_exists) {
        if (worker->ports.fs->rmdir(worker->ports.fs->ctx, job->wrapper) ==
            FS_OK)
            wrapper_exists = 0;
    }
    if (wrapper_exists)
        fmt_copy(folder, sizeof(folder), job->wrapper);

    char subject[WORKER_ARCHIVE_REPORT_MAX];    snprintf(subject, sizeof(subject), "%s%s%s", job->archive,
             wrapper_exists ? " -> " : "",
             wrapper_exists ? job->wrapper : "");

    ArchiveReportRequest request;
    memset(&request, 0, sizeof(request));
    request.subject = subject;
    request.complete = job->report_ok && job->skips.total == 0;
    request.cancelled = job->report_cancelled;
    request.failed = !job->report_ok && !job->report_cancelled;

    XferReportResult result = archive_report_write(
        worker->ports.fs, folder, &request, &job->skips, job->report_path,
        sizeof(job->report_path));
    if (result != XFER_REPORT_OK) {
        size_t len = strlen(job->detail);
        if (len + 17 < sizeof(job->detail))
            snprintf(job->detail + len, sizeof(job->detail) - len,
                     " - REPORT NOT SAVED");
        log_detail(worker, LOGEV_LOG, "extraction report not saved");
    }
    job->report_done = 1;
    archive_job_terminal(worker, job, job->report_ok, job->report_cancelled,
                         job->detail, job->cause, job->stage_reason);
}

static void archive_job_pump(Worker *worker)
{
    if (worker == NULL || worker->archive_job == NULL)
        return;
    if (worker->local_lane.kind != LOCAL_JOB_EXTRACT ||
        worker->local_lane.owner.job != worker->archive_job)
        return;

    ArchiveJob *job = worker->archive_job;
    switch (job->stage) {
    case ARCHIVE_STAGE_OPEN:
        archive_job_open_step(worker, job);
        break;
    case ARCHIVE_STAGE_SCAN:
        archive_job_scan_step(worker, job);
        break;
    case ARCHIVE_STAGE_PROMPT:
        break;
    case ARCHIVE_STAGE_WAIT_PASSWORD:
        /* U11/R25: the lane stays held while the card waits. A dock cancel is
         * still observed, so a read cannot become uncancellable. */
        if (archive_job_cancelled(worker)) {
            worker->archive_password_wait = 0;
            archive_job_terminal(worker, job, 0, 1, "CANCELLED",
                                 OP_CAUSE_USER, OP_STAGE_COMMAND);
        }
        break;
    case ARCHIVE_STAGE_WRITE:
        archive_job_write_step(worker, job);
        break;
    case ARCHIVE_STAGE_REPORT:
        archive_job_report_step(worker, job);
        break;
    case ARCHIVE_STAGE_TERMINAL:
        break;
    }
}

static int archive_job_copy_password(ArchiveJob *job, const char *password,
                                     size_t len)
{
    if (password == NULL || len == 0)
        return 1;
    if (len > WORKER_PASSWORD_MAX)
        return 0;
    job->passphrase = malloc(len + 1);
    if (job->passphrase == NULL)
        return 0;
    memcpy(job->passphrase, password, len);
    job->passphrase[len] = '\0';
    job->passphrase_len = len;
    return 1;
}

/* U11/R25: every copy the job owns is zeroed when a value is replaced or the
 * prompt is cancelled. The scan's own copy is zeroed by the reader's setter. */
static void archive_job_drop_password(ArchiveJob *job)
{
    if (job->passphrase != NULL) {
        worker_zero(job->passphrase, job->passphrase_len + 1);
        free(job->passphrase);
        job->passphrase = NULL;
    }
    job->passphrase_len = 0;
    job->password_direct = 0;
}

/* Pause before the wrapper exists and ask the UI for one value. The iterator
 * restarts from the first header when the answer arrives, so every entry
 * already collected is dropped here rather than duplicated by the re-scan. */
static void archive_job_request_password(Worker *worker, ArchiveJob *job,
                                         int wrong)
{
    if (worker == NULL || job == NULL || job->terminal)
        return;

    worker_password_clear(worker, job->archive);
    archive_job_drop_password(job);
    if (job->scan != NULL) {
        const char *reason = NULL;
        (void)archive_scan_set_passphrase(job->scan, "", &reason);
    }
    job->entry_count = 0;
    job->scan_done = 0;
    job->scan_partial = 0;
    job->scan_overflow = 0;
    job->validating = 0;
    job->password_checked = 0;
    job->awaiting_password = 1;

    worker->password_seq++;
    if (worker->password_seq == 0)
        worker->password_seq++;
    job->password_token = worker->password_seq;
    job->stage = ARCHIVE_STAGE_WAIT_PASSWORD;
    worker->archive_password_wait = 1;

    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PASSWORD_REQUIRED);
    event.token = job->password_token;
    event.again = wrong != 0;
    event.password_origin = UI_PASSWORD_ORIGIN_EXTRACT;
    event.remote = 0;
    event.pane = job->pane;
    event.value = job->whole ? 0 : job->row_index;
    fmt_copy(event.path, sizeof(event.path), job->archive);
    fmt_copy(event.detail, sizeof(event.detail), last_name(job->archive));
    emit(worker, &event);
}

/* The extraction's answer. A stale token is ignored: another job may own the
 * prompt by the time a slow command lands. */
static void archive_job_answer_password(Worker *worker,
                                        const UiCommand *command)
{
    ArchiveJob *job = worker->archive_job;
    if (job == NULL || !job->awaiting_password ||
        job->password_token != command->prompt_id)
        return;

    size_t len = strlen(command->text);
    if (len > WORKER_PASSWORD_MAX) {
        emit_error(worker, job->pane, "PASSWORD TOO LONG", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        archive_job_request_password(worker, job, 0);
        return;
    }
    if (len == 0) {
        /* An empty value is not a passphrase; ask again with the same job. */
        archive_job_request_password(worker, job, 0);
        return;
    }
    if (job->scan == NULL) {
        archive_job_terminal(worker, job, 0, 0, "CORRUPT ARCHIVE",
                             OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    archive_job_drop_password(job);
    if (!archive_job_copy_password(job, command->text, len)) {
        emit_error(worker, job->pane, "OUT OF MEMORY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        archive_job_request_password(worker, job, 0);
        return;
    }
    job->awaiting_password = 0;
    job->password_checked = 0;
    job->validating = 0;
    job->scan_done = 0;
    job->scan_partial = 0;
    job->scan_overflow = 0;
    job->entry_count = 0;
    worker->archive_password_wait = 0;

    const char *reason = NULL;
    if (archive_scan_set_passphrase(job->scan, job->passphrase, &reason) !=
        ARCHIVE_OK) {
        archive_job_terminal(worker, job, 0, 0, "CORRUPT ARCHIVE",
                             OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }
    job->stage = ARCHIVE_STAGE_SCAN;
}

static void archive_job_cancel_password(Worker *worker,
                                        const UiCommand *command)
{
    ArchiveJob *job = worker->archive_job;
    if (job == NULL || !job->awaiting_password ||
        job->password_token != command->prompt_id)
        return;
    job->awaiting_password = 0;
    worker->archive_password_wait = 0;
    /* R25: Circle ends the read. The one terminal is this job's, with no
     * wrapper created and the required word on the dock. */
    archive_job_terminal(worker, job, 0, 1, "PASSWORD REQUIRED",
                         OP_CAUSE_USER, OP_STAGE_COMMAND);
}

int worker_archive_extract_begin(Worker *worker,
                                 const ArchiveExtractRequest *request)
{
    if (worker == NULL || request == NULL || request->archive_path == NULL)
        return 0;
    UiPane pane = ui_pane_is_local(request->pane) ? request->pane
                                                  : UI_PANE_LOCAL;
    if (!ui_pane_is_local(request->pane)) {
        emit_error(worker, request->pane, "DOWNLOAD FIRST", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (worker->pending.valid || local_lane_busy(worker)) {
        emit_error(worker, pane, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (request->password != NULL &&
        request->password_len > WORKER_PASSWORD_MAX) {
        emit_error(worker, pane, "PASSWORD TOO LONG", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (!request->whole_archive &&
        (request->row_index < 0 || request->depth < 0)) {
        emit_error(worker, pane, "ENTRY NOT FOUND", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }

    Path archive;
    if (path_canonicalize(request->archive_path, &archive) != PATH_OK) {
        emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    if (worker->ports.fs->stat(worker->ports.fs->ctx, archive.text, &entry) !=
            FS_OK ||
        entry.type != FS_ENTRY_FILE) {
        emit_error(worker, pane, "NOT AN ARCHIVE", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    Volume volume;
    if (path_volume(archive.text, &volume) &&
        path_volume_is_read_only(volume)) {
        emit_error(worker, pane, "READ ONLY", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    ArchiveJob *job = calloc(1, sizeof(*job));
    if (job == NULL) {
        emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    job->fs = worker->ports.fs;
    job->pane = pane;
    job->stage = ARCHIVE_STAGE_OPEN;
    job->row_index = request->row_index;
    job->depth = request->depth;
    job->whole = request->whole_archive;
    job->start_ms = now_ms(worker);
    fmt_copy(job->archive, sizeof(job->archive), archive.text);
    Path parent;
    if (path_parent(archive.text, &parent) == PATH_OK)
        fmt_copy(job->folder, sizeof(job->folder), parent.text);

    job->entries = calloc(WORKER_ARCHIVE_ENTRIES_MAX, sizeof(*job->entries));
    job->paths = malloc((size_t)WORKER_ARCHIVE_ENTRIES_MAX * PATH_MAX_LEN);
    job->chunk = malloc(WORKER_ARCHIVE_CHUNK_BYTES);
    job->entry_cap = WORKER_ARCHIVE_ENTRIES_MAX;
    if (job->entries == NULL || job->paths == NULL || job->chunk == NULL) {
        archive_job_free(worker, job);
        emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    if (!archive_skip_list_init(&job->skips, ARCHIVE_SKIP_ROWS)) {
        /* The list still counts skips; the report says how many are missing. */
    }

    if (request->password != NULL && request->password_len > 0) {
        if (!archive_job_copy_password(job, request->password,
                                       request->password_len)) {
            archive_job_free(worker, job);
            emit_error(worker, pane, "PASSWORD TOO LONG", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
        job->password_direct = 1;
    } else {
        char remembered[WORKER_PASSWORD_MAX + 1];
        if (worker_password_lookup(worker, archive.text, remembered,
                                   sizeof(remembered))) {
            if (!archive_job_copy_password(job, remembered,
                                           strlen(remembered))) {
                worker_zero(remembered, sizeof(remembered));
                archive_job_free(worker, job);
                emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP,
                           OP_STAGE_PLAN);
                return 0;
            }
        }
        worker_zero(remembered, sizeof(remembered));
    }

    if (!worker_local_begin(worker, LOCAL_JOB_EXTRACT, job)) {
        archive_job_free(worker, job);
        emit_error(worker, pane, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }

    /* R29: the source is read for the whole job, so it is claimed before the
     * first scan and released by the one terminal. The target claim waits for
     * the scan to derive the wrapper. */
    char blocker[PATH_MAX_LEN];
    if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_LOCAL,
                            RESERVE_READ_TREE, job->archive, blocker,
                            sizeof(blocker))) {
        log_detail(worker, LOGEV_LOG, "extract source held");
        worker_local_end(worker);
        archive_job_free(worker, job);
        emit_error(worker, pane, "PATH IN USE", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    worker->archive_job = job;

    HandoffEvent started;
    event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
    started.direction = XFER_DIR_LOCAL_EXTRACT;
    started.direction_known = 1;
    started.ok = 1;
    fmt_copy(started.detail, sizeof(started.detail), last_name(job->archive));
    fmt_copy(started.path, sizeof(started.path), job->archive);
    emit(worker, &started);
    return 1;
}

/* --- creation job (U9) --------------------------------------------------- */

/*
 * KTD10: one heap-owned streaming job beside the extraction job. The selection
 * is small (the clipboard cap), the DFS frame stack is bounded, and the chunk
 * buffer is the unit of cancel latency. The writer writes a sidecar temp and
 * the commit is the existing aside rule; no path here opens the target
 * directly.
 *
 * The walk is depth-first with one open listing handle per level, so an empty
 * folder still gets its own header and a large folder is listed a bounded
 * number of rows per step. All-or-nothing: the first unreadable, unsupported,
 * changed, or short/long entry removes the temp and leaves the old target
 * (R17, R19).
 */
#define WORKER_CREATE_SOURCES_MAX UI_CLIP_MAX
/* A refused-source detail carries the leaf name; cap it so the 160-byte
 * detail stays one line and the compiler can see the bound. */
#define CREATE_DETAIL_NAME_MAX 96
#define WORKER_CREATE_DEPTH 32
#define WORKER_CREATE_CHUNK_BYTES (8u * 1024u)
#define WORKER_CREATE_BYTES_PER_STEP (64u * 1024u)
#define WORKER_CREATE_LIST_PER_STEP 64
/* R20: the deflate overhead and the per-entry headers are a small fraction of
 * the payload, but they are not zero. A fixed margin keeps a nearly-full
 * volume from starting a job that cannot finish. Folder contents are not in
 * the root sum, so the check is a lower bound like an unknown size. */
#define WORKER_CREATE_SPACE_MARGIN (1u * 1024u * 1024u)
#define WORKER_CREATE_COPY_NAMES 100

typedef enum {
    CREATE_STAGE_TARGET = 0,      /* the target conflict question is open */
    CREATE_STAGE_TARGET_ANSWER,   /* a choice is latched for the pump */
    CREATE_STAGE_PREFLIGHT,       /* free space, temp open, writer open */
    CREATE_STAGE_WRITE,           /* entries are streaming */
    CREATE_STAGE_TERMINAL
} CreateStage;

/* One folder in the DFS. `stored` is the archive prefix (no trailing slash) and
 * `dir` is the open listing, NULL until the frame's own turn. */
typedef struct {
    char source[PATH_MAX_LEN];
    char stored[PATH_MAX_LEN];
    FsDir *dir;
} CreateFrame;

struct CreateJob {
    CreateStage stage;
    FsPort *fs;
    UiPane pane;
    /* U1/KTD1: the command batch this job belongs to, echoed at its
     * terminal so the reducer clears only this operation's state. */
    unsigned batch_id;
    char folder[PATH_MAX_LEN];
    char target[PATH_MAX_LEN];
    char *passphrase;
    size_t passphrase_len;

    ArchiveSelectionItem *items;
    char (*source_paths)[PATH_MAX_LEN];
    uint64_t *item_sizes;
    int *item_size_known;
    int item_count;
    int root_index;

    CreateFrame stack[WORKER_CREATE_DEPTH];
    int depth;

    ArchiveWriter *writer;
    FtpTempWrite temp;
    FsFile *src;
    char file_source[PATH_MAX_LEN];
    char entry_name[PATH_NAME_MAX];
    uint64_t file_size;
    int file_size_known;
    uint64_t file_written;

    unsigned char *chunk;
    uint64_t bytes_done;
    uint64_t bytes_total;
    int bytes_known;
    int attempted;
    int total;

    FsResult sink_error;

    /* -1 means "no answer latched"; calloc's 0 is UI_CHOICE_CANCEL, so the
     * begin explicitly clears it. */
    int target_choice;

    uint64_t start_ms;
    uint64_t next_space_check;
    char detail[160];
    int terminal;
};

static void create_job_emit_progress(Worker *worker, CreateJob *job)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PROGRESS);
    event.direction = XFER_DIR_LOCAL_COMPRESS;
    event.direction_known = 1;
    event.bytes = job->bytes_done;
    event.total = job->bytes_total;
    event.total_known = job->bytes_known;
    event.item_index = job->attempted;
    event.item_total = job->total;
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    event.elapsed_ms = elapsed;
    event.elapsed_known = elapsed > 0;
    if (elapsed > 0) {
        event.rate = job->bytes_done * 1000u / elapsed;
        event.rate_known = 1;
    }
    fmt_copy(event.path, sizeof(event.path), job->target);
    emit(worker, &event);
}

static void create_job_free(Worker *worker, CreateJob *job)
{
    if (job == NULL)
        return;
    if (job->src != NULL) {
        (void)job->fs->close(job->fs->ctx, job->src);
        job->src = NULL;
    }
    if (job->writer != NULL) {
        archive_writer_abort(job->writer);
        job->writer = NULL;
    }
    if (job->temp.open || job->temp.file != NULL)
        ftp_temp_abort(job->fs, &job->temp);
    for (int i = 0; i < job->depth; ++i) {
        if (job->stack[i].dir != NULL)
            job->fs->list_close(job->fs->ctx, job->stack[i].dir);
    }
    if (job->passphrase != NULL) {
        worker_zero(job->passphrase, job->passphrase_len + 1);
        free(job->passphrase);
    }
    free(job->items);
    free(job->source_paths);
    free(job->item_sizes);
    free(job->item_size_known);
    free(job->chunk);

    if (worker != NULL) {
        if (worker->create_job == job)
            worker->create_job = NULL;
        if (worker->pending.valid &&
            worker->pending.kind == PENDING_CREATE_TARGET) {
            worker->pending.valid = 0;
            worker->pending.kind = PENDING_NONE;
        }
    }
    memset(job, 0, sizeof(*job));
    free(job);
}

static void create_job_terminal(Worker *worker, CreateJob *job, int ok,
                                int cancelled, const char *detail,
                                OpCause cause, OpStage stage)
{
    if (job == NULL || job->terminal)
        return;
    job->terminal = 1;
    job->stage = CREATE_STAGE_TERMINAL;

    char cancel_text[64];
    if (cancelled) {
        snprintf(cancel_text, sizeof(cancel_text), "CANCELLED %d OF %d",
                 job->attempted, job->total);
        detail = cancel_text;
    }
    if (detail != NULL)
        fmt_copy(job->detail, sizeof(job->detail), detail);

    HandoffEvent done;
    event_init(&done, cancelled ? HANDOFF_EVT_TRANSFER_CANCELLED
                                : HANDOFF_EVT_TRANSFER_DONE);
    done.ok = ok && !cancelled;
    done.direction = XFER_DIR_LOCAL_COMPRESS;
    done.direction_known = 1;
    done.cause = cause;
    done.stage = stage;
    done.item_index = job->attempted;
    done.item_total = job->total;
    done.batch_id = job->batch_id;
    done.bytes = job->bytes_done;
    done.total = job->bytes_total;
    done.total_known = job->bytes_known;
    done.batch_cancelled = cancelled ? 1 : 0;
    done.batch_failed = ok || cancelled ? 0 : 1;
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    done.elapsed_ms = elapsed;
    done.elapsed_known = elapsed > 0;
    if (elapsed > 0) {
        done.rate = job->bytes_done * 1000u / elapsed;
        done.rate_known = 1;
    }
    fmt_copy(done.path, sizeof(done.path), job->target);
    fmt_copy(done.detail, sizeof(done.detail), job->detail);
    emit(worker, &done);

    worker_local_log_archive(worker, job->target, job->detail);
    if (job->folder[0] != '\0') {
        volume_free_invalidate(worker, job->folder);
        worker_local_reload_tree(worker, job->folder);
    }
    worker_local_end(worker);
    create_job_free(worker, job);
}

static void create_job_fail(Worker *worker, CreateJob *job, const char *reason,
                            const char *entry, OpCause cause, OpStage stage)
{
    char detail[160];
    if (entry != NULL && entry[0] != '\0')
        snprintf(detail, sizeof(detail), "%s %s", reason, entry);
    else
        fmt_copy(detail, sizeof(detail), reason);
    create_job_terminal(worker, job, 0, 0, detail, cause, stage);
}

static const char *create_job_sink_reason(const CreateJob *job)
{
    switch (job->sink_error) {
    case FS_NO_SPACE:
        return "NO SPACE";
    case FS_DENIED:
        return "DENIED";
    default:
        return "WRITE FAILED";
    }
}

/* The writer's failure vocabulary is the dock's. An AES refusal is final and
 * keeps the UI's ENCRYPTION UNAVAILABLE word (R23); a size refusal names the
 * entry that changed. */
static void create_job_write_failed(Worker *worker, CreateJob *job,
                                    ArchiveWriteResult result)
{
    const char *reason = "ARCHIVE FAILED";
    OpCause cause = OP_CAUSE_STORAGE;
    OpStage stage = OP_STAGE_DATA;
    switch (result) {
    case ARCHIVE_WRITE_ENCRYPTION:
        reason = "ENCRYPTION UNAVAILABLE";
        cause = OP_CAUSE_APP;
        stage = OP_STAGE_PLAN;
        break;
    case ARCHIVE_WRITE_SIZE:
        reason = "SIZE CHANGED";
        break;
    case ARCHIVE_WRITE_SINK:
        reason = create_job_sink_reason(job);
        break;
    case ARCHIVE_WRITE_CLOSE:
        reason = "CLOSE FAILED";
        stage = OP_STAGE_COMMIT;
        break;
    case ARCHIVE_WRITE_INVALID:
        reason = "INVALID ARCHIVE";
        cause = OP_CAUSE_APP;
        stage = OP_STAGE_PLAN;
        break;
    case ARCHIVE_WRITE_FAILED:
    case ARCHIVE_WRITE_OK:
    default:
        break;
    }
    create_job_fail(worker, job, reason, job->entry_name, cause, stage);
}

/* The sink keeps the caller's handle: `ftp_temp_finish` is the one close, sync,
 * and commit step (KTD10), so the writer must not close it here. */
static int create_job_sink_write(void *ctx, const void *data, size_t len)
{
    CreateJob *job = ctx;
    if (job == NULL || job->temp.file == NULL ||
        (data == NULL && len != 0))
        return -1;

    const unsigned char *bytes = data;
    size_t done = 0;
    while (done < len) {
        size_t wrote = 0;
        FsResult result = job->fs->write(job->fs->ctx, job->temp.file,
                                         bytes + done, len - done, &wrote);
        if (result != FS_OK || wrote == 0 || wrote > len - done) {
            job->sink_error = result != FS_OK ? result : FS_IO;
            return -1;
        }
        done += wrote;
    }
    return 0;
}

static void create_job_prompt_target(Worker *worker, CreateJob *job)
{
    job->stage = CREATE_STAGE_TARGET;
    memset(&worker->prompt_items[0], 0, sizeof(worker->prompt_items[0]));
    fmt_copy(worker->prompt_items[0].path.text,
             sizeof(worker->prompt_items[0].path.text), job->target);
    request_prompt(worker, UI_CONFIRM_ARCHIVE_TARGET, job->pane, job->target, 1,
                   1, 0);
    worker->pending.valid = 1;
    worker->pending.kind = PENDING_CREATE_TARGET;
}

static void create_job_after_target(CreateJob *job)
{
    /* U7/R10: a settled target goes straight to the writer. The creation
     * question has no password answer, so nothing stands between the target
     * and the preflight. `CreateJob.passphrase` is the host writer-test hook
     * only; the console never supplies one. */
    job->stage = CREATE_STAGE_PREFLIGHT;
}

/* R16: KEEP BOTH is the same copy-name rule the local planner uses. The target
 * claim moves with the name, and a candidate that is not free is never
 * replaced. */
static int create_job_pick_copy_name(Worker *worker, CreateJob *job)
{
    char name[PATH_NAME_MAX];
    for (int n = 0; n < WORKER_CREATE_COPY_NAMES; ++n) {
        if (!fsop_copy_name(job->target, 0, n, name, sizeof(name)))
            break;
        Path candidate;
        if (path_join(job->folder, name, &candidate) != PATH_OK)
            continue;
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx,
                                                candidate.text, &entry);
        if (found == FS_OK)
            continue;
        if (found != FS_NOT_FOUND)
            continue;
        /* R15: KEEP BOTH must not land on one of the selected sources either.
         * The current naming makes this unreachable, but the guard keeps the
         * rule true if the derivation changes. */
        int is_source = 0;
        for (int i = 0; i < job->item_count && !is_source; ++i) {
            if (path_ci_equal(job->items[i].source, candidate.text))
                is_source = 1;
        }
        if (is_source)
            continue;

        char blocker[PATH_MAX_LEN];
        if (!reserve_claim_target(worker->reserve, RESERVE_LANE_LOCAL,
                                  candidate.text, blocker, sizeof(blocker))) {
            log_detail(worker, LOGEV_LOG, "compress target held");
            create_job_fail(worker, job, "PATH IN USE", candidate.text,
                            OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
        fmt_copy(job->target, sizeof(job->target), candidate.text);
        return 1;
    }
    create_job_fail(worker, job, "NAME IN USE", job->target, OP_CAUSE_APP,
                    OP_STAGE_PLAN);
    return 0;
}

static void create_job_apply_target(Worker *worker, CreateJob *job)
{
    int choice = job->target_choice;
    job->target_choice = -1;

    if (choice == UI_CHOICE_CANCEL) {
        create_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                            OP_STAGE_COMMAND);
        return;
    }
    if (choice == UI_CHOICE_OVERWRITE) {
        /* REPLACE changes nothing now: the aside commit swaps the old target
         * only after the last entry and a successful close (R16). */
        create_job_after_target(job);
        return;
    }
    if (choice == UI_CHOICE_SAVE_DUPLICATE) {
        if (!create_job_pick_copy_name(worker, job))
            return;
        create_job_after_target(job);
        return;
    }
    /* An answer that is not on the prompt's table confirms nothing. */
    create_job_prompt_target(worker, job);
}

static void create_job_note_file(CreateJob *job, uint64_t size,
                                 int size_known)
{
    job->total++;
    if (!size_known) {
        job->bytes_known = 0;
        return;
    }
    if (UINT64_MAX - job->bytes_total < size)
        job->bytes_total = UINT64_MAX;
    else
        job->bytes_total += size;
}

static int create_job_write_dir_entry(Worker *worker, CreateJob *job,
                                      const char *stored, const char *name)
{
    const char *reason = NULL;
    ArchiveWriteResult result = archive_writer_entry_begin(
        job->writer, stored, 1, 0, 1, &reason);
    if (result == ARCHIVE_WRITE_OK)
        result = archive_writer_entry_end(job->writer, &reason);
    if (result != ARCHIVE_WRITE_OK) {
        fmt_copy(job->entry_name, sizeof(job->entry_name), name);
        create_job_write_failed(worker, job, result);
        return 0;
    }
    job->attempted++;
    return 1;
}

static int create_job_push_dir(Worker *worker, CreateJob *job,
                               const char *source, const char *stored,
                               const char *name)
{
    if (job->depth >= WORKER_CREATE_DEPTH) {
        create_job_fail(worker, job, "FOLDER TOO DEEP", name, OP_CAUSE_APP,
                        OP_STAGE_PLAN);
        return 0;
    }
    CreateFrame *frame = &job->stack[job->depth];
    memset(frame, 0, sizeof(*frame));
    fmt_copy(frame->source, sizeof(frame->source), source);
    fmt_copy(frame->stored, sizeof(frame->stored), stored);
    job->depth++;
    return 1;
}

/* Begin one file entry. `index` is the selection index for a root (its begin
 * stat is the size baseline) and -1 for a child discovered by the walk. */
static void create_job_start_file(Worker *worker, CreateJob *job,
                                  const char *source, const char *stored,
                                  const char *leaf, int index)
{
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found = job->fs->stat(job->fs->ctx, source, &entry);
    if (found != FS_OK) {
        create_job_fail(worker, job, "UNREADABLE", leaf, OP_CAUSE_STORAGE,
                        OP_STAGE_DATA);
        return;
    }
    if (entry.type != FS_ENTRY_FILE) {
        /* A selected root's derived name was typed at begin, so a type change
         * would make that name a lie. A child was typed by the listing just
         * above, so this is only a late change or an unsupported node. */
        const char *reason = entry.type == FS_ENTRY_DIR ? "TYPE CHANGED"
                                                        : "UNSUPPORTED";
        create_job_fail(worker, job, reason, leaf,
                        index >= 0 ? OP_CAUSE_APP : OP_CAUSE_STORAGE,
                        OP_STAGE_DATA);
        return;
    }
    if (index >= 0) {
        /* R17: the root was stat'd at begin, before the target and password
         * questions. A change in between is still a change during the job and
         * would make the begin total a lie. */
        if (job->item_size_known[index] != entry.size_known ||
            (entry.size_known && entry.size != job->item_sizes[index])) {
            create_job_fail(worker, job, "SIZE CHANGED", leaf,
                            OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }
    }

    fmt_copy(job->file_source, sizeof(job->file_source), source);
    fmt_copy(job->entry_name, sizeof(job->entry_name), leaf);
    job->file_size = entry.size;
    job->file_size_known = entry.size_known;
    job->file_written = 0;

    const char *reason = NULL;
    ArchiveWriteResult result = archive_writer_entry_begin(
        job->writer, stored, 0, entry.size, entry.size_known, &reason);
    if (result != ARCHIVE_WRITE_OK) {
        create_job_write_failed(worker, job, result);
        return;
    }

    FsFile *file = NULL;
    found = job->fs->open(job->fs->ctx, source, FS_OPEN_READ, &file);
    if (found != FS_OK || file == NULL) {
        create_job_fail(worker, job,
                        found == FS_DENIED ? "DENIED" : "UNREADABLE", leaf,
                        OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }
    job->src = file;
}

static void create_job_finish_file(Worker *worker, CreateJob *job)
{
    if (job->src != NULL) {
        (void)job->fs->close(job->fs->ctx, job->src);
        job->src = NULL;
    }

    /* R17: a short or long read against the entry-time stat, or a size (or
     * type) that changed while the bytes streamed, fails the whole archive.
     * A same-size content change is invisible here because the Vita stat
     * reports no mtime (D48). */
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found = job->fs->stat(job->fs->ctx, job->file_source, &entry);
    const char *reason = "SIZE CHANGED";
    int changed = 0;
    if (found != FS_OK) {
        changed = 1;
    } else if (entry.type != FS_ENTRY_FILE) {
        changed = 1;
        reason = "TYPE CHANGED";
    } else if (job->file_size_known) {
        if (!entry.size_known || entry.size != job->file_size)
            changed = 1;
    } else if (entry.size_known && entry.size != job->file_written) {
        changed = 1;
    }
    if (job->file_size_known && job->file_written != job->file_size)
        changed = 1;
    if (changed) {
        create_job_fail(worker, job, reason, job->entry_name,
                        OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    const char *reason_text = NULL;
    ArchiveWriteResult result =
        archive_writer_entry_end(job->writer, &reason_text);
    if (result != ARCHIVE_WRITE_OK) {
        create_job_write_failed(worker, job, result);
        return;
    }
    job->attempted++;
    create_job_emit_progress(worker, job);
}

static void create_job_write_file_chunk(Worker *worker, CreateJob *job)
{
    size_t budget = WORKER_CREATE_BYTES_PER_STEP;
    while (budget > 0) {
        if (archive_job_cancelled(worker)) {
            create_job_terminal(worker, job, 0, 1, "CANCELLED",
                                OP_CAUSE_USER, OP_STAGE_COMMAND);
            return;
        }

        size_t cap = WORKER_CREATE_CHUNK_BYTES;
        if (cap > budget)
            cap = budget;
        if (job->file_size_known) {
            uint64_t left = job->file_size - job->file_written;
            if (left == 0) {
                /* The declared bytes are in. The re-stat inside the finish
                 * still catches a source that grew behind the declared size. */
                create_job_finish_file(worker, job);
                return;
            }
            if (left < cap)
                cap = (size_t)left;
        }

        size_t got = 0;
        FsResult read = job->fs->read(job->fs->ctx, job->src, job->chunk, cap,
                                      &got);
        if (read == FS_END) {
            create_job_finish_file(worker, job);
            return;
        }
        if (read != FS_OK || got == 0) {
            create_job_fail(worker, job, "UNREADABLE", job->entry_name,
                            OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }
        if (got > cap)
            got = cap;
        if (job->file_size_known && job->file_written + got > job->file_size) {
            create_job_fail(worker, job, "SIZE CHANGED", job->entry_name,
                            OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }

        const char *reason = NULL;
        ArchiveWriteResult result = archive_writer_data(job->writer,
                                                        job->chunk, got,
                                                        &reason);
        if (result != ARCHIVE_WRITE_OK) {
            create_job_write_failed(worker, job, result);
            return;
        }
        job->file_written += got;
        job->bytes_done += got;
        budget -= got;
    }
    create_job_emit_progress(worker, job);
}

/* Start the next selected root. A folder gets its own header before its first
 * child, so an empty folder is represented (R17). */
static void create_job_start_root(Worker *worker, CreateJob *job)
{
    int index = job->root_index;
    job->root_index++;
    const ArchiveSelectionItem *item = &job->items[index];
    const char *source = item->source;
    const char *leaf = last_name(source);

    ArchivePathResult screen = archive_path_screen(leaf, strlen(leaf));
    if (screen != ARCHIVE_PATH_OK) {
        create_job_fail(worker, job, archive_path_reason(screen), leaf,
                        OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }

    if (item->is_dir) {
        if (!create_job_write_dir_entry(worker, job, leaf, leaf))
            return;
        (void)create_job_push_dir(worker, job, source, leaf, leaf);
        return;
    }
    create_job_start_file(worker, job, source, leaf, leaf, index);
}

/* One folder frame per step: open its listing, then walk up to a bounded
 * number of rows. A file or folder start returns so a long file is written in
 * its own step slices. */
static void create_job_walk_frame(Worker *worker, CreateJob *job)
{
    CreateFrame *frame = &job->stack[job->depth - 1];
    if (frame->dir == NULL) {
        FsDir *dir = NULL;
        FsResult opened =
            job->fs->list_open(job->fs->ctx, frame->source, &dir);
        if (opened != FS_OK || dir == NULL) {
            create_job_fail(worker, job, "UNREADABLE",
                            last_name(frame->source), OP_CAUSE_STORAGE,
                            OP_STAGE_DATA);
            return;
        }
        frame->dir = dir;
        return;
    }

    for (int row = 0; row < WORKER_CREATE_LIST_PER_STEP; ++row) {
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        FsResult next =
            job->fs->list_next(job->fs->ctx, frame->dir, &entry);
        if (next == FS_END) {
            (void)job->fs->list_close(job->fs->ctx, frame->dir);
            frame->dir = NULL;
            job->depth--;
            memset(frame, 0, sizeof(*frame));
            return;
        }
        if (next != FS_OK) {
            (void)job->fs->list_close(job->fs->ctx, frame->dir);
            frame->dir = NULL;
            create_job_fail(worker, job, "UNREADABLE",
                            last_name(frame->source), OP_CAUSE_STORAGE,
                            OP_STAGE_DATA);
            return;
        }
        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0)
            continue;
        if (!path_name_is_safe(entry.name)) {
            create_job_fail(worker, job, "UNSAFE NAME", entry.name,
                            OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }

        Path child;
        if (path_join(frame->source, entry.name, &child) != PATH_OK) {
            create_job_fail(worker, job, "INVALID PATH", entry.name,
                            OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        if (strlen(frame->stored) + 1 + strlen(entry.name) >= PATH_MAX_LEN) {
            create_job_fail(worker, job, "PATH TOO LONG", entry.name,
                            OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        char stored[PATH_MAX_LEN];
        snprintf(stored, sizeof(stored), "%s/%s", frame->stored, entry.name);
        ArchivePathResult screen = archive_path_screen(stored, strlen(stored));
        if (screen != ARCHIVE_PATH_OK) {
            create_job_fail(worker, job, archive_path_reason(screen),
                            entry.name, OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }

        /* The listing row can be stale; stat decides the current type so the
         * archive never writes a file under a directory header (or reverse). */
        FsEntry current;
        memset(&current, 0, sizeof(current));
        FsResult found =
            job->fs->stat(job->fs->ctx, child.text, &current);
        if (found != FS_OK) {
            create_job_fail(worker, job, "UNREADABLE", entry.name,
                            OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }
        if (current.type == FS_ENTRY_DIR) {
            job->total++;
            if (!create_job_write_dir_entry(worker, job, stored, entry.name))
                return;
            (void)create_job_push_dir(worker, job, child.text, stored,
                                      entry.name);
            return;
        }
        if (current.type != FS_ENTRY_FILE) {
            create_job_fail(worker, job, "UNSUPPORTED", entry.name,
                            OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        create_job_note_file(job, current.size, current.size_known);
        create_job_start_file(worker, job, child.text, stored, entry.name, -1);
        return;
    }
}

static void create_job_preflight(Worker *worker, CreateJob *job)
{
    if (archive_job_cancelled(worker)) {
        create_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                            OP_STAGE_COMMAND);
        return;
    }

    uint64_t need = WORKER_CREATE_SPACE_MARGIN;
    for (int i = 0; i < job->item_count; ++i) {
        if (job->items[i].is_dir)
            continue;
        /* R20: the begin size can be stale after a password question; stat
         * the root again. An unknown size leaves the sum a lower bound. */
        FsEntry current;
        memset(&current, 0, sizeof(current));
        if (job->fs->stat(job->fs->ctx, job->items[i].source, &current) !=
                FS_OK ||
            current.type != FS_ENTRY_FILE || !current.size_known)
            continue;
        if (UINT64_MAX - need < current.size)
            need = UINT64_MAX;
        else
            need += current.size;
    }
    uint64_t free_bytes = 0;
    if (archive_job_free_bytes(worker, job->folder, &free_bytes) &&
        need > free_bytes) {
        char shortfall[32];
        fmt_size(shortfall, sizeof(shortfall), need - free_bytes, 1);
        char text[96];
        snprintf(text, sizeof(text), "NOT ENOUGH SPACE - %s SHORT", shortfall);
        create_job_fail(worker, job, text, NULL, OP_CAUSE_STORAGE,
                        OP_STAGE_PLAN);
        return;
    }

    FsResult opened = ftp_temp_open(job->fs, job->target, &job->temp);
    if (opened != FS_OK) {
        const char *reason = opened == FS_NO_SPACE
                                 ? "NO SPACE"
                                 : opened == FS_DENIED
                                       ? "DENIED"
                                       : opened == FS_INVALID ? "NAME IN USE"
                                                              : "STORAGE ERROR";
        create_job_fail(worker, job, reason, NULL, OP_CAUSE_STORAGE,
                        OP_STAGE_PLAN);
        return;
    }

    ArchiveSink sink;
    memset(&sink, 0, sizeof(sink));
    sink.ctx = job;
    sink.write = create_job_sink_write;
    const char *reason = NULL;
    ArchiveWriteResult result = archive_writer_open(
        &sink, job->passphrase, job->passphrase_len, &job->writer, &reason);
    if (result != ARCHIVE_WRITE_OK) {
        create_job_write_failed(worker, job, result);
        return;
    }

    job->stage = CREATE_STAGE_WRITE;
    create_job_emit_progress(worker, job);
}

static void create_job_write_step(Worker *worker, CreateJob *job)
{
    if (archive_job_cancelled(worker)) {
        create_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                            OP_STAGE_COMMAND);
        return;
    }
    if (job->src != NULL) {
        create_job_write_file_chunk(worker, job);
        return;
    }
    if (job->depth > 0) {
        create_job_walk_frame(worker, job);
        return;
    }
    if (job->root_index < job->item_count) {
        create_job_start_root(worker, job);
        return;
    }

    /* Last entry done. The close is the writer's proof; the commit is the
     * existing aside rule, so a failure leaves the old target (R18, R19). */
    job->entry_name[0] = '\0';
    ArchiveWriter *writer = job->writer;
    job->writer = NULL;
    const char *reason = NULL;
    ArchiveWriteResult closed = archive_writer_close(writer, &reason);
    if (closed != ARCHIVE_WRITE_OK) {
        create_job_write_failed(worker, job, closed);
        return;
    }

    FtpCommitStep step = FTP_COMMIT_OK;
    FsResult committed = ftp_temp_finish(job->fs, &job->temp, &step);
    if (committed != FS_OK) {
        const char *text = step == FTP_COMMIT_CLOSE ? "CLOSE FAILED"
                          : step == FTP_COMMIT_RENAME ? "COMMIT FAILED"
                                                      : "COMMIT FAILED";
        create_job_fail(worker, job, text, NULL, OP_CAUSE_STORAGE,
                        OP_STAGE_COMMIT);
        return;
    }

    if (job->passphrase != NULL) {
        worker_password_remember(worker, job->target, job->passphrase,
                                 job->passphrase_len);
    } else {
        /* R24: an unprotected archive replaced over a previously protected
         * one must not leave the old value behind for the next open. */
        worker_password_clear(worker, job->target);
    }
    char detail[64];
    snprintf(detail, sizeof(detail), "COMPRESSED %d OF %d", job->attempted,
             job->total);
    create_job_terminal(worker, job, 1, 0, detail, OP_CAUSE_APP,
                        OP_STAGE_COMMIT);
}

static void create_job_pump(Worker *worker)
{
    if (worker == NULL || worker->create_job == NULL)
        return;
    if (worker->local_lane.kind != LOCAL_JOB_COMPRESS ||
        worker->local_lane.owner.job != worker->create_job)
        return;

    CreateJob *job = worker->create_job;
    switch (job->stage) {
    case CREATE_STAGE_TARGET:
        if (archive_job_cancelled(worker))
            create_job_terminal(worker, job, 0, 1, "CANCELLED",
                                OP_CAUSE_USER, OP_STAGE_COMMAND);
        break;
    case CREATE_STAGE_TARGET_ANSWER:
        create_job_apply_target(worker, job);
        break;
    case CREATE_STAGE_PREFLIGHT:
        create_job_preflight(worker, job);
        break;
    case CREATE_STAGE_WRITE:
        create_job_write_step(worker, job);
        break;
    case CREATE_STAGE_TERMINAL:
        break;
    }
}

int worker_archive_compress_begin(Worker *worker,
                                  const ArchiveCompressRequest *request)
{
    if (worker == NULL || request == NULL)
        return 0;
    UiPane pane = ui_pane_is_local(request->pane) ? request->pane
                                                  : UI_PANE_LOCAL;
    if (!ui_pane_is_local(request->pane)) {
        /* R13: COMPRESS is not offered on a remote pane; a caller that asks
         * anyway is refused before it reads a remote namespace. */
        emit_error(worker, request->pane, "DOWNLOAD FIRST", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (worker->pending.valid || local_lane_busy(worker)) {
        emit_error(worker, pane, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (request->source_count <= 0 || request->sources == NULL) {
        emit_error(worker, pane, "NOTHING SELECTED", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (request->source_count > WORKER_CREATE_SOURCES_MAX) {
        emit_error(worker, pane, "TOO MANY ITEMS", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (request->passphrase != NULL &&
        request->passphrase_len > WORKER_PASSWORD_MAX) {
        emit_error(worker, pane, "PASSWORD TOO LONG", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (request->passphrase != NULL &&
        memchr(request->passphrase, '\0', request->passphrase_len) != NULL) {
        emit_error(worker, pane, "INVALID PASSWORD", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (request->pane_folder == NULL || request->pane_folder[0] == '\0' ||
        strcmp(request->pane_folder, "*") == 0) {
        emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }

    Path folder;
    if (path_canonicalize(request->pane_folder, &folder) != PATH_OK) {
        emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    Volume volume;
    if (path_volume(folder.text, &volume) &&
        path_volume_is_read_only(volume)) {
        /* R20: a read-only volume refuses before any temp exists. */
        emit_error(worker, pane, "READ ONLY", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    CreateJob *job = calloc(1, sizeof(*job));
    if (job == NULL) {
        emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    job->fs = worker->ports.fs;
    job->pane = pane;
    job->start_ms = now_ms(worker);
    job->target_choice = -1;
    job->bytes_known = 1;
    fmt_copy(job->folder, sizeof(job->folder), folder.text);

    job->item_count = request->source_count;
    job->items = calloc((size_t)job->item_count, sizeof(*job->items));
    job->source_paths =
        malloc((size_t)job->item_count * PATH_MAX_LEN);
    job->item_sizes =
        calloc((size_t)job->item_count, sizeof(*job->item_sizes));
    job->item_size_known =
        calloc((size_t)job->item_count, sizeof(*job->item_size_known));
    job->chunk = malloc(WORKER_CREATE_CHUNK_BYTES);
    if (job->items == NULL || job->source_paths == NULL ||
        job->item_sizes == NULL || job->item_size_known == NULL ||
        job->chunk == NULL) {
        create_job_free(worker, job);
        emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }

    if (request->passphrase != NULL && request->passphrase_len > 0) {
        job->passphrase = malloc(request->passphrase_len + 1);
        if (job->passphrase == NULL) {
            create_job_free(worker, job);
            emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
        memcpy(job->passphrase, request->passphrase, request->passphrase_len);
        job->passphrase[request->passphrase_len] = '\0';
        job->passphrase_len = request->passphrase_len;
    }

    /* R13/R15: every source is a direct child of the pane folder and the
     * target must not land inside a selected folder. The inside check comes
     * first because a source that is the pane's ancestor makes the derived
     * target a child of that source, which is the more specific refusal. */
    for (int i = 0; i < job->item_count; ++i) {
        const char *raw = request->sources[i];
        if (raw == NULL || raw[0] == '\0') {
            create_job_free(worker, job);
            emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
        Path source;
        if (path_canonicalize(raw, &source) != PATH_OK) {
            create_job_free(worker, job);
            emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
        FsEntry entry;
        memset(&entry, 0, sizeof(entry));
        FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx,
                                                source.text, &entry);
        if (found != FS_OK) {
            char reason[32];
            fmt_copy(reason, sizeof(reason),
                     found == FS_NOT_FOUND ? "NOT FOUND" : "UNREADABLE");
            create_job_free(worker, job);
            char detail[160];
            snprintf(detail, sizeof(detail), "%s %.*s", reason,
                     CREATE_DETAIL_NAME_MAX, last_name(source.text));
            emit_error(worker, pane, detail, OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
        if (entry.type != FS_ENTRY_FILE && entry.type != FS_ENTRY_DIR) {
            create_job_free(worker, job);
            char detail[160];
            snprintf(detail, sizeof(detail), "UNSUPPORTED %.*s",
                     CREATE_DETAIL_NAME_MAX, last_name(source.text));
            emit_error(worker, pane, detail, OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
        /* R13: the row for a volume in the ALL DRIVES root is not a selection;
         * it is the volume itself. */
        if (path_is_volume_root(source.text)) {
            create_job_free(worker, job);
            char detail[160];
            snprintf(detail, sizeof(detail), "SAME FOLDER ONLY %.*s",
                     CREATE_DETAIL_NAME_MAX, last_name(source.text));
            emit_error(worker, pane, detail, OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
        if (entry.type == FS_ENTRY_DIR &&
            (path_ci_equal(source.text, folder.text) ||
             path_is_ancestor(source.text, folder.text))) {
            create_job_free(worker, job);
            emit_error(worker, pane, "TARGET INSIDE SELECTION", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
        if (!source_in_folder(source.text, folder.text)) {
            create_job_free(worker, job);
            char detail[160];
            snprintf(detail, sizeof(detail), "SAME FOLDER ONLY %.*s",
                     CREATE_DETAIL_NAME_MAX, last_name(source.text));
            emit_error(worker, pane, detail, OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }
        for (int j = 0; j < i; ++j) {
            if (path_ci_equal(job->source_paths[j], source.text)) {
                create_job_free(worker, job);
                emit_error(worker, pane, "DUPLICATE ENTRY", OP_CAUSE_APP,
                           OP_STAGE_PLAN);
                return 0;
            }
        }
        const char *leaf = last_name(source.text);
        ArchivePathResult screen = archive_path_screen(leaf, strlen(leaf));
        if (screen != ARCHIVE_PATH_OK) {
            create_job_free(worker, job);
            char detail[160];
            snprintf(detail, sizeof(detail), "%s %s",
                     archive_path_reason(screen), leaf);
            emit_error(worker, pane, detail, OP_CAUSE_APP, OP_STAGE_PLAN);
            return 0;
        }

        fmt_copy(job->source_paths[i], PATH_MAX_LEN, source.text);
        job->items[i].source = job->source_paths[i];
        job->items[i].is_dir = entry.type == FS_ENTRY_DIR;
        job->item_sizes[i] = entry.size;
        job->item_size_known[i] = entry.size_known;
    }

    Path target;
    ArchiveCreateResult created = archive_creation_target(
        folder.text, job->items, job->item_count, &target);
    if (created != ARCHIVE_CREATE_OK) {
        create_job_free(worker, job);
        emit_error(worker, pane, archive_create_reason(created),
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    fmt_copy(job->target, sizeof(job->target), target.text);

    if (!worker_local_begin(worker, LOCAL_JOB_COMPRESS, job)) {
        create_job_free(worker, job);
        emit_error(worker, pane, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }

    char blocker[PATH_MAX_LEN];
    for (int i = 0; i < job->item_count; ++i) {
        if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_LOCAL,
                                RESERVE_READ_TREE, job->items[i].source,
                                blocker, sizeof(blocker))) {
            log_detail(worker, LOGEV_LOG, "compress source held");
            worker_local_end(worker);
            create_job_free(worker, job);
            emit_error(worker, pane, "PATH IN USE", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
    }
    if (!reserve_claim_target(worker->reserve, RESERVE_LANE_LOCAL,
                              job->target, blocker, sizeof(blocker))) {
        log_detail(worker, LOGEV_LOG, "compress target held");
        worker_local_end(worker);
        create_job_free(worker, job);
        emit_error(worker, pane, "PATH IN USE", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    FsEntry existing;
    memset(&existing, 0, sizeof(existing));
    FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx,
                                            job->target, &existing);
    if (found == FS_OK && existing.type != FS_ENTRY_FILE) {
        /* R16: a directory is never replaced by a file. */
        worker_local_end(worker);
        create_job_free(worker, job);
        emit_error(worker, pane, "NAME IN USE", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (found != FS_OK && found != FS_NOT_FOUND) {
        worker_local_end(worker);
        create_job_free(worker, job);
        emit_error(worker, pane, "STORAGE ERROR", OP_CAUSE_STORAGE,
                   OP_STAGE_PLAN);
        return 0;
    }
    int target_exists = found == FS_OK;
    if (!target_exists) {
        /* A lone aside is a target the temp-open recovery will restore; the
         * commit would then replace it without ever asking. Treat the aside
         * as the existing target here so REPLACE is an explicit answer and
         * KEEP BOTH/CANCEL leave it alone (R16). */
        char aside[PATH_MAX_LEN];
        if (path_sidecar_path(aside, sizeof(aside), job->target,
                              PATH_SIDECAR_ASIDE)) {
            memset(&existing, 0, sizeof(existing));
            target_exists =
                worker->ports.fs->stat(worker->ports.fs->ctx, aside,
                                       &existing) == FS_OK;
        }
    }

    job->total = job->item_count;
    for (int i = 0; i < job->item_count; ++i) {
        if (job->items[i].is_dir)
            continue;
        if (job->item_size_known[i]) {
            if (UINT64_MAX - job->bytes_total < job->item_sizes[i])
                job->bytes_total = UINT64_MAX;
            else
                job->bytes_total += job->item_sizes[i];
        } else {
            job->bytes_known = 0;
        }
    }
    worker->create_job = job;

    HandoffEvent started;
    event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
    started.direction = XFER_DIR_LOCAL_COMPRESS;
    started.direction_known = 1;
    started.ok = 1;
    started.item_total = job->total;
    started.total = job->bytes_total;
    started.total_known = job->bytes_known;
    fmt_copy(started.detail, sizeof(started.detail), last_name(job->target));
    fmt_copy(started.path, sizeof(started.path), job->target);
    emit(worker, &started);

    if (target_exists)
        create_job_prompt_target(worker, job);
    else
        job->stage = CREATE_STAGE_PREFLIGHT;
    return 1;
}

/* --- install job (U5) ---------------------------------------------------- */

/*
 * One install or a marked batch runs as a second heap job on the worker. It
 * mirrors the extraction job's bounded scan and chunked write, but has its own
 * stage machine: scan and validate, extract into the private staging tree,
 * synthesize the package header, hand the tree to the asynchronous promoter,
 * then clean up. The promoter is polled from this pump, so the server and the
 * network lane keep stepping while the package utility runs.
 *
 * The confirmation snapshot is the caller's; the job re-reads every package
 * and refuses a source the user did not confirm (PACKAGE CHANGED). A batch is
 * one job that loops the confirmed paths, counts each outcome, keeps going
 * after a package failure, and runs a self-update last (R38-R43).
 */
#define WORKER_INSTALL_ENTRIES_MAX 4096
#define WORKER_INSTALL_SCAN_PER_STEP 64
#define WORKER_INSTALL_CHUNK_BYTES (8u * 1024u)
#define WORKER_INSTALL_BYTES_PER_STEP (64u * 1024u)
#define WORKER_INSTALL_SFO_MAX (64u * 1024u)
#define WORKER_INSTALL_EBOOT_BYTES 0x88u
/* The mid-extraction space recheck interval (R23). */
#define WORKER_INSTALL_SPACE_CHECK_BYTES (4u * 1024u * 1024u)
#define WORKER_INSTALL_SPACE_MARGIN (1u * 1024u * 1024u)

typedef enum {
    INSTALL_STAGE_OPEN = 0,
    INSTALL_STAGE_EXTRACT,
    INSTALL_STAGE_HEADER,
    INSTALL_STAGE_PROMOTE,
    INSTALL_STAGE_CLEANUP
} InstallStage;

typedef struct InstallIo InstallIo;

typedef struct {
    InstallInfo info;
    ArchiveScanEntry *entries;
    char (*paths)[PATH_MAX_LEN];
    int entry_count;
    SfoInfo sfo;
    unsigned char *sfo_bytes;
    size_t sfo_len;
    unsigned char eboot[WORKER_INSTALL_EBOOT_BYTES];
    size_t eboot_len;
    char detail[160];
} InstallPreflight;

struct InstallJob {
    InstallStage stage;
    FsPort *fs;
    UiPane pane;
    unsigned batch_id;
    int batch;
    int count;
    int index;
    int installed;
    int failed;
    int cancelled;
    int terminal;
    int restart;
    int current_updated;
    uint64_t start_ms;
    uint64_t next_space_check;
    char detail[160];

    char paths[INSTALL_BATCH_MAX][PATH_MAX_LEN];
    InstallInfo confirmed[INSTALL_BATCH_MAX];

    InstallPreflight pre;
    char current_title_id[16];
    char current_version[16];
    FsFile *src;
    uint64_t src_size;
    InstallIo *src_io;
    ArchiveScan *scan;
    int scan_open;
    FsFile *dst;
    char dst_path[PATH_MAX_LEN];
    int in_entry;
    unsigned char *chunk;
    char target[PATH_MAX_LEN];
    int target_set;
    int item_ok;
    OpCause item_cause;
    OpStage item_stage;

    uint64_t bytes_done;
    uint64_t bytes_total;
    int bytes_known;
    uint64_t last_progress_ms;
    uint64_t last_progress_bytes;
    int last_progress_stage;
    char last_dir[PATH_MAX_LEN];
};

static void install_preflight_release_scan(InstallPreflight *pre)
{
    if (pre == NULL)
        return;
    free(pre->entries);
    free(pre->paths);
    free(pre->sfo_bytes);
    pre->entries = NULL;
    pre->paths = NULL;
    pre->sfo_bytes = NULL;
    pre->entry_count = 0;
    pre->sfo_len = 0;
}

static void install_preflight_free(InstallPreflight *pre)
{
    if (pre == NULL)
        return;
    char detail[sizeof(pre->detail)];
    fmt_copy(detail, sizeof(detail), pre->detail);
    install_preflight_release_scan(pre);
    memset(pre, 0, sizeof(*pre));
    fmt_copy(pre->detail, sizeof(pre->detail), detail);
}

static int install_path_is(const char *path, size_t len, const char *wanted)
{
    size_t n = strlen(wanted);
    if (len != n)
        return 0;
    for (size_t i = 0; i < len; ++i)
        if (lower_char(path[i]) != lower_char(wanted[i]))
            return 0;
    return 1;
}

static ArchiveEntryKind install_entry_kind(ArchiveStreamKind kind)
{
    switch (kind) {
    case ARCHIVE_STREAM_FILE:
        return ARCHIVE_ENTRY_FILE;
    case ARCHIVE_STREAM_DIR:
        return ARCHIVE_ENTRY_DIR;
    case ARCHIVE_STREAM_LINK:
        return ARCHIVE_ENTRY_LINK;
    default:
        return ARCHIVE_ENTRY_OTHER;
    }
}

static int install_read_prefix(ArchiveScan *scan, unsigned char *buf,
                               size_t cap, size_t *got)
{
    size_t used = 0;
    for (;;) {
        size_t chunk = 0;
        const char *reason = NULL;
        ArchiveResult result =
            archive_scan_read(scan, buf + used, cap - used, &chunk, &reason);
        if (result != ARCHIVE_OK)
            return result == ARCHIVE_PASSWORD_REQUIRED ||
                   result == ARCHIVE_PASSWORD_WRONG ||
                   result == ARCHIVE_ENCRYPTION_UNSUPPORTED
                       ? -2
                       : -1;
        if (chunk == 0)
            break;
        used += chunk;
        if (used == cap)
            break;
    }
    *got = used;
    return 1;
}

static int install_read_all(ArchiveScan *scan, unsigned char *buf, size_t cap,
                            size_t *got, int *too_large)
{
    size_t used = 0;
    *too_large = 0;
    for (;;) {
        size_t chunk = 0;
        const char *reason = NULL;
        if (used == cap) {
            unsigned char probe;
            ArchiveResult extra =
                archive_scan_read(scan, &probe, 1, &chunk, &reason);
            if (extra != ARCHIVE_OK) {
                if (extra == ARCHIVE_PASSWORD_REQUIRED ||
                    extra == ARCHIVE_PASSWORD_WRONG ||
                    extra == ARCHIVE_ENCRYPTION_UNSUPPORTED)
                    return -2;
                return -1;
            }
            if (chunk != 0) {
                *too_large = 1;
                return 0;
            }
            break;
        }
        ArchiveResult result = archive_scan_read(
            scan, buf + used, cap - used, &chunk, &reason);
        if (result != ARCHIVE_OK) {
            if (result == ARCHIVE_PASSWORD_REQUIRED ||
                result == ARCHIVE_PASSWORD_WRONG ||
                result == ARCHIVE_ENCRYPTION_UNSUPPORTED)
                return -2;
            return -1;
        }
        if (chunk == 0)
            break;
        used += chunk;
    }
    *got = used;
    return 1;
}

static int install_sha1_file(Worker *worker, const char *path,
                             unsigned char out[20])
{
    FsFile *file = NULL;
    if (worker->ports.fs->open(worker->ports.fs->ctx, path, FS_OPEN_READ,
                               &file) != FS_OK ||
        file == NULL)
        return 0;

    unsigned char chunk[WORKER_INSTALL_CHUNK_BYTES];
    Sha1 ctx;
    sha1_init(&ctx);
    for (;;) {
        size_t got = 0;
        FsResult result =
            worker->ports.fs->read(worker->ports.fs->ctx, file, chunk,
                                   sizeof(chunk), &got);
        if (result == FS_END)
            break;
        if (result != FS_OK || got == 0) {
            if (result == FS_OK) {
                worker->ports.fs->close(worker->ports.fs->ctx, file);
                return 0;
            }
            worker->ports.fs->close(worker->ports.fs->ctx, file);
            return 0;
        }
        sha1_update(&ctx, chunk, got);
    }
    worker->ports.fs->close(worker->ports.fs->ctx, file);
    sha1_final(&ctx, out);
    return 1;
}

static size_t install_read_installed_sfo(Worker *worker, const char *title_id,
                                         unsigned char **out)
{
    *out = NULL;
    if (title_id == NULL || title_id[0] == '\0')
        return 0;

    Path app;
    Path path;
    if (path_join("ux0:app", title_id, &app) != PATH_OK ||
        path_join(app.text, "sce_sys/param.sfo", &path) != PATH_OK)
        return 0;

    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    if (worker->ports.fs->stat(worker->ports.fs->ctx, path.text, &entry) !=
            FS_OK ||
        entry.type != FS_ENTRY_FILE)
        return 0;

    size_t cap = WORKER_INSTALL_SFO_MAX;
    unsigned char *buf = malloc(cap);
    if (buf == NULL)
        return 0;

    FsFile *file = NULL;
    if (worker->ports.fs->open(worker->ports.fs->ctx, path.text, FS_OPEN_READ,
                               &file) != FS_OK ||
        file == NULL) {
        free(buf);
        return 0;
    }

    size_t used = 0;
    for (;;) {
        if (used == cap) {
            /* The installed metadata is unreadable rather than absent: one
             * sentinel byte makes the version unknown while the state stays
             * UPDATE. */
            used = 1;
            break;
        }
        size_t got = 0;
        if (worker->ports.fs->read(worker->ports.fs->ctx, file, buf + used,
                                   cap - used, &got) != FS_OK ||
            got == 0)
            break;
        used += got;
    }
    worker->ports.fs->close(worker->ports.fs->ctx, file);
    if (used == 0)
        buf[0] = 0;
    *out = buf;
    return used > 0 ? used : 1;
}

struct InstallIo {
    Worker *worker;
    FsFile *file;
};

static int install_io_read_at(void *ctx, uint64_t offset, void *buf,
                              size_t cap, size_t *got)
{
    InstallIo *io = ctx;
    if (io == NULL || io->worker == NULL || io->file == NULL || got == NULL)
        return -1;
    *got = 0;
    FsResult result = io->worker->ports.fs->read_at(
        io->worker->ports.fs->ctx, io->file, offset, buf, cap, got);
    return result == FS_OK || result == FS_END ? 0 : -1;
}

static int install_preflight_read(Worker *worker, const char *path,
                                  InstallPreflight *pre)
{
    memset(pre, 0, sizeof(*pre));

    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    if (worker->ports.fs->stat(worker->ports.fs->ctx, path, &entry) != FS_OK ||
        entry.type != FS_ENTRY_FILE || !entry.size_known || entry.size == 0) {
        fmt_copy(pre->detail, sizeof(pre->detail), "NOT A VPK");
        return 0;
    }

    pre->entries = calloc(WORKER_INSTALL_ENTRIES_MAX, sizeof(*pre->entries));
    pre->paths = malloc((size_t)WORKER_INSTALL_ENTRIES_MAX * PATH_MAX_LEN);
    pre->sfo_bytes = malloc(WORKER_INSTALL_SFO_MAX);
    if (pre->entries == NULL || pre->paths == NULL || pre->sfo_bytes == NULL) {
        install_preflight_free(pre);
        fmt_copy(pre->detail, sizeof(pre->detail), "OUT OF MEMORY");
        return 0;
    }

    FsFile *file = NULL;
    if (worker->ports.fs->open(worker->ports.fs->ctx, path, FS_OPEN_READ,
                               &file) != FS_OK ||
        file == NULL) {
        install_preflight_free(pre);
        fmt_copy(pre->detail, sizeof(pre->detail),
                 install_check_text(INSTALL_NOT_ARCHIVE));
        return 0;
    }

    InstallIo install_io = {worker, file};
    ArchiveIo io;
    memset(&io, 0, sizeof(io));
    io.ctx = &install_io;
    io.size = entry.size;
    io.read_at = install_io_read_at;

    ArchiveScan *scan = NULL;
    const char *reason = NULL;
    ArchiveResult opened = archive_scan_open(&io, NULL, NULL, &scan, &reason);
    if (opened != ARCHIVE_OK) {
        worker->ports.fs->close(worker->ports.fs->ctx, file);
        install_preflight_free(pre);
        fmt_copy(pre->detail, sizeof(pre->detail),
                 opened == ARCHIVE_ENCRYPTION_UNSUPPORTED
                     ? install_check_text(INSTALL_ENCRYPTED)
                     : (reason != NULL ? reason
                                       : install_check_text(
                                             INSTALL_NOT_ARCHIVE)));
        return 0;
    }

    int result = 0;
    int encrypted = 0;
    int bad_path = 0;
    int sfo_seen = 0;
    int eboot_seen = 0;
    const char *failed = NULL;

    while (pre->entry_count < WORKER_INSTALL_ENTRIES_MAX) {
        ArchiveStreamEntry stream;
        ArchiveResult next = archive_scan_next(scan, &stream, &reason);
        if (next == ARCHIVE_END)
            break;
        if (next != ARCHIVE_OK) {
            failed = (next == ARCHIVE_PASSWORD_REQUIRED ||
                      next == ARCHIVE_PASSWORD_WRONG ||
                      next == ARCHIVE_ENCRYPTION_UNSUPPORTED)
                         ? "ENCRYPTED VPK"
                         : "NOT A READABLE VPK";
            goto done;
        }

        int index = pre->entry_count;
        ArchiveScanEntry *record = &pre->entries[index];
        char *copy = pre->paths[index];
        size_t copy_len = stream.path_len < PATH_MAX_LEN ? stream.path_len
                                                         : PATH_MAX_LEN - 1;
        memcpy(copy, stream.path, copy_len);
        copy[copy_len] = '\0';
        record->path = copy;
        record->path_len = copy_len;
        if (stream.path_len >= PATH_MAX_LEN)
            bad_path = 1;
        record->kind = install_entry_kind(stream.kind);
        record->size = stream.size;
        record->size_known = stream.size_known;
        record->encrypted = stream.encrypted;
        pre->entry_count++;
        if (stream.encrypted)
            encrypted = 1;
        if (stream.path_len >= PATH_MAX_LEN)
            bad_path = 1;

            if (install_path_is(stream.path, stream.path_len,
                            INSTALL_SFO_PATH)) {
            size_t got = 0;
            int too_large = 0;
            int read = install_read_all(scan, pre->sfo_bytes,
                                        WORKER_INSTALL_SFO_MAX, &got,
                                        &too_large);
            if (read == -2) {
                failed = install_check_text(INSTALL_ENCRYPTED);
                goto done;
            }
            if (read != 1 || too_large) {
                failed = install_check_text(INSTALL_BAD_SFO);
                goto done;
            }
            pre->sfo_len = got;
            sfo_seen = 1;
        } else if (install_path_is(stream.path, stream.path_len,
                                   INSTALL_EBOOT_PATH)) {
            size_t got = 0;
            int read = install_read_prefix(scan, pre->eboot,
                                           sizeof(pre->eboot), &got);
            if (read == -2) {
                failed = install_check_text(INSTALL_ENCRYPTED);
                goto done;
            }
            if (read != 1) {
                failed = install_check_text(INSTALL_BAD_EBOOT);
                goto done;
            }
            pre->eboot_len = got;
            eboot_seen = 1;
        }
    }

    if (pre->entry_count >= WORKER_INSTALL_ENTRIES_MAX) {
        failed = "TOO MANY ENTRIES";
        goto done;
    }
    if (encrypted) {
        failed = install_check_text(INSTALL_ENCRYPTED);
        goto done;
    }
    if (!sfo_seen) {
        failed = install_check_text(INSTALL_NO_SFO);
        goto done;
    }
    if (!eboot_seen) {
        failed = install_check_text(INSTALL_NO_EBOOT);
        goto done;
    }

    if (path_is_ancestor(STORE_INSTALL_DIR, path) ||
        path_ci_equal(STORE_INSTALL_DIR, path)) {
        failed = "STAGING SOURCE";
        goto done;
    }
    if (sfo_parse(pre->sfo_bytes, pre->sfo_len, &pre->sfo, NULL) != SFO_OK) {
        failed = install_check_text(INSTALL_BAD_SFO);
        goto done;
    }

    /* Validate the metadata before any path is built from TITLE_ID: the
     * installed-SFO read names `ux0:app/<TITLE_ID>`, and a hostile title id
     * must never reach the filesystem adapter. */
    InstallView view;
    memset(&view, 0, sizeof(view));
    view.source_path = path;
    view.entries = pre->entries;
    view.entry_count = pre->entry_count;
    view.archive_readable = 1;
    view.sfo = pre->sfo_bytes;
    view.sfo_len = pre->sfo_len;
    view.eboot = pre->eboot;
    view.eboot_len = pre->eboot_len;
    view.source_size = entry.size;
    view.source_size_known = entry.size_known;
    view.source_mtime = entry.mtime;
    view.source_mtime_known = entry.mtime_known;
    InstallCheck check = install_validate(&view, &pre->info);
    if (check != INSTALL_OK) {
        failed = install_check_text(check);
        goto done;
    }

    unsigned char *installed = NULL;
    size_t installed_len =
        install_read_installed_sfo(worker, pre->sfo.title_id, &installed);

    unsigned char sha1[20];
    if (!install_sha1_file(worker, path, sha1)) {
        free(installed);
        failed = "SOURCE HASH FAILED";
        goto done;
    }

    view.installed_sfo = installed;
    view.installed_sfo_len = installed_len;
    view.sha1 = sha1;
    check = install_validate(&view, &pre->info);
    free(installed);
    if (check != INSTALL_OK) {
        failed = install_check_text(check);
        goto done;
    }

    /* The extraction writes every stored path below the staging leaf. A path
     * the archive screen refuses is a package defect, not a skipped row: a
     * missing file would produce a broken install. */
    for (int i = 0; i < pre->entry_count; ++i) {
        ArchiveScanEntry *record = &pre->entries[i];
        if (record->kind != ARCHIVE_ENTRY_FILE &&
            record->kind != ARCHIVE_ENTRY_DIR) {
            bad_path = 1;
            break;
        }
        if (record->path_len >= PATH_MAX_LEN ||
            archive_path_screen(record->path, record->path_len) !=
            ARCHIVE_PATH_OK) {
            bad_path = 1;
            break;
        }
    }
    if (bad_path) {
        failed = "UNSAFE PACKAGE PATH";
        goto done;
    }
    uint64_t free_bytes = 0;
    uint64_t required = 0;
    int free_known =
        archive_job_free_bytes(worker, STORE_INSTALL_DIR, &free_bytes);
    if (!install_space_fits(&pre->info, free_bytes, free_known, &required)) {
        char need[32];
        char free_text[32];
        fmt_size(need, sizeof(need), required, 1);
        fmt_size(free_text, sizeof(free_text), free_bytes, 1);
        static char space[96];
        snprintf(space, sizeof(space), "NOT ENOUGH SPACE - %s NEEDED, %s FREE",
                 need, free_text);
        failed = space;
        goto done;
    }

    FsEntry ux;
    memset(&ux, 0, sizeof(ux));
    if (worker->ports.fs->stat(worker->ports.fs->ctx, "ux0:", &ux) != FS_OK ||
        ux.type != FS_ENTRY_DIR) {
        failed = "STAGING UNAVAILABLE";
        goto done;
    }

    result = 1;

done:
    archive_scan_close(scan);
    worker->ports.fs->close(worker->ports.fs->ctx, file);
    if (!result)
        fmt_copy(pre->detail, sizeof(pre->detail),
                 failed != NULL ? failed : "INSTALL REFUSED");
    return result;
}


int worker_install_preflight(Worker *worker, const char *path, InstallInfo *out,
                             char *reason, size_t cap)
{
    if (worker == NULL || path == NULL || out == NULL)
        return 0;
    if (reason != NULL && cap > 0)
        reason[0] = '\0';

    InstallPreflight pre;
    /* install_preflight_read owns the scan io shim; the wrapper is split so
     * the job can keep the preflight's entries for extraction. */
    if (!install_preflight_read(worker, path, &pre)) {
        if (reason != NULL && cap > 0)
            fmt_copy(reason, cap, pre.detail);
        install_preflight_free(&pre);
        return 0;
    }
    *out = pre.info;
    install_preflight_free(&pre);
    return 1;
}

static void install_job_emit_started(Worker *worker, InstallJob *job)
{
    HandoffEvent started;
    event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
    started.direction = XFER_DIR_LOCAL_INSTALL;
    started.direction_known = 1;
    started.ok = 1;
    started.item_index = job->index + 1;
    started.item_total = job->count;
    fmt_copy(started.detail, sizeof(started.detail),
             last_name(job->paths[job->index]));
    fmt_copy(started.path, sizeof(started.path), job->paths[job->index]);
    emit(worker, &started);
}

static void install_job_emit_progress(Worker *worker, InstallJob *job)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PROGRESS);
    event.direction = XFER_DIR_LOCAL_INSTALL;
    event.direction_known = 1;
    event.bytes = job->bytes_done;
    event.total = job->bytes_total;
    event.total_known = job->bytes_known;
    event.item_index = job->index + 1;
    event.item_total = job->count;
    uint64_t now = now_ms(worker);
    /* The extraction step can run on a directory-only slice; a repeated
     * sample changes nothing. The promote poll is capped to four a second. */
    if (job->stage == INSTALL_STAGE_PROMOTE) {
        if (job->last_progress_stage == (int)job->stage &&
            now - job->last_progress_ms < 250)
            return;
    } else if (job->last_progress_stage == (int)job->stage &&
               job->last_progress_bytes == job->bytes_done) {
        return;
    }
    uint64_t elapsed = now - job->start_ms;
    event.elapsed_ms = elapsed;
    event.elapsed_known = elapsed > 0;
    fmt_copy(event.path, sizeof(event.path), job->paths[job->index]);
    if (job->stage == INSTALL_STAGE_PROMOTE) {
        event.total_known = 0;
        event.phase = XFER_PHASE_VERIFY;
        event.phase_known = 1;
    }
    job->last_progress_ms = now;
    job->last_progress_bytes = job->bytes_done;
    job->last_progress_stage = (int)job->stage;
    emit(worker, &event);
}

static void install_job_free(Worker *worker, InstallJob *job)
{
    if (job == NULL)
        return;
    if (job->dst != NULL)
        job->fs->close(job->fs->ctx, job->dst);
    free(job->src_io);
    if (job->scan_open && job->scan != NULL)
        archive_scan_close(job->scan);
    if (job->src != NULL)
        job->fs->close(job->fs->ctx, job->src);
    install_preflight_free(&job->pre);
    if (job->target_set)
        path_clear_install_target();
    free(job->chunk);
    if (worker != NULL && worker->install_job == job)
        worker->install_job = NULL;
    memset(job, 0, sizeof(*job));
    free(job);
}

static void install_job_terminal(Worker *worker, InstallJob *job, int ok,
                                 int cancelled, const char *detail,
                                 OpCause cause, OpStage stage)
{
    if (job == NULL || job->terminal)
        return;
    job->terminal = 1;

    char text[160];
    if (cancelled) {
        if (job->batch)
            snprintf(text, sizeof(text), "%d INSTALLED, %d FAILED, CANCELLED",
                     job->installed, job->failed);
        else
            snprintf(text, sizeof(text), "CANCELLED");
    } else if (job->batch) {
        snprintf(text, sizeof(text), "%d INSTALLED, %d FAILED",
                 job->installed, job->failed);
    } else if (ok) {
        snprintf(text, sizeof(text), "%s",
                 job->current_updated ? "UPDATED" : "INSTALLED");
    } else {
        snprintf(text, sizeof(text), "%s",
                 detail != NULL && detail[0] != '\0' ? detail : "FAILED");
    }

    HandoffEvent done;
    event_init(&done, cancelled ? HANDOFF_EVT_TRANSFER_CANCELLED
                                : HANDOFF_EVT_TRANSFER_DONE);
    /* R40: a batch that installed some packages is a partial success, not a
     * total failure; the word stays INSTALLED and the counts name the rest. */
    done.ok = (ok && !cancelled) ||
              (job->batch && !cancelled && job->installed > 0);
    done.direction = XFER_DIR_LOCAL_INSTALL;
    done.direction_known = 1;
    done.cause = cause;
    done.stage = stage;
    done.item_index = job->index + 1;
    done.item_total = job->count;
    done.batch_id = job->batch_id;
    done.bytes = job->bytes_done;
    done.total = job->bytes_total;
    done.total_known = job->bytes_known;
    done.batch_failed = job->failed;
    done.batch_cancelled = cancelled ? 1 : 0;
    done.notice = job->restart;
    done.value = job->current_updated ? 1 : 0;
    uint64_t elapsed = now_ms(worker) - job->start_ms;
    done.elapsed_ms = elapsed;
    done.elapsed_known = elapsed > 0;
    fmt_copy(done.path, sizeof(done.path), job->paths[job->index]);
    fmt_copy(done.detail, sizeof(done.detail), text);
    emit(worker, &done);

    /* R30: the source and outcome are one line; the format's detail line
     * carries the title and version, never package contents. */
    char log_line[128];
    snprintf(log_line, sizeof(log_line), "%s %s %s",
             job->current_title_id[0] != '\0' ? job->current_title_id : "--",
             job->current_version[0] != '\0' ? job->current_version : "--",
             text);
    log_detail(worker, LOGEV_LOG, log_line);
    log_event(worker, LOGEV_LOG, NULL, NULL, done.path, "install",
              op_cause_name(cause), 0, 0);

    volume_free_invalidate(worker, "ux0:");
    if (job->installed > 0)
        worker_local_reload_tree(worker, "ux0:app");
    worker_local_end(worker);
    install_job_free(worker, job);
}

/* The failure path's one home: count it, keep the reason, then let the
 * cleanup stage remove staging and decide whether the batch continues. */
static void install_job_fail_item(InstallJob *job, const char *detail,
                                  OpCause cause, OpStage stage)
{
    job->failed++;
    fmt_copy(job->detail, sizeof(job->detail),
             detail != NULL ? detail : "INSTALL FAILED");
    job->item_cause = cause;
    job->item_stage = stage;
    job->item_ok = 0;
    job->stage = INSTALL_STAGE_CLEANUP;
}

static int install_job_open_scan(Worker *worker, InstallJob *job)
{
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    if (job->fs->stat(job->fs->ctx, job->paths[job->index], &entry) != FS_OK ||
        entry.type != FS_ENTRY_FILE || !entry.size_known)
        return 0;

    FsFile *file = NULL;
    if (job->fs->open(job->fs->ctx, job->paths[job->index], FS_OPEN_READ,
                      &file) != FS_OK ||
        file == NULL)
        return 0;
    job->src = file;
    job->src_size = entry.size;

    InstallIo *io = calloc(1, sizeof(*io));
    if (io == NULL)
        return 0;
    io->worker = worker;
    io->file = file;
    /* The io shim lives for the scan's lifetime; keep it in the job's src
     * context by leaking the tiny record? No: the scan copies ArchiveIo by
     * value, so a stack copy is unsafe. Store it in the job. */
    job->src_io = io;

    ArchiveIo archive_io;
    memset(&archive_io, 0, sizeof(archive_io));
    archive_io.ctx = io;
    archive_io.size = entry.size;
    archive_io.read_at = install_io_read_at;

    const char *reason = NULL;
    ArchiveScan *scan = NULL;
    if (archive_scan_open(&archive_io, NULL, NULL, &scan, &reason) !=
        ARCHIVE_OK)
        return 0;
    job->scan = scan;
    job->scan_open = 1;
    return 1;
}

static int install_job_write_all(FsPort *fs, FsFile *file,
                                 const unsigned char *data, size_t len)
{
    size_t done = 0;
    while (done < len) {
        size_t written = 0;
        if (fs->write(fs->ctx, file, data + done, len - done, &written) !=
                FS_OK ||
            written == 0)
            return 0;
        done += written;
    }
    return 1;
}

static int install_job_ensure_dir(Worker *worker, const char *dir)
{
    FsEntry entry;
    memset(&entry, 0, sizeof(entry));
    FsResult found = worker->ports.fs->stat(worker->ports.fs->ctx, dir, &entry);
    if (found == FS_OK)
        return entry.type == FS_ENTRY_DIR;
    if (found != FS_NOT_FOUND)
        return 0;

    if (worker->ports.fs->mkdir(worker->ports.fs->ctx, dir) == FS_OK)
        return 1;
    memset(&entry, 0, sizeof(entry));
    return worker->ports.fs->stat(worker->ports.fs->ctx, dir, &entry) == FS_OK &&
           entry.type == FS_ENTRY_DIR;
}

static int install_job_ensure_parent(Worker *worker, const char *path)
{
    Path parent;
    if (path_parent(path, &parent) != PATH_OK)
        return 0;
    if (!path_ci_equal(parent.text, STORE_INSTALL_DIR) &&
        !path_is_ancestor(STORE_INSTALL_DIR, parent.text))
        return 0;
    if (path_ci_equal(parent.text, STORE_INSTALL_DIR))
        return 1;
    InstallJob *job = worker->install_job;
    if (job != NULL && job->last_dir[0] != '\0' &&
        path_ci_equal(job->last_dir, parent.text))
        return 1;

    char work[PATH_MAX_LEN];
    fmt_copy(work, sizeof(work), parent.text);
    size_t base = strlen(STORE_INSTALL_DIR);
    for (size_t i = base; work[i] != '\0'; ++i) {
        if (work[i] != '/')
            continue;
        work[i] = '\0';
        int ok = install_job_ensure_dir(worker, work);
        work[i] = '/';
        if (!ok)
            return 0;
    }
    int ok = install_job_ensure_dir(worker, work);
    if (ok && job != NULL)
        fmt_copy(job->last_dir, sizeof(job->last_dir), parent.text);
    return ok;
}

static void install_job_open_step(Worker *worker, InstallJob *job)
{
    if (archive_job_cancelled(worker)) {
        job->cancelled = 1;
        job->detail[0] = '\0';
        job->item_ok = 0;
        job->stage = INSTALL_STAGE_CLEANUP;
        return;
    }

    if (!install_preflight_read(worker, job->paths[job->index], &job->pre)) {
        install_job_fail_item(job, job->pre.detail, OP_CAUSE_APP,
                              OP_STAGE_PLAN);
        return;
    }
    fmt_copy(job->current_title_id, sizeof(job->current_title_id),
             job->pre.info.title_id);
    fmt_copy(job->current_version, sizeof(job->current_version),
             job->pre.info.version);
    /* The scan tables and SFO bytes are only needed to validate; the header
     * keeps the parsed SfoInfo and the job keeps InstallInfo. */
    install_preflight_release_scan(&job->pre);

    const InstallInfo *confirmed = &job->confirmed[job->index];
    if (!install_source_matches(confirmed, job->pre.info.source_size,
                                job->pre.info.source_size_known,
                                job->pre.info.source_mtime,
                                job->pre.info.source_mtime_known,
                                job->pre.info.sha1, 1)) {
        install_job_fail_item(job, "PACKAGE CHANGED", OP_CAUSE_APP,
                              OP_STAGE_PLAN);
        return;
    }

    if (store_remove_tree(job->fs, STORE_INSTALL_DIR) != STORE_OK) {
        install_job_fail_item(job, "STAGING UNAVAILABLE",
                              OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }
    if (!install_job_ensure_dir(worker, STORE_INSTALL_DIR)) {
        install_job_fail_item(job, "STAGING UNAVAILABLE",
                              OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    if (!install_job_open_scan(worker, job)) {
        install_job_fail_item(job, "NOT A READABLE VPK",
                              OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }

    Path target;
    if (path_join("ux0:app", job->pre.info.title_id, &target) != PATH_OK) {
        install_job_fail_item(job, "STAGING WRITE FAILED", OP_CAUSE_APP,
                              OP_STAGE_PLAN);
        return;
    }
    fmt_copy(job->target, sizeof(job->target), target.text);
    char blocker[PATH_MAX_LEN];
    if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_LOCAL,
                            RESERVE_TREE, job->target, blocker,
                            sizeof(blocker))) {
        install_job_fail_item(job, "PATH IN USE", OP_CAUSE_APP,
                              OP_STAGE_PLAN);
        return;
    }
    path_set_install_target(job->target);
    job->target_set = 1;

    job->bytes_done = 0;
    job->bytes_total = job->pre.info.unpacked_size;
    job->bytes_known = job->pre.info.unpacked_known;
    job->next_space_check = WORKER_INSTALL_SPACE_CHECK_BYTES;
    job->stage = INSTALL_STAGE_EXTRACT;
    install_job_emit_progress(worker, job);
}

static void install_job_extract_step(Worker *worker, InstallJob *job)
{
    uint64_t budget = WORKER_INSTALL_BYTES_PER_STEP;
    int headers = 0;

    while (budget > 0 && headers < WORKER_INSTALL_SCAN_PER_STEP) {
        if (archive_job_cancelled(worker)) {
            job->cancelled = 1;
            job->item_ok = 0;
            job->stage = INSTALL_STAGE_CLEANUP;
            return;
        }

        if (!job->in_entry) {
            ArchiveStreamEntry stream;
            const char *reason = NULL;
            ArchiveResult next = archive_scan_next(job->scan, &stream, &reason);
            if (next == ARCHIVE_END) {
                job->stage = INSTALL_STAGE_HEADER;
                return;
            }
            if (next != ARCHIVE_OK) {
                install_job_fail_item(job, "CORRUPT PACKAGE",
                                      OP_CAUSE_STORAGE, OP_STAGE_DATA);
                return;
            }
            headers++;
            if (stream.path_len >= PATH_MAX_LEN) {
                install_job_fail_item(job, "UNSAFE PACKAGE PATH",
                                      OP_CAUSE_APP, OP_STAGE_PLAN);
                return;
            }

            if (stream.kind == ARCHIVE_STREAM_DIR) {
                Path target;
                if (archive_path_target(STORE_INSTALL_DIR, stream.path,
                                        stream.path_len, &target) !=
                    ARCHIVE_PATH_OK) {
                    install_job_fail_item(job, "UNSAFE PACKAGE PATH",
                                          OP_CAUSE_APP, OP_STAGE_PLAN);
                    return;
                }
                if (!install_job_ensure_dir(worker, target.text)) {
                    install_job_fail_item(job, "STAGING WRITE FAILED",
                                          OP_CAUSE_STORAGE, OP_STAGE_DATA);
                    return;
                }
                continue;
            }
            if (stream.kind != ARCHIVE_STREAM_FILE) {
                install_job_fail_item(job, "UNSAFE PACKAGE PATH",
                                      OP_CAUSE_APP, OP_STAGE_PLAN);
                return;
            }

            Path target;
            if (archive_path_target(STORE_INSTALL_DIR, stream.path,
                                    stream.path_len, &target) !=
                ARCHIVE_PATH_OK) {
                install_job_fail_item(job, "UNSAFE PACKAGE PATH",
                                      OP_CAUSE_APP, OP_STAGE_PLAN);
                return;
            }
            if (!install_job_ensure_parent(worker, target.text)) {
                install_job_fail_item(job, "STAGING WRITE FAILED",
                                      OP_CAUSE_STORAGE, OP_STAGE_DATA);
                return;
            }
            FsFile *file = NULL;
            if (job->fs->open(job->fs->ctx, target.text, FS_OPEN_WRITE_TRUNC,
                              &file) != FS_OK ||
                file == NULL) {
                install_job_fail_item(job, "STAGING WRITE FAILED",
                                      OP_CAUSE_STORAGE, OP_STAGE_DATA);
                return;
            }
            job->dst = file;
            fmt_copy(job->dst_path, sizeof(job->dst_path), target.text);
            job->in_entry = 1;
        }

        size_t cap = budget < WORKER_INSTALL_CHUNK_BYTES
                         ? (size_t)budget
                         : WORKER_INSTALL_CHUNK_BYTES;
        size_t got = 0;
        const char *reason = NULL;
        ArchiveResult read =
            archive_scan_read(job->scan, job->chunk, cap, &got, &reason);
        if (read != ARCHIVE_OK) {
            install_job_fail_item(job, "CORRUPT PACKAGE",
                                  OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }
        if (got == 0) {
            job->fs->close(job->fs->ctx, job->dst);
            job->dst = NULL;
            job->in_entry = 0;
            job->last_dir[0] = '\0';
            continue;
        }
        if (!install_job_write_all(job->fs, job->dst, job->chunk, got)) {
            install_job_fail_item(job, "STAGING WRITE FAILED",
                                  OP_CAUSE_STORAGE, OP_STAGE_DATA);
            return;
        }
        job->bytes_done += got;
        if (job->bytes_done >= job->next_space_check) {
            uint64_t free_bytes = 0;
            int free_known =
                archive_job_free_bytes(worker, STORE_INSTALL_DIR, &free_bytes);
            uint64_t remaining = job->bytes_known &&
                                         job->bytes_total > job->bytes_done
                                     ? job->bytes_total - job->bytes_done
                                     : 0;
            if (free_known && free_bytes < remaining +
                                                 WORKER_INSTALL_SPACE_MARGIN) {
                install_job_fail_item(job,
                                      install_check_text(INSTALL_NO_SPACE),
                                      OP_CAUSE_STORAGE, OP_STAGE_DATA);
                return;
            }
            job->next_space_check =
                job->bytes_done + WORKER_INSTALL_SPACE_CHECK_BYTES;
        }
        budget = got >= budget ? 0 : budget - got;
    }

    install_job_emit_progress(worker, job);
}

static void install_job_header_step(Worker *worker, InstallJob *job)
{
    if (job->dst != NULL) {
        job->fs->close(job->fs->ctx, job->dst);
        job->dst = NULL;
    }
    if (job->scan_open && job->scan != NULL) {
        archive_scan_close(job->scan);
        job->scan = NULL;
        job->scan_open = 0;
    }
    if (job->src != NULL) {
        job->fs->close(job->fs->ctx, job->src);
        job->src = NULL;
    }
    free(job->src_io);
    job->src_io = NULL;

    unsigned char header[PKG_HEADER_SIZE];
    if (!pkg_header_build(&job->pre.sfo, header)) {
        install_job_fail_item(job, "PACKAGE HEADER FAILED",
                              OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }

    Path dir;
    if (path_join(STORE_INSTALL_DIR, "sce_sys/package", &dir) != PATH_OK ||
        !install_job_ensure_dir(worker, dir.text)) {
        install_job_fail_item(job, "STAGING WRITE FAILED",
                              OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    Path head_path;
    if (path_join(dir.text, "head.bin", &head_path) != PATH_OK) {
        install_job_fail_item(job, "STAGING WRITE FAILED", OP_CAUSE_STORAGE,
                              OP_STAGE_DATA);
        return;
    }
    FsFile *file = NULL;
    if (job->fs->open(job->fs->ctx, head_path.text, FS_OPEN_WRITE_TRUNC,
                      &file) != FS_OK ||
        file == NULL) {
        install_job_fail_item(job, "STAGING WRITE FAILED",
                              OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }
    int ok = install_job_write_all(job->fs, file, header, sizeof(header));
    if (job->fs->sync(job->fs->ctx, file) != FS_OK)
        ok = 0;
    if (job->fs->close(job->fs->ctx, file) != FS_OK)
        ok = 0;
    if (!ok) {
        install_job_fail_item(job, "STAGING WRITE FAILED",
                              OP_CAUSE_STORAGE, OP_STAGE_DATA);
        return;
    }

    if (!worker->ports.promoter->start(worker->ports.promoter->ctx,
                                       STORE_INSTALL_DIR)) {
        char detail[64];
        snprintf(detail, sizeof(detail), "PROMOTE FAILED %d",
                 worker->ports.promoter->result(
                     worker->ports.promoter->ctx));
        install_job_fail_item(job, detail, OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }
    job->current_updated = job->pre.info.state == INSTALL_STATE_UPDATE;
    job->stage = INSTALL_STAGE_PROMOTE;
    install_job_emit_progress(worker, job);
}

static void install_job_promote_step(Worker *worker, InstallJob *job)
{
    PromoterState state = worker->ports.promoter->state(
        worker->ports.promoter->ctx);
    if (state == PROMOTER_RUNNING) {
        install_job_emit_progress(worker, job);
        return;
    }

    if (state == PROMOTER_DONE) {
        job->installed++;
        job->item_ok = 1;
        if (job->pre.info.restart_required)
            job->restart = 1;
    } else {
        int result = worker->ports.promoter->result(
            worker->ports.promoter->ctx);
        snprintf(job->detail, sizeof(job->detail), "PROMOTE FAILED %d",
                 result);
        job->failed++;
        job->item_ok = 0;
        job->item_cause = OP_CAUSE_APP;
        job->item_stage = OP_STAGE_DATA;
    }
    job->stage = INSTALL_STAGE_CLEANUP;
}

static void install_job_cleanup_step(Worker *worker, InstallJob *job)
{
    if (job->dst != NULL) {
        job->fs->close(job->fs->ctx, job->dst);
        job->dst = NULL;
        job->in_entry = 0;
    }
    if (job->scan_open && job->scan != NULL) {
        archive_scan_close(job->scan);
        job->scan = NULL;
        job->scan_open = 0;
    }
    if (job->src != NULL) {
        job->fs->close(job->fs->ctx, job->src);
        job->src = NULL;
    }
    free(job->src_io);
    job->src_io = NULL;
    if (job->target_set) {
        path_clear_install_target();
        job->target_set = 0;
    }
    install_preflight_free(&job->pre);

    if (store_remove_tree(job->fs, STORE_INSTALL_DIR) != STORE_OK) {
        if (job->item_ok) {
            job->item_ok = 0;
            job->installed--;
            job->failed++;
        }
        fmt_copy(job->detail, sizeof(job->detail), "STAGING CLEANUP FAILED");
    }

    if (job->cancelled) {
        install_job_terminal(worker, job, 0, 1, "CANCELLED", OP_CAUSE_USER,
                             OP_STAGE_COMMAND);
        return;
    }

    if (job->batch && job->index + 1 < job->count) {
        job->index++;
        job->stage = INSTALL_STAGE_OPEN;
        return;
    }

    if (job->failed > 0 || !job->item_ok)
        install_job_terminal(worker, job, 0, 0, job->detail, job->item_cause,
                             job->item_stage);
    else
        install_job_terminal(worker, job, 1, 0, "INSTALLED", OP_CAUSE_APP,
                             OP_STAGE_DATA);
}

static void install_job_pump(Worker *worker)
{
    InstallJob *job = worker->install_job;
    if (job == NULL || job->terminal)
        return;

    switch (job->stage) {
    case INSTALL_STAGE_OPEN:
        install_job_open_step(worker, job);
        break;
    case INSTALL_STAGE_EXTRACT:
        install_job_extract_step(worker, job);
        break;
    case INSTALL_STAGE_HEADER:
        install_job_header_step(worker, job);
        break;
    case INSTALL_STAGE_PROMOTE:
        install_job_promote_step(worker, job);
        break;
    case INSTALL_STAGE_CLEANUP:
        install_job_cleanup_step(worker, job);
        break;
    default:
        break;
    }
}

int worker_install_begin(Worker *worker, const WorkerInstallRequest *request)
{
    if (worker == NULL || request == NULL || request->count < 1 ||
        request->paths == NULL || request->confirmed == NULL)
        return 0;
    if (!ui_pane_is_local(request->pane)) {
        emit_error(worker, request->pane, "DOWNLOAD FIRST", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    UiPane pane = request->pane;

    if (worker->install_job != NULL) {
        emit_error(worker, pane, "INSTALL IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (local_lane_busy(worker) || worker->pending.valid) {
        emit_error(worker, pane, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (request->count > INSTALL_BATCH_MAX) {
        emit_error(worker, pane, "MAX 32 PER BATCH", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }
    if (!request->batch && request->count != 1) {
        emit_error(worker, pane, "ONE PACKAGE ONLY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return 0;
    }

    InstallJob *job = calloc(1, sizeof(*job));
    if (job == NULL) {
        emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    job->fs = worker->ports.fs;
    job->pane = pane;
    job->batch = request->batch;
    job->count = request->count;
    job->start_ms = now_ms(worker);
    job->stage = INSTALL_STAGE_OPEN;
    job->chunk = malloc(WORKER_INSTALL_CHUNK_BYTES);
    if (job->chunk == NULL) {
        free(job);
        emit_error(worker, pane, "OUT OF MEMORY", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    int order[INSTALL_BATCH_MAX];
    install_batch_order(request->confirmed, request->count, order);
    int write = 0;
    for (int o = 0; o < request->count; ++o) {
        int i = order[o];
        if (request->paths[i] == NULL)
            continue;
        fmt_copy(job->paths[write], sizeof(job->paths[write]),
                 request->paths[i]);
        job->confirmed[write] = request->confirmed[i];
        write++;
    }
    job->count = write;
    if (job->count < 1) {
        install_job_free(worker, job);
        emit_error(worker, pane, "NO SELECTION", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    if (!worker_local_begin(worker, LOCAL_JOB_INSTALL, job)) {
        install_job_free(worker, job);
        emit_error(worker, pane, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }

    char blocker[PATH_MAX_LEN];
    if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_LOCAL,
                            RESERVE_TREE, STORE_INSTALL_DIR, blocker,
                            sizeof(blocker))) {
        log_detail(worker, LOGEV_LOG, "install staging held");
        worker_local_end(worker);
        install_job_free(worker, job);
        emit_error(worker, pane, "PATH IN USE", OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    for (int i = 0; i < job->count; ++i) {
        if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_LOCAL,
                                RESERVE_READ_TREE, job->paths[i], blocker,
                                sizeof(blocker))) {
            log_detail(worker, LOGEV_LOG, "install source held");
            worker_local_end(worker);
            install_job_free(worker, job);
            emit_error(worker, pane, "PATH IN USE", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return 0;
        }
    }

    worker->install_job = job;
    install_job_emit_started(worker, job);
    return 1;
}

int worker_install_active(const Worker *worker)
{
    return worker != NULL && worker->install_job != NULL;
}

static int worker_power_busy(const Worker *worker)
{
    if (worker == NULL)
        return 0;
    if (worker->server != NULL &&
        ftp_server_state(worker->server) != FTP_SERVER_OFF)
        return 1;
    if (xfer_busy(&worker->queue))
        return 1;
    if (worker->folder_job != NULL)
        return 1;
    if (preview_owns_lane(worker))
        return 1;
    if (worker->local_lane.kind != LOCAL_JOB_NONE &&
        worker->local_lane.kind != LOCAL_JOB_WAIT)
        return 1;
    if (worker->archive_job != NULL || worker->create_job != NULL ||
        worker->install_job != NULL)
        return 1;
    if (texteditor_power_busy(worker))
        return 1;
    return 0;
}

static void worker_power_sync(Worker *worker)
{
    if (worker == NULL || worker->ports.power == NULL)
        return;
    int held = worker_power_busy(worker);
    if (held == __atomic_load_n(&worker->power_held, __ATOMIC_ACQUIRE))
        return;
    worker->ports.power->set_hold(worker->ports.power->ctx, held);
    __atomic_store_n(&worker->power_held, held, __ATOMIC_RELEASE);
    /* D128: the hold transition is the hardware-evidence line. The adapter
     * thread keeps the tick alive while the main loop may be stalled. */
    log_detail(worker, LOGEV_LOG, held ? "power hold on" : "power hold off");
}

/* A WAIT item is head-of-line: retry its reservation every worker step. */
static void busy_retry(Worker *worker)
{
    if (worker->local_lane.kind != LOCAL_JOB_WAIT || !worker->busy_waiting)
        return;
    if (worker->pending.valid)
        return;

    FsOpPlan *waiting = worker->local_lane.owner.waiting;
    char blocker[PATH_MAX_LEN];
    int held = reserve_local_plan(worker, waiting, blocker, sizeof(blocker));
    if (held == 0)
        return;
    if (held < 0) {
        emit_error(worker, local_view(&worker->busy_command),
                   "TOO MANY FILES TO TRACK", OP_CAUSE_APP, OP_STAGE_PLAN);
        local_wait_drop(worker);
        return;
    }

    /* D73: the wait may have changed the destination. Rebuild the plan from
     * the command so a file that appeared during the wait asks again instead
     * of being overwritten silently. */
    UiCommand command = worker->busy_command;
    local_wait_drop(worker);
    release_local_reservations(worker);
    execute_action(worker, &command, FSOP_CONFLICT_ASK);
}

/* Start a local plan as a resumable run. On success the run or the waiting
 * prompt owns `plan`; on 0 the caller frees it. */
static int start_local_plan(Worker *worker, const UiCommand *command,
                            FsOpPlan *plan)
{
    char blocker[PATH_MAX_LEN];
    int held = reserve_local_plan(worker, plan, blocker, sizeof(blocker));
    if (held < 0) {
        emit_error(worker, local_view(command), "TOO MANY FILES TO TRACK",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }
    if (held == 0) {
        request_path_busy(worker, command, plan, blocker);
        return 1;
    }
    if (!run_plan_begin(worker, command, plan)) {
        release_local_reservations(worker);
        return 0;
    }
    return 1;
}

static int run_plan_begin(Worker *worker, const UiCommand *command,
                          FsOpPlan *plan)
{
    if (local_lane_busy(worker))
        return 0; /* the lane is already owned; never replace it */

    FsOpRun *run = fsop_run_create(plan);
    if (run == NULL) {
        emit_error(worker, local_view(command), "OUT OF MEMORY",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return 0;
    }

    worker->local_lane.kind = LOCAL_JOB_RUN;
    worker->local_lane.owner.run = run;
    worker->local_plan = plan;
    worker->local_run_command = *command;
    worker->local_run_started_ms = now_ms(worker);
    worker->local_run_last_bytes = 0;
    worker->local_cancel_requested = 0;
    worker->local_cancel_seen = 0;
    worker->local_batch_cancel_requested = 0;

    LocalBatch *batch = &worker->local_batch;
    int item_index = batch->active ? batch->index + 1 : 1;
    int item_total = batch->active ? batch->total : 1;

    HandoffEvent started;
    event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
    fmt_copy(started.detail, sizeof(started.detail), last_name(command->path));
    started.item_index = item_index;
    started.item_total = item_total;
    started.total = plan->total_bytes;
    started.total_known = plan->total_known;
    fmt_copy(started.path, sizeof(started.path), command->path);
    started.op[0] = '\0';
    started.direction = action_direction(command->action);
    emit(worker, &started);
    return 1;
}

/* True when the source already lives in `folder`. The copy-name candidates are
 * statted only for this case: the planner must see an existing `A copy.TXT`
 * before it can choose `A copy 2.TXT` (R17, KTD6). */
static int source_in_folder(const char *source, const char *folder)
{
    Path parent;
    if (path_parent(source, &parent) != PATH_OK)
        return 0;
    return path_ci_equal(parent.text, folder);
}

static void add_copy_candidates(Worker *worker, const char *source,
                                const char *destination, int source_is_dir)
{
    for (int n = 0; n < 100; ++n) {
        char candidate[PATH_NAME_MAX + 16];
        if (!fsop_copy_name(source, source_is_dir, n, candidate,
                            sizeof(candidate)))
            return;

        Path target;
        if (path_join(destination, candidate, &target) != PATH_OK)
            return;
        fact_stat(worker, target.text);
        if (worker->facts_truncated)
            return;
    }
}

static void drain_pending_actions(Worker *worker)
{
    while (!worker->pending.valid && worker->pending_command_count > 0) {
        UiCommand command = worker->pending_commands[0];
        memmove(&worker->pending_commands[0], &worker->pending_commands[1],
                (size_t)(worker->pending_command_count - 1) *
                    sizeof(UiCommand));
        worker->pending_command_count--;
        handle_action(worker, &command);
    }
}

static void queue_pending_action(Worker *worker, const UiCommand *command)
{
    if (worker->pending_command_count >=
        (int)(sizeof(worker->pending_commands) /
              sizeof(worker->pending_commands[0]))) {
        emit_error(worker, local_view(command), "ACTION QUEUE FULL",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }
    worker->pending_commands[worker->pending_command_count++] = *command;
}

static void execute_action(Worker *worker, const UiCommand *command,
                           FsOpConflict conflict)
{
    const char *source = command->path;
    const char *destination = command->path2;
    UiPane issuing = local_view(command);

    FsOpKind kind;
    switch (command->action) {
    case UI_ACTION_COPY:
        kind = FSOP_COPY;
        break;
    case UI_ACTION_MOVE:
        kind = FSOP_MOVE;
        break;
    case UI_ACTION_DELETE:
        kind = FSOP_DELETE;
        break;
    case UI_ACTION_NEW_FOLDER:
        kind = FSOP_MKDIR;
        break;
    case UI_ACTION_RENAME:
        kind = FSOP_RENAME;
        break;
    default:
        emit_error(worker, issuing, "ACTION NOT SUPPORTED", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return;
    }

    facts_reset(worker);
    if (kind == FSOP_MKDIR) {
        /* plan_mkdir reads the destination fact and nothing else. Scanning the
         * current folder's whole tree here was both wasted work and, under the
         * b40 frame, a stack-overflow trigger on ur0:data. */
        fact_stat_canonical(worker, destination);
    } else if (kind == FSOP_RENAME) {
        /* plan_rename reads the source and destination facts; a folder source
         * does not need its children. */
        fact_stat_canonical(worker, source);
        fact_stat_canonical(worker, destination);
    } else {
        fact_tree(worker, source, 0);
    }
    if (worker->fact_count == 0 || worker->facts_truncated) {
        emit_error(worker, issuing,
                   worker->facts_truncated ? "PLAN TOO LARGE"
                                           : "SOURCE NOT FOUND",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }

    FsEntry source_entry;
    memset(&source_entry, 0, sizeof(source_entry));
    int source_is_dir = 0;
    if (worker->ports.fs->stat(worker->ports.fs->ctx, source,
                               &source_entry) == FS_OK)
        source_is_dir = source_entry.type == FS_ENTRY_DIR;

    if ((kind == FSOP_COPY || kind == FSOP_MOVE) && destination != NULL &&
        destination[0] != '\0') {
        if (!build_dest_facts(worker, source, destination, source_is_dir)) {
            emit_error(worker, issuing, "PLAN TOO LARGE", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
        if (kind == FSOP_COPY &&
            source_in_folder(source, destination))
            add_copy_candidates(worker, source, destination, source_is_dir);
        if (worker->facts_truncated) {
            emit_error(worker, issuing, "PLAN TOO LARGE", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
    }

    const char *sources[1] = {source};
    FsOpFacts facts;
    facts.items = worker->facts;
    facts.count = worker->fact_count;

    FsOpRequest request;
    memset(&request, 0, sizeof(request));
    request.kind = kind;
    request.sources = sources;
    request.source_count = 1;
    request.destination = destination;
    request.facts = &facts;
    request.conflict = conflict;

    FsOpPlan *plan = calloc(1, sizeof(FsOpPlan));
    if (plan == NULL) {
        emit_error(worker, issuing, "OUT OF MEMORY", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return;
    }

    int built = fsop_plan_build(plan, &request);
    if (!built || !plan->ok) {
        emit_error(worker, issuing,
                   plan->reason[0] != '\0' ? plan->reason : "PLAN REFUSED",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        free(plan);
        return;
    }

    if (plan->needs_conflict) {
        request_local_conflict(worker, command, plan);
        free(plan);
        return;
    }

    if (plan->needs_duplicate) {
        /* The same-folder copy: no step exists until SAVE DUPLICATES answers
         * (R16, KTD6). The item list names what the prompt can show. */
        worker->prompt_count = 0;
        int named = plan->duplicate.named;
        if (named > WORKER_CONFIRM_ITEMS)
            named = WORKER_CONFIRM_ITEMS;
        for (int i = 0; i < named; ++i)
            prompt_item_add(worker, fsop_plan_duplicate_source(plan, i),
                            source_entry.size, source_entry.size_known, 0);
        request_prompt(worker, UI_CONFIRM_DUPLICATE, issuing, destination,
                       named, named, 0);
        worker->pending.valid = 1;
        worker->pending.kind = PENDING_LOCAL_CONFLICT;
        worker->pending.command = *command;
        worker->pending.conflict = FSOP_CONFLICT_ASK;
        free(plan);
        return;
    }

    if (!start_local_plan(worker, command, plan))
        free(plan);
}

static FtpClientResult remote_action_begin(Worker *worker,
                                           const UiCommand *command)
{
    char target[PATH_MAX_LEN];

    if (command->action == UI_ACTION_NEW_FOLDER ||
        command->action == UI_ACTION_RENAME) {
        if (command->text[0] == '\0' || strchr(command->text, '/') != NULL ||
            strchr(command->text, '\\') != NULL)
            return FTP_CLIENT_INVALID;
    }

    switch (command->action) {
    case UI_ACTION_NEW_FOLDER:
        if (!remote_join(command->path2, command->text, target,
                         sizeof(target)))
            return FTP_CLIENT_INVALID;
        return ftp_client_mkdir(worker->client, target);

    case UI_ACTION_RENAME: {
        char parent[PATH_MAX_LEN];
        if (!remote_parent(command->path, parent, sizeof(parent)) ||
            !remote_join(parent, command->text, target, sizeof(target)))
            return FTP_CLIENT_INVALID;
        return ftp_client_rename(worker->client, command->path, target);
    }

    case UI_ACTION_DELETE:
        if (command->source_type == UI_ROW_DIR)
            return ftp_client_rmdir(worker->client, command->path);
        return ftp_client_delete(worker->client, command->path);

    default:
        return FTP_CLIENT_INVALID;
    }
}

static void pump_remote_actions(Worker *worker)
{
    if (worker->folder_job != NULL)
        return; /* the job owns the lane for its whole life (KTD1) */
    while (worker->remote_action_count > 0) {
        if (!worker->connected) {
            worker->remote_action_count = 0;
            return;
        }
        if (ftp_client_busy(worker->client))
            return;

        UiCommand command = worker->remote_actions[0];
        memmove(&worker->remote_actions[0], &worker->remote_actions[1],
                (size_t)(worker->remote_action_count - 1) *
                    sizeof(UiCommand));
        worker->remote_action_count--;

        if (texteditor_remote_blocks(worker, command.path)) {
            emit_error(worker, UI_PANE_REMOTE, "PATH BUSY", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            continue;
        }
        FtpClientResult result = remote_action_begin(worker, &command);
        if (result == FTP_CLIENT_OK)
            return; /* one FTP command at a time; OP_DONE pumps the next */
        if (result == FTP_CLIENT_BUSY) {
            memmove(&worker->remote_actions[1], &worker->remote_actions[0],
                    (size_t)worker->remote_action_count * sizeof(UiCommand));
            worker->remote_actions[0] = command;
            worker->remote_action_count++;
            return;
        }
        emit_error(worker, UI_PANE_REMOTE,
                   result == FTP_CLIENT_INVALID ? "INVALID NAME"
                                                : "NOT CONNECTED",
                   OP_CAUSE_APP, OP_STAGE_COMMAND);
    }
}

static void queue_remote_action(Worker *worker, const UiCommand *command)
{
    if (worker->remote_action_count >=
        (int)(sizeof(worker->remote_actions) /
              sizeof(worker->remote_actions[0]))) {
        emit_error(worker, UI_PANE_REMOTE, "ACTION QUEUE FULL", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return;
    }
    worker->remote_actions[worker->remote_action_count++] = *command;
    pump_remote_actions(worker);
}

static void batch_reset(Worker *worker)
{
    worker->batch_total = 0;
    worker->batch_done = 0;
    worker->batch_conflict_decided = 0;
    worker->batch_conflict = XFER_CONFLICT_NONE;
    /* A probe belongs to one batch; a result that arrives after its batch
     * ended must not decide the next one (KTD3). */
    upload_preflight_clear(worker);
}

/*
 * Every path that ends a remote session drops the queued batch with it. A
 * batch cannot resume across a new login, and keeping an OVERWRITE ALL answer
 * would silently replace files on the next site (D66).
 */
static void reset_remote_session(Worker *worker)
{
    /* U8: the card's spool and lane item die with the session; the reducer
     * closes the card so RECONNECT stays reachable (R19). */
    preview_abort(worker);
    if (worker->folder_job != NULL) {
        XferPhase phase = folder_phase_for_stage(worker->folder_job->stage);
        folder_job_end(worker, 0, 0, "SESSION LOST", OP_CAUSE_NETWORK,
                       OP_STAGE_CONNECT, phase);
    }
    worker->connected = 0;
    worker->refresh_remote = 0;
    worker->remote_action_count = 0;
    /* A walk cannot survive the session it was reading (R3): it stops with the
     * plan unfinished, and the caller discards it. */
    walk_stop(worker, "SESSION LOST");
    worker->remote_perm_known = 0;
    worker->remote_perm_mask = 0;
    worker->remote_perm_pending = 0;
    worker->remote_perm_active = 0;
    if (worker->probe_active) {
        log_detail(worker, LOGEV_LOG, "probe left");
        if (worker->probe_file_written)
            (void)worker->ports.fs->remove(worker->ports.fs->ctx,
                                           WORKER_PROBE_LOCAL);
    }
    worker->probe_active = 0;
    worker->probe_pending = 0;
    worker->probe_wait_step = 0;
    worker->probe_file_written = 0;
    worker->probe_stage = PROBE_STAGE_NONE;
    /* A new session starts unknown, so neither the dead session's mark nor a
     * reconnect to a same-looking root can dim the new folder (R18). */
    remote_perm_emit(worker);
    worker->upload_stat_active = 0;
    worker->upload_stat_ready = 0;
    worker->upload_stat_failed = 0;
    worker->upload_stat_used_size = 0;
    worker->upload_stat_disabled = 0;
    worker->remote_row_count = 0;
    remote_listing_abort(worker);
    xfer_init(&worker->queue);
    worker->transfer_batch_count = 0;
    worker->transfer_batch_id = 0;
    batch_reset(worker);
}

static void handle_disconnect(Worker *worker)
{
    if (worker->transfer_active) {
        emit_error(worker, UI_PANE_REMOTE, "TRANSFER IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_CONNECT);
        return;
    }

    (void)ftp_client_disconnect(worker->client);
    reset_remote_session(worker);
    log_event(worker, LOGEV_CONNECT,
              worker->connecting_valid ? worker->connecting_site.name : NULL,
              worker->connecting_valid ? worker->connecting_site.host : NULL,
              NULL, "disconnect", "app", 0, 0);
}

/* U10/R13: the COMPRESS selection crosses the command handoff one source at a
 * time. Gather the batch and start U9's one job on its last command; the job
 * then owns the local lane and the dock. */
static void handle_install_preflight(Worker *worker,
                                     const UiCommand *command)
{
    if (command->batch_index == 0 ||
        command->batch_id != worker->install_batch_id) {
        worker->install_batch_id = command->batch_id;
        worker->install_card_count = 0;
    }

    InstallInfo info;
    char reason[160];
    reason[0] = '\0';
    if (!worker_install_preflight(worker, command->path, &info, reason,
                                  sizeof(reason))) {
        worker->install_card_count = 0;
        handoff_install_publish_error(worker->handoff, reason);
        HandoffEvent event;
        event_init(&event, HANDOFF_EVT_INSTALL_INFO);
        event.ok = 0;
        fmt_copy(event.detail, sizeof(event.detail), reason);
        fmt_copy(event.path, sizeof(event.path), command->path);
        emit(worker, &event);
        log_detail(worker, LOGEV_LOG, reason);
        return;
    }

    if (worker->install_card_count >= INSTALL_BATCH_MAX) {
        worker->install_card_count = 0;
        handoff_install_publish_error(worker->handoff,
                                      "MAX 32 PER BATCH");
        HandoffEvent event;
        event_init(&event, HANDOFF_EVT_INSTALL_INFO);
        event.ok = 0;
        fmt_copy(event.detail, sizeof(event.detail), "MAX 32 PER BATCH");
        emit(worker, &event);
        return;
    }
    worker->install_card[worker->install_card_count++] = info;

    int total = command->batch_total > 0 ? command->batch_total : 1;
    if (!command->batch_last && command->batch_index + 1 < total)
        return;

    worker->install_card_batch = total > 1;
    handoff_install_publish(worker->handoff, worker->install_card_batch,
                            worker->install_card,
                            worker->install_card_count);
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_INSTALL_INFO);
    event.ok = 1;
    event.item_total = worker->install_card_count;
    event.value = worker->install_card_batch;
    fmt_copy(event.path, sizeof(event.path), command->path);
    emit(worker, &event);
}

static void handle_install(Worker *worker, const UiCommand *command)
{
    if (command->batch_index == 0 ||
        command->batch_id != worker->install_batch_id) {
        worker->install_batch_id = command->batch_id;
        worker->install_confirm_count = 0;
    }
    if (worker->install_confirm_count >= INSTALL_BATCH_MAX) {
        worker->install_confirm_count = 0;
        emit_error(worker, command->pane, "MAX 32 PER BATCH", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return;
    }

    int slot = worker->install_confirm_count;
    int found = 0;
    for (int i = 0; i < worker->install_card_count; ++i) {
        if (path_ci_equal(worker->install_card[i].source, command->path)) {
            worker->install_confirm[slot] = worker->install_card[i];
            found = 1;
            break;
        }
    }
    if (!found) {
        char reason[160];
        reason[0] = '\0';
        if (!worker_install_preflight(worker, command->path,
                                      &worker->install_confirm[slot], reason,
                                      sizeof(reason))) {
            emit_error(worker, command->pane, reason, OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
    }
    worker->install_confirm_count++;

    int total = command->batch_total > 0 ? command->batch_total : 1;
    if (!command->batch_last && command->batch_index + 1 < total)
        return;

    const char *paths[INSTALL_BATCH_MAX];
    for (int i = 0; i < worker->install_confirm_count; ++i)
        paths[i] = worker->install_confirm[i].source;
    WorkerInstallRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = command->pane;
    request.batch = worker->install_confirm_count > 1;
    request.count = worker->install_confirm_count;
    request.paths = paths;
    request.confirmed = worker->install_confirm;
    (void)worker_install_begin(worker, &request);
    if (worker->install_job != NULL)
        worker->install_job->batch_id = command->batch_id;
    worker->install_confirm_count = 0;
    worker->install_card_count = 0;
}

static void handle_archive_compress(Worker *worker, const UiCommand *command)
{
    if (command->batch_id != worker->compress_batch_id) {
        worker->compress_batch_id = command->batch_id;
        worker->compress_count = 0;
    }
    if (worker->compress_count >= UI_CLIP_MAX) {
        worker->compress_count = 0;
        emit_error(worker, local_view(command), "TOO MANY ITEMS",
                   OP_CAUSE_APP, OP_STAGE_PLAN);
        return;
    }
    fmt_copy(worker->compress_sources[worker->compress_count], PATH_MAX_LEN,
             command->path);
    worker->compress_count++;
    if (!command->batch_last)
        return;

    const char *const *sources = worker->compress_ptrs;
    for (int i = 0; i < worker->compress_count; ++i)
        worker->compress_ptrs[i] = worker->compress_sources[i];

    ArchiveCompressRequest request;
    memset(&request, 0, sizeof(request));
    request.pane = ui_pane_is_local(command->pane) ? command->pane
                                                  : UI_PANE_LOCAL;
    request.pane_folder = command->path2;
    request.source_count = worker->compress_count;
    request.sources = sources;
    worker->compress_count = 0;
    worker->compress_batch_id = 0;
    (void)worker_archive_compress_begin(worker, &request);
    if (worker->create_job != NULL)
        worker->create_job->batch_id = command->batch_id;
}

static void handle_action(Worker *worker, const UiCommand *command)
{
    UiPane issuing = local_view(command);
    if (command->action == UI_ACTION_UPLOAD ||
        command->action == UI_ACTION_DOWNLOAD) {
        /* Keep the command's action and move flag: the transfer bridge needs
         * them to tell a plain download from a verified move (R12, U5). */
        handle_transfer(worker, command);
        return;
    }

    /* R1/R10: the ACTIONS row unpacks the whole cursor archive. U8 owns the
     * non-archive, read-only, and lane checks. */
    if (command->action == UI_ACTION_EXTRACT) {
        ArchiveExtractRequest request;
        memset(&request, 0, sizeof(request));
        request.pane = command->pane;
        request.archive_path = command->path;
        request.whole_archive = 1;
        (void)worker_archive_extract_begin(worker, &request);
        return;
    }

    /* R13/R21: one ZIP from the gathered marked set or cursor. */
    if (command->action == UI_ACTION_COMPRESS) {
        handle_archive_compress(worker, command);
        return;
    }

    /* A remote-pane COPY or MOVE is the local clipboard pasted into the
     * current remote folder (R11, K8). It is an upload, never a local job. */
    if (command->pane == ui_pane_remote_view() &&
        (command->action == UI_ACTION_COPY ||
         command->action == UI_ACTION_MOVE)) {
        handle_transfer(worker, command);
        return;
    }

    if (command->pane == ui_pane_remote_view()) {
        if (command->action == UI_ACTION_DISCONNECT) {
            handle_disconnect(worker);
            return;
        }
        if (command->action == UI_ACTION_NEW_FOLDER ||
            command->action == UI_ACTION_RENAME ||
            command->action == UI_ACTION_DELETE) {
            if (worker->folder_job != NULL) {
                /* R3: the remote write rows are dim during a job; a command
                 * that outlived the dim must not run after it on a stale
                 * path. */
                emit_error(worker, UI_PANE_REMOTE, "TRANSFER IN PROGRESS",
                           OP_CAUSE_APP, OP_STAGE_COMMAND);
                return;
            }
            queue_remote_action(worker, command);
            return;
        }
    }

    if (command->action != UI_ACTION_COPY &&
        command->action != UI_ACTION_MOVE &&
        command->action != UI_ACTION_DELETE &&
        command->action != UI_ACTION_NEW_FOLDER &&
        command->action != UI_ACTION_RENAME) {
        emit_error(worker, issuing, "ACTION NOT SUPPORTED", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return;
    }

    /* One local job at a time. A second action must not overwrite the run that
     * is still copying: the old run, its handle, and its temp would leak. */
    if (local_lane_busy(worker)) {
        emit_error(worker, issuing, "LOCAL JOB IN PROGRESS", OP_CAUSE_APP,
                   OP_STAGE_TRANSFER);
        return;
    }

    local_batch_begin(worker, command, action_direction(command->action));

    if (!worker->batch_executing && command->batch_id != 0) {
        if (worker->pending.valid) {
            queue_pending_action(worker, command);
            return;
        }
        if (worker->batch_preflight_count == 0 ||
            worker->batch_preflight_id != command->batch_id) {
            worker->batch_preflight_count = 0;
            worker->batch_preflight_id = command->batch_id;
        }
        if (worker->batch_preflight_count < UI_CLIP_MAX)
            worker->batch_preflight[worker->batch_preflight_count++] =
                *command;
        if (!command->batch_last)
            return;
        local_batch_preflight(worker);
        return;
    }

    if (worker->pending.valid) {
        queue_pending_action(worker, command);
        return;
    }

    if (command->action == UI_ACTION_NEW_FOLDER ||
        command->action == UI_ACTION_RENAME) {
        if (command->text[0] == '\0') {
            emit_error(worker, issuing, "NAME REQUIRED", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
        Path target;
        if (command->action == UI_ACTION_NEW_FOLDER) {
            const char *dir = command->path2[0] != '\0' ? command->path2
                                                         : command->path;
            if (path_join(dir, command->text, &target) != PATH_OK) {
                emit_error(worker, issuing, "PATH TOO LONG", OP_CAUSE_APP,
                           OP_STAGE_PLAN);
                return;
            }
        } else {
            Path parent;
            if (path_parent(command->path, &parent) != PATH_OK ||
                path_join(parent.text, command->text, &target) != PATH_OK) {
                emit_error(worker, issuing, "PATH TOO LONG", OP_CAUSE_APP,
                           OP_STAGE_PLAN);
                return;
            }
        }
        UiCommand adjusted = *command;
        fmt_copy(adjusted.path2, sizeof(adjusted.path2), target.text);
        execute_action(worker, &adjusted,
                       command->value == 1
                           ? FSOP_CONFLICT_OVERWRITE
                           : (worker->local_conflict_set
                                  ? worker->local_conflict
                                  : FSOP_CONFLICT_ASK));
        return;
    }

    execute_action(worker, command,
                   command->value == 1
                       ? FSOP_CONFLICT_OVERWRITE
                       : (worker->local_conflict_set
                              ? worker->local_conflict
                              : FSOP_CONFLICT_ASK));
}

static void handle_save_site(Worker *worker, const UiCommand *command)
{
    int ok;
    if (command->index < 0)
        ok = site_book_add(&worker->book, &command->site);
    else
        ok = site_book_update(&worker->book, (unsigned)command->index,
                              &command->site);

    if (!ok) {
        HandoffEvent event;
        event_init(&event, HANDOFF_EVT_SITE_BOOK);
        event.ok = 0;
        fmt_copy(event.detail, sizeof(event.detail),
                 command->index < 0 ? "SITE BOOK FULL" : "SITE NOT FOUND");
        emit(worker, &event);
        return;
    }

    save_sites(worker);
    worker->site_dirty = 1;
    publish_site_book(worker);
}

static void handle_delete_site(Worker *worker, const UiCommand *command)
{
    if (!site_book_remove(&worker->book, (unsigned)command->index)) {
        HandoffEvent event;
        event_init(&event, HANDOFF_EVT_SITE_BOOK);
        event.ok = 0;
        fmt_copy(event.detail, sizeof(event.detail), "SITE NOT FOUND");
        emit(worker, &event);
        return;
    }
    if (worker->last_site_index == command->index)
        worker->last_site_index = -1;
    save_sites(worker);
    worker->site_dirty = 1;
    publish_site_book(worker);
}

static void handle_connect(Worker *worker, const UiCommand *command)
{
    const Site *site = site_book_at(&worker->book, (unsigned)command->index);
    if (site == NULL) {
        emit_error(worker, UI_PANE_REMOTE, "SITE NOT FOUND", OP_CAUSE_APP,
                   OP_STAGE_CONNECT);
        return;
    }

    /* One predicate for every client command that would arm a passive data
     * connection; a queued item must not be dropped by a session reset. */
    if (worker->transfer_active || xfer_busy(&worker->queue) ||
        ftp_server_busy(worker->server)) {
        emit_error(worker, UI_PANE_REMOTE, "TRANSFER IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_CONNECT);
        return;
    }

    /* A connect attempt replaces the current session before it dials (KTD4):
     * the old control connection is torn down and the worker's session state
     * is reset, so a failure leaves no session behind and the UI can show the
     * reason without a stale live session under it (R13). This also fixes a
     * stale half-open session and a refused connect. */
    if (ftp_client_state(worker->client) != FTP_CLIENT_IDLE) {
        (void)ftp_client_disconnect(worker->client);
    }
    reset_remote_session(worker);

    worker->connecting_site = *site;
    worker->connecting_valid = 1;
    worker->last_site_index = command->index;

    /* U2/R4: a reconnect carries the pane's last path; the first listing
     * starts there instead of the login root. */
    if (command->path[0] != '\0')
        ftp_client_set_start_path(worker->client, command->path);

    FtpClientLogin login;
    memset(&login, 0, sizeof(login));
    login.host = worker->connecting_site.host;
    login.port = worker->connecting_site.port;
    login.anonymous = worker->connecting_site.anonymous;
    login.username = worker->connecting_site.username;
    login.password = worker->connecting_site.password;

    FtpClientResult result = ftp_client_connect(worker->client, &login);
    if (result != FTP_CLIENT_OK) {
        emit_error(worker, UI_PANE_REMOTE, "CONNECT REFUSED", OP_CAUSE_APP,
                   OP_STAGE_CONNECT);
    }
}

static void handle_transfer(Worker *worker, const UiCommand *command)
{
    if (ui_pane_is_local(command->pane) && !worker->connected) {
        emit_error(worker, local_view(command), "NOT CONNECTED",
                   OP_CAUSE_APP, OP_STAGE_CONNECT);
        return;
    }
    if (command->pane == ui_pane_remote_view() && !worker->connected) {
        emit_error(worker, ui_pane_remote_view(), "NOT CONNECTED",
                   OP_CAUSE_APP, OP_STAGE_CONNECT);
        return;
    }

    /* U5: gather one marked set before deciding its shape. An unbatched
     * command is a one-item set and takes the same rules. */
    if (command->batch_id != 0) {
        if (worker->transfer_batch_count > 0 &&
            worker->transfer_batch_id != command->batch_id) {
            /* The tail of a lost batch cannot be completed; its gathered
             * commands were never started, so dropping them moves nothing. */
            worker->transfer_batch_count = 0;
        }
        worker->transfer_batch_id = command->batch_id;
        if (worker->transfer_batch_count < UI_CLIP_MAX)
            worker->transfer_batch[worker->transfer_batch_count++] = *command;
        if (!command->batch_last)
            return;
        transfer_batch_flush(worker);
        return;
    }

    worker->transfer_batch[0] = *command;
    worker->transfer_batch_count = 1;
    worker->transfer_batch_id = 0;
    transfer_batch_flush(worker);
}

static int local_destination_exists(Worker *worker, const XferItem *item)
{
    if (item->direction != XFER_DIR_DOWNLOAD)
        return 0;
    FsEntry entry;
    return worker->ports.fs->stat(worker->ports.fs->ctx, item->destination.text,
                                  &entry) == FS_OK;
}

static int local_destination_is_dir(Worker *worker, const XferItem *item)
{
    if (item->direction != XFER_DIR_DOWNLOAD)
        return 0;
    FsEntry entry;
    return worker->ports.fs->stat(worker->ports.fs->ctx, item->destination.text,
                                  &entry) == FS_OK &&
           entry.type == FS_ENTRY_DIR;
}

static void batch_finish(Worker *worker)
{
    if (worker->batch_total > 0 && worker->batch_done >= worker->batch_total)
        batch_reset(worker);
}

static void start_transfer_item(Worker *worker, const XferItem *item)
{
    /* A queued item waits for a held local path; it does not prompt. The
     * queue keeps the item active and retries on the next step. */
    ReserveKind kind = item->direction == XFER_DIR_DOWNLOAD ? RESERVE_WRITE
                                                            : RESERVE_READ;
    const char *local = item->direction == XFER_DIR_DOWNLOAD
                            ? item->destination.text
                            : item->source.text;
    char blocker[PATH_MAX_LEN];
    if (reserve_conflict(worker->reserve, kind, local, blocker,
                         sizeof(blocker))) {
        if (!worker->network_waiting)
            request_network_path_busy(worker, item, blocker);
        return;
    }
    worker->network_waiting = 0;
    if (!reserve_add(worker->reserve, RESERVE_LANE_NETWORK, kind, local)) {
        emit_error(worker, UI_PANE_REMOTE, "TOO MANY FILES TO TRACK", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        xfer_release(&worker->queue, NULL);
        worker->batch_done++;
        batch_finish(worker);
        return;
    }

    FtpClientResult result;
    worker->transfer_start_ms = now_ms(worker);
    worker->transfer_last_bytes = 0;
    worker->transfer_cancelled = 0;

    if (item->direction == XFER_DIR_DOWNLOAD) {
        FtpClientTransfer transfer;
        transfer.remote_path = item->source.text;
        transfer.local_path = item->destination.text;
        transfer.total = item->total;
        transfer.total_known = item->total_known;
        result = ftp_client_download(worker->client, &transfer, NULL);
    } else if (texteditor_remote_blocks(worker, item->destination.text)) {
        emit_error(worker, UI_PANE_REMOTE, "PATH BUSY", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        xfer_release(&worker->queue, NULL);
        worker->batch_done++;
        batch_finish(worker);
        return;
    } else {
        FtpClientTransfer transfer;
        transfer.remote_path = item->destination.text;
        transfer.local_path = item->source.text;
        transfer.total = item->total;
        transfer.total_known = item->total_known;
        result = ftp_client_upload(worker->client, &transfer);
    }

    if (result != FTP_CLIENT_OK) {
        int local_failed = result == FTP_CLIENT_LOCAL_FAILED;
        OpCause cause = local_failed ? OP_CAUSE_STORAGE : OP_CAUSE_APP;
        const char *detail = local_failed ? ftp_client_last_detail(worker->client)
                                          : "TRANSFER REFUSED";
        XferItem next;
        memset(&next, 0, sizeof(next));
        xfer_release(&worker->queue, &next);
        reserve_release(worker->reserve, RESERVE_LANE_NETWORK);
        worker->batch_done++;
        emit_transfer_done(worker, item->direction, item->source.text, 0, 0, 0,
                           item->total, item->total_known, cause,
                           OP_STAGE_TRANSFER, 0, detail);
        emit_error(worker,
                   item->direction == XFER_DIR_DOWNLOAD ? UI_PANE_LOCAL
                                                        : UI_PANE_REMOTE,
                   detail, cause, OP_STAGE_TRANSFER);
        if (item->direction == XFER_DIR_DOWNLOAD)
            worker_list_local(worker, UI_PANE_LOCAL,
                              worker->local_path[UI_PANE_LOCAL]);
        batch_finish(worker);
        return;
    }

    /* A terminal the client reported inside the call already released the
     * item; latching now would recreate the wedge. */
    if (!xfer_busy(&worker->queue))
        return;

    worker->transfer_active = 1;
    log_event(worker, LOGEV_TRANSFER_START,
              worker->connecting_valid ? worker->connecting_site.name : NULL,
              worker->connecting_valid ? worker->connecting_site.host : NULL,
              item->source.text, "start", "app", item->total,
              item->total_known ? item->total : 0);
    HandoffEvent started;
    event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
    started.pane = item->direction == XFER_DIR_DOWNLOAD ? UI_PANE_REMOTE
                                                        : UI_PANE_LOCAL;
    started.direction = item->direction;
    started.total = item->total;
    started.total_known = item->total_known;
    started.item_index = worker->batch_done + 1;
    started.item_total = worker->batch_total > 0 ? worker->batch_total : 1;
    started.rate_known = 0;
    fmt_copy(started.detail, sizeof(started.detail),
             last_name(item->source.text));
    fmt_copy(started.path, sizeof(started.path), item->source.text);
    emit(worker, &started);
}

/* Start this item's preflight and give its answer an identity. The token is
 * captured here, not when the answer arrives: `batch_reset` moves the token on
 * while the probe flies, and the answer must still say which item it was asked
 * for (KTD3). */
/* A probe belongs to one item and one batch.  Dropping it moves the token on
 * and clears the refresh latches together, so an answer that outlives its item
 * matches nothing, even when the next item reuses the same destination path
 * (KTD3).  One helper because three sites drop a preflight and a missed latch
 * stalls the lane. */
static void upload_preflight_clear(Worker *worker)
{
    worker->upload_stat_active = 0;
    worker->upload_stat_ready = 0;
    worker->upload_stat_token++;
    worker->upload_stat_refresh_used = 0;
    worker->upload_stat_refresh_active = 0;
    worker->upload_stat_refresh_done = 0;
}

static void upload_stat_begin(Worker *worker, const char *destination,
                              int use_size)
{
    upload_preflight_clear(worker);
    worker->upload_stat_answer_token = worker->upload_stat_token;
    worker->upload_stat_active = 1;
    worker->upload_stat_used_size = use_size;
    fmt_copy(worker->upload_stat_path, sizeof(worker->upload_stat_path),
             destination);
}

/* R7: refresh the destination's own parent, once, and only while the pane
 * still shows that directory. KTD4: this is the ordinary listing path, so the
 * rows land in the pane's own slot and the next pump decides from them; it must
 * not set refresh_remote, which would ask for the listing again forever.
 * KTD5: LISTING_BEGIN runs inside ftp_client_list, so `collecting` says now
 * whether a slot was taken; waiting for a completion that never publishes
 * would wait forever. */
static UploadRefresh upload_stat_refresh(Worker *worker)
{
    char parent[PATH_MAX_LEN];
    if (!remote_parent(worker->upload_stat_path, parent, sizeof(parent)) ||
        strcmp(worker->remote_path, parent) != 0)
        return UPLOAD_REFRESH_UNTYPED;

    worker->listing_pane = ui_pane_remote_view();
    FtpClientResult result = ftp_client_list(worker->client, parent);
    if (result == FTP_CLIENT_BUSY)
        return UPLOAD_REFRESH_BUSY;
    if (result != FTP_CLIENT_OK)
        return UPLOAD_REFRESH_UNTYPED;
    return worker->collecting ? UPLOAD_REFRESH_STARTED
                              : UPLOAD_REFRESH_UNCOLLECTED;
}

static void pump_queue(Worker *worker)
{
    if (texteditor_owns_lane(worker))
        return;
    /*
     * Iterate instead of calling back into this function after a skipped or
     * failed item. Each frame carries an XferItem, and a 64-item SKIP batch
     * would otherwise need more than the 128 KiB worker stack (D57, D66).
     */
    for (;;) {
        if (worker->folder_job != NULL)
            return; /* a folder job owns the network lane (KTD1) */
        /* KTD10: a preview owns the lane under its own direction. A preview
         * that is merely queued does not hold it, so a user batch keeps its
         * order and its n OF m. */
        if (preview_owns_lane(worker))
            return;
        if (worker->transfer_active || worker->pending.valid)
            return;
        if (ftp_server_busy(worker->server))
            return;
        if (ftp_client_busy(worker->client))
            return;

        XferItem item;
        int already_active = xfer_busy(&worker->queue);
        if (already_active) {
            if (!xfer_active(&worker->queue, &item))
                return;
        } else if (!xfer_claim(&worker->queue, &item)) {
            return;
        }

        if (item.direction == XFER_DIR_DOWNLOAD) {
            if (local_destination_is_dir(worker, &item)) {
                xfer_release(&worker->queue, NULL);
                worker->batch_done++;
                emit_transfer_done(worker, item.direction, item.source.text, 0, 0,
                                   0, item.total, item.total_known,
                                   OP_CAUSE_STORAGE, OP_STAGE_TRANSFER, 0,
                                   "DESTINATION IS A FOLDER");
                emit_error(worker, UI_PANE_LOCAL, "DESTINATION IS A FOLDER",
                           OP_CAUSE_STORAGE, OP_STAGE_TRANSFER);
                batch_finish(worker);
                continue;
            }
            if (local_destination_exists(worker, &item) &&
                !worker->batch_conflict_decided) {
                request_transfer_conflict(worker, &item);
                return;
            }
            if (local_destination_exists(worker, &item) &&
                worker->batch_conflict == XFER_CONFLICT_SKIP_EXISTING) {
                xfer_release(&worker->queue, NULL);
                worker->batch_done++;
                batch_finish(worker);
                continue;
            }
            start_transfer_item(worker, &item);
            return;
        }

        /* Uploads: check the remote destination before the STOR. Prefer
         * MLST; a server without it (or one that refuses MLST) falls back to
         * SIZE. When neither answers, the transfer starts as before. R41 asks
         * once per batch and applies the answer to every file. */
        if (worker->upload_stat_refresh_active)
            return; /* the refresh listing owns the lane until it ends */

        /* An answer decides this item only when it was asked for this item
         * (KTD3). The refreshed rows are the answer's second half, so a
         * finished refresh re-enters the same decision (KTD4). */
        int answering = 0;
        if (worker->upload_stat_refresh_done) {
            worker->upload_stat_refresh_done = 0;
            answering = worker->upload_stat_answer_token ==
                        worker->upload_stat_token;
        } else if (worker->upload_stat_ready) {
            worker->upload_stat_ready = 0;
            answering = worker->upload_stat_answer_token ==
                        worker->upload_stat_token;
        }

        if (answering) {
            if (worker->upload_stat_failed) {
                emit_error(worker, UI_PANE_REMOTE, "REMOTE CHECK FAILED",
                           worker->upload_stat_cause,
                           worker->upload_stat_stage);
                xfer_release(&worker->queue, NULL);
                worker->batch_done++;
                batch_finish(worker);
                continue;
            }
            if (worker->upload_stat_unsupported &&
                !worker->upload_stat_used_size) {
                /* MLST was refused; ask SIZE before giving up (b37). This is
                 * still the same item, so it keeps the same token. */
                FtpClientResult size =
                    ftp_client_size(worker->client, worker->upload_stat_path);
                if (size == FTP_CLIENT_OK) {
                    worker->upload_stat_used_size = 1;
                    worker->upload_stat_active = 1;
                    return;
                }
                if (size == FTP_CLIENT_BUSY)
                    return;
                emit_error(worker, UI_PANE_REMOTE, "NOT CONNECTED",
                           OP_CAUSE_APP, OP_STAGE_CONNECT);
                xfer_release(&worker->queue, NULL);
                worker->batch_done++;
                batch_finish(worker);
                continue;
            }
            if (worker->upload_stat_unsupported) {
                /* SIZE is refused too: no probe exists on this server. */
                worker->upload_stat_disabled = 1;
            }
            if (worker->upload_stat_unsupported || !worker->upload_stat_exists) {
                start_transfer_item(worker, &item);
                return;
            }
            /* SIZE says the destination exists but cannot say what it is. The
             * pane's rows type it when they belong to its parent; a row that
             * says "file" needs no refresh, and a missing row costs one. */
            if (!worker->upload_stat_is_dir && worker->upload_stat_used_size) {
                int row_type =
                    remote_listing_type(worker, worker->upload_stat_path);
                if (row_type == UI_ROW_DIR)
                    worker->upload_stat_is_dir = 1;
                else if (row_type < 0 && !worker->upload_stat_refresh_used) {
                    UploadRefresh refresh = upload_stat_refresh(worker);
                    if (refresh == UPLOAD_REFRESH_BUSY)
                        return; /* keepalive holds the slot; retry next step */
                    worker->upload_stat_refresh_used = 1;
                    if (refresh == UPLOAD_REFRESH_STARTED) {
                        worker->upload_stat_refresh_active = 1;
                        return; /* the rows decide it when the listing ends */
                    }
                    if (refresh == UPLOAD_REFRESH_UNCOLLECTED) {
                        /* The listing runs but will never be collected; decide
                         * once the client is idle again (R9). */
                        worker->upload_stat_refresh_done = 1;
                        return;
                    }
                }
            }
            if (worker->upload_stat_is_dir) {
                emit_error(worker, UI_PANE_REMOTE, "DESTINATION IS A FOLDER",
                           OP_CAUSE_APP, OP_STAGE_TRANSFER);
                xfer_release(&worker->queue, NULL);
                worker->batch_done++;
                batch_finish(worker);
                continue;
            }
            if (worker->batch_conflict == XFER_CONFLICT_SKIP_EXISTING) {
                xfer_release(&worker->queue, NULL);
                worker->batch_done++;
                batch_finish(worker);
                continue;
            }
            if (!worker->batch_conflict_decided) {
                request_transfer_conflict(worker, &item);
                return;
            }
            start_transfer_item(worker, &item);
            return;
        }

        if (worker->batch_conflict != XFER_CONFLICT_OVERWRITE_ALL &&
            !worker->upload_stat_disabled) {
            int use_size = worker->upload_stat_used_size ||
                           !ftp_client_has_mlsd(worker->client);
            FtpClientResult check =
                use_size ? ftp_client_size(worker->client,
                                           item.destination.text)
                         : ftp_client_mlst(worker->client,
                                           item.destination.text);
            if (check == FTP_CLIENT_OK) {
                upload_stat_begin(worker, item.destination.text, use_size);
                return;
            }
            if (check == FTP_CLIENT_BUSY)
                return; /* a keepalive is in flight; retry on the next step */
            emit_error(worker, UI_PANE_REMOTE, "NOT CONNECTED", OP_CAUSE_APP,
                       OP_STAGE_CONNECT);
            xfer_release(&worker->queue, NULL);
            worker->batch_done++;
            batch_finish(worker);
            continue;
        }

        start_transfer_item(worker, &item);
        return;
    }
}

static void default_local_dir(Worker *worker, char *out, size_t cap)
{
    FsEntry entry;
    if (worker->ports.fs->stat(worker->ports.fs->ctx, "ux0:data", &entry) ==
            FS_OK &&
        entry.type == FS_ENTRY_DIR) {
        fmt_copy(out, cap, "ux0:data");
        return;
    }
    for (int v = 0; v < VOLUME_COUNT; ++v) {
        const char *name = path_volume_name((Volume)v);
        if (worker->ports.fs->stat(worker->ports.fs->ctx, name, &entry) ==
                FS_OK &&
            entry.type == FS_ENTRY_DIR) {
            fmt_copy(out, cap, name);
            return;
        }
    }
    fmt_copy(out, cap, "ux0:data");
}

/* D108/KTD3: the direction comes from the command, never the pane. A remote
 * set pasted into a local view emits a DOWNLOAD from a local pane, so the pane
 * alone cannot name the direction; an untyped workspace Cross falls back to
 * it. */
static int transfer_downloads(const UiCommand *command)
{
    if (command->action == UI_ACTION_DOWNLOAD)
        return 1;
    if (command->action == UI_ACTION_UPLOAD)
        return 0;
    if (command->type == UI_CMD_TRANSFER)
        return !ui_pane_is_local(command->pane);
    return 0;
}

/* U5: a transfer command's direction and its verified-delete intent. A
 * workspace Cross is a plain transfer; the ACTIONS transfer rows carry their
 * action; a remote-pane COPY or MOVE is a clipboard paste of local items into
 * the current remote folder. */
static int transfer_command_kind(const UiCommand *command,
                                 XferPlanDirection *direction, int *move)
{
    if (command->type == UI_CMD_TRANSFER) {
        *direction = transfer_downloads(command) ? XFER_PLAN_DOWNLOAD
                                                 : XFER_PLAN_UPLOAD;
        *move = command->move ? 1 : 0;
        return 1;
    }
    switch (command->action) {
    case UI_ACTION_UPLOAD:
        *direction = XFER_PLAN_UPLOAD;
        *move = 0;
        return 1;
    case UI_ACTION_DOWNLOAD:
        *direction = XFER_PLAN_DOWNLOAD;
        *move = command->move ? 1 : 0;
        return 1;
    case UI_ACTION_COPY:
    case UI_ACTION_MOVE:
        if (command->pane == ui_pane_remote_view()) {
            *direction = XFER_PLAN_UPLOAD;
            *move = command->action == UI_ACTION_MOVE;
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

/* A download's pane already knows the mark's type; an upload's pane may have
 * lost it, so the local stat decides. */
static int transfer_source_is_folder(Worker *worker, const UiCommand *command,
                                     XferPlanDirection direction)
{
    if (direction == XFER_PLAN_DOWNLOAD)
        return command->source_type == UI_ROW_DIR;
    FsEntry entry;
    return worker->ports.fs->stat(worker->ports.fs->ctx, command->path,
                                  &entry) == FS_OK &&
           entry.type == FS_ENTRY_DIR;
}

/* R1/R10: one marked set is one plan, however many roots it holds. */
static int enqueue_folder_batch(Worker *worker, const UiCommand *batch,
                                int count, XferPlanDirection direction,
                                int move, const char *destination)
{
    const char *sources[UI_CLIP_MAX];
    int types[UI_CLIP_MAX];
    uint64_t sizes[UI_CLIP_MAX];
    int size_known[UI_CLIP_MAX];
    int source_count = 0;

    if (count > UI_CLIP_MAX)
        count = UI_CLIP_MAX;
    for (int i = 0; i < count; ++i) {
        if (batch[i].path[0] == '\0')
            continue;
        sources[source_count] = batch[i].path;
        if (direction == XFER_PLAN_DOWNLOAD) {
            types[source_count] = batch[i].source_type;
            sizes[source_count] = batch[i].total;
            size_known[source_count] = batch[i].total_known;
        } else {
            FsEntry entry;
            memset(&entry, 0, sizeof(entry));
            int found = worker->ports.fs->stat(worker->ports.fs->ctx,
                                               batch[i].path, &entry) == FS_OK;
            types[source_count] =
                found && entry.type == FS_ENTRY_DIR ? UI_ROW_DIR : UI_ROW_FILE;
            sizes[source_count] = found ? entry.size : 0;
            size_known[source_count] = found ? entry.size_known : 0;
        }
        source_count++;
    }
    if (source_count == 0)
        return 0;

    WorkerFolderRequest request;
    memset(&request, 0, sizeof(request));
    request.direction = direction;
    request.move = move;
    request.origin = batch[0].pane;
    request.destination = destination;
    request.source_count = source_count;
    request.sources = sources;
    request.types = types;
    request.sizes = sizes;
    request.size_known = size_known;
    return worker_folder_begin(worker, &request);
}

/* U5: a marked set arrives as one command per mark. A set with a folder, or a
 * remote MOVE, runs as the one folder job; a pure file set keeps the existing
 * one-queue-item-per-file path. */
static void transfer_batch_flush(Worker *worker) __attribute__((noinline));
static void transfer_batch_flush(Worker *worker)
{
    int count = worker->transfer_batch_count;
    UiCommand *batch = worker->transfer_batch;
    worker->transfer_batch_count = 0;
    worker->transfer_batch_id = 0;
    if (count <= 0)
        return;

    XferPlanDirection direction;
    int move = 0;
    if (!transfer_command_kind(&batch[0], &direction, &move)) {
        enqueue_transfer(worker, &batch[0]);
        return;
    }

    char fallback[PATH_MAX_LEN];
    const char *destination = batch[0].path2;
    if (direction == XFER_PLAN_DOWNLOAD &&
        (destination[0] == '\0' || strcmp(destination, "*") == 0)) {
        default_local_dir(worker, fallback, sizeof(fallback));
        destination = fallback;
    }

    int has_folder = 0;
    for (int i = 0; i < count && !has_folder; ++i)
        has_folder =
            transfer_source_is_folder(worker, &batch[i], direction);

    /* A remote MOVE is a folder job even for one file: only that job verifies
     * the copy and then deletes the source (R12, K4). A paste with a folder
     * uses the same plan; a paste of plain files keeps the upload path. */
    if (has_folder || move) {
        (void)enqueue_folder_batch(worker, batch, count, direction, move,
                                   destination);
        return;
    }

    /* R20: a pure file set is one download request. The sum covers only the
     * sizes the pane knows, so an unknown size is a lower bound, never a
     * reason to guess. An unknown free space skips the check. */
    if (direction == XFER_PLAN_DOWNLOAD) {
        uint64_t bytes = 0;
        for (int i = 0; i < count; ++i) {
            if (batch[i].total_known)
                bytes += batch[i].total;
        }
        if (bytes > 0) {
            char reason[64];
            if (!download_space_ok(worker, destination, bytes, reason,
                                   sizeof(reason))) {
                emit_error(worker, batch[0].pane, reason,
                           OP_CAUSE_STORAGE, OP_STAGE_PLAN);
                return;
            }
        }
    }

    for (int i = 0; i < count; ++i) {
        UiCommand item = batch[i];
        item.type = UI_CMD_TRANSFER;
        item.action = direction == XFER_PLAN_UPLOAD ? UI_ACTION_UPLOAD
                                                    : UI_ACTION_DOWNLOAD;
        if (direction == XFER_PLAN_UPLOAD && !ui_pane_is_local(item.pane))
            item.pane = UI_PANE_LOCAL;
        enqueue_transfer(worker, &item);
    }
}

static void enqueue_folder_transfer(Worker *worker, const UiCommand *command)
{
    char fallback[PATH_MAX_LEN];
    const char *destination = command->path2;
    XferPlanDirection direction =
        transfer_downloads(command) ? XFER_PLAN_DOWNLOAD : XFER_PLAN_UPLOAD;
    if (direction == XFER_PLAN_DOWNLOAD &&
        (destination[0] == '\0' || strcmp(destination, "*") == 0)) {
        default_local_dir(worker, fallback, sizeof(fallback));
        destination = fallback;
    }

    const char *sources[1] = {command->path};
    int types[1] = {command->source_type == UI_ROW_DIR ? UI_ROW_DIR
                                                       : UI_ROW_FILE};
    uint64_t sizes[1] = {command->total};
    int size_known[1] = {command->total_known};
    WorkerFolderRequest request;
    memset(&request, 0, sizeof(request));
    request.direction = direction;
    request.move = command->move ? 1 : 0;
    request.origin = command->pane;
    request.destination = destination;
    request.source_count = 1;
    request.sources = sources;
    request.types = types;
    request.sizes = sizes;
    request.size_known = size_known;
    (void)worker_folder_begin(worker, &request);
}

static void enqueue_transfer(Worker *worker, const UiCommand *command)
{
    XferItem item;
    memset(&item, 0, sizeof(item));

    /* R22/R23: a folder is never sent as one RETR/STOR. A move, even of one
     * file, needs the job's verify-then-delete path (R12, K4). */
    if (command->source_type == UI_ROW_DIR || command->move) {
        enqueue_folder_transfer(worker, command);
        return;
    }

    if (!transfer_downloads(command)) {
        UiPane issuing = local_view(command);
        item.direction = XFER_DIR_UPLOAD;
        Path source;
        if (path_canonicalize(command->path, &source) != PATH_OK) {
            emit_error(worker, issuing, "INVALID SOURCE", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
        const char *name = last_name(source.text);
        if (!path_name_is_safe(name)) {
            emit_error(worker, issuing, "UNSAFE NAME", OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
        fmt_copy(item.source.text, sizeof(item.source.text), source.text);
        char remote[PATH_MAX_LEN];
        if (!remote_join(command->path2, name, remote, sizeof(remote))) {
            emit_error(worker, issuing, "REMOTE PATH TOO LONG",
                       OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        fmt_copy(item.destination.text, sizeof(item.destination.text), remote);
        FsEntry entry;
        if (worker->ports.fs->stat(worker->ports.fs->ctx, source.text,
                                   &entry) == FS_OK) {
            if (entry.type == FS_ENTRY_DIR) {
                /* A pane that lost its mark's type still gets the recursive
                 * path instead of a misleading one-file STOR. */
                enqueue_folder_transfer(worker, command);
                return;
            }
            item.total = entry.size;
            item.total_known = entry.size_known;
        }
    } else {
        item.direction = XFER_DIR_DOWNLOAD;
        UiPane issuing = command->pane;
        fmt_copy(item.source.text, sizeof(item.source.text), command->path);
        const char *name = remote_last_name(command->path);
        if (!path_name_is_safe(name)) {
            emit_error(worker, issuing, "UNSAFE REMOTE NAME",
                       OP_CAUSE_SERVER, OP_STAGE_PLAN);
            return;
        }
        char fallback[PATH_MAX_LEN];
        const char *destination_dir = command->path2;
        if (destination_dir[0] == '\0' ||
            strcmp(destination_dir, "*") == 0) {
            default_local_dir(worker, fallback, sizeof(fallback));
            destination_dir = fallback;
        }
        Path dest;
        if (path_join(destination_dir, name, &dest) != PATH_OK) {
            emit_error(worker, issuing, "LOCAL PATH TOO LONG",
                       OP_CAUSE_APP, OP_STAGE_PLAN);
            return;
        }
        /* Every download entry point shares this refusal: the ACTIONS row
         * dims earlier, but Cross and a marked set reach the queue directly
         * (R2). A read-only destination must fail before an item exists. */
        PathResult writable = path_check_write(dest.text, 0, NULL);
        if (writable != PATH_OK) {
            const char *reason = "INVALID PATH";
            if (writable == PATH_READ_ONLY)
                reason = "READ-ONLY MOUNT";
            else if (writable == PATH_PROTECTED)
                reason = "PROTECTED PATH";
            else if (writable == PATH_DENIED)
                reason = "DENIED PATH";
            emit_error(worker, issuing, reason, OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            return;
        }
        fmt_copy(item.destination.text, sizeof(item.destination.text),
                 dest.text);
        item.total = command->total;
        item.total_known = command->total_known;
        item.install_intent = command->install_intent ? 1 : 0;
    }

    if (!xfer_enqueue(&worker->queue, &item)) {
        emit_error(worker, command->pane, "QUEUE FULL", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        return;
    }
    worker->batch_total++;
    log_event(worker, LOGEV_QUEUE, NULL, NULL, item.source.text, "enqueue",
              "app", (uint64_t)xfer_depth(&worker->queue), 0);
    pump_queue(worker);
}

/* U8/R10: a completed install-intent download is the only remote path into
 * the card. The file is local now, so the same preflight reads it; a failed
 * or cancelled download never reaches here. */
int worker_install_prompt_file(Worker *worker, const char *local_path)
{
    if (worker == NULL || local_path == NULL)
        return 0;
    if (worker->install_job != NULL || worker->install_card_count > 0) {
        emit_error(worker, UI_PANE_REMOTE, "INSTALL IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }

    InstallInfo info;
    char reason[160];
    reason[0] = '\0';
    if (!worker_install_preflight(worker, local_path, &info, reason,
                                  sizeof(reason))) {
        handoff_install_publish_error(worker->handoff, reason);
        HandoffEvent event;
        event_init(&event, HANDOFF_EVT_INSTALL_INFO);
        event.ok = 0;
        fmt_copy(event.detail, sizeof(event.detail), reason);
        fmt_copy(event.path, sizeof(event.path), local_path);
        emit(worker, &event);
        return 0;
    }

    worker->install_card[0] = info;
    worker->install_card_count = 1;
    worker->install_card_batch = 0;
    handoff_install_publish(worker->handoff, 0, worker->install_card, 1);
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_INSTALL_INFO);
    event.ok = 1;
    event.item_total = 1;
    event.value = 1; /* the post-download origin */
    fmt_copy(event.path, sizeof(event.path), local_path);
    emit(worker, &event);
    return 1;
}

static void remote_install_prompt(Worker *worker, const XferItem *item)
{
    if (item == NULL || !item->install_intent)
        return;
    (void)worker_install_prompt_file(worker, item->destination.text);
}

static void client_listing_end(Worker *worker, const FtpClientEvent *event)
{
    /* The folder's own cdir/pdir row is not published, but its perm facts are
     * the current folder's capability (R18). Only a successful listing of the
     * folder the session sits in may stamp it; a preflight of another folder
     * says nothing about the pane's folder. */
    if (event->ok && event->perm_known && event->path != NULL &&
        strcmp(event->path, ftp_client_cwd_text(worker->client)) == 0)
        remote_perm_set(worker, event->perm_mask);
    if (!worker->collecting)
        return;
    remote_listing_end(worker, event->ok);
    /* A preflight refresh ends here, whatever its result: the same decision
     * runs again with the rows just published, and an empty or failed listing
     * leaves the destination untyped (R8, R9). The latch is separate from
     * upload_stat_active, which clears when the SIZE answer arrives, or a
     * cancel would be refused only while the probe flies. */
    if (worker->upload_stat_refresh_active) {
        worker->upload_stat_refresh_active = 0;
        worker->upload_stat_refresh_done = 1;
    }
}

static void client_operation_done(Worker *worker, const FtpClientEvent *event)
{
    /* U10/R13: the probe owns its MKD/RMD/STOR/DELE replies, so a refused
     * probe never enters the user's action or transfer path. */
    if (worker->probe_active && probe_handles(event->operation)) {
        probe_op_done(worker, event);
        return;
    }

    if (event->operation == FTP_CLIENT_OP_CWD) {
        if (event->ok) {
            fmt_copy(worker->remote_path, sizeof(worker->remote_path),
                     ftp_client_cwd_text(worker->client));
            /* A new folder is unknown until its own facts arrive. The client
             * is still inside its operation event; the listing and the MLST
             * start from worker_step once the slot is released. */
            remote_perm_clear(worker, 1);
            worker->remote_perm_pending = 1;
            worker->refresh_remote = 1;
        } else {
            emit_error(worker, UI_PANE_REMOTE,
                       event->detail != NULL ? event->detail : "CWD FAILED",
                       event->cause, event->stage);
        }
        return;
    }

    if (event->operation == FTP_CLIENT_OP_STAT) {
        if (worker->remote_perm_active) {
            worker->remote_perm_active = 0;
            /* A 550 or an absent perm never marks the folder (R18). */
            if (event->ok && event->exists && event->perm_known)
                remote_perm_set(worker, event->perm_mask);
            return;
        }
        if (!worker->upload_stat_active)
            return;
        /* The answer keeps the token the request was started under, so a batch
         * reset in between cannot make it look like the next item's. */
        worker->upload_stat_active = 0;
        worker->upload_stat_ready = 1;
        worker->upload_stat_failed = !event->ok;
        worker->upload_stat_cause = event->cause;
        worker->upload_stat_stage = event->stage;
        worker->upload_stat_exists = event->exists;
        worker->upload_stat_is_dir = event->is_dir;
        worker->upload_stat_unsupported = event->unsupported;
        return;
    }

    if (event->operation == FTP_CLIENT_OP_MKDIR ||
        event->operation == FTP_CLIENT_OP_RENAME ||
        event->operation == FTP_CLIENT_OP_DELETE ||
        event->operation == FTP_CLIENT_OP_RMDIR) {
        if (!event->ok) {
            emit_error(worker, UI_PANE_REMOTE,
                       event->detail != NULL ? event->detail : "REMOTE FAILED",
                       event->cause, event->stage);
            /* U10/R13: a permission-class refusal is the first evidence a
             * folder that did not answer the probe gives; a 552/553 is not. */
            if (probe_refusal(event)) {
                int absent = 0;
                if (event->operation == FTP_CLIENT_OP_MKDIR)
                    absent = LISTING_PERM_MKDIR;
                else if (event->operation == FTP_CLIENT_OP_RENAME)
                    absent = LISTING_PERM_WRITE;
                else
                    absent = LISTING_PERM_DELETE;
                remote_perm_stamp(worker, absent);
            }
        } else if (worker->remote_perm_known) {
            /* A successful write clears the probed verdict; the next ACTIONS
             * open probes the folder again. */
            remote_perm_clear(worker, 1);
        }
        if (worker->remote_action_count == 0)
            worker->refresh_remote = 1;
        pump_remote_actions(worker);
        return;
    }

    if (event->operation != FTP_CLIENT_OP_DOWNLOAD &&
        event->operation != FTP_CLIENT_OP_UPLOAD)
        return;

    /* Queue ownership, not the lane latch: a synchronous terminal must never
     * be dropped while an item is still claimed. */
    if (!xfer_busy(&worker->queue))
        return;

    int ok = event->ok;
    int cancelled = worker->transfer_cancelled;
    XferItem finished;
    memset(&finished, 0, sizeof(finished));
    (void)xfer_active(&worker->queue, &finished);

    /* A download wrote (or removed its partial) on the destination volume. */
    if (finished.direction == XFER_DIR_DOWNLOAD)
        volume_free_invalidate(worker, finished.destination.text);

    xfer_release(&worker->queue, NULL);
    reserve_release(worker->reserve, RESERVE_LANE_NETWORK);
    worker->transfer_active = 0;
    worker->transfer_cancelled = 0;
    worker->batch_done++;

    if (cancelled) {
        HandoffEvent cancelled_event;
        event_init(&cancelled_event, HANDOFF_EVT_TRANSFER_CANCELLED);
        cancelled_event.direction = finished.direction;
        cancelled_event.direction_known = 1;
        cancelled_event.batch_id = worker->transfer_batch_id;
        emit(worker, &cancelled_event);
    } else if (ok) {
        emit_transfer_done(worker, finished.direction, finished.source.text, 1, 0,
                           event->bytes, event->total, event->total_known,
                           OP_CAUSE_APP, OP_STAGE_TRANSFER,
                           worker->transfer_start_ms, NULL);
        log_event(worker, LOGEV_TRANSFER_DONE,
                  worker->connecting_valid ? worker->connecting_site.name : NULL,
                  worker->connecting_valid ? worker->connecting_site.host : NULL,
                  finished.source.text, "done", "app", event->bytes,
                  event->total);
        if (finished.direction == XFER_DIR_DOWNLOAD) {
            refresh_local_after_download(worker, &finished);
            remote_install_prompt(worker, &finished);
        } else {
            if (worker->remote_perm_known)
                remote_perm_clear(worker, 1);
            worker->refresh_remote = 1;
        }
    } else {
        if (finished.direction == XFER_DIR_UPLOAD && probe_refusal(event))
            remote_perm_stamp(worker, LISTING_PERM_WRITE | LISTING_PERM_CREATE);
        emit_transfer_done(worker, finished.direction, finished.source.text, 0,
                           event->file_kept, event->bytes, event->total, event->total_known,
                           event->cause, event->stage,
                           worker->transfer_start_ms, event->detail);
        emit_error(worker,
                   event->operation == FTP_CLIENT_OP_UPLOAD ? UI_PANE_LOCAL
                                                            : UI_PANE_REMOTE,
                   event->detail != NULL ? event->detail : "TRANSFER FAILED",
                   event->cause, event->stage);
        log_event(worker, LOGEV_TRANSFER_FAIL,
                  worker->connecting_valid ? worker->connecting_site.name : NULL,
                  worker->connecting_valid ? worker->connecting_site.host : NULL,
                  finished.source.text, op_stage_name(event->stage),
                  op_cause_name(event->cause), event->bytes, event->total);
    }

    batch_finish(worker);
    /* worker_step pumps every step; pumping here would nest a second transfer
     * inside the client call that produced this event. */
}

/* --- preview card (U8) -------------------------------------------------- */

/*
 * The spool has one fixed home under the app data folder (R18); nothing here
 * ever builds a local path from a remote name. Every buffer is heap-owned by
 * the Preview or by a published snapshot, never a worker stack local.
 */

static void preview_snapshot_prune(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    for (int i = 0; i < preview->snapshot_count;) {
        const void *ptr = preview->snapshots[i];
        if (handoff_preview_snapshot_live(worker->handoff, ptr)) {
            i++;
            continue;
        }
        free((void *)ptr);
        preview->snapshots[i] =
            preview->snapshots[preview->snapshot_count - 1];
        preview->snapshot_count--;
    }
}

static void preview_snapshots_free(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    for (int i = 0; i < preview->snapshot_count; ++i)
        free((void *)preview->snapshots[i]);
    preview->snapshot_count = 0;
}

/* Publish one record, copying the bytes into a writer-owned snapshot. The
 * reader may hold the previous two records, so the copy is freed only once no
 * lane slot references it. */
static void preview_publish(Worker *worker, HandoffPreviewTag tag,
                            const void *data, size_t len, int width, int height,
                            int count, int scrolling, int truncated)
{
    Preview *preview = worker->preview;
    if (preview == NULL || preview->mute)
        return;
    preview_snapshot_prune(worker);
    if (data != NULL && len > 0 &&
        preview->snapshot_count >= PREVIEW_SNAPSHOT_MAX)
        return; /* the reader has not released enough room; drop this frame */

    void *copy = NULL;
    if (data != NULL && len > 0) {
        copy = malloc(len);
        if (copy == NULL)
            return;
        memcpy(copy, data, len);
    }

    int slot = handoff_preview_begin(worker->handoff);
    if (slot < 0) {
        free(copy);
        return;
    }
    HandoffPreview record;
    memset(&record, 0, sizeof(record));
    record.tag = tag;
    record.pane = (UiPane)preview->pane;
    record.data = copy;
    record.len = len;
    record.width = width;
    record.height = height;
    record.count = count;
    record.scrolling = scrolling;
    record.truncated = truncated;
    fmt_copy(record.path, sizeof(record.path), preview->path);
    handoff_preview_publish(worker->handoff, slot, &record);
    if (copy != NULL && preview->snapshot_count < PREVIEW_SNAPSHOT_MAX)
        preview->snapshots[preview->snapshot_count++] = copy;
    preview_snapshot_prune(worker);
}

static int preview_text_lines(const void *data, size_t len)
{
    const unsigned char *bytes = data;
    int lines = 0;
    if (bytes == NULL || len == 0)
        return 0;
    lines = 1;
    for (size_t i = 0; i < len; ++i) {
        if (bytes[i] == '\n')
            lines++;
    }
    if (bytes[len - 1] == '\n')
        lines--;
    return lines;
}

static int preview_hex_lines(size_t len)
{
    return (int)((len + 15u) / 16u);
}

static void preview_publish_text(Worker *worker, const void *text, size_t len)
{
    int lines = preview_text_lines(text, len);
    int scrolling = lines > preview_visible_lines();
    preview_publish(worker, HANDOFF_PREVIEW_TEXT, text, len, 0, 0, scrolling,
                    scrolling, 0);
}

static void preview_publish_hex(Worker *worker, const void *bytes, size_t len)
{
    int scrolling = preview_hex_lines(len) > preview_visible_lines();
    preview_publish(worker, HANDOFF_PREVIEW_HEX, bytes, len, 0, 0, scrolling,
                    scrolling, 0);
}

static void preview_publish_pixels(Worker *worker, const void *rgba, int width,
                                   int height)
{
    size_t len = (size_t)width * (size_t)height * 4u;
    preview_publish(worker, HANDOFF_PREVIEW_PIXELS, rgba, len, width, height,
                    0, 0, 0);
}

/* A status record; `body` is the progressive text or the truncated prefix, and
 * NULL for the states that draw only their own words. */
static void preview_publish_status(Worker *worker, UiPreviewState state,
                                   const void *body, size_t body_len,
                                   int width, int height, int scrolling,
                                   int truncated)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    size_t len = body != NULL
                     ? body_len
                     : (state == UI_PREVIEW_FETCHING_IMAGE
                            ? (size_t)preview->received
                            : 0);
    preview_publish(worker, HANDOFF_PREVIEW_STATE, body, len, width, height,
                    (int)state, scrolling, truncated);
}

static void preview_publish_entries(Worker *worker, const UiPreviewEntry *rows,
                                    int count, int depth, int archive)
{
    preview_publish(worker, HANDOFF_PREVIEW_ENTRIES, rows,
                    (size_t)count * sizeof(UiPreviewEntry), archive, depth,
                    count, 0, 0);
}

static void preview_spool_clear(Worker *worker)
{
    FsPort *fs = worker->ports.fs;
    char path[PATH_MAX_LEN];
    (void)fs->remove(fs->ctx, STORE_SPOOL_FILE);
    if (path_sidecar_path(path, sizeof(path), STORE_SPOOL_FILE,
                          PATH_SIDECAR_TEMP) == PATH_OK)
        (void)fs->remove(fs->ctx, path);
    if (path_sidecar_path(path, sizeof(path), STORE_SPOOL_FILE,
                          PATH_SIDECAR_ASIDE) == PATH_OK)
        (void)fs->remove(fs->ctx, path);
}

/* R16: every launch starts from an empty spool folder, before the workspace
 * accepts input. Only files directly under the app's own spool folder are
 * removed; a directory there is left untouched. */
static void preview_spool_sweep(Worker *worker)
{
    FsPort *fs = worker->ports.fs;
    (void)fs->mkdir(fs->ctx, STORE_SPOOL_DIR);
    preview_spool_clear(worker);

    /* Collect the leaves before removing any: a platform directory handle
     * need not survive removing an entry it is positioned on. The batch is
     * heap-owned; a spool never holds more than the app's own files. */
    char(*names)[PATH_MAX_LEN] =
        malloc(PREVIEW_SWEEP_BATCH * PATH_MAX_LEN);
    if (names == NULL)
        return;
    for (int pass = 0; pass < PREVIEW_SWEEP_PASSES; ++pass) {
        FsDir *dir = NULL;
        if (fs->list_open(fs->ctx, STORE_SPOOL_DIR, &dir) != FS_OK)
            break;
        int count = 0;
        FsEntry entry;
        while (count < PREVIEW_SWEEP_BATCH &&
               fs->list_next(fs->ctx, dir, &entry) == FS_OK) {
            if (entry.type != FS_ENTRY_FILE)
                continue;
            int n = snprintf(names[count], PATH_MAX_LEN, "%s/%s",
                             STORE_SPOOL_DIR, entry.name);
            if (n > 0 && n < PATH_MAX_LEN)
                count++;
        }
        fs->list_close(fs->ctx, dir);
        if (count == 0)
            break;
        for (int i = 0; i < count; ++i)
            (void)fs->remove(fs->ctx, names[i]);
    }
    free(names);
}

static void preview_archive_close(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    if (preview->archive != NULL) {
        archive_close(preview->archive);
        preview->archive = NULL;
    }
    if (preview->archive_file != NULL) {
        worker->ports.fs->close(worker->ports.fs->ctx, preview->archive_file);
        preview->archive_file = NULL;
    }
    preview->archive_open = 0;
}

/* One teardown for every path that leaves a preview: the archive may hold the
 * spool open, so close it before the spool is removed. */
static void preview_drop_spool(Worker *worker)
{
    preview_archive_close(worker);
    preview_spool_clear(worker);
}

/* One cause and one stage through the log port; the card carries the reason
 * and no raw library string reaches either (SC2). */
static void preview_record_failure(Worker *worker, const char *reason,
                                   OpCause cause, OpStage stage)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    fmt_copy(preview->reason, sizeof(preview->reason),
             reason != NULL ? reason : "PREVIEW FAILED");
    if (worker->ports.log != NULL) {
        LogRecord record;
        logev_init(&record, LOGEV_ERROR);
        if (worker->connecting_valid) {
            record.site = worker->connecting_site.name;
            record.host = worker->connecting_site.host;
        }
        record.path = preview->path;
        record.stage = op_stage_name(stage);
        record.cls = op_cause_name(cause);
        record.detail = preview->reason;
        (void)logev_emit(worker->ports.log, now_ms(worker), &record);
    }
}

/* The job ends with a reason and no content. The card stays open (R19). */
static void preview_fail(Worker *worker, const char *reason, OpCause cause,
                         OpStage stage)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    preview_record_failure(worker, reason, cause, stage);
    if (!preview->mute)
        preview_publish_status(worker, UI_PREVIEW_FAILURE, preview->reason,
                               strlen(preview->reason), 0, 0, 0, 0);
    preview_drop_spool(worker);
    preview->active = 0;
    preview->stage = PREVIEW_STAGE_DONE;
}

static void preview_emit_terminal(Worker *worker, int ok, int cancelled,
                                  const char *detail)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    if (!preview->lane_started)
        return;
    preview->lane_started = 0;
    HandoffEvent event;
    event_init(&event, cancelled ? HANDOFF_EVT_TRANSFER_CANCELLED
                                 : HANDOFF_EVT_TRANSFER_DONE);
    event.ok = ok;
    event.direction = XFER_DIR_PREVIEW;
    event.direction_known = 1;
    event.bytes = preview->received;
    event.total = preview->confirmed_known ? preview->confirmed
                                           : WORKER_PREVIEW_GATE_BYTES;
    event.total_known = preview->confirmed_known;
    event.item_index = 1;
    event.item_total = 1;
    if (preview->start_ms != 0) {
        uint64_t elapsed = now_ms(worker) - preview->start_ms;
        event.elapsed_ms = elapsed;
        event.elapsed_known = elapsed > 0;
        if (elapsed > 0)
            event.rate = preview->received * 1000u / elapsed;
        event.rate_known = elapsed > 0;
    }
    if (detail != NULL)
        fmt_copy(event.detail, sizeof(event.detail), detail);
    fmt_copy(event.path, sizeof(event.path), preview->path);
    emit(worker, &event);

    if (worker->ports.log != NULL) {
        LogRecord record;
        logev_init(&record, LOGEV_LOG);
        if (worker->connecting_valid) {
            record.site = worker->connecting_site.name;
            record.host = worker->connecting_site.host;
        }
        record.path = preview->path;
        record.detail = cancelled ? "preview cancelled"
                                  : (ok ? "preview done" : "preview failed");
        (void)logev_emit(worker->ports.log, now_ms(worker), &record);
    }
}

static void preview_reset_fields(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    preview_archive_close(worker);
    preview->stage = PREVIEW_STAGE_IDLE;
    preview->active = 0;
    preview->mute = 0;
    preview->remote = 0;
    preview->pane = 0;
    preview->path[0] = '\0';
    preview->name[0] = '\0';
    preview->hint_size = 0;
    preview->hint_known = 0;
    preview->confirmed = 0;
    preview->confirmed_known = 0;
    preview->received = 0;
    preview->start_ms = 0;
    preview->need_preflight = 0;
    preview->queued_published = 0;
    preview->oversize = 0;
    preview->hex_stop = 0;
    preview->ceiling = 0;
    preview->reason[0] = '\0';
    preview->kind = PREVIEW_KIND_TEXT;
    preview->classified = 0;
    preview->download_active = 0;
    preview->lane_started = 0;
    preview->mirror_len = 0;
    preview->peek_outstanding = 0;
    preview->peek_discard = 0;
    preview->peek_waiting = 0;
    preview->peek_count = 0;
    preview->archive_open = 0;
    preview->archive_size = 0;
    preview->awaiting_password = 0;
    preview->password_token = 0;
    preview->password_flat = 0;
    preview->archive_rows[0].name[0] = '\0';
    preview->archive_row_count = 0;
    preview->archive_dir[0] = '\0';
    preview->archive_depth = 0;
    preview->level_count = 0;
}

static int preview_lane_free(const Worker *worker)
{
    return worker->connected && worker->folder_job == NULL &&
           !worker->transfer_active && !xfer_busy(&worker->queue) &&
           !worker->remote_perm_active && !worker->upload_stat_active &&
           !worker->upload_stat_refresh_active && !worker->pending.valid &&
           !worker_walk_active(worker) && !ftp_server_busy(worker->server) &&
           !ftp_client_busy(worker->client) &&
           !texteditor_owns_lane(worker) &&
           ftp_client_state(worker->client) == FTP_CLIENT_READY;
}

/* True while a preview owns the network lane, so the queue pump yields. A
 * preview that is merely queued does not hold it. */
static int preview_owns_lane(const Worker *worker)
{
    const Preview *preview = worker->preview;
    if (preview == NULL || !preview->active)
        return 0;
    return preview->stage == PREVIEW_STAGE_PREFLIGHT ||
           preview->stage == PREVIEW_STAGE_DOWNLOAD ||
           preview->stage == PREVIEW_STAGE_CANCEL_WAIT ||
           preview->stage == PREVIEW_STAGE_PEEK;
}

static int preview_body_rect(LayoutRect *body)
{
    unsigned count = 0;
    const LayoutRect *regions = layout_regions(LAYOUT_PREVIEW, &count);

    if (regions == NULL || count == 0)
        return 0;
    *body = layout_card_body(regions[0]);
    return 1;
}

static size_t preview_body_width(void)
{
    LayoutRect body;

    if (!preview_body_rect(&body))
        return PREVIEW_FALLBACK_BODY_W;
    return (size_t)body.w;
}

/* The image fits the band's content area, not the whole card. */
static void preview_image_bounds(int *width, int *height)
{
    LayoutRect body;
    int content_h;

    if (!preview_body_rect(&body)) {
        *width = PREVIEW_FALLBACK_BODY_W;
        *height = PREVIEW_FALLBACK_CONTENT_H;
        return;
    }
    content_h = body.h - (int)PREVIEW_BAND_H;
    *width = body.w;
    *height = content_h > 0 ? content_h : 1;
}

static int preview_visible_lines(void)
{
    LayoutRect body;
    int lines;

    if (!preview_body_rect(&body))
        return PREVIEW_FALLBACK_VISIBLE_LINES;
    lines = (int)(((float)body.h - PREVIEW_BAND_H) / PREVIEW_LINE_H);
    return lines > 0 ? lines : 1;
}

static int preview_measure(void *ctx, uint32_t codepoint)
{
    (void)ctx;
    float width = draw_text_codepoint_width(TEXT_PX, codepoint);
    if (width <= 0.0f)
        return (int)TEXT_PX;
    return (int)(width + 0.5f);
}

static int preview_read_prefix(Worker *worker, const char *path,
                               unsigned char *buf, size_t cap, size_t *len)
{
    FsFile *file = NULL;
    FsResult open = worker->ports.fs->open(worker->ports.fs->ctx, path,
                                           FS_OPEN_READ, &file);
    if (open != FS_OK)
        return 0;

    size_t total = 0;
    while (total < cap) {
        size_t got = 0;
        FsResult result = worker->ports.fs->read(worker->ports.fs->ctx, file,
                                                 buf + total, cap - total,
                                                 &got);
        if (result == FS_END)
            break;
        if (result != FS_OK || got == 0) {
            worker->ports.fs->close(worker->ports.fs->ctx, file);
            *len = total;
            return result == FS_OK || result == FS_END;
        }
        total += got;
    }
    worker->ports.fs->close(worker->ports.fs->ctx, file);
    *len = total;
    return 1;
}

/* The ISO descriptor is beyond the first probe; one absolute read answers it
 * without reading the whole image. A failed probe only loses the archive
 * classification, never the preview. */
static int preview_read_sector(Worker *worker, const char *path,
                               unsigned char *buf, size_t cap, size_t *len)
{
    FsFile *file = NULL;
    *len = 0;
    if (worker->ports.fs->open(worker->ports.fs->ctx, path, FS_OPEN_READ,
                               &file) != FS_OK)
        return 0;

    size_t got = 0;
    FsResult result = worker->ports.fs->read_at(
        worker->ports.fs->ctx, file, PREVIEW_ISO_PROBE_OFFSET, buf, cap, &got);
    worker->ports.fs->close(worker->ports.fs->ctx, file);
    *len = got;
    return result == FS_OK || result == FS_END;
}

static int preview_stat_size(Worker *worker, const char *path,
                             uint64_t *size, int *known)
{
    FsEntry entry;
    if (worker->ports.fs->stat(worker->ports.fs->ctx, path, &entry) != FS_OK ||
        entry.type != FS_ENTRY_FILE)
        return 0;
    *size = entry.size;
    *known = entry.size_known;
    return 1;
}

static void preview_decode_image(Worker *worker, const unsigned char *bytes,
                                 size_t len)
{
    int max_width;
    int max_height;
    DecodeImage image;
    const char *reason = NULL;

    preview_image_bounds(&max_width, &max_height);
    if (decode_image(bytes, len, max_width, max_height, &image, &reason) !=
        DECODE_OK) {
        preview_fail(worker, reason != NULL ? reason : "IMAGE DECODE FAILED",
                     OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }
    preview_publish_pixels(worker, image.rgba, image.width, image.height);
    decode_image_free(&image);
    worker->preview->stage = PREVIEW_STAGE_DONE;
}

/* Drop an incomplete trailing UTF-8 sequence at the read cap. */
static size_t preview_utf8_trim(const unsigned char *bytes, size_t len)
{
    size_t lead = len;

    while (lead > 0 && (bytes[lead - 1] & 0xC0) == 0x80)
        lead--;
    if (lead == 0)
        return len;
    unsigned char c = bytes[lead - 1];
    size_t need = 0;
    if ((c & 0xE0) == 0xC0)
        need = 1;
    else if ((c & 0xF0) == 0xE0)
        need = 2;
    else if ((c & 0xF8) == 0xF0)
        need = 3;
    if (need == 0 || len - lead >= need)
        return len;
    return lead - 1;
}

static void preview_decode_text(Worker *worker, const unsigned char *bytes,
                                size_t len)
{
    DecodeText text;
    const char *reason = NULL;
    int width = (int)preview_body_width();

    memset(&text, 0, sizeof(text));
    DecodeResult result =
        decode_text(bytes, len, preview_measure, NULL, width, &text, &reason);
    if (result != DECODE_OK && len == PREVIEW_TEXT_MAX) {
        size_t trimmed = preview_utf8_trim(bytes, len);
        if (trimmed < len) {
            memset(&text, 0, sizeof(text));
            reason = NULL;
            result = decode_text(bytes, trimmed, preview_measure, NULL, width,
                                 &text, &reason);
        }
    }
    if (result != DECODE_OK) {
        /* R9: bytes that do not decode fall to the hex view rather than a
         * failure body. */
        size_t probe = len < PREVIEW_PROBE_BYTES ? len : PREVIEW_PROBE_BYTES;
        preview_publish_hex(worker, bytes, probe);
        worker->preview->stage = PREVIEW_STAGE_DONE;
        return;
    }
    preview_publish_text(worker, text.text, text.len);
    decode_text_free(&text);
    worker->preview->stage = PREVIEW_STAGE_DONE;
}

static void preview_local_text_file(Worker *worker, const char *path)
{
    unsigned char *bytes = malloc(PREVIEW_TEXT_MAX);
    size_t len = 0;
    if (bytes == NULL ||
        !preview_read_prefix(worker, path, bytes, PREVIEW_TEXT_MAX, &len)) {
        free(bytes);
        preview_fail(worker, "FILE UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    if (len == 0) {
        free(bytes);
        preview_publish_status(worker, UI_PREVIEW_EMPTY, NULL, 0, 0, 0, 0, 0);
        worker->preview->stage = PREVIEW_STAGE_DONE;
        worker->preview->active = 0;
        return;
    }
    preview_decode_text(worker, bytes, len);
    worker->preview->active = 0;
    free(bytes);
}

static void preview_local_image_file(Worker *worker, const char *path,
                                     uint64_t size, int size_known)
{
    if (size_known && size > PREVIEW_IMAGE_FILE_MAX) {
        preview_fail(worker, "IMAGE TOO LARGE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    size_t cap = PREVIEW_IMAGE_FILE_MAX;
    if (size_known && size > 0 && size < cap)
        cap = (size_t)size;
    unsigned char *bytes = malloc(cap);
    size_t len = 0;
    if (bytes == NULL ||
        !preview_read_prefix(worker, path, bytes, cap, &len)) {
        free(bytes);
        preview_fail(worker, "FILE UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    preview_decode_image(worker, bytes, len);
    worker->preview->active = 0;
    free(bytes);
}

static void preview_local_hex_file(Worker *worker, const char *path)
{
    Preview *preview = worker->preview;
    unsigned char *probe = preview->scratch;
    size_t len = 0;
    if (probe == NULL ||
        !preview_read_prefix(worker, path, probe, PREVIEW_PROBE_BYTES,
                             &len)) {
        preview_fail(worker, "FILE UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    preview_publish_hex(worker, probe, len);
    preview->stage = PREVIEW_STAGE_DONE;
    preview->active = 0;
}

/* --- archives ---------------------------------------------------------- */

static int preview_archive_read_at(void *ctx, uint64_t offset, void *buf,
                                   size_t cap, size_t *got)
{
    Worker *worker = ctx;
    Preview *preview = worker != NULL ? worker->preview : NULL;
    if (preview == NULL || preview->archive_file == NULL)
        return -1;
    FsResult result = worker->ports.fs->read_at(
        worker->ports.fs->ctx, preview->archive_file, offset, buf, cap, got);
    return result == FS_OK || result == FS_END ? 0 : -1;
}

static int preview_archive_begin(Worker *worker, const char *path)
{
    Preview *preview = worker->preview;
    uint64_t size = 0;
    int known = 0;
    if (!preview_stat_size(worker, path, &size, &known) || !known) {
        preview_fail(worker, "ARCHIVE UNAVAILABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return 0;
    }
    if (worker->ports.fs->open(worker->ports.fs->ctx, path, FS_OPEN_READ,
                               &preview->archive_file) != FS_OK) {
        preview->archive_file = NULL;
        preview_fail(worker, "ARCHIVE UNAVAILABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return 0;
    }
    preview->archive_size = size;
    int archive_total = 0;
    ArchiveIo io;
    io.ctx = worker;
    io.read_at = preview_archive_read_at;
    io.size = size;
    const char *reason = NULL;
    if (archive_open(&io, &preview->archive, &reason) != ARCHIVE_OK) {
        preview_archive_close(worker);
        preview_fail(worker, reason != NULL ? reason : "UNSUPPORTED ARCHIVE",
                     OP_CAUSE_APP, OP_STAGE_DATA);
        return 0;
    }
    if (archive_list(preview->archive, preview->archive_rows,
                     WORKER_LIST_CAP, &preview->archive_row_count,
                     &archive_total, &reason) != ARCHIVE_OK) {
        preview_archive_close(worker);
        preview_fail(worker, reason != NULL ? reason : "ARCHIVE CORRUPT",
                     OP_CAUSE_APP, OP_STAGE_DATA);
        return 0;
    }
    preview->archive_open = 1;
    preview->archive_dir[0] = '\0';
    preview->archive_depth = 0;
    return 1;
}

/* Copy the leaf and parent of a stored archive path. A trailing slash marks a
 * directory and is not part of its name. */
static void preview_split_archive_path(const char *stored, char *parent,
                                       size_t parent_cap, char *leaf,
                                       size_t leaf_cap)
{
    size_t len = stored != NULL ? strlen(stored) : 0;
    while (len > 0 && stored[len - 1] == '/')
        len--;
    size_t slash = len;
    while (slash > 0 && stored[slash - 1] != '/')
        slash--;
    size_t parent_len = slash > 0 ? slash - 1 : 0;
    if (parent_len >= parent_cap)
        parent_len = parent_cap > 0 ? parent_cap - 1 : 0;
    if (parent != NULL && parent_cap > 0) {
        memcpy(parent, stored, parent_len);
        parent[parent_len] = '\0';
    }
    size_t leaf_len = len > slash ? len - slash : 0;
    if (leaf_len >= leaf_cap)
        leaf_len = leaf_cap > 0 ? leaf_cap - 1 : 0;
    if (leaf != NULL && leaf_cap > 0) {
        memcpy(leaf, stored + slash, leaf_len);
        leaf[leaf_len] = '\0';
    }
}

static void preview_archive_publish_level(Worker *worker)
{
    Preview *preview = worker->preview;
    int count = 0;
    char parent[PATH_MAX_LEN];
    char leaf[PATH_NAME_MAX];

    for (int i = 0; i < preview->archive_row_count &&
                    count < WORKER_PREVIEW_ENTRIES;
         ++i) {
        ArchiveEntry *entry = &preview->archive_rows[i];
        preview_split_archive_path(entry->name, parent, sizeof(parent), leaf,
                                   sizeof(leaf));
        if (leaf[0] == '\0' || strcmp(parent, preview->archive_dir) != 0)
            continue;
        UiPreviewEntry *row = &preview->level_rows[count];
        memset(row, 0, sizeof(*row));
        /* The stored path keeps the breadcrumb derivable (R10). */
        fmt_copy(row->name, sizeof(row->name), entry->name);
        row->is_dir = entry->is_dir;
        row->size = entry->size;
        row->size_known = entry->size_known;
        preview->level_map[count] = i;
        /* KTD8: the card's extraction carries this flat index, never the
         * drawn name, so a stored path over the 256-byte name field still
         * resolves when the worker reopens the archive. */
        row->flat_index = preview->level_map[count];
        count++;
    }
    preview->level_count = count;
    preview_publish_entries(worker, preview->level_rows, count,
                            preview->archive_depth, 1);
    preview->stage = PREVIEW_STAGE_DONE;
}

/* U11/R25: the session key for a preview's passphrase. A local archive uses
 * its path, which the worker's table canonicalizes; a remote archive uses the
 * live site plus the remote path, stored verbatim so a case-sensitive remote
 * namespace cannot collide with a local one. */
static int preview_password_key(Worker *worker, char *out, size_t cap)
{
    Preview *preview = worker->preview;
    if (preview == NULL || out == NULL || cap == 0)
        return 0;
    out[0] = '\0';
    if (!preview->remote) {
        fmt_copy(out, cap, preview->path);
        return out[0] != '\0';
    }
    if (!worker->connecting_valid)
        return 0;
    const char *site = worker->connecting_site.name[0] != '\0'
                           ? worker->connecting_site.name
                           : worker->connecting_site.host;
    int n = snprintf(out, cap, "%s|%s", site, preview->path);
    return n > 0 && (size_t)n < cap;
}

/* One masked request for the card. A wrong value clears the memory before the
 * new token is issued, so a retry cannot silently reuse the rejected one. */
static void preview_password_request(Worker *worker, int flat, int wrong)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;

    char key[PATH_MAX_LEN];
    if (preview_password_key(worker, key, sizeof(key)))
        worker_password_clear(worker, key);
    worker_zero(key, sizeof(key));

    worker->password_seq++;
    if (worker->password_seq == 0)
        worker->password_seq++;
    preview->password_token = worker->password_seq;
    preview->password_flat = flat;
    preview->awaiting_password = 1;
    preview->stage = PREVIEW_STAGE_PASSWORD;
    preview->reason[0] = '\0';

    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_PASSWORD_REQUIRED);
    event.token = preview->password_token;
    event.again = wrong != 0;
    event.password_origin = UI_PASSWORD_ORIGIN_PREVIEW;
    event.remote = preview->remote;
    event.pane = preview->pane;
    fmt_copy(event.path, sizeof(event.path), preview->path);
    fmt_copy(event.detail, sizeof(event.detail), preview->name);
    emit(worker, &event);
}

/* The entry's bytes are already in hand: classify and publish exactly as the
 * random-access reader path always did. */
static void preview_archive_publish_body(Worker *worker, const char *name,
                                         unsigned char *bytes, size_t len)
{
    Preview *preview = worker->preview;
    PreviewBytes probe;
    probe.head = bytes;
    probe.head_len = len;
    probe.sector = len > PREVIEW_ISO_PROBE_OFFSET
                       ? bytes + PREVIEW_ISO_PROBE_OFFSET
                       : NULL;
    probe.sector_len =
        probe.sector != NULL ? len - PREVIEW_ISO_PROBE_OFFSET : 0;
    PreviewKind kind = preview_classify_bytes(name, &probe);

    if (kind == PREVIEW_KIND_IMAGE) {
        int max_width;
        int max_height;
        DecodeImage image;
        const char *decode_reason = NULL;

        preview_image_bounds(&max_width, &max_height);
        if (decode_image(bytes, len, max_width, max_height, &image,
                         &decode_reason) == DECODE_OK) {
            preview_publish_pixels(worker, image.rgba, image.width,
                                   image.height);
            decode_image_free(&image);
        } else {
            preview_fail(worker,
                         decode_reason != NULL ? decode_reason
                                               : "IMAGE DECODE FAILED",
                         OP_CAUSE_APP, OP_STAGE_DATA);
        }
    } else if (kind == PREVIEW_KIND_TEXT) {
        DecodeText text;
        const char *decode_reason = NULL;
        int width = (int)preview_body_width();
        size_t text_len = len < PREVIEW_TEXT_MAX ? len : PREVIEW_TEXT_MAX;
        if (decode_text(bytes, text_len, preview_measure, NULL, width, &text,
                        &decode_reason) == DECODE_OK) {
            preview_publish_text(worker, text.text, text.len);
            decode_text_free(&text);
        } else if (len == 0) {
            preview_publish_text(worker, NULL, 0);
        } else {
            preview_publish_hex(worker, bytes,
                                len < PREVIEW_PROBE_BYTES ? len
                                                          : PREVIEW_PROBE_BYTES);
        }
    } else {
        preview_publish_hex(worker, bytes,
                            len < PREVIEW_PROBE_BYTES ? len
                                                      : PREVIEW_PROBE_BYTES);
    }
    preview->stage = PREVIEW_STAGE_DONE;
}

/*
 * U11/R25: read one entry through the streaming reader so a passphrase can be
 * supplied. The card reader has no setter; the scan does, and it restarts the
 * iterator itself. The entry is found by its flat archive index, the same index
 * the level map stores, so a wrong value cannot resolve to another row.
 */
static ArchiveResult preview_archive_scan_entry(
    Worker *worker, int flat, const char *passphrase, unsigned char *buf,
    size_t cap, size_t *len, int *too_large, const char **reason)
{
    Preview *preview = worker->preview;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveResult result;
    size_t total = 0;
    size_t got = 0;

    if (len != NULL)
        *len = 0;
    if (too_large != NULL)
        *too_large = 0;
    if (preview == NULL || buf == NULL || len == NULL ||
        !preview->archive_open || preview->archive_file == NULL)
        return ARCHIVE_FAILED;

    memset(&io, 0, sizeof(io));
    io.ctx = worker;
    io.read_at = preview_archive_read_at;
    io.size = preview->archive_size;

    result = archive_scan_open(&io, NULL, NULL, &scan, reason);
    if (result != ARCHIVE_OK)
        return result;
    if (passphrase != NULL && passphrase[0] != '\0') {
        result = archive_scan_set_passphrase(scan, passphrase, reason);
        if (result != ARCHIVE_OK) {
            archive_scan_close(scan);
            return result;
        }
    }

    for (int i = 0; i <= flat; ++i) {
        result = archive_scan_next(scan, &entry, reason);
        if (result != ARCHIVE_OK) {
            archive_scan_close(scan);
            return result;
        }
    }
    if (entry.kind != ARCHIVE_STREAM_FILE) {
        archive_scan_close(scan);
        return ARCHIVE_FAILED;
    }

    if (entry.size_known && entry.size > (uint64_t)cap) {
        if (too_large != NULL)
            *too_large = 1;
        archive_scan_close(scan);
        return ARCHIVE_TOO_LARGE;
    }

    for (;;) {
        result = archive_scan_read(scan, buf + total, cap - total, &got,
                                   reason);
        if (result != ARCHIVE_OK) {
            archive_scan_close(scan);
            return result;
        }
        if (got == 0)
            break;
        total += got;
        if (total == cap) {
            /* One more byte decides fit versus too large without writing past
             * the caller's buffer. */
            unsigned char probe = 0;
            result = archive_scan_read(scan, &probe, 1, &got, reason);
            if (result != ARCHIVE_OK) {
                archive_scan_close(scan);
                return result;
            }
            if (got > 0) {
                if (too_large != NULL)
                    *too_large = 1;
                archive_scan_close(scan);
                return ARCHIVE_TOO_LARGE;
            }
            break;
        }
    }

    *len = total;
    archive_scan_close(scan);
    return ARCHIVE_OK;
}

/* A failed or unavailable entry ends the card with a visible reason. The AES
 * stop condition (D123) lands here: the prompt is never reopened. */
static void preview_archive_entry_fail(Worker *worker, ArchiveResult result,
                                       int too_large, const char *reason)
{
    if (result == ARCHIVE_ENCRYPTION_UNSUPPORTED) {
        preview_fail(worker, "ENCRYPTION UNAVAILABLE", OP_CAUSE_APP,
                     OP_STAGE_DATA);
        return;
    }
    preview_fail(worker,
                 too_large ? "ENTRY TOO LARGE"
                           : (reason != NULL ? reason : "ENTRY UNREADABLE"),
                 too_large ? OP_CAUSE_APP : OP_CAUSE_STORAGE, OP_STAGE_DATA);
}

static void preview_archive_entry(Worker *worker, int index)
{
    Preview *preview = worker->preview;
    if (index < 0 || index >= preview->level_count)
        return;
    int flat = preview->level_map[index];
    ArchiveEntry *entry = &preview->archive_rows[flat];

    if (entry->is_dir) {
        /* Descend: the stored path minus its trailing slash is the prefix. */
        size_t len = strlen(entry->name);
        while (len > 0 && entry->name[len - 1] == '/')
            len--;
        if (len >= sizeof(preview->archive_dir))
            len = sizeof(preview->archive_dir) - 1;
        memcpy(preview->archive_dir, entry->name, len);
        preview->archive_dir[len] = '\0';
        preview->archive_depth++;
        preview_archive_publish_level(worker);
        return;
    }

    unsigned char *bytes = malloc(PREVIEW_ENTRY_MAX);
    if (bytes == NULL) {
        preview_fail(worker, "ENTRY TOO LARGE", OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }
    size_t len = 0;
    int too_large = 0;
    const char *reason = NULL;
    char key[PATH_MAX_LEN];
    char remembered[WORKER_PASSWORD_MAX + 1];
    int have_remembered = 0;

    if (preview_password_key(worker, key, sizeof(key)))
        have_remembered = worker_password_lookup(worker, key, remembered,
                                                 sizeof(remembered));
    worker_zero(key, sizeof(key));

    ArchiveResult result;
    if (have_remembered) {
        result = preview_archive_scan_entry(worker, flat, remembered, bytes,
                                            PREVIEW_ENTRY_MAX, &len,
                                            &too_large, &reason);
        worker_zero(remembered, sizeof(remembered));
        if (result == ARCHIVE_PASSWORD_REQUIRED ||
            result == ARCHIVE_PASSWORD_WRONG) {
            /* R26: a remembered value the reader rejects is cleared, then the
             * card asks again with WRONG PASSWORD. R27: a 7z/RAR encryption
             * this build cannot use never opens the prompt. */
            free(bytes);
            if (preview_password_key(worker, key, sizeof(key)))
                worker_password_clear(worker, key);
            worker_zero(key, sizeof(key));
            if (archive_name_classify(preview->path) ==
                ARCHIVE_NAME_UNDECRYPTABLE) {
                preview_fail(worker, "ENCRYPTED - UNSUPPORTED", OP_CAUSE_APP,
                             OP_STAGE_DATA);
                return;
            }
            preview_password_request(worker, flat,
                                     result == ARCHIVE_PASSWORD_WRONG ? 1 : 0);
            return;
        }
    } else {
        result = archive_read_entry(preview->archive, flat, bytes,
                                    PREVIEW_ENTRY_MAX, &len, &too_large,
                                    &reason);
        if (result == ARCHIVE_PASSWORD_REQUIRED) {
            free(bytes);
            if (archive_name_classify(preview->path) ==
                ARCHIVE_NAME_UNDECRYPTABLE) {
                preview_fail(worker, "ENCRYPTED - UNSUPPORTED", OP_CAUSE_APP,
                             OP_STAGE_DATA);
                return;
            }
            preview_password_request(worker, flat, 0);
            return;
        }
    }

    if (result != ARCHIVE_OK) {
        free(bytes);
        preview_archive_entry_fail(worker, result, too_large, reason);
        return;
    }

    preview_archive_publish_body(worker, entry->name, bytes, len);
    free(bytes);
    preview->awaiting_password = 0;
}

/* The preview's answer to the one-field card. */
static void preview_password_submit(Worker *worker, const UiCommand *command)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->awaiting_password ||
        preview->password_token != command->prompt_id)
        return;
    if (!preview->archive_open || preview->password_flat < 0 ||
        preview->password_flat >= preview->archive_row_count) {
        preview_fail(worker, "ENTRY UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }

    size_t pass_len = strlen(command->text);
    if (pass_len > WORKER_PASSWORD_MAX) {
        emit_error(worker, preview->pane, "PASSWORD TOO LONG", OP_CAUSE_APP,
                   OP_STAGE_PLAN);
        preview_password_request(worker, preview->password_flat, 0);
        return;
    }
    if (pass_len == 0) {
        preview_password_request(worker, preview->password_flat, 0);
        return;
    }

    ArchiveEntry *entry = &preview->archive_rows[preview->password_flat];
    unsigned char *bytes = malloc(PREVIEW_ENTRY_MAX);
    if (bytes == NULL) {
        preview_fail(worker, "ENTRY TOO LARGE", OP_CAUSE_APP, OP_STAGE_DATA);
        return;
    }
    size_t len = 0;
    int too_large = 0;
    const char *reason = NULL;
    ArchiveResult result = preview_archive_scan_entry(
        worker, preview->password_flat, command->text, bytes,
        PREVIEW_ENTRY_MAX, &len, &too_large, &reason);
    if (result == ARCHIVE_OK) {
        char key[PATH_MAX_LEN];
        if (preview_password_key(worker, key, sizeof(key)))
            worker_password_remember(worker, key, command->text, pass_len);
        worker_zero(key, sizeof(key));
        preview_archive_publish_body(worker, entry->name, bytes, len);
        preview->awaiting_password = 0;
        free(bytes);
        return;
    }

    free(bytes);
    if (result == ARCHIVE_PASSWORD_REQUIRED ||
        result == ARCHIVE_PASSWORD_WRONG) {
        char key[PATH_MAX_LEN];
        if (preview_password_key(worker, key, sizeof(key)))
            worker_password_clear(worker, key);
        worker_zero(key, sizeof(key));
        preview_password_request(worker, preview->password_flat,
                                 result == ARCHIVE_PASSWORD_WRONG ? 1 : 0);
        return;
    }
    preview_archive_entry_fail(worker, result, too_large, reason);
}

static void preview_password_cancel(Worker *worker,
                                    const UiCommand *command)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->awaiting_password ||
        preview->password_token != command->prompt_id)
        return;
    preview->awaiting_password = 0;
    /* R25: the read does not start; the card behind the prompt keeps the
     * required word and no spool is left behind. */
    preview_fail(worker, "PASSWORD REQUIRED", OP_CAUSE_USER, OP_STAGE_DATA);
}

/* --- folders and local files ------------------------------------------- */

static int preview_entry_compare(const void *a, const void *b)
{
    const UiPreviewEntry *left = a;
    const UiPreviewEntry *right = b;
    if (left->is_dir != right->is_dir)
        return left->is_dir ? -1 : 1;
    const char *l = left->name;
    const char *r = right->name;
    while (*l != '\0' && *r != '\0') {
        char lc = *l;
        char rc = *r;
        if (lc >= 'A' && lc <= 'Z')
            lc = (char)(lc - 'A' + 'a');
        if (rc >= 'A' && rc <= 'Z')
            rc = (char)(rc - 'A' + 'a');
        if (lc != rc)
            return lc < rc ? -1 : 1;
        l++;
        r++;
    }
    if (*l == *r)
        return 0;
    return *l == '\0' ? -1 : 1;
}

static void preview_local_folder(Worker *worker, const char *path)
{
    Preview *preview = worker->preview;
    FsPort *fs = worker->ports.fs;
    FsDir *dir = NULL;

    if (fs->list_open(fs->ctx, path, &dir) != FS_OK) {
        preview_fail(worker, "FOLDER UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    int count = 0;
    FsEntry entry;
    FsResult listed = FS_END;
    while ((listed = fs->list_next(fs->ctx, dir, &entry)) == FS_OK) {
        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0)
            continue;
        if (count >= WORKER_PREVIEW_ENTRIES)
            continue;
        UiPreviewEntry *row = &preview->peek_rows[count];
        memset(row, 0, sizeof(*row));
        fmt_copy(row->name, sizeof(row->name), entry.name);
        row->is_dir = entry.type == FS_ENTRY_DIR;
        row->size = entry.size;
        row->size_known = entry.size_known;
        count++;
    }
    fs->list_close(fs->ctx, dir);
    if (listed != FS_END) {
        preview_fail(worker, "FOLDER UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    preview->peek_count = count;
    qsort(preview->peek_rows, (size_t)count, sizeof(UiPreviewEntry),
          preview_entry_compare);
    preview_publish_entries(worker, preview->peek_rows, count, 0, 0);
    preview->stage = PREVIEW_STAGE_DONE;
    preview->active = 0;
}

static void preview_local_file(Worker *worker)
{
    Preview *preview = worker->preview;
    unsigned char *probe = preview->scratch;
    size_t probe_len = 0;
    uint64_t size = 0;
    int size_known = 0;

    if (probe == NULL ||
        !preview_stat_size(worker, preview->path, &size, &size_known) ||
        !preview_read_prefix(worker, preview->path, probe,
                             PREVIEW_PROBE_BYTES, &probe_len)) {
        preview_fail(worker, "FILE UNREADABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_DATA);
        return;
    }
    if (size_known && size == 0) {
        preview_publish_status(worker, UI_PREVIEW_EMPTY, NULL, 0, 0, 0, 0, 0);
        preview->stage = PREVIEW_STAGE_DONE;
        preview->active = 0;
        return;
    }

    PreviewBytes bytes;
    bytes.head = probe;
    bytes.head_len = probe_len;
    bytes.sector = NULL;
    bytes.sector_len = 0;
    if (preview_needs_iso_probe(preview->name) && preview->sector != NULL) {
        size_t sector_len = 0;
        if (preview_read_sector(worker, preview->path, preview->sector,
                                PREVIEW_PROBE_BYTES, &sector_len)) {
            bytes.sector = preview->sector;
            bytes.sector_len = sector_len;
        }
    }

    PreviewKind kind = preview_classify_bytes(preview->name, &bytes);
    preview->kind = kind;
    preview->classified = 1;
    switch (kind) {
    case PREVIEW_KIND_IMAGE:
        preview_local_image_file(worker, preview->path, size, size_known);
        break;
    case PREVIEW_KIND_ARCHIVE:
        if (preview_archive_begin(worker, preview->path))
            preview_archive_publish_level(worker);
        break;
    case PREVIEW_KIND_PACKAGE:
        preview_publish_status(worker, UI_PREVIEW_PACKAGE_UNLISTABLE, NULL, 0,
                               0, 0, 0, 0);
        preview->stage = PREVIEW_STAGE_DONE;
        preview->active = 0;
        break;
    case PREVIEW_KIND_TEXT:
        preview_local_text_file(worker, preview->path);
        break;
    case PREVIEW_KIND_HEX:
    default:
        preview_local_hex_file(worker, preview->path);
        break;
    }
}

/* --- remote folder peek ------------------------------------------------ */

static void preview_remote_peek(Worker *worker)
{
    Preview *preview = worker->preview;
    char normalized[PATH_MAX_LEN];

    int hard_busy = worker->transfer_active || xfer_busy(&worker->queue) ||
                    worker->folder_job != NULL ||
                    worker_walk_active(worker) ||
                    ftp_server_busy(worker->server) || worker->pending.valid;
    if (!hard_busy && !preview_lane_free(worker)) {
        /* The client is finishing our own previous operation or the folder
         * probe; wait a step rather than refusing a rebind (KTD11). */
        preview->peek_waiting = 1;
        preview->stage = PREVIEW_STAGE_START;
        return;
    }
    if (hard_busy ||
        !ftp_remote_normalize(ftp_client_cwd_text(worker->client),
                              preview->path, normalized,
                              sizeof(normalized))) {
        preview_publish_status(worker, UI_PREVIEW_REFUSED, NULL, 0, 0, 0, 0,
                               0);
        preview->stage = PREVIEW_STAGE_DONE;
        preview->active = 0;
        if (!preview->mute)
            preview_record_failure(worker, "NETWORK BUSY", OP_CAUSE_APP,
                                   OP_STAGE_COMMAND);
        return;
    }
    preview->peek_waiting = 0;
    preview->peek_outstanding = 1;
    preview->peek_discard = 0;
    preview->peek_count = 0;
    preview->stage = PREVIEW_STAGE_PEEK;
    if (ftp_client_list(worker->client, normalized) != FTP_CLIENT_OK) {
        preview->peek_outstanding = 0;
        preview_fail(worker, "NETWORK BUSY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return;
    }
    preview_publish_status(worker, UI_PREVIEW_READING, NULL, 0, 0, 0, 0, 0);
}

/* --- remote file download ---------------------------------------------- */

static void preview_request_confirm(Worker *worker)
{
    Preview *preview = worker->preview;
    HandoffConfirm request;
    memset(&request, 0, sizeof(request));
    request.valid = 1;
    request.kind = UI_CONFIRM_PREVIEW_SIZE;
    request.pane = (int)preview->pane;
    request.item_count = 1;
    request.items[0].size = preview->hint_size;
    request.items[0].size_known = preview->hint_known;
    fmt_copy(request.items[0].name, sizeof(request.items[0].name),
             preview->name);
    if (preview->hint_known) {
        char size[32];
        char name[80];
        fmt_size(size, sizeof(size), preview->hint_size, 1);
        fmt_copy(name, sizeof(name), preview->name);
        snprintf(request.context, sizeof(request.context), "%s  %s", name,
                 size);
    } else {
        fmt_copy(request.context, sizeof(request.context), preview->name);
    }
    confirm_request(worker, &request);
    preview->stage = PREVIEW_STAGE_CONFIRM;
}

static void preview_start_download(Worker *worker)
{
    Preview *preview = worker->preview;
    FsPort *fs = worker->ports.fs;

    preview->need_preflight = 0;
    if (!worker->connected) {
        preview_fail(worker, "NOT CONNECTED", OP_CAUSE_NETWORK,
                     OP_STAGE_CONNECT);
        return;
    }
    if (!preview_lane_free(worker)) {
        preview->stage = PREVIEW_STAGE_QUEUED;
        if (!preview->queued_published) {
            preview_publish_status(worker, UI_PREVIEW_QUEUED, NULL, 0, 0, 0, 0,
                                   0);
            preview->queued_published = 1;
        }
        return;
    }

    uint64_t need = preview->confirmed_known ? preview->confirmed
                                             : WORKER_PREVIEW_GATE_BYTES;
    FsResult mkdir = fs->mkdir(fs->ctx, STORE_SPOOL_DIR);
    FsEntry entry;
    int spool_dir = mkdir == FS_OK ||
                    (fs->stat(fs->ctx, STORE_SPOOL_DIR, &entry) == FS_OK &&
                     entry.type == FS_ENTRY_DIR);
    if (!spool_dir) {
        preview_fail(worker, "SPOOL UNAVAILABLE", OP_CAUSE_STORAGE,
                     OP_STAGE_PLAN);
        return;
    }
    FsFreeSpace space;
    memset(&space, 0, sizeof(space));
    if (fs->free_space(fs->ctx, STORE_SPOOL_DIR, &space) == FS_OK &&
        space.known && space.bytes < need) {
        preview_fail(worker, "NOT ENOUGH SPACE", OP_CAUSE_STORAGE,
                     OP_STAGE_PLAN);
        return;
    }

    preview->stage = PREVIEW_STAGE_DOWNLOAD;
    preview->download_active = 1;
    preview->received = 0;
    preview->start_ms = now_ms(worker);
    preview->mirror_len = 0;
    preview->classified = 0;
    preview->hex_stop = 0;
    preview->ceiling = 0;
    preview->oversize = 0;

    FtpClientTransfer transfer;
    memset(&transfer, 0, sizeof(transfer));
    transfer.remote_path = preview->path;
    transfer.local_path = STORE_SPOOL_FILE;
    transfer.total = preview->confirmed_known ? preview->confirmed : 0;
    transfer.total_known = preview->confirmed_known;
    FtpClientResult result =
        ftp_client_download(worker->client, &transfer, NULL);
    if (result != FTP_CLIENT_OK) {
        preview->download_active = 0;
        preview_fail(worker,
                     result == FTP_CLIENT_LOCAL_FAILED
                         ? "SPOOL OPEN FAILED"
                         : "TRANSFER REFUSED",
                     result == FTP_CLIENT_LOCAL_FAILED ? OP_CAUSE_STORAGE
                                                       : OP_CAUSE_APP,
                     OP_STAGE_TRANSFER);
        return;
    }

    HandoffEvent started;
    event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
    started.pane = (int)preview->pane;
    started.direction = XFER_DIR_PREVIEW;
    started.direction_known = 1;
    started.total = transfer.total;
    started.total_known = transfer.total_known;
    started.item_index = 1;
    started.item_total = 1;
    fmt_copy(started.detail, sizeof(started.detail), preview->name);
    fmt_copy(started.path, sizeof(started.path), preview->path);
    preview->lane_started = 1;
    emit(worker, &started);
}

static void preview_remote_gate(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview->hint_known &&
        preview->hint_size > WORKER_PREVIEW_GATE_BYTES) {
        preview_request_confirm(worker);
        return;
    }
    if (!preview->hint_known) {
        preview_request_confirm(worker);
        return;
    }
    preview->confirmed = preview->hint_size;
    preview->confirmed_known = 1;
    preview_start_download(worker);
}

static void preview_preflight_done(Worker *worker,
                                   const FtpClientEvent *event)
{
    Preview *preview = worker->preview;
    if (event->ok && event->exists && event->file_size_known) {
        preview->hint_size = event->file_size;
        preview->hint_known = 1;
    }
    preview_remote_gate(worker);
}

static void preview_start_preflight(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview->hint_known &&
        preview->hint_size <= WORKER_PREVIEW_GATE_BYTES) {
        /* The listing already answers. The download's own SIZE stays the
         * authority (KTD7), and it runs inside the RETR. */
        preview->confirmed = preview->hint_size;
        preview->confirmed_known = 1;
        preview_start_download(worker);
        return;
    }
    if (!preview_lane_free(worker)) {
        preview->stage = PREVIEW_STAGE_QUEUED;
        if (!preview->queued_published) {
            preview_publish_status(worker, UI_PREVIEW_QUEUED, NULL, 0, 0, 0, 0,
                                   0);
            preview->queued_published = 1;
        }
        return;
    }
    preview->stage = PREVIEW_STAGE_PREFLIGHT;
    FtpClientResult result =
        ftp_client_size(worker->client, preview->path);
    if (result != FTP_CLIENT_OK) {
        /* SIZE is a preflight, not the authority: an unavailable answer falls
         * back to the listing hint, and an unknown one asks (KTD7). */
        preview->stage = PREVIEW_STAGE_START;
        preview_remote_gate(worker);
    }
}

static void preview_finish_cancel(Worker *worker)
{
    Preview *preview = worker->preview;
    /* The spool is the remote archive's open file: close it before remove. */
    preview_drop_spool(worker);
    preview->download_active = 0;
    preview->stage = PREVIEW_STAGE_DONE;
    preview->active = 0;
    preview_emit_terminal(worker, 0, 1, "PREVIEW CANCELLED");
    preview->mute = 0;
    /* A begin that arrived during the abort starts from preview_pump once the
     * client is READY and the lane is actually free. */
}

static void preview_terminal_cleanup(Worker *worker)
{
    Preview *preview = worker->preview;
    /* The spool is the remote archive's open file: close it before remove. */
    preview_drop_spool(worker);
    preview->download_active = 0;
    preview->active = 0;
    preview->stage = PREVIEW_STAGE_DONE;
}

static void preview_download_done(Worker *worker,
                                  const FtpClientEvent *event)
{
    Preview *preview = worker->preview;
    preview->download_active = 0;

    if (preview->mute) {
        preview_finish_cancel(worker);
        return;
    }

    if (preview->oversize) {
        preview_terminal_cleanup(worker);
        if (!preview->mute)
            preview_publish_status(worker, UI_PREVIEW_FAILURE,
                                   "FILE LARGER THAN CONFIRMED",
                                   strlen("FILE LARGER THAN CONFIRMED"), 0, 0,
                                   0, 0);
        preview_emit_terminal(worker, 0, 0, "FILE LARGER THAN CONFIRMED");
        preview->stage = PREVIEW_STAGE_DONE;
        return;
    }

    if (preview->hex_stop) {
        preview_terminal_cleanup(worker);
        preview_emit_terminal(worker, 1, 0, "STOPPED AT 4096 BYTES");
        preview->stage = PREVIEW_STAGE_DONE;
        return;
    }

    if (preview->ceiling) {
        preview_terminal_cleanup(worker);
        preview_emit_terminal(worker, 1, 0, "TRUNCATED AT 5 MB");
        preview->stage = PREVIEW_STAGE_DONE;
        return;
    }

    if (!event->ok) {
        preview_terminal_cleanup(worker);
        preview_fail(worker,
                     event->detail != NULL ? event->detail
                                           : "TRANSFER FAILED",
                     event->cause, event->stage);
        preview_emit_terminal(worker, 0, 0,
                              event->detail != NULL ? event->detail
                                                    : "TRANSFER FAILED");
        return;
    }

    /* The commit rename has landed; read the spool only now (KTD6). */
    if (!preview->classified) {
        PreviewBytes bytes;
        bytes.head = preview->mirror;
        bytes.head_len = preview->mirror_len;
        bytes.sector = preview->mirror_len > PREVIEW_ISO_PROBE_OFFSET
                           ? preview->mirror + PREVIEW_ISO_PROBE_OFFSET
                           : NULL;
        bytes.sector_len = bytes.sector != NULL
                               ? preview->mirror_len -
                                     PREVIEW_ISO_PROBE_OFFSET
                               : 0;
        preview->kind = preview_classify_bytes(preview->name, &bytes);
        preview->classified = 1;
    }

    if (preview->received == 0) {
        preview_terminal_cleanup(worker);
        preview_publish_status(worker, UI_PREVIEW_EMPTY, NULL, 0, 0, 0, 0, 0);
        preview_emit_terminal(worker, 1, 0, NULL);
        return;
    }

    switch (preview->kind) {
    case PREVIEW_KIND_IMAGE: {
        /* A confirmed remote image is downloaded in full; the 5 MB constant
         * is only the confirmation threshold, never a content cap. */
        size_t image_cap = preview->received > 0
                               ? (size_t)preview->received
                               : (size_t)PREVIEW_IMAGE_FILE_MAX;
        if (image_cap > PREVIEW_IMAGE_FILE_MAX) {
            preview_fail(worker, "IMAGE TOO LARGE", OP_CAUSE_STORAGE,
                         OP_STAGE_DATA);
            return;
        }
        unsigned char *bytes = malloc(image_cap);
        size_t len = 0;
        if (bytes == NULL ||
            !preview_read_prefix(worker, STORE_SPOOL_FILE, bytes,
                                 image_cap, &len)) {
            free(bytes);
            preview_terminal_cleanup(worker);
            preview_fail(worker, "FILE UNREADABLE", OP_CAUSE_STORAGE,
                         OP_STAGE_DATA);
            preview_emit_terminal(worker, 0, 0, "FILE UNREADABLE");
            return;
        }
        preview_terminal_cleanup(worker);
        preview_decode_image(worker, bytes, len);
        free(bytes);
        preview_emit_terminal(
            worker, preview->stage == PREVIEW_STAGE_DONE &&
                        preview->reason[0] == '\0',
            0, preview->reason[0] != '\0' ? preview->reason : NULL);
        break;
    }
    case PREVIEW_KIND_TEXT: {
        unsigned char *bytes = malloc(PREVIEW_TEXT_MAX);
        size_t len = 0;
        if (bytes == NULL ||
            !preview_read_prefix(worker, STORE_SPOOL_FILE, bytes,
                                 PREVIEW_TEXT_MAX, &len)) {
            free(bytes);
            preview_terminal_cleanup(worker);
            preview_fail(worker, "FILE UNREADABLE", OP_CAUSE_STORAGE,
                         OP_STAGE_DATA);
            preview_emit_terminal(worker, 0, 0, "FILE UNREADABLE");
            return;
        }
        preview_terminal_cleanup(worker);
        preview_decode_text(worker, bytes, len);
        free(bytes);
        preview_emit_terminal(worker, 1, 0, NULL);
        break;
    }
    case PREVIEW_KIND_ARCHIVE:
        /* R10: the committed spool is the archive. Keep it open for the
         * card's listing; closing the card removes it (R16). */
        preview->download_active = 0;
        preview->stage = PREVIEW_STAGE_DONE;
        if (preview_archive_begin(worker, STORE_SPOOL_FILE)) {
            preview->active = 1;
            preview_archive_publish_level(worker);
            preview->stage = PREVIEW_STAGE_DONE;
            preview_emit_terminal(worker, 1, 0, NULL);
        } else {
            preview_terminal_cleanup(worker);
            preview_emit_terminal(worker, 0, 0,
                                  preview->reason[0] != '\0'
                                      ? preview->reason
                                      : "UNSUPPORTED ARCHIVE");
        }
        break;
    case PREVIEW_KIND_HEX:
    case PREVIEW_KIND_PACKAGE:
    default: {
        preview_terminal_cleanup(worker);
        preview_publish_hex(worker, preview->mirror,
                            preview->mirror_len < PREVIEW_PROBE_BYTES
                                ? preview->mirror_len
                                : PREVIEW_PROBE_BYTES);
        preview->stage = PREVIEW_STAGE_DONE;
        preview_emit_terminal(worker, 1, 0, NULL);
        break;
    }
    }
}

static void preview_client_progress(Worker *worker,
                                    const FtpClientEvent *event)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->download_active)
        return;
    if (preview->stage != PREVIEW_STAGE_DOWNLOAD)
        return;

    if (preview->confirmed_known && event->total_known &&
        event->total > preview->confirmed) {
        preview->oversize = 1;
        preview->stage = PREVIEW_STAGE_CANCEL_WAIT;
        preview_publish_status(worker, UI_PREVIEW_FAILURE,
                               "FILE LARGER THAN CONFIRMED",
                               strlen("FILE LARGER THAN CONFIRMED"), 0, 0, 0,
                               0);
        if (ftp_client_cancel(worker->client) != FTP_CLIENT_OK) {
            preview->download_active = 0;
            preview_finish_cancel(worker);
        }
        return;
    }

    preview->received = event->bytes;
    if (event->data != NULL && event->data_len > 0) {
        size_t room = PREVIEW_MIRROR_BYTES - preview->mirror_len;
        size_t copy = event->data_len < room ? event->data_len : room;
        if (copy > 0) {
            memcpy(preview->mirror + preview->mirror_len, event->data, copy);
            preview->mirror_len += copy;
        }
    }

    /* A file that outgrows what the confirmation approved is the one case the
     * download's own SIZE may not report (a server without SIZE). */
    if (preview->confirmed_known &&
        preview->received > preview->confirmed) {
        preview->oversize = 1;
        preview->stage = PREVIEW_STAGE_CANCEL_WAIT;
        preview_publish_status(worker, UI_PREVIEW_FAILURE,
                               "FILE LARGER THAN CONFIRMED",
                               strlen("FILE LARGER THAN CONFIRMED"), 0, 0, 0,
                               0);
        if (ftp_client_cancel(worker->client) != FTP_CLIENT_OK) {
            preview->download_active = 0;
            preview_finish_cancel(worker);
        }
        return;
    }

    int complete = event->total_known && event->bytes >= event->total;
    /* An ISO's first 4 KiB say nothing; wait for the sector-16 signature
     * before deciding, or the generic probe would stop a listable image at
     * the hex cap (KTD13). */
    int iso_wait = preview_needs_iso_probe(preview->name) && !complete &&
                   preview->mirror_len <
                       PREVIEW_ISO_PROBE_OFFSET + 6;
    if (!preview->classified && !iso_wait &&
        (preview->mirror_len >= PREVIEW_PROBE_BYTES || complete)) {
        size_t probe = preview->mirror_len < PREVIEW_PROBE_BYTES
                           ? preview->mirror_len
                           : PREVIEW_PROBE_BYTES;
        PreviewBytes bytes;
        bytes.head = preview->mirror;
        bytes.head_len = probe;
        bytes.sector = preview->mirror_len > PREVIEW_ISO_PROBE_OFFSET
                           ? preview->mirror + PREVIEW_ISO_PROBE_OFFSET
                           : NULL;
        bytes.sector_len = bytes.sector != NULL
                               ? preview->mirror_len -
                                     PREVIEW_ISO_PROBE_OFFSET
                               : 0;
        preview->kind = preview_classify_bytes(preview->name, &bytes);
        preview->classified = 1;
        if (preview->kind == PREVIEW_KIND_IMAGE) {
            preview_publish_status(worker, UI_PREVIEW_FETCHING_IMAGE, NULL, 0,
                                   0, 0, 0, 0);
        } else if (preview->kind == PREVIEW_KIND_TEXT) {
            int lines = preview_text_lines(preview->mirror,
                                           preview->mirror_len);
            preview_publish_status(
                worker, UI_PREVIEW_FETCHING_TEXT, preview->mirror,
                preview->mirror_len, 0, 0, lines > preview_visible_lines(), 0);
        } else if (preview->mirror_len >= PREVIEW_PROBE_BYTES) {
            preview->hex_stop = 1;
            preview->stage = PREVIEW_STAGE_CANCEL_WAIT;
            preview_publish_hex(worker, preview->mirror,
                                PREVIEW_PROBE_BYTES);
            if (ftp_client_cancel(worker->client) != FTP_CLIENT_OK) {
                preview->download_active = 0;
                preview_finish_cancel(worker);
            }
            return;
        }
    } else if (preview->classified &&
               preview->kind == PREVIEW_KIND_TEXT) {
        int lines = preview_text_lines(preview->mirror, preview->mirror_len);
        preview_publish_status(worker, UI_PREVIEW_FETCHING_TEXT,
                               preview->mirror, preview->mirror_len, 0, 0,
                               lines > preview_visible_lines(), 0);
    } else if (preview->classified &&
               preview->kind == PREVIEW_KIND_IMAGE) {
        preview_publish_status(worker, UI_PREVIEW_FETCHING_IMAGE, NULL, 0, 0,
                               0, 0, 0);
    }

    if (!preview->confirmed_known &&
        preview->received >= WORKER_PREVIEW_GATE_BYTES) {
        preview->ceiling = 1;
        preview->stage = PREVIEW_STAGE_CANCEL_WAIT;
        if (preview->kind == PREVIEW_KIND_TEXT) {
            int lines =
                preview_text_lines(preview->mirror, preview->mirror_len);
            preview_publish_status(worker, UI_PREVIEW_TRUNCATED,
                                   preview->mirror, preview->mirror_len, 0, 0,
                                   lines > preview_visible_lines(), 1);
        } else {
            preview_publish_status(worker, UI_PREVIEW_TRUNCATED, NULL, 0, 0,
                                   0, 0, 1);
        }
        if (ftp_client_cancel(worker->client) != FTP_CLIENT_OK) {
            preview->download_active = 0;
            preview_finish_cancel(worker);
        }
    }

    preview_emit_progress(worker);
}

static void preview_emit_progress(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    HandoffEvent progress;
    event_init(&progress, HANDOFF_EVT_PROGRESS);
    progress.pane = (int)preview->pane;
    progress.direction = XFER_DIR_PREVIEW;
    progress.direction_known = 1;
    progress.bytes = preview->received;
    progress.total = preview->confirmed_known ? preview->confirmed
                                              : WORKER_PREVIEW_GATE_BYTES;
    progress.total_known = preview->confirmed_known;
    progress.item_index = 1;
    progress.item_total = 1;
    if (preview->start_ms != 0) {
        uint64_t elapsed = now_ms(worker) - preview->start_ms;
        progress.elapsed_ms = elapsed;
        progress.elapsed_known = elapsed > 0;
        if (elapsed > 0)
            progress.rate = preview->received * 1000u / elapsed;
        progress.rate_known = elapsed > 0;
    }
    emit(worker, &progress);
}

static int preview_client_done(Worker *worker, const FtpClientEvent *event)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->active)
        return 0;
    if (event->operation == FTP_CLIENT_OP_STAT &&
        preview->stage == PREVIEW_STAGE_PREFLIGHT) {
        preview_preflight_done(worker, event);
        return 1;
    }
    if (event->operation == FTP_CLIENT_OP_STAT &&
        preview->stage == PREVIEW_STAGE_CANCEL_WAIT &&
        !preview->download_active) {
        preview_finish_cancel(worker);
        return 1;
    }
    if (event->operation == FTP_CLIENT_OP_DOWNLOAD &&
        (preview->stage == PREVIEW_STAGE_DOWNLOAD ||
         preview->stage == PREVIEW_STAGE_CANCEL_WAIT)) {
        preview_download_done(worker, event);
        return 1;
    }
    return 0;
}

static int preview_listing_begin(Worker *worker, const FtpClientEvent *event)
{
    (void)event;
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->peek_outstanding)
        return 0;
    preview->peek_count = 0;
    return 1;
}

static int preview_listing_row(Worker *worker, const FtpClientEvent *event)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->peek_outstanding || event->row == NULL)
        return 0;
    if (preview->peek_discard || !preview->active ||
        preview->stage != PREVIEW_STAGE_PEEK)
        return 1;
    if (preview->peek_count >= WORKER_PREVIEW_ENTRIES)
        return 1;
    UiPreviewEntry *row = &preview->peek_rows[preview->peek_count];
    memset(row, 0, sizeof(*row));
    fmt_copy(row->name, sizeof(row->name), event->row->name);
    row->is_dir = event->row->type == LISTING_DIR;
    row->size = event->row->size;
    row->size_known = event->row->size_known;
    preview->peek_count++;
    return 1;
}

static int preview_listing_end(Worker *worker, const FtpClientEvent *event)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->peek_outstanding)
        return 0;
    preview->peek_outstanding = 0;
    if (preview->peek_discard || !preview->active ||
        preview->stage != PREVIEW_STAGE_PEEK) {
        preview->peek_discard = 0;
        return 1;
    }
    if (!event->ok) {
        preview_fail(worker, "READING FAILED", OP_CAUSE_NETWORK,
                     OP_STAGE_DATA);
        return 1;
    }
    qsort(preview->peek_rows, (size_t)preview->peek_count,
          sizeof(UiPreviewEntry), preview_entry_compare);
    preview_publish_entries(worker, preview->peek_rows, preview->peek_count,
                            0, 0);
    preview->stage = PREVIEW_STAGE_DONE;
    preview->active = 0;
    return 1;
}

/* --- begin, cancel, and the command surface ---------------------------- */

static void preview_start(Worker *worker, const UiCommand *command)
{
    Preview *preview = worker->preview;
    preview_reset_fields(worker);
    preview->active = 1;
    preview->mute = 0;
    preview->pane = command->pane;
    preview->remote = !ui_pane_is_local(command->pane);
    preview->hint_size = command->total;
    preview->hint_known = command->total_known;
    fmt_copy(preview->path, sizeof(preview->path), command->path);
    fmt_copy(preview->name, sizeof(preview->name),
             preview->remote ? remote_last_name(command->path)
                             : last_name(command->path));
    preview->stage = PREVIEW_STAGE_START;

    if (command->source_type == UI_ROW_DIR ||
        command->source_type == UI_ROW_UP) {
        char path[PATH_MAX_LEN];
        fmt_copy(path, sizeof(path), command->path);
        if (!preview->remote) {
            Path canonical;
            if (path_canonicalize(path, &canonical) == PATH_OK)
                preview_local_folder(worker, canonical.text);
            else
                preview_fail(worker, "FOLDER UNREADABLE", OP_CAUSE_APP,
                             OP_STAGE_DATA);
        } else {
            preview_remote_peek(worker);
        }
        return;
    }

    if (!preview->remote) {
        preview_local_file(worker);
        return;
    }
    preview->need_preflight = 1;
    /* START is pumped from worker_step, where the lane is known idle or not. */
}

static void preview_cancel_internal(Worker *worker)
{
    Preview *preview = worker->preview;
    preview->mute = 1;
    if (preview->stage == PREVIEW_STAGE_DOWNLOAD ||
        preview->stage == PREVIEW_STAGE_PREFLIGHT) {
        preview->stage = PREVIEW_STAGE_CANCEL_WAIT;
        if (ftp_client_cancel(worker->client) != FTP_CLIENT_OK)
            preview_finish_cancel(worker);
        return;
    }
    if (preview->stage == PREVIEW_STAGE_PEEK &&
        preview->peek_outstanding) {
        /* KTD11: never abort a started peek. Its rows are dropped at the end
         * and nothing is published after this. */
        preview->peek_discard = 1;
        preview->active = 0;
        preview->stage = PREVIEW_STAGE_IDLE;
        return;
    }
    /* The spool is the remote archive's open file: close it before remove. */
    preview_drop_spool(worker);
    preview->download_active = 0;
    preview->active = 0;
    preview->awaiting_password = 0;
    preview->stage = PREVIEW_STAGE_IDLE;
    preview->mute = 0;
}

static void preview_begin(Worker *worker, const UiCommand *command)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;

    if (preview->begin_pending) {
        /* A newer begin supersedes the one waiting for the old transfer. */
        preview->begin_pending = 0;
    }
    if (preview->active || preview->stage != PREVIEW_STAGE_IDLE ||
        preview->peek_outstanding) {
        if (preview->stage == PREVIEW_STAGE_CANCEL_WAIT ||
            preview->stage == PREVIEW_STAGE_PREFLIGHT ||
            preview->stage == PREVIEW_STAGE_DOWNLOAD ||
            (preview->stage == PREVIEW_STAGE_PEEK &&
             preview->peek_outstanding)) {
            preview->begin_pending = 1;
            preview->pending_pane = command->pane;
            preview->pending_type = (uint8_t)command->source_type;
            preview->pending_size = command->total;
            preview->pending_size_known = command->total_known;
            fmt_copy(preview->pending_path, sizeof(preview->pending_path),
                     command->path);
            preview_cancel_internal(worker);
            return;
        }
        preview_cancel_internal(worker);
    }
    preview_start(worker, command);
}

static void preview_cancel_command(Worker *worker, const UiCommand *command)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->active)
        return;
    if (command->path[0] != '\0' && strcmp(command->path, preview->path) != 0)
        return;
    if (preview->stage == PREVIEW_STAGE_CONFIRM) {
        /* R19: a refused size confirmation leaves the card open with its
         * reason and starts nothing (KTD7). */
        preview->stage = PREVIEW_STAGE_DONE;
        preview->active = 0;
        preview_publish_status(worker, UI_PREVIEW_FAILURE, "NOT PREVIEWED",
                               strlen("NOT PREVIEWED"), 0, 0, 0, 0);
        return;
    }
    preview_cancel_internal(worker);
}

static void preview_fetch(Worker *worker, const UiCommand *command)
{
    Preview *preview = worker->preview;
    if (preview == NULL || preview->stage != PREVIEW_STAGE_CONFIRM)
        return;
    if (command->path[0] != '\0' && strcmp(command->path, preview->path) != 0)
        return;
    preview->confirmed = command->total;
    preview->confirmed_known = command->total_known;
    preview_start_download(worker);
}

static void preview_archive_back(Worker *worker, const UiCommand *command)
{
    Preview *preview = worker->preview;
    if (preview == NULL || !preview->archive_open || !preview->active)
        return;
    int target = command->value - 1;
    if (target < 0)
        target = 0;
    while (preview->archive_depth > target &&
           preview->archive_dir[0] != '\0') {
        char *slash = strrchr(preview->archive_dir, '/');
        if (slash != NULL)
            *slash = '\0';
        else
            preview->archive_dir[0] = '\0';
        preview->archive_depth--;
    }
    preview_archive_publish_level(worker);
}

static void preview_command(Worker *worker, const UiCommand *command)
{
    switch (command->type) {
    case UI_CMD_PREVIEW_BEGIN:
        preview_begin(worker, command);
        break;
    case UI_CMD_PREVIEW_CANCEL:
        preview_cancel_command(worker, command);
        break;
    case UI_CMD_PREVIEW_FETCH:
        preview_fetch(worker, command);
        break;
    case UI_CMD_PREVIEW_BACK:
        preview_archive_back(worker, command);
        break;
    case UI_CMD_PREVIEW_ENTRY:
        if (worker->preview != NULL && worker->preview->archive_open &&
            worker->preview->active)
            preview_archive_entry(worker, command->value);
        break;
    default:
        break;
    }
}

static void preview_pump(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;

    preview_snapshot_prune(worker);

    if (preview->begin_pending && !preview_owns_lane(worker) &&
        !preview->peek_outstanding && !ftp_client_busy(worker->client) &&
        (ui_pane_is_local(preview->pending_pane) ||
         preview_lane_free(worker))) {
        UiCommand pending;
        memset(&pending, 0, sizeof(pending));
        pending.type = UI_CMD_PREVIEW_BEGIN;
        pending.pane = preview->pending_pane;
        pending.source_type = preview->pending_type;
        pending.total = preview->pending_size;
        pending.total_known = preview->pending_size_known;
        fmt_copy(pending.path, sizeof(pending.path), preview->pending_path);
        preview->begin_pending = 0;
        preview_command(worker, &pending);
        return;
    }

    if (preview->stage == PREVIEW_STAGE_CANCEL_WAIT &&
        !ftp_client_busy(worker->client)) {
        preview_finish_cancel(worker);
        return;
    }

    if (preview->stage == PREVIEW_STAGE_START && preview->peek_waiting &&
        preview_lane_free(worker)) {
        preview->peek_waiting = 0;
        preview_remote_peek(worker);
        return;
    }

    if (preview->stage == PREVIEW_STAGE_START && preview->need_preflight) {
        preview_start_preflight(worker);
        return;
    }

    if (preview->stage == PREVIEW_STAGE_QUEUED &&
        preview->need_preflight && preview_lane_free(worker)) {
        preview->stage = PREVIEW_STAGE_START;
        preview_start_preflight(worker);
        return;
    }

    if (preview->stage == PREVIEW_STAGE_QUEUED &&
        !preview->need_preflight && preview_lane_free(worker)) {
        /* The size was already confirmed (or the listing supplied it); only
         * the lane was busy, so start the download without asking again. */
        preview_start_download(worker);
    }
}

/* A session loss drops the card's job without a client round trip; the
 * reducer closes the card and the app invalidates the lane. */
static void preview_abort(Worker *worker)
{
    Preview *preview = worker->preview;
    if (preview == NULL)
        return;
    int was_active = preview->active || preview->stage != PREVIEW_STAGE_IDLE;
    /* The spool is the remote archive's open file: close it before remove. */
    preview_drop_spool(worker);
    preview->download_active = 0;
    preview->begin_pending = 0;
    preview->peek_outstanding = 0;
    preview->peek_discard = 0;
    preview->peek_waiting = 0;
    preview->awaiting_password = 0;
    preview->active = 0;
    preview->mute = 1;
    preview->stage = PREVIEW_STAGE_IDLE;
    if (was_active)
        preview_emit_terminal(worker, 0, 1, "CONNECTION LOST");
}

static void client_event(void *ctx, const FtpClientEvent *event)
{
    Worker *worker = ctx;
    if (worker == NULL || event == NULL)
        return;

    switch (event->kind) {
    case FTP_CLIENT_EVENT_STATE:
        if (event->state == FTP_CLIENT_CONNECTING) {
            if (worker->ports.log != NULL) {
                char address[16];
                format_ip(event->peer.addr, address, sizeof(address));
                LogRecord record;
                logev_init(&record, LOGEV_CONNECT);
                if (worker->connecting_valid) {
                    record.site = worker->connecting_site.name;
                    record.host = worker->connecting_site.host;
                }
                record.path = address[0] != '\0' ? address : NULL;
                record.port = (int)event->peer.port;
                record.stage = "begin";
                record.cls = "app";
                (void)logev_emit(worker->ports.log, now_ms(worker), &record);
            }
        } else if (event->state == FTP_CLIENT_READY) {
            if (!worker->connected) {
                worker->connected = 1;
                /* The login folder's own capability is unknown until the
                 * probe answers; the first listing may already have supplied
                 * it from its cdir row. */
                worker->remote_perm_pending = 1;
                emit_session(worker, 1, NULL);
                if (worker->connecting_valid) {
                    log_event(worker, LOGEV_CONNECT,
                              worker->connecting_site.name,
                              worker->connecting_site.host, NULL, "ready",
                              "app", 0, 0);
                    log_event(worker, LOGEV_LOGIN,
                              worker->connecting_site.name,
                              worker->connecting_site.host, NULL, "login",
                              "app", 0, 0);
                }
            }
        } else if (event->state == FTP_CLIENT_LOST ||
                   event->state == FTP_CLIENT_FAILED ||
                   event->state == FTP_CLIENT_STALLED) {
            texteditor_session_lost(worker);
            worker->connected = 0;
            if (worker->ports.log != NULL) {
                LogRecord record;
                logev_init(&record, LOGEV_CONNECT_FAIL);
                if (worker->connecting_valid) {
                    record.site = worker->connecting_site.name;
                    record.host = worker->connecting_site.host;
                }
                char address[16];
                format_ip(event->peer.addr, address, sizeof(address));
                record.path = address[0] != '\0' ? address : NULL;
                record.port = (int)event->peer.port;
                record.stage = op_stage_name(event->stage);
                record.cls = op_cause_name(event->cause);
                record.detail = event->detail;
                record.value = (int)event->net;
                (void)logev_emit(worker->ports.log, now_ms(worker), &record);
            }
            emit_session(worker, 0,
                         event->detail != NULL ? event->detail
                                               : "CONTROL CONNECTION LOST");
            if (worker->folder_job != NULL) {
                XferPhase phase =
                    folder_phase_for_stage(worker->folder_job->stage);
                folder_job_end(worker, 0, 0,
                               event->detail != NULL ? event->detail
                                                     : "CONNECTION LOST",
                               event->cause, event->stage, phase);
            }
            if (worker->transfer_active) {
                XferItem item;
                memset(&item, 0, sizeof(item));
                (void)xfer_active(&worker->queue, &item);
                xfer_release(&worker->queue, NULL);
                reserve_release(worker->reserve, RESERVE_LANE_NETWORK);
                worker->transfer_active = 0;
                /* The queue cannot survive the session, so the one terminal
                 * names what else died with it instead of clearing silently. */
                char detail[128];
                int remaining = worker->batch_total - worker->batch_done - 1;
                const char *text = event->detail != NULL ? event->detail
                                                         : "CONNECTION LOST";
                if (remaining > 0) {
                    snprintf(detail, sizeof(detail),
                             remaining == 1
                                 ? "%s - 1 ITEM CANCELLED"
                                 : "%s - %d ITEMS CANCELLED",
                             text, remaining);
                    text = detail;
                }
                emit_transfer_done(worker, item.direction, item.source.text, 0,
                                   event->file_kept, event->bytes, event->total,
                                   event->total_known, event->cause,
                                   event->stage, worker->transfer_start_ms,
                                   text);
                if (event->file_kept &&
                    item.direction == XFER_DIR_DOWNLOAD)
                    refresh_local_after_download(worker, &item);
            }
            reset_remote_session(worker);
        }
        break;
    case FTP_CLIENT_EVENT_LISTING_BEGIN:
        /* U8: a folder peek starts only when the lane is otherwise idle, so
         * its rows are its own and never reach a pane generation (KTD11). */
        if (preview_listing_begin(worker, event))
            break;
        /* U3: the job's own destination scan and verification run first; its
         * rows never take a pane slot (KTD3). */
        if (folder_job_listing_begin(worker, event))
            break;
        /* U2: the walk's private collector runs first, so its rows never take
         * a pane slot (KTD3). */
        if (walk_listing_begin(worker, event))
            break;
        remote_listing_begin(worker, worker->listing_pane, event->path);
        break;
    case FTP_CLIENT_EVENT_LISTING_ROW:
        if (preview_listing_row(worker, event))
            break;
        if (folder_job_listing_row(worker, event))
            break;
        if (walk_listing_row(worker, event))
            break;
        remote_listing_row(worker, event->row);
        break;
    case FTP_CLIENT_EVENT_LISTING_END:
        if (preview_listing_end(worker, event))
            break;
        if (folder_job_listing_end(worker, event))
            break;
        if (walk_listing_end(worker, event))
            break;
        client_listing_end(worker, event);
        break;
    case FTP_CLIENT_EVENT_PROGRESS: {
        /* U5: the editor's open/save owns the progress while it transfers. */
        if (texteditor_remote_progress(worker, event))
            break;
        /* U8: the card's download mirrors this chunk (KTD6). */
        if (worker->preview != NULL && worker->preview->download_active) {
            preview_client_progress(worker, event);
            break;
        }
        if (worker->folder_job != NULL) {
            FolderJob *job = worker->folder_job;
            /* R8: the server accepted the STOR (the 150/125 reply emits
             * progress before any payload byte), so a failure from here on
             * leaves a remote partial that must be removed. A refused STOR
             * never reaches this event and wrote nothing. */
            if (job->awaiting && job->awaiting_op == FTP_CLIENT_OP_UPLOAD)
                job->store_started = 1;
            if (job->copy_started) {
                folder_job_emit_progress(
                    worker, XFER_PHASE_COPY,
                    job->done_bytes + event->bytes,
                    job->plan->total_bytes, job->plan->bytes_known,
                    job->entries_done + 1,
                    job->entry_total > 0 ? job->entry_total : 1);
            }
            break;
        }
        if (!worker->transfer_active)
            break;
        uint64_t elapsed = now_ms(worker) - worker->transfer_start_ms;
        HandoffEvent progress;
        event_init(&progress, HANDOFF_EVT_PROGRESS);
        progress.bytes = event->bytes;
        progress.total = event->total;
        progress.total_known = event->total_known;
        progress.item_index = worker->batch_done + 1;
        progress.item_total = worker->batch_total > 0 ? worker->batch_total : 1;
        progress.elapsed_ms = elapsed;
        progress.elapsed_known = elapsed > 0;
        if (elapsed > 0) {
            progress.rate = event->bytes * 1000u / elapsed;
            progress.rate_known = 1;
        }
        emit(worker, &progress);
        break;
    }
    case FTP_CLIENT_EVENT_OPERATION_DONE:
        /* U5: the editor's STAT/DOWNLOAD/UPLOAD/RENAME/DELETE are claimed
         * before the pane's preflight and transfer paths see them. */
        if (texteditor_client_done(worker, event))
            break;
        /* U8: the preview's own SIZE query and RETR are claimed before the
         * pane's upload preflight and transfer paths see them. */
        if (preview_client_done(worker, event))
            break;
        if (folder_job_client_done(worker, event))
            break;
        client_operation_done(worker, event);
        break;
    default:
        break;
    }
}

static const char *server_op_name(const char *command)
{
    if (strcmp(command, "RETR") == 0)
        return "DOWNLOAD";
    if (strcmp(command, "STOR") == 0)
        return "UPLOAD";
    return "BROWSING";
}

/* D84 diagnostic: the FTP command/reply and data milestones go to the session
 * log, so a console-only upload failure has a trace. PASS is masked by the
 * server before this callback runs. */
static void server_trace_line(void *ctx, const char *line)
{
    Worker *worker = ctx;
    if (worker == NULL || line == NULL)
        return;
    LogRecord record;
    logev_init(&record, LOGEV_LOG);
    record.detail = line;
    (void)logev_emit(worker->ports.log, now_ms(worker), &record);
}

static void server_event(void *ctx, const FtpServerEvent *event)
{
    Worker *worker = ctx;
    if (worker == NULL || event == NULL)
        return;

    UiServerRun run = UI_SERVER_OFF;
    if (event->state == FTP_SERVER_BINDING ||
        event->state == FTP_SERVER_STOPPING)
        run = UI_SERVER_STARTING;
    else if (event->state == FTP_SERVER_ON ||
             event->state == FTP_SERVER_SESSION ||
             event->state == FTP_SERVER_REFUSING)
        run = UI_SERVER_ON;

    switch (event->kind) {
    case FTP_SERVER_EVENT_STATE:
        emit_server_state(worker, run, event->clients);
        if (run == UI_SERVER_OFF)
            worker->server_transfer_active = 0;
        break;
    case FTP_SERVER_EVENT_CLIENT: {
        HandoffEvent client;
        event_init(&client, HANDOFF_EVT_SERVER_CLIENT);
        client.ok = event->clients > 0;
        client.clients = event->clients;
        char peer[32] = "--";
        if (event->clients > 0 && event->peer.addr != 0)
            format_peer(event->peer, peer, sizeof(peer));
        fmt_copy(client.detail, sizeof(client.detail), peer);
        fmt_copy(client.op, sizeof(client.op),
                 server_op_name(event->op != NULL ? event->op : ""));
        fmt_copy(client.path, sizeof(client.path),
                 event->path != NULL ? event->path : "");
        client.bytes = event->bytes;
        client.total = event->total;
        client.total_known = event->total_known;
        emit(worker, &client);

        LogRecord record;
        logev_init(&record, LOGEV_SERVER_CLIENT);
        record.detail = peer;
        record.path = event->path != NULL ? event->path : NULL;
        record.clients = event->clients;
        record.bytes = event->bytes;
        record.total = event->total;
        (void)logev_emit(worker->ports.log, now_ms(worker), &record);
        break;
    }
    case FTP_SERVER_EVENT_PROGRESS: {
        if (!worker->server_transfer_active) {
            worker->server_transfer_active = 1;
            worker->server_transfer_start_ms = now_ms(worker);
            const char *command = event->op;
            worker->server_direction =
                command != NULL && strcmp(command, "STOR") == 0
                                           ? XFER_DIR_SERVER_UPLOAD
                                           : XFER_DIR_SERVER_DOWNLOAD;
            fmt_copy(worker->server_name, sizeof(worker->server_name),
                     event->path != NULL ? last_name(event->path) : "SERVER");
            HandoffEvent started;
            event_init(&started, HANDOFF_EVT_TRANSFER_STARTED);
            started.direction = worker->server_direction;
            started.total = event->total;
            started.total_known = event->total_known;
            fmt_copy(started.detail, sizeof(started.detail),
                     worker->server_name);
            emit(worker, &started);
        }
        HandoffEvent progress;
        event_init(&progress, HANDOFF_EVT_PROGRESS);
        progress.bytes = event->bytes;
        progress.total = event->total;
        progress.total_known = event->total_known;
        emit(worker, &progress);
        break;
    }
    case FTP_SERVER_EVENT_TRANSFER_DONE:
        worker->server_transfer_active = 0;
        /* The server transfer touched the local volume (a STOR writes, a
         * failed one may leave no partial at all). Invalidate, never guess:
         * the next read is one free_space call, not a stale number. */
        if (event->path != NULL)
            volume_free_invalidate(worker, event->path);
        emit_transfer_done(worker, worker->server_direction,
                           worker->server_name, event->ok, 0, event->bytes,
                           event->total, event->total_known, event->cause,
                           event->stage, worker->server_transfer_start_ms,
                           event->detail);
        log_event(worker, event->ok ? LOGEV_TRANSFER_DONE : LOGEV_TRANSFER_FAIL,
                  NULL, NULL, worker->server_name,
                  op_stage_name(event->stage), op_cause_name(event->cause),
                  event->bytes, event->total);
        break;
    case FTP_SERVER_EVENT_ERROR:
        emit_error(worker, UI_PANE_REMOTE,
                   event->detail != NULL ? event->detail : "SERVER ERROR",
                   event->cause, event->stage);
        emit_server_state(worker, run, event->clients);
        break;
    default:
        break;
    }
}

static void cancel_local_lane(Worker *worker)
{
    switch (worker->local_lane.kind) {
    case LOCAL_JOB_RUN:
        worker->local_cancel_requested = 1;
        worker->local_batch_cancel_requested = 1;
        return;
    case LOCAL_JOB_EXTRACT:
    case LOCAL_JOB_COMPRESS:
    case LOCAL_JOB_INSTALL:
        /* The job pump reads the same latch the executor does. The batch
         * flag stays clear: only the transfer lane has its own batch. */
        worker->local_cancel_requested = 1;
        return;
    case LOCAL_JOB_NONE:
    case LOCAL_JOB_WAIT:
    default:
        break;
    }
    if (worker->local_cancel_seen) {
        /* The executor already saw this cancel and stopped. */
        worker->local_cancel_seen = 0;
        return;
    }
    if (worker->local_lane.kind == LOCAL_JOB_WAIT)
        local_wait_drop(worker);
    if (worker->local_batch.active)
        local_batch_cancel(worker);
}

static void cancel_network_transfer(Worker *worker)
{
    /* A folder job owns the network lane; its cancel stops the scan, the copy
     * or the verification on that phase's own terms (R3, R14). A delete stops
     * between commands. */
    if (worker->folder_job != NULL) {
        folder_job_cancel(worker);
        return;
    }
    /* KTD10: a preview owns the network lane under its own item. A queued
     * preview never swallows the user's cancel of the transfer ahead of it. */
    if (worker->preview != NULL && worker->preview->active &&
        (worker->preview->stage == PREVIEW_STAGE_DOWNLOAD ||
         worker->preview->stage == PREVIEW_STAGE_PREFLIGHT)) {
        preview_cancel_internal(worker);
        return;
    }
    /* The probe and its refresh are two commands but one preflight; a cancel
     * between them would leave the item undecided, so both latches refuse. */
    if (worker->upload_stat_active || worker->upload_stat_refresh_active) {
        emit_error(worker, UI_PANE_REMOTE, "REMOTE CHECK IN PROGRESS",
                   OP_CAUSE_APP, OP_STAGE_COMMAND);
        return;
    }
    if (worker->transfer_active) {
        worker->transfer_cancelled = 1;
        if (ftp_client_cancel(worker->client) != FTP_CLIENT_OK)
            emit_error(worker, UI_PANE_REMOTE, "CANCEL UNAVAILABLE",
                       OP_CAUSE_APP, OP_STAGE_TRANSFER);
        return;
    }
    if (xfer_busy(&worker->queue)) {
        /* A preflight answer that outlived its item must not decide the next
         * one (the client op, if still active, is ignored on arrival). */
        worker->upload_stat_ready = 0;
        upload_preflight_clear(worker);
        (void)xfer_cancel_active(&worker->queue, NULL);
        worker->batch_done++;
        batch_finish(worker);
        HandoffEvent cancelled;
        event_init(&cancelled, HANDOFF_EVT_TRANSFER_CANCELLED);
        cancelled.batch_id = worker->transfer_batch_id;
        emit(worker, &cancelled);
        pump_queue(worker);
    }
}

/* The single-lane confirm means the lane that is running. */
static void cancel_current_transfer(Worker *worker)
{
    if (local_lane_busy(worker) || worker->local_batch.active) {
        cancel_local_lane(worker);
        return;
    }
    cancel_network_transfer(worker);
}


/* --- U4: the text editor job --------------------------------------------- */

typedef enum {
    TE_OPENING = 0,
    TE_READY,
    TE_SAVE_CHECK,
    TE_SAVE_BACKUP,
    TE_SAVING
} TextEditorStage;

/* U5: the remote lane's stages. The local save stages above are not used for a
 * remote file; the buffer and window stay the same. */
typedef enum {
    TE_REMOTE_NONE = 0,
    TE_REMOTE_QUEUED_OPEN,
    TE_REMOTE_STAT_OPEN,
    TE_REMOTE_ASK_OPEN,
    TE_REMOTE_DOWNLOAD,
    TE_REMOTE_START_DOWNLOAD,
    TE_REMOTE_READ,
    TE_REMOTE_SAVE_STAT,
    TE_REMOTE_SAVE_ASK,
    TE_REMOTE_START_REFRESH,
    TE_REMOTE_SAVE_REFRESH,
    TE_REMOTE_SAVE_BACKUP,
    TE_REMOTE_SAVE_SPOOL,
    TE_REMOTE_SAVE_PROBE,
    TE_REMOTE_START_UPLOAD,
    TE_REMOTE_UPLOAD,
    TE_REMOTE_START_RENAME,
    TE_REMOTE_RENAME,
    TE_REMOTE_START_CLEANUP,
    TE_REMOTE_CLEANUP,
    TE_REMOTE_RECONNECT
} TeRemoteStage;

struct TextEditorJob {
    TextEditorStage stage;
    UiPane pane;
    char path[PATH_MAX_LEN];
    TextBuf *buf;
    FsFile *file;
    unsigned char *io;
    TextBufWriter writer;
    FtpTempWrite temp;
    int temp_open;
    FsFile *check_file;
    size_t check_offset;
    int backup_written;
    int save_overwrite;
    UiTextEditorPrompt save_prompt;
    UiTextEditorSave save;
    int close_after_save;
    /* U9/R12: the buffer has no path until its first successful save. A failed
     * first save returns the job to this state. */
    int new_file;
    int hold;
    uint32_t first_line;
    uint32_t horizontal;
    char message[64];
    char find_term[TEXTBUF_IME_MAX];
    int find_case;
    /* The edit counter captured when the save stream starts (R30). */
    uint32_t save_generation;

    /* U5: the captured site and the remote lane. */
    int remote;
    TeRemoteStage remote_stage;
    Site site;
    EditPlanClaims claims;
    int remote_lost;
    int remote_claimed;
    int open_size_ok;       /* the unknown-size OPEN acceptance */
    int save_overwrite_ok;  /* the save-side OVERWRITE/UNKNOWN acceptance */
    int stat_started;
    int stat_retry_size;
    uint64_t remote_size;
    int remote_size_known;
    uint32_t remote_mtime;
    int remote_mtime_known;
    char spool[PATH_MAX_LEN];
    char backup[PATH_MAX_LEN];
    char temp_name[PATH_NAME_MAX];
    int temp_counter;
    /* The remote temp a save uploaded; a dropped session leaves it behind and
     * the reconnect deletes it (R27). */
    char remote_temp[PATH_MAX_LEN];
    int remote_temp_valid;
    int remote_temp_delete;
    int remote_backup_written;
    FsFile *spool_file;
    int remote_cleanup_fail;
};

static void te_message(TextEditorJob *job, const char *text)
{
    fmt_copy(job->message, sizeof(job->message), text != NULL ? text : "");
}

static void te_untitle_new_file(TextEditorJob *job)
{
    if (job != NULL && job->new_file)
        job->path[0] = '\0';
}

static UiTextEditorState te_state(const TextEditorJob *job)
{
    switch (job->stage) {
    case TE_OPENING:
        return UI_TEXTEDITOR_OPENING;
    case TE_READY:
        return UI_TEXTEDITOR_OPEN;
    case TE_SAVE_CHECK:
    case TE_SAVE_BACKUP:
    case TE_SAVING:
        return UI_TEXTEDITOR_SAVING;
    }
    return UI_TEXTEDITOR_CLOSED;
}

static void __attribute__((noinline)) te_publish(Worker *worker, TextEditorJob *job,
                       UiTextEditorState state)
{
    HandoffTextEditor *editor = &worker->texteditor_publish;
    int slot;
    uint32_t count;
    uint32_t cursor;
    uint32_t first;

    if (worker == NULL || job == NULL || job->buf == NULL)
        return;

    memset(editor, 0, sizeof(*editor));
    count = textbuf_line_count(job->buf);
    cursor = textbuf_cursor_line(job->buf);
    first = job->first_line;
    if (count > 0) {
        if (cursor >= count)
            cursor = count - 1u;
        if (first > count - 1u)
            first = count - 1u;
    } else {
        cursor = 0;
        first = 0;
    }

    editor->state = state;
    editor->save = job->save;
    editor->prompt = job->save_prompt;
    fmt_copy(editor->path, sizeof(editor->path), job->path);
    editor->line_count = count;
    editor->cursor_line = cursor;
    editor->cursor_column = textbuf_cursor_column(job->buf);
    editor->first_line = first;
    editor->horizontal = job->horizontal;
    editor->dirty = textbuf_dirty(job->buf);
    editor->overlong =
        count > 0 ? textbuf_line_overlong(job->buf, cursor) : 0;
    editor->queued_save = job->save == UI_TEXTEDITOR_SAVE_QUEUED;
    fmt_copy(editor->message, sizeof(editor->message), job->message);

    if (count > 0) {
        size_t len = 0;
        if (textbuf_current_line(job->buf, editor->current_line,
                                 sizeof(editor->current_line), &len) ==
            TEXTBUF_OK)
            editor->current_len = (uint32_t)len;
    }

    for (uint32_t i = 0; i < HANDOFF_TEXTEDITOR_LINES && count > 0; i++) {
        uint32_t line = first + i;
        size_t len = 0;
        TextBufMatch matches[HANDOFF_TEXTEDITOR_MATCHES];

        if (line >= count)
            break;
        if (textbuf_line_slice(job->buf, line, job->horizontal,
                               editor->lines[i].text,
                               sizeof(editor->lines[i].text), &len) !=
            TEXTBUF_OK)
            continue;
        editor->lines[i].len = (uint16_t)len;
        if (job->find_term[0] != '\0') {
            int found = textbuf_line_matches(job->buf, line, job->find_term,
                                             job->find_case, matches,
                                             HANDOFF_TEXTEDITOR_MATCHES);
            for (int m = 0; m < found && m < HANDOFF_TEXTEDITOR_MATCHES; m++) {
                if (matches[m].end <= job->horizontal)
                    continue;
                uint32_t start = matches[m].start;
                if (start < job->horizontal)
                    start = job->horizontal;
                if (start - job->horizontal >= len)
                    continue;
                uint32_t end = matches[m].end;
                if (end > job->horizontal + len)
                    end = job->horizontal + (uint32_t)len;
                editor->lines[i].matches[editor->lines[i].match_count].start =
                    start - job->horizontal;
                editor->lines[i].matches[editor->lines[i].match_count].end =
                    end - job->horizontal;
                editor->lines[i].match_count++;
            }
        }
        editor->line_count_visible = (int)i + 1;
    }

    slot = handoff_texteditor_begin(worker->handoff);
    if (slot >= 0)
        (void)handoff_texteditor_publish(worker->handoff, slot, editor);
}

static void te_prompt(Worker *worker, TextEditorJob *job,
                      UiTextEditorPrompt prompt, const char *detail)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TEXTEDIT);
    event.pane = job->pane;
    event.ok = prompt == UI_TEXTEDITOR_PROMPT_NONE ? 1 : 0;
    event.value = (int)prompt;
    fmt_copy(event.path, sizeof(event.path), job->path);
    fmt_copy(event.detail, sizeof(event.detail),
             detail != NULL ? detail : "");
    emit(worker, &event);
}

static int te_claim(Worker *worker, TextEditorJob *job)
{
    char blocker[PATH_MAX_LEN];
    if (!reserve_claim_texteditor_target(worker->reserve, job->path, blocker,
                                         sizeof(blocker))) {
        te_message(job, "PATH BUSY");
        return 0;
    }
    if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_EDITOR,
                            RESERVE_TREE, PATH_EDITOR_DIR, blocker,
                            sizeof(blocker))) {
        reserve_release(worker->reserve, RESERVE_LANE_EDITOR);
        te_message(job, "PATH BUSY");
        return 0;
    }
    return 1;
}

static void texteditor_job_free(Worker *worker, TextEditorJob *job)
{
    if (job == NULL)
        return;
    if (worker != NULL && worker->reserve != NULL)
        reserve_release(worker->reserve, RESERVE_LANE_EDITOR);
    if (job->remote && worker != NULL) {
        if (job->spool_file != NULL)
            (void)worker->ports.fs->close(worker->ports.fs->ctx,
                                          job->spool_file);
        if (job->spool[0] != '\0')
            (void)worker->ports.fs->remove(worker->ports.fs->ctx, job->spool);
        (void)worker->ports.fs->remove(
            worker->ports.fs->ctx, PATH_EDITOR_SPOOL_SAVE);
        editplan_remote_release(&job->claims, &job->site, job->path);
        editplan_remote_release(&job->claims, &job->site, job->spool);
        memset(&job->claims, 0, sizeof(job->claims));
    }
    if (job->temp_open)
        ftp_temp_abort(worker->ports.fs, &job->temp);
    if (job->check_file != NULL)
        (void)worker->ports.fs->close(worker->ports.fs->ctx, job->check_file);
    if (job->file != NULL)
        (void)worker->ports.fs->close(worker->ports.fs->ctx, job->file);
    if (job->buf != NULL)
        textbuf_free(job->buf);
    free(job->io);
    free(job);
}

static void te_teardown(Worker *worker, TextEditorJob *job)
{
    if (worker == NULL || job == NULL)
        return;
    reserve_release(worker->reserve, RESERVE_LANE_EDITOR);
    if (worker->texteditor == job)
        worker->texteditor = NULL;
    texteditor_job_free(worker, job);
}

static void te_refuse(Worker *worker, TextEditorJob *job, const char *reason)
{
    if (job != NULL)
        emit_error(worker, job->pane, reason, OP_CAUSE_APP, OP_STAGE_COMMAND);
    te_teardown(worker, job);
}

static void te_close(Worker *worker, TextEditorJob *job)
{
    if (worker == NULL || job == NULL)
        return;
    te_message(job, "");
    te_publish(worker, job, UI_TEXTEDITOR_CLOSED);
    te_teardown(worker, job);
}

static void te_transfer_started(Worker *worker, TextEditorJob *job)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TRANSFER_STARTED);
    event.direction = XFER_DIR_LOCAL_SAVE;
    event.direction_known = 1;
    event.pane = UI_PANE_LOCAL;
    event.total = textbuf_serialized_size(job->buf);
    event.total_known = 1;
    fmt_copy(event.path, sizeof(event.path), job->path);
    fmt_copy(event.detail, sizeof(event.detail), "SAVE");
    emit(worker, &event);
}

static void te_transfer_done(Worker *worker, TextEditorJob *job, int ok,
                             const char *detail)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TRANSFER_DONE);
    event.direction = XFER_DIR_LOCAL_SAVE;
    event.direction_known = 1;
    event.pane = UI_PANE_LOCAL;
    event.ok = ok;
    event.bytes = textbuf_serialized_size(job->buf);
    event.total = event.bytes;
    event.total_known = 1;
    fmt_copy(event.path, sizeof(event.path), job->path);
    fmt_copy(event.detail, sizeof(event.detail), detail != NULL ? detail : "");
    emit(worker, &event);
}

static void te_save_failed(Worker *worker, TextEditorJob *job,
                           const char *detail)
{
    if (job->temp_open) {
        ftp_temp_abort(worker->ports.fs, &job->temp);
        job->temp_open = 0;
    }
    te_untitle_new_file(job);
    job->save = UI_TEXTEDITOR_SAVE_FAILED;
    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
    job->stage = TE_READY;
    te_message(job, detail != NULL ? detail : "SAVE FAILED");
    te_transfer_done(worker, job, 0, job->message);
    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
}

static void te_open_finish(Worker *worker, TextEditorJob *job)
{
    TextBufResult r;
    FsPort *fs = worker->ports.fs;

    if (job->file != NULL) {
        (void)fs->close(fs->ctx, job->file);
        job->file = NULL;
    }
    r = textbuf_open_finish(job->buf);
    if (r != TEXTBUF_OK) {
        te_refuse(worker, job, textbuf_result_reason(r));
        return;
    }
    job->stage = TE_READY;
    job->save = UI_TEXTEDITOR_SAVE_NONE;
    te_message(job, "");
    log_detail(worker, LOGEV_LOG, "editor: open");
    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
}

static void te_open_step(Worker *worker, TextEditorJob *job)
{
    FsPort *fs = worker->ports.fs;
    size_t got = 0;
    FsResult r = fs->read(fs->ctx, job->file, job->io, 64u * 1024u, &got);

    if (r == FS_END || got == 0) {
        te_open_finish(worker, job);
        return;
    }
    if (r != FS_OK) {
        te_refuse(worker, job, "READ FAILED");
        return;
    }
    {
        TextBufResult tr = textbuf_open_feed(job->buf, job->io, got);
        if (tr != TEXTBUF_OK)
            te_refuse(worker, job, textbuf_result_reason(tr));
    }
}

/* R12: `notes` becomes `notes.txt`, while `notes.txt` keeps its one suffix.
 * The comparison is folded because the exposed volumes are. */
static int te_new_file_name(const char *typed, char *out, size_t cap)
{
    char name[PATH_NAME_MAX];
    size_t len;

    if (typed == NULL)
        return 0;
    len = strlen(typed);
    if (len == 0 || len >= sizeof(name))
        return 0;
    memcpy(name, typed, len + 1u);
    if (!path_ci_ends_with(name, ".txt")) {
        if (len + 4u >= sizeof(name))
            return 0;
        memcpy(name + len, ".txt", 5u);
    }
    if (!path_name_is_safe(name) || strlen(name) >= cap)
        return 0;
    fmt_copy(out, cap, name);
    return 1;
}

/*
 * R12: build the first save's target from the typed name. The local side is a
 * Vita path and passes path_check_write; the remote side joins the current
 * remote folder and is checked against the server's own path rules.
 */
static int te_new_file_target(Worker *worker, TextEditorJob *job,
                              const char *typed, char *why, size_t why_cap)
{
    char name[PATH_NAME_MAX];

    if (why != NULL && why_cap > 0)
        fmt_copy(why, why_cap, "INVALID NAME");
    if (!te_new_file_name(typed, name, sizeof(name)))
        return 0;

    if (job->remote) {
        const char *folder =
            worker->remote_path[0] != '\0' ? worker->remote_path : "/";
        if (!remote_join(folder, name, job->path, sizeof(job->path))) {
            if (why != NULL && why_cap > 0)
                fmt_copy(why, why_cap, "PATH TOO LONG");
            job->path[0] = '\0';
            return 0;
        }
        return 1;
    }

    {
        Path target;
        PathRisk risk = PATH_RISK_NORMAL;
        PathResult check;

        if (path_join(worker->local_path[local_index((UiPane)job->pane)],
                      name, &target) != PATH_OK) {
            if (why != NULL && why_cap > 0)
                fmt_copy(why, why_cap, "INVALID PATH");
            return 0;
        }
        check = path_check_write(target.text, 0, &risk);
        if (check != PATH_OK) {
            if (why != NULL && why_cap > 0)
                fmt_copy(why, why_cap,
                         path_result_reason(check, target.text));
            return 0;
        }
        if (strlen(target.text) >= sizeof(job->path)) {
            if (why != NULL && why_cap > 0)
                fmt_copy(why, why_cap, "PATH TOO LONG");
            return 0;
        }
        fmt_copy(job->path, sizeof(job->path), target.text);
    }
    return 1;
}

static void te_begin_save(Worker *worker, TextEditorJob *job, int overwrite)
{
    job->save_overwrite = overwrite;
    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
    job->save = UI_TEXTEDITOR_SAVE_RUNNING;
    /* R12: a new file has no original to compare, so the staleness check is
     * skipped; the atomic temp-plus-rename still creates it. */
    job->stage = job->new_file ? TE_SAVE_BACKUP : TE_SAVE_CHECK;
    job->check_offset = 0;
    te_message(job, "SAVING");
    te_publish(worker, job, UI_TEXTEDITOR_SAVING);
}

static void te_save_prompt(Worker *worker, TextEditorJob *job,
                           UiTextEditorPrompt prompt, const char *detail,
                           UiTextEditorSave save)
{
    job->stage = TE_READY;
    job->save = save;
    job->save_prompt = prompt;
    te_message(job, detail);
    te_prompt(worker, job, prompt, detail);
    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
}

static void te_step_check(Worker *worker, TextEditorJob *job)
{
    FsPort *fs = worker->ports.fs;
    const unsigned char *checkpoint;
    size_t checkpoint_len = 0;
    size_t got = 0;
    FsResult r;

    if (job->save_overwrite) {
        job->stage = TE_SAVE_BACKUP;
        return;
    }

    checkpoint = textbuf_checkpoint(job->buf, &checkpoint_len);
    if (job->check_file == NULL) {
        FsEntry entry;
        r = fs->stat(fs->ctx, job->path, &entry);
        if (r == FS_NOT_FOUND) {
            te_save_prompt(worker, job, UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
                           "FILE CHANGED", UI_TEXTEDITOR_SAVE_NONE);
            return;
        }
        if (r != FS_OK) {
            te_save_failed(worker, job, "SAVE FAILED");
            return;
        }
        if (entry.type == FS_ENTRY_DIR) {
            te_save_prompt(worker, job, UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
                           "FILE CHANGED", UI_TEXTEDITOR_SAVE_NONE);
            return;
        }
        r = fs->open(fs->ctx, job->path, FS_OPEN_READ, &job->check_file);
        if (r != FS_OK) {
            te_save_prompt(worker, job, UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
                           "FILE CHANGED", UI_TEXTEDITOR_SAVE_NONE);
            return;
        }
        job->check_offset = 0;
    }

    r = fs->read(fs->ctx, job->check_file, job->io, 64u * 1024u, &got);
    if (r == FS_END || got == 0) {
        (void)fs->close(fs->ctx, job->check_file);
        job->check_file = NULL;
        if (job->check_offset == checkpoint_len) {
            job->stage = TE_SAVE_BACKUP;
            return;
        }
        te_save_prompt(worker, job, UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
                       "FILE CHANGED", UI_TEXTEDITOR_SAVE_NONE);
        return;
    }
    if (r != FS_OK) {
        (void)fs->close(fs->ctx, job->check_file);
        job->check_file = NULL;
        te_save_failed(worker, job, "SAVE FAILED");
        return;
    }
    if (job->check_offset + got > checkpoint_len ||
        memcmp(job->io, checkpoint + job->check_offset, got) != 0) {
        (void)fs->close(fs->ctx, job->check_file);
        job->check_file = NULL;
        te_save_prompt(worker, job, UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
                       "FILE CHANGED", UI_TEXTEDITOR_SAVE_NONE);
        return;
    }
    job->check_offset += got;
}

static void te_step_backup(Worker *worker, TextEditorJob *job)
{
    FsPort *fs = worker->ports.fs;
    TextBufResult tr;
    FsResult r;

    if (!job->backup_written && !job->new_file) {
        const unsigned char *checkpoint;
        size_t checkpoint_len = 0;
        int skipped = 0;
        checkpoint = textbuf_checkpoint(job->buf, &checkpoint_len);
        r = editplan_write_backup(fs, job->path, checkpoint, checkpoint_len,
                                  &skipped);
        if (r != FS_OK) {
            te_save_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                           "BACKUP FAILED", UI_TEXTEDITOR_SAVE_FAILED);
            return;
        }
        job->backup_written = 1;
    }

    tr = textbuf_prepare_save(job->buf);
    if (tr != TEXTBUF_OK) {
        te_save_failed(worker, job, textbuf_result_reason(tr));
        return;
    }

    r = ftp_temp_open(fs, job->path, &job->temp);
    if (r != FS_OK) {
        te_save_failed(worker, job, "SAVE FAILED");
        return;
    }
    job->temp_open = 1;
    textbuf_serialize_begin(&job->writer);
    job->save_generation = textbuf_generation(job->buf);
    job->stage = TE_SAVING;
    job->save = UI_TEXTEDITOR_SAVE_RUNNING;
    te_transfer_started(worker, job);
    te_publish(worker, job, UI_TEXTEDITOR_SAVING);
}

static void te_step_saving(Worker *worker, TextEditorJob *job)
{
    FsPort *fs = worker->ports.fs;
    size_t got = 0;
    TextBufResult tr =
        textbuf_serialize_next(job->buf, &job->writer, (char *)job->io,
                               64u * 1024u, &got);
    if (tr != TEXTBUF_OK) {
        te_save_failed(worker, job, "SAVE FAILED");
        return;
    }
    if (got == 0) {
        FtpCommitStep step = FTP_COMMIT_OK;
        FsResult r = ftp_temp_finish(fs, &job->temp, &step);
        job->temp_open = 0;
        if (r != FS_OK) {
            te_save_failed(worker, job, "SAVE FAILED");
            return;
        }
        if (textbuf_checkpoint_commit(job->buf) != TEXTBUF_OK) {
            te_save_failed(worker, job, "SAVE FAILED");
            return;
        }
        textbuf_mark_saved_at(job->buf, job->save_generation);
        job->new_file = 0;
        job->save = UI_TEXTEDITOR_SAVE_SAVED;
        te_message(job, "SAVED");
        te_transfer_done(worker, job, 1, "SAVED");
        log_detail(worker, LOGEV_LOG, "editor: save");
        if (job->close_after_save) {
            te_close(worker, job);
            return;
        }
        job->stage = TE_READY;
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }

    {
        size_t offset = 0;
        while (offset < got) {
            size_t written = 0;
            FsResult r = fs->write(fs->ctx, job->temp.file,
                                   job->io + offset, got - offset, &written);
            if (r != FS_OK || written == 0) {
                te_save_failed(worker, job, "SAVE FAILED");
                return;
            }
            offset += written;
        }
    }
}

/* --- U5: the remote editor lane ------------------------------------------ */

typedef struct {
    TextBuf *buf;
    TextBufWriter *writer;
} TeSerializeCtx;

static int te_serialize(void *ctx, char *out, size_t cap, size_t *len)
{
    TeSerializeCtx *c = ctx;
    TextBufResult r =
        textbuf_serialize_next(c->buf, c->writer, out, cap, len);
    if (r != TEXTBUF_OK)
        return -1;
    return *len > 0 ? 1 : 0;
}

static int texteditor_owns_lane(const Worker *worker)
{
    if (worker == NULL || worker->texteditor == NULL ||
        !worker->texteditor->remote)
        return 0;
    switch (worker->texteditor->remote_stage) {
    case TE_REMOTE_STAT_OPEN:
    case TE_REMOTE_DOWNLOAD:
    case TE_REMOTE_START_DOWNLOAD:
    case TE_REMOTE_READ:
    case TE_REMOTE_SAVE_STAT:
    case TE_REMOTE_START_REFRESH:
    case TE_REMOTE_SAVE_REFRESH:
    case TE_REMOTE_SAVE_BACKUP:
    case TE_REMOTE_SAVE_SPOOL:
    case TE_REMOTE_SAVE_PROBE:
    case TE_REMOTE_START_UPLOAD:
    case TE_REMOTE_UPLOAD:
    case TE_REMOTE_START_RENAME:
    case TE_REMOTE_RENAME:
    case TE_REMOTE_START_CLEANUP:
    case TE_REMOTE_CLEANUP:
        return 1;
    default:
        return 0;
    }
}

static int texteditor_remote_busy(const Worker *worker)
{
    return worker != NULL && worker->texteditor != NULL &&
           worker->texteditor->remote &&
           worker->texteditor->remote_stage != TE_REMOTE_NONE;
}

static int texteditor_remote_blocks(Worker *worker, const char *path)
{
    if (worker == NULL || path == NULL || worker->texteditor == NULL ||
        !worker->texteditor->remote)
        return 0;
    return editplan_remote_held(&worker->texteditor->claims,
                                &worker->texteditor->site, path);
}

static int te_remote_lane_free(Worker *worker)
{
    return !worker->transfer_active && !xfer_busy(&worker->queue) &&
           worker->folder_job == NULL && !preview_owns_lane(worker) &&
           !ftp_client_busy(worker->client) && !worker->upload_stat_active &&
           !worker->upload_stat_refresh_active;
}

static int te_remote_temp_path(const char *remote, const char *leaf, char *out,
                               size_t cap)
{
    const char *slash = strrchr(remote, '/');
    size_t dir_len = slash != NULL ? (size_t)(slash - remote) + 1u : 0u;
    size_t leaf_len = strlen(leaf);
    if (dir_len + leaf_len >= cap)
        return 0;
    memcpy(out, remote, dir_len);
    memcpy(out + dir_len, leaf, leaf_len + 1u);
    return 1;
}

static int te_remote_send_stat(Worker *worker, TextEditorJob *job,
                               const char *path)
{
    FtpClientResult r = job->stat_retry_size
                            ? ftp_client_size(worker->client, path)
                            : ftp_client_mlst(worker->client, path);
    if (r == FTP_CLIENT_BUSY) {
        job->stat_started = 0;
        return 0;
    }
    if (r != FTP_CLIENT_OK)
        return -1;
    job->stat_started = 1;
    return 1;
}

static void te_remote_transfer_started(Worker *worker, TextEditorJob *job,
                                       uint64_t total, int total_known)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TRANSFER_STARTED);
    event.direction = XFER_DIR_EDITOR;
    event.direction_known = 1;
    event.pane = UI_PANE_REMOTE;
    event.total = total;
    event.total_known = total_known;
    fmt_copy(event.path, sizeof(event.path), job->path);
    fmt_copy(event.detail, sizeof(event.detail), "EDIT");
    emit(worker, &event);
}

static void te_remote_transfer_done(Worker *worker, TextEditorJob *job, int ok,
                                    uint64_t bytes, uint64_t total,
                                    int total_known, const char *detail)
{
    HandoffEvent event;
    event_init(&event, HANDOFF_EVT_TRANSFER_DONE);
    event.direction = XFER_DIR_EDITOR;
    event.direction_known = 1;
    event.pane = UI_PANE_REMOTE;
    event.ok = ok;
    event.bytes = bytes;
    event.total = total;
    event.total_known = total_known;
    fmt_copy(event.path, sizeof(event.path), job->path);
    fmt_copy(event.detail, sizeof(event.detail), detail != NULL ? detail : "");
    emit(worker, &event);
}

static void te_remote_claim(Worker *worker, TextEditorJob *job)
{
    char blocker[PATH_MAX_LEN];
    char temp_leaf[PATH_NAME_MAX];
    char temp_path[PATH_MAX_LEN];

    if (!reserve_claim_tree(worker->reserve, RESERVE_LANE_EDITOR,
                            RESERVE_TREE, PATH_EDITOR_DIR, blocker,
                            sizeof(blocker))) {
        te_refuse(worker, job, "PATH BUSY");
        return;
    }
    if (!editplan_remote_claim(&job->claims, &job->site, job->path) ||
        !editplan_remote_claim(&job->claims, &job->site, job->spool)) {
        te_refuse(worker, job, "PATH BUSY");
        return;
    }
    if (editplan_remote_temp_name(temp_leaf, sizeof(temp_leaf), job->path,
                                  0) == EDITPLAN_OK &&
        te_remote_temp_path(job->path, temp_leaf, temp_path,
                            sizeof(temp_path)))
        (void)editplan_remote_claim(&job->claims, &job->site, temp_path);
    job->remote_claimed = 1;
}

static void te_remote_download_start(Worker *worker, TextEditorJob *job)
{
    FtpClientTransfer transfer;
    FtpClientResult r;

    if (editplan_ensure_dirs(worker->ports.fs) != FS_OK) {
        te_refuse(worker, job, "SPOOL UNAVAILABLE");
        return;
    }
    fmt_copy(job->spool, sizeof(job->spool), PATH_EDITOR_SPOOL_OPEN);
    memset(&transfer, 0, sizeof(transfer));
    transfer.remote_path = job->path;
    transfer.local_path = job->spool;
    transfer.total = job->remote_size_known ? job->remote_size : 0;
    transfer.total_known = job->remote_size_known;
    r = ftp_client_download(worker->client, &transfer, NULL);
    if (r != FTP_CLIENT_OK) {
        te_refuse(worker, job,
                  r == FTP_CLIENT_LOCAL_FAILED ? "SPOOL OPEN FAILED"
                                               : "DOWNLOAD REFUSED");
        return;
    }
    job->remote_stage = TE_REMOTE_DOWNLOAD;
    te_message(job, "DOWNLOADING");
    job->save = UI_TEXTEDITOR_SAVE_NONE;
    te_publish(worker, job, UI_TEXTEDITOR_OPENING);
    te_remote_transfer_started(worker, job, transfer.total,
                               transfer.total_known);
}

static void te_remote_open_stat(Worker *worker, TextEditorJob *job,
                                const FtpClientEvent *event)
{
    if (event->unsupported) {
        if (!job->stat_retry_size) {
            job->stat_retry_size = 1;
            job->stat_started = 0;
            return;
        }
    } else {
        if (!event->exists) {
            te_refuse(worker, job, "NOT FOUND");
            return;
        }
        if (event->is_dir) {
            te_refuse(worker, job, "NOT A FILE");
            return;
        }
        job->remote_size = event->file_size;
        job->remote_size_known = event->file_size_known;
        job->remote_mtime = event->file_mtime;
        job->remote_mtime_known = event->file_mtime_known;
    }

    if (job->remote_size_known && job->remote_size > WORKER_PREVIEW_GATE_BYTES) {
        te_refuse(worker, job, "FILE TOO LARGE");
        return;
    }
    if (!job->remote_size_known && !job->open_size_ok) {
        job->remote_stage = TE_REMOTE_ASK_OPEN;
        te_message(job, "SIZE UNKNOWN");
        te_publish(worker, job, UI_TEXTEDITOR_QUEUED);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_EDIT, "SIZE UNKNOWN");
        return;
    }
    job->remote_stage = TE_REMOTE_START_DOWNLOAD;
}

static void te_remote_read_step(Worker *worker, TextEditorJob *job)
{
    FsPort *fs = worker->ports.fs;
    size_t got = 0;
    FsResult r;
    FsEntry entry;

    if (job->spool_file == NULL) {
        r = fs->stat(fs->ctx, job->spool, &entry);
        if (r != FS_OK || entry.type != FS_ENTRY_FILE ||
            (entry.size_known && entry.size > WORKER_PREVIEW_GATE_BYTES)) {
            fs->remove(fs->ctx, job->spool);
            te_refuse(worker, job, "FILE TOO LARGE");
            return;
        }
        r = fs->open(fs->ctx, job->spool, FS_OPEN_READ, &job->spool_file);
        if (r != FS_OK) {
            fs->remove(fs->ctx, job->spool);
            te_refuse(worker, job, "READ FAILED");
            return;
        }
    }

    r = fs->read(fs->ctx, job->spool_file, job->io, 64u * 1024u, &got);
    if (r == FS_END || got == 0) {
        (void)fs->close(fs->ctx, job->spool_file);
        job->spool_file = NULL;
        fs->remove(fs->ctx, job->spool);
        job->remote_stage = TE_REMOTE_NONE;
        job->stage = TE_READY;
        job->save = UI_TEXTEDITOR_SAVE_NONE;
        if (textbuf_open_finish(job->buf) != TEXTBUF_OK) {
            te_refuse(worker, job, "NOT A TEXT FILE");
            return;
        }
        te_remote_claim(worker, job);
        if (worker->texteditor != job)
            return;
        te_message(job, "");
        log_detail(worker, LOGEV_LOG, "editor: open");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }
    if (r != FS_OK) {
        (void)fs->close(fs->ctx, job->spool_file);
        job->spool_file = NULL;
        fs->remove(fs->ctx, job->spool);
        te_refuse(worker, job, "READ FAILED");
        return;
    }
    if (textbuf_open_feed(job->buf, job->io, got) != TEXTBUF_OK) {
        (void)fs->close(fs->ctx, job->spool_file);
        job->spool_file = NULL;
        fs->remove(fs->ctx, job->spool);
        te_refuse(worker, job, "NOT A TEXT FILE");
    }
}

static int te_site_matches(const Site *a, const Site *b)
{
    if (a == NULL || b == NULL)
        return 0;
    return path_ci_equal(a->host, b->host) && a->port == b->port &&
           strcmp(a->username, b->username) == 0;
}

static int te_remote_site_is_live(Worker *worker, TextEditorJob *job)
{
    return worker->connected && worker->connecting_valid &&
           te_site_matches(&worker->connecting_site, &job->site);
}

static void te_remote_save_begin(Worker *worker, TextEditorJob *job)
{
    if (!te_remote_site_is_live(worker, job)) {
        /* R30: a live session on another site is not the captured one; the
         * editor keeps its buffer and offers the captured-site reconnect. */
        const char *why = worker->connected ? "SITE CHANGED" : "SESSION LOST";
        job->remote_lost = 1;
        job->remote_stage = TE_REMOTE_NONE;
        te_untitle_new_file(job);
        te_message(job, why);
        te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_RECONNECT, why);
        return;
    }
    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
    job->stat_started = 0;
    job->stat_retry_size = 0;
    /* R30/KTD12: the save waits before its upload; the window carries the
     * queued flag so Circle can still cancel it. */
    job->save = UI_TEXTEDITOR_SAVE_QUEUED;
    job->remote_stage = TE_REMOTE_SAVE_STAT;
    te_message(job, "SAVING");
    te_publish(worker, job, UI_TEXTEDITOR_SAVING);
}

static void te_remote_save_stat(Worker *worker, TextEditorJob *job,
                                const FtpClientEvent *event)
{
    EditPlanFacts captured;
    EditPlanFacts current;
    EditPlanStale stale;

    if (event->unsupported && !job->stat_retry_size) {
        job->stat_retry_size = 1;
        job->stat_started = 0;
        return;
    }

    /* R12: a new file has no captured facts to compare. The stat only
     * decides whether the name already exists; an existing name and an
     * answer that cannot confirm the name both ask before the atomic
     * temp-plus-rename. */
    if (job->new_file) {
        if (!job->save_overwrite_ok &&
            (!event->ok || event->unsupported || event->exists)) {
            const char *why = event->exists ? "REMOTE FILE EXISTS"
                                            : "REMOTE STATUS UNKNOWN";
            job->remote_stage = TE_REMOTE_SAVE_ASK;
            job->save_prompt = UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED;
            job->save = UI_TEXTEDITOR_SAVE_NONE;
            te_message(job, why);
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
            te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED, why);
            return;
        }
        job->remote_stage = TE_REMOTE_SAVE_BACKUP;
        return;
    }

    memset(&captured, 0, sizeof(captured));
    captured.size = job->remote_size;
    captured.size_known = job->remote_size_known;
    captured.mtime = job->remote_mtime;
    captured.mtime_known = job->remote_mtime_known;

    memset(&current, 0, sizeof(current));
    if (!event->unsupported && event->exists) {
        current.size = event->file_size;
        current.size_known = event->file_size_known;
        current.mtime = event->file_mtime;
        current.mtime_known = event->file_mtime_known;
    } else if (!event->unsupported && !event->exists) {
        current.size_known = captured.size_known;
        current.size = captured.size + 1u;
        current.mtime_known = captured.mtime_known;
        current.mtime = captured.mtime + 1u;
    }

    stale = editplan_stale(&captured, &current);
    if (stale == EDITPLAN_STALE_CHANGED && !job->save_overwrite_ok) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save_prompt = UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED;
        job->save = UI_TEXTEDITOR_SAVE_NONE;
        te_message(job, "REMOTE CHANGED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED,
                  "REMOTE CHANGED");
        return;
    }
    if (stale == EDITPLAN_STALE_UNKNOWN && !job->save_overwrite_ok) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save_prompt = UI_TEXTEDITOR_PROMPT_STATUS_UNKNOWN;
        job->save = UI_TEXTEDITOR_SAVE_NONE;
        te_message(job, "REMOTE STATUS UNKNOWN");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_STATUS_UNKNOWN,
                  "REMOTE STATUS UNKNOWN");
        return;
    }
    job->remote_stage = stale == EDITPLAN_STALE_SAME
                            ? TE_REMOTE_SAVE_BACKUP
                            : TE_REMOTE_START_REFRESH;
}

static int te_remote_backup_path(Worker *worker, TextEditorJob *job)
{
    Path backup;
    EditPlanResult er;

    if (job->backup[0] != '\0')
        return 1;
    er = editplan_remote_backup_path(worker->ports.fs, job->site.host,
                                     job->path, &backup);
    if (er != EDITPLAN_OK) {
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_message(job, editplan_result_reason(er));
        return 0;
    }
    fmt_copy(job->backup, sizeof(job->backup), backup.text);
    return 1;
}

static void te_remote_write_backup(Worker *worker, TextEditorJob *job)
{
    if (job->new_file) {
        job->remote_stage = TE_REMOTE_SAVE_SPOOL;
        return;
    }
    const unsigned char *checkpoint;
    size_t checkpoint_len = 0;
    FsResult r;

    if (!job->remote_backup_written) {
        if (!te_remote_backup_path(worker, job)) {
            job->remote_stage = TE_REMOTE_SAVE_ASK;
            te_untitle_new_file(job);
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
            te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                      job->message);
            return;
        }
        checkpoint = textbuf_checkpoint(job->buf, &checkpoint_len);
        r = editplan_write_file(worker->ports.fs, job->backup, checkpoint,
                                checkpoint_len);
        if (r != FS_OK) {
            job->remote_stage = TE_REMOTE_SAVE_ASK;
            job->save = UI_TEXTEDITOR_SAVE_FAILED;
            te_untitle_new_file(job);
            te_message(job, "BACKUP FAILED");
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
            te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                      "BACKUP FAILED");
            return;
        }
        job->remote_backup_written = 1;
    }
    job->remote_stage = TE_REMOTE_SAVE_SPOOL;
}

static void te_remote_write_spool(Worker *worker, TextEditorJob *job)
{
    TeSerializeCtx ctx;
    TextBufWriter writer;
    char save_path[PATH_MAX_LEN];
    FtpCommitStep step = FTP_COMMIT_OK;
    FsResult r;

    fmt_copy(save_path, sizeof(save_path), PATH_EDITOR_SPOOL_SAVE);
    if (textbuf_prepare_save(job->buf) != TEXTBUF_OK) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_untitle_new_file(job);
        te_message(job, "FILE TOO LARGE");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }
    textbuf_serialize_begin(&writer);
    job->save_generation = textbuf_generation(job->buf);
    ctx.buf = job->buf;
    ctx.writer = &writer;
    r = editplan_save_local(worker->ports.fs, save_path, te_serialize, &ctx,
                            &step);
    if (r != FS_OK) {
        worker->ports.fs->remove(worker->ports.fs->ctx, save_path);
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_untitle_new_file(job);
        te_message(job, "SAVE FAILED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }
    job->temp_counter = 0;
    if (editplan_remote_temp_name(job->temp_name, sizeof(job->temp_name),
                                  job->path, 0) != EDITPLAN_OK ||
        !te_remote_temp_path(job->path, job->temp_name, job->spool,
                             sizeof(job->spool))) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_untitle_new_file(job);
        te_message(job, "NAME TOO LONG");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }
    fmt_copy(job->remote_temp, sizeof(job->remote_temp), job->spool);
    job->remote_temp_valid = 1;
    if (!job->remote_claimed) {
        te_remote_claim(worker, job);
        if (worker->texteditor != job)
            return;
    }
    job->remote_stage = TE_REMOTE_SAVE_PROBE;
    job->stat_started = 0;
    job->stat_retry_size = 0;
}

static void te_remote_probe(Worker *worker, TextEditorJob *job,
                            const FtpClientEvent *event)
{
    if (event->unsupported) {
        if (!job->stat_retry_size) {
            job->stat_retry_size = 1;
            job->stat_started = 0;
            return;
        }
    } else if (event->exists) {
        job->temp_counter++;
        if (editplan_remote_temp_name(job->temp_name,
                                      sizeof(job->temp_name), job->path,
                                      job->temp_counter) != EDITPLAN_OK ||
            !te_remote_temp_path(job->path, job->temp_name, job->spool,
                                 sizeof(job->spool))) {
            job->remote_stage = TE_REMOTE_SAVE_ASK;
            job->save = UI_TEXTEDITOR_SAVE_FAILED;
            te_untitle_new_file(job);
            te_message(job, "NAME TOO LONG");
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
            return;
        }
        job->stat_started = 0;
        job->stat_retry_size = 0;
        return;
    }

    job->remote_stage = TE_REMOTE_START_UPLOAD;
}

static void te_remote_upload_done(Worker *worker, TextEditorJob *job,
                                  const FtpClientEvent *event)
{
    if (event->ok) {
        job->remote_stage = TE_REMOTE_START_RENAME;
        return;
    }

    if (event->total_known && event->total > 0 && event->bytes == event->total) {
        job->remote_stage = TE_REMOTE_NONE;
        job->save = UI_TEXTEDITOR_SAVE_UNCONFIRMED;
        te_untitle_new_file(job);
        te_message(job, "SAVE UNCONFIRMED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_SAVE_UNCONFIRMED,
                  "SAVE UNCONFIRMED");
        te_remote_transfer_done(worker, job, 0, event->bytes, event->total,
                                event->total_known, "SAVE UNCONFIRMED");
        return;
    }

    job->remote_cleanup_fail = 0;
    job->remote_stage = TE_REMOTE_START_CLEANUP;
}

static void te_remote_rename_done(Worker *worker, TextEditorJob *job,
                                  const FtpClientEvent *event)
{
    char save_path[PATH_MAX_LEN];

    if (!event->ok) {
        job->remote_cleanup_fail = 1;
        job->remote_stage = TE_REMOTE_START_CLEANUP;
        return;
    }

    if (textbuf_checkpoint_commit(job->buf) != TEXTBUF_OK) {
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_untitle_new_file(job);
        te_message(job, "SAVE FAILED");
        job->remote_stage = TE_REMOTE_NONE;
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }
    textbuf_mark_saved_at(job->buf, job->save_generation);
    job->new_file = 0;
    job->save_overwrite_ok = 0;
    job->remote_temp_valid = 0;
    job->remote_size = textbuf_serialized_size(job->buf);
    job->remote_size_known = 1;
    job->remote_mtime_known = 0;
    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
    job->save = UI_TEXTEDITOR_SAVE_SAVED;
    te_message(job, "SAVED");
    te_remote_transfer_done(worker, job, 1, job->remote_size,
                            job->remote_size, 1, "SAVED");
    log_detail(worker, LOGEV_LOG, "editor: save");
    fmt_copy(save_path, sizeof(save_path), PATH_EDITOR_SPOOL_SAVE);
    worker->ports.fs->remove(worker->ports.fs->ctx, save_path);
    if (job->close_after_save) {
        te_close(worker, job);
        return;
    }
    job->remote_stage = TE_REMOTE_NONE;
    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
}

static void te_remote_cleanup_done(Worker *worker, TextEditorJob *job,
                                   const FtpClientEvent *event)
{
    char save_path[PATH_MAX_LEN];
    (void)event;
    fmt_copy(save_path, sizeof(save_path), PATH_EDITOR_SPOOL_SAVE);
    worker->ports.fs->remove(worker->ports.fs->ctx, save_path);
    job->remote_stage = TE_REMOTE_NONE;
    job->save_overwrite_ok = 0;
    if (event != NULL && event->ok)
        job->remote_temp_valid = 0;
    te_untitle_new_file(job);
    job->save = UI_TEXTEDITOR_SAVE_FAILED;
    te_message(job, job->remote_cleanup_fail ? "SERVER CANNOT REPLACE"
                                             : "SAVE FAILED");
    te_remote_transfer_done(worker, job, 0, 0, 0, 0, job->message);
    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
}

static void te_remote_upload_start(Worker *worker, TextEditorJob *job)
{
    FtpClientTransfer transfer;
    char save_path[PATH_MAX_LEN];
    fmt_copy(save_path, sizeof(save_path), PATH_EDITOR_SPOOL_SAVE);
    memset(&transfer, 0, sizeof(transfer));
    transfer.remote_path = job->spool;
    transfer.local_path = save_path;
    transfer.total = textbuf_serialized_size(job->buf);
    transfer.total_known = 1;
    if (ftp_client_upload(worker->client, &transfer) != FTP_CLIENT_OK) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_message(job, "UPLOAD REFUSED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return;
    }
    job->remote_stage = TE_REMOTE_UPLOAD;
    /* KTD12: the first network command is the boundary; from here Circle is
     * refused with SAVE IN PROGRESS. */
    job->save = UI_TEXTEDITOR_SAVE_RUNNING;
    te_publish(worker, job, UI_TEXTEDITOR_SAVING);
    te_remote_transfer_started(worker, job, transfer.total,
                               transfer.total_known);
}

static void te_remote_rename_start(Worker *worker, TextEditorJob *job)
{
    /* U8/R11: record the exact pair so only this commit is exempt from the
     * server's target hold. */
    ftp_server_set_editor_commit(worker->server, job->spool, job->path);
    if (ftp_client_rename(worker->client, job->spool, job->path) !=
        FTP_CLIENT_OK) {
        /* The command never left; do not leave a usable exemption behind. */
        ftp_server_set_editor_commit(worker->server, NULL, NULL);
        job->remote_cleanup_fail = 0;
        job->remote_stage = TE_REMOTE_START_CLEANUP;
        return;
    }
    job->remote_stage = TE_REMOTE_RENAME;
}

static void te_remote_cleanup_start(Worker *worker, TextEditorJob *job)
{
    if (ftp_client_delete(worker->client, job->spool) != FTP_CLIENT_OK) {
        te_remote_cleanup_done(worker, job, NULL);
        return;
    }
    job->remote_stage = TE_REMOTE_CLEANUP;
}

static void te_remote_refresh_start(Worker *worker, TextEditorJob *job)
{
    FtpClientTransfer transfer;
    if (!te_remote_backup_path(worker, job)) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                  job->message);
        return;
    }
    fmt_copy(job->spool, sizeof(job->spool), PATH_EDITOR_SPOOL_REFRESH);
    memset(&transfer, 0, sizeof(transfer));
    transfer.remote_path = job->path;
    transfer.local_path = job->spool;
    transfer.total = job->remote_size_known ? job->remote_size : 0;
    transfer.total_known = job->remote_size_known;
    if (ftp_client_download(worker->client, &transfer, NULL) !=
        FTP_CLIENT_OK) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_message(job, "BACKUP FAILED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                  "BACKUP FAILED");
        return;
    }
    job->remote_stage = TE_REMOTE_SAVE_REFRESH;
}

static void te_remote_refresh_done(Worker *worker, TextEditorJob *job,
                                   const FtpClientEvent *event)
{
    FsResult r;
    if (!event->ok ||
        (event->total_known && event->bytes > WORKER_PREVIEW_GATE_BYTES)) {
        worker->ports.fs->remove(worker->ports.fs->ctx, job->spool);
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_message(job, "BACKUP FAILED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                  "BACKUP FAILED");
        return;
    }
    r = editplan_copy_file(worker->ports.fs, job->spool, job->backup);
    worker->ports.fs->remove(worker->ports.fs->ctx, job->spool);
    if (r != FS_OK) {
        job->remote_stage = TE_REMOTE_SAVE_ASK;
        job->save = UI_TEXTEDITOR_SAVE_FAILED;
        te_message(job, "BACKUP FAILED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        te_prompt(worker, job, UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
                  "BACKUP FAILED");
        return;
    }
    job->remote_backup_written = 1;
    job->remote_stage = TE_REMOTE_SAVE_SPOOL;
}

static void __attribute__((noinline)) te_remote_pump(Worker *worker, TextEditorJob *job)
{
    if (job->remote_lost) {
        if (te_remote_site_is_live(worker, job)) {
            /* R27: the reconnect is the only owner of a temp a dropped
             * session left behind. Delete it before the editor is usable
             * again; a refused delete reports TEMP LEFT AS <name>. */
            if (job->remote_temp_valid && !job->remote_temp_delete) {
                FtpClientResult cr = ftp_client_delete(worker->client,
                                                       job->remote_temp);
                if (cr == FTP_CLIENT_BUSY)
                    return;
                if (cr == FTP_CLIENT_OK)
                    job->remote_temp_delete = 1;
                else
                    job->remote_temp_valid = 0;
            }
            job->remote_lost = 0;
            job->remote_stage = TE_REMOTE_NONE;
            te_message(job, "RECONNECTED");
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        }
        return;
    }

    switch (job->remote_stage) {
    case TE_REMOTE_QUEUED_OPEN:
        if (te_remote_lane_free(worker)) {
            job->remote_stage = TE_REMOTE_STAT_OPEN;
            job->stat_started = 0;
            job->stat_retry_size = 0;
            te_message(job, "READING");
            te_publish(worker, job, UI_TEXTEDITOR_OPENING);
        }
        break;
    case TE_REMOTE_STAT_OPEN:
        if (!job->stat_started &&
            te_remote_send_stat(worker, job, job->path) < 0)
            te_refuse(worker, job, "REMOTE STATUS FAILED");
        break;
    case TE_REMOTE_START_DOWNLOAD:
        if (!ftp_client_busy(worker->client))
            te_remote_download_start(worker, job);
        break;
    case TE_REMOTE_READ:
        te_remote_read_step(worker, job);
        break;
    case TE_REMOTE_SAVE_STAT:
        if (!job->stat_started &&
            te_remote_send_stat(worker, job, job->path) < 0) {
            job->remote_stage = TE_REMOTE_SAVE_ASK;
            job->save = UI_TEXTEDITOR_SAVE_FAILED;
            te_untitle_new_file(job);
            te_message(job, "REMOTE STATUS FAILED");
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        }
        break;
    case TE_REMOTE_START_REFRESH:
        if (!ftp_client_busy(worker->client))
            te_remote_refresh_start(worker, job);
        break;
    case TE_REMOTE_SAVE_BACKUP:
        te_remote_write_backup(worker, job);
        break;
    case TE_REMOTE_SAVE_SPOOL:
        te_remote_write_spool(worker, job);
        break;
    case TE_REMOTE_START_UPLOAD:
        if (!ftp_client_busy(worker->client))
            te_remote_upload_start(worker, job);
        break;
    case TE_REMOTE_START_RENAME:
        if (!ftp_client_busy(worker->client))
            te_remote_rename_start(worker, job);
        break;
    case TE_REMOTE_START_CLEANUP:
        if (!ftp_client_busy(worker->client))
            te_remote_cleanup_start(worker, job);
        break;
    case TE_REMOTE_SAVE_PROBE:
        if (!job->stat_started &&
            te_remote_send_stat(worker, job, job->spool) < 0) {
            job->remote_stage = TE_REMOTE_SAVE_ASK;
            job->save = UI_TEXTEDITOR_SAVE_FAILED;
            te_untitle_new_file(job);
            te_message(job, "REMOTE STATUS FAILED");
            te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        }
        break;
    default:
        break;
    }
}

static int texteditor_client_done(Worker *worker, const FtpClientEvent *event)
{
    TextEditorJob *job = worker->texteditor;
    if (job == NULL || !job->remote || job->remote_stage == TE_REMOTE_NONE)
        return 0;

    switch (event->operation) {
    case FTP_CLIENT_OP_STAT:
        /* Claim only the STAT the editor itself started. A pane permission
         * probe already in flight when a save stage is entered is not the
         * editor's answer: it must reach client_operation_done so the perm
         * latch clears, and it must not be read as the file's stale facts. */
        if (!job->stat_started)
            return 0;
        job->stat_started = 0;
        if (job->remote_stage == TE_REMOTE_STAT_OPEN) {
            te_remote_open_stat(worker, job, event);
            return 1;
        }
        if (job->remote_stage == TE_REMOTE_SAVE_STAT) {
            te_remote_save_stat(worker, job, event);
            return 1;
        }
        if (job->remote_stage == TE_REMOTE_SAVE_PROBE) {
            te_remote_probe(worker, job, event);
            return 1;
        }
        return 0;
    case FTP_CLIENT_OP_DOWNLOAD:
        if (job->remote_stage == TE_REMOTE_SAVE_REFRESH) {
            te_remote_refresh_done(worker, job, event);
            return 1;
        }
        if (job->remote_stage != TE_REMOTE_DOWNLOAD)
            return 0;
        if (!event->ok) {
            job->remote_stage = TE_REMOTE_NONE;
            te_refuse(worker, job,
                      event->detail != NULL ? event->detail
                                            : "DOWNLOAD FAILED");
            return 1;
        }
        job->remote_stage = TE_REMOTE_READ;
        job->spool_file = NULL;
        return 1;
    case FTP_CLIENT_OP_UPLOAD:
        if (job->remote_stage == TE_REMOTE_UPLOAD) {
            te_remote_upload_done(worker, job, event);
            return 1;
        }
        return 0;
    case FTP_CLIENT_OP_RENAME:
        if (job->remote_stage == TE_REMOTE_RENAME) {
            te_remote_rename_done(worker, job, event);
            return 1;
        }
        return 0;
    case FTP_CLIENT_OP_DELETE:
        if (job->remote_temp_delete) {
            const char *leaf = path_leaf(job->remote_temp);
            job->remote_temp_delete = 0;
            if (event->ok) {
                job->remote_temp_valid = 0;
            } else {
                char detail[PATH_NAME_MAX + 16];
                snprintf(detail, sizeof(detail), "TEMP LEFT AS %s", leaf);
                te_message(job, detail);
                te_publish(worker, job, UI_TEXTEDITOR_OPEN);
            }
            return 1;
        }
        if (job->remote_stage == TE_REMOTE_CLEANUP) {
            te_remote_cleanup_done(worker, job, event);
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

static int texteditor_remote_progress(Worker *worker,
                                      const FtpClientEvent *event)
{
    TextEditorJob *job = worker->texteditor;
    if (job == NULL || !job->remote)
        return 0;
    if (job->remote_stage != TE_REMOTE_DOWNLOAD &&
        job->remote_stage != TE_REMOTE_UPLOAD)
        return 0;
    HandoffEvent progress;
    event_init(&progress, HANDOFF_EVT_PROGRESS);
    progress.bytes = event->bytes;
    progress.total = event->total;
    progress.total_known = event->total_known;
    emit(worker, &progress);
    return 1;
}

static void texteditor_session_lost(Worker *worker)
{
    TextEditorJob *job = worker->texteditor;
    if (job == NULL || !job->remote || job->remote_stage == TE_REMOTE_NONE)
        return;
    if (job->spool_file != NULL) {
        (void)worker->ports.fs->close(worker->ports.fs->ctx, job->spool_file);
        job->spool_file = NULL;
    }
    worker->ports.fs->remove(worker->ports.fs->ctx, job->spool);
    job->remote_stage = TE_REMOTE_NONE;
    job->remote_lost = 1;
    job->save = UI_TEXTEDITOR_SAVE_FAILED;
    te_message(job, "SESSION LOST");
    te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
    te_remote_transfer_done(worker, job, 0, 0, 0, 0, "CONNECTION LOST");
}

static int texteditor_reconnect(Worker *worker, TextEditorJob *job)
{
    unsigned index = 0;
    const Site *found = NULL;
    FtpClientLogin login;

    if (job == NULL || !job->remote)
        return 0;
    for (unsigned i = 0; i < site_book_count(&worker->book); i++) {
        const Site *site = site_book_at(&worker->book, i);
        if (te_site_matches(site, &job->site)) {
            found = site;
            index = i;
            break;
        }
    }
    if (found == NULL) {
        te_message(job, "SITE NOT FOUND");
        te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
        return 1;
    }
    if (worker->connected && worker->connecting_valid &&
        !te_site_matches(&worker->connecting_site, &job->site)) {
        te_message(job, "SITE CHANGED");
        te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
        return 1;
    }

    if (ftp_client_state(worker->client) != FTP_CLIENT_IDLE)
        (void)ftp_client_disconnect(worker->client);
    worker->connecting_site = *found;
    worker->connecting_valid = 1;
    worker->last_site_index = (int)index;

    memset(&login, 0, sizeof(login));
    login.host = worker->connecting_site.host;
    login.port = worker->connecting_site.port;
    login.anonymous = worker->connecting_site.anonymous;
    login.username = worker->connecting_site.username;
    login.password = worker->connecting_site.password;
    worker->connected = 0;
    if (ftp_client_connect(worker->client, &login) != FTP_CLIENT_OK) {
        te_message(job, "CONNECT REFUSED");
        te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
        return 1;
    }
    job->remote_stage = TE_REMOTE_NONE;
    job->remote_lost = 1;
    te_message(job, "RECONNECTING");
    te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
    return 1;
}

void worker_texteditor_step(Worker *worker)
{
    TextEditorJob *job;

    if (worker == NULL)
        return;
    job = worker->texteditor;
    if (job == NULL)
        return;
    if (job->remote) {
        te_remote_pump(worker, job);
        return;
    }

    switch (job->stage) {
    case TE_OPENING:
        te_open_step(worker, job);
        break;
    case TE_SAVE_CHECK:
        te_step_check(worker, job);
        break;
    case TE_SAVE_BACKUP:
        te_step_backup(worker, job);
        break;
    case TE_SAVING:
        te_step_saving(worker, job);
        break;
    case TE_READY:
    default:
        break;
    }
}

static void texteditor_pump(Worker *worker)
{
    worker_texteditor_step(worker);
}

static int texteditor_power_busy(const Worker *worker)
{
    if (worker == NULL || worker->texteditor == NULL)
        return 0;
    if (texteditor_remote_busy(worker))
        return 1;
    return worker->texteditor->hold ||
           worker->texteditor->stage == TE_SAVING ||
           worker->texteditor->stage == TE_SAVE_CHECK ||
           worker->texteditor->stage == TE_SAVE_BACKUP;
}

int worker_texteditor_active(const Worker *worker)
{
    return worker != NULL && worker->texteditor != NULL;
}

int worker_texteditor_open(Worker *worker, const char *path, UiPane pane)
{
    Path canonical;
    PathRisk risk = PATH_RISK_NORMAL;
    PathResult pr;
    FsEntry entry;
    FsResult fr;
    TextEditorJob *job;

    if (worker == NULL || path == NULL)
        return 0;
    if (worker->texteditor != NULL) {
        emit_error(worker, pane, "EDITOR BUSY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    if (!ui_pane_is_local(pane)) {
        const Site *site = NULL;
        if (!worker->connected) {
            emit_error(worker, pane, "NOT CONNECTED", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            return 0;
        }
        if (worker->connecting_valid)
            site = &worker->connecting_site;
        else if (worker->last_site_index >= 0)
            site = site_book_at(&worker->book,
                                (unsigned)worker->last_site_index);
        if (site == NULL) {
            emit_error(worker, pane, "SITE NOT FOUND", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            return 0;
        }
        job = calloc(1, sizeof(*job));
        if (job == NULL) {
            emit_error(worker, pane, "NO MEMORY", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            return 0;
        }
        job->io = malloc(64u * 1024u);
        {
            TextBufLimits limits;
            textbuf_limits_default(&limits, 1);
            job->buf = textbuf_open_begin(&limits);
        }
        if (job->io == NULL || job->buf == NULL) {
            free(job->io);
            if (job->buf != NULL)
                textbuf_free(job->buf);
            free(job);
            emit_error(worker, pane, "NO MEMORY", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            return 0;
        }
        job->remote = 1;
        job->site = *site;
        editplan_claims_init(&job->claims);
        job->stage = TE_READY;
        job->remote_stage = TE_REMOTE_QUEUED_OPEN;
        job->pane = pane;
        job->save = UI_TEXTEDITOR_SAVE_NONE;
        fmt_copy(job->path, sizeof(job->path), path);
        worker->texteditor = job;
        te_message(job, "WAITING FOR NETWORK LANE");
        te_publish(worker, job, UI_TEXTEDITOR_QUEUED);
        return 1;
    }
    if (path_sidecar_kind(path) == PATH_SIDECAR_BKP) {
        emit_error(worker, pane, "RECOVERY COPY", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (path_canonicalize(path, &canonical) != PATH_OK) {
        emit_error(worker, pane, "INVALID PATH", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (path_is_ancestor(PATH_EDITOR_DIR, canonical.text)) {
        emit_error(worker, pane, "PROTECTED PATH", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    pr = path_check_write(canonical.text, 0, &risk);
    if (pr != PATH_OK) {
        emit_error(worker, pane, path_result_reason(pr, canonical.text),
                   OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    fr = worker->ports.fs->stat(worker->ports.fs->ctx, canonical.text, &entry);
    if (fr != FS_OK) {
        emit_error(worker, pane, "NOT FOUND", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    if (entry.type != FS_ENTRY_FILE) {
        emit_error(worker, pane, "NOT A FILE", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }
    if (entry.size_known && entry.size > TEXTBUF_LOCAL_MAX_BYTES) {
        emit_error(worker, pane, "FILE TOO LARGE", OP_CAUSE_APP,
                   OP_STAGE_COMMAND);
        return 0;
    }

    job = calloc(1, sizeof(*job));
    if (job == NULL) {
        emit_error(worker, pane, "NO MEMORY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    job->io = malloc(64u * 1024u);
    job->buf = textbuf_open_begin(NULL);
    if (job->io == NULL || job->buf == NULL) {
        texteditor_job_free(worker, job);
        emit_error(worker, pane, "NO MEMORY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    job->stage = TE_OPENING;
    job->pane = pane;
    job->save = UI_TEXTEDITOR_SAVE_NONE;
    fmt_copy(job->path, sizeof(job->path), canonical.text);
    worker->texteditor = job;

    if (!te_claim(worker, job)) {
        te_refuse(worker, job, job->message[0] ? job->message : "PATH BUSY");
        return 0;
    }

    fr = worker->ports.fs->open(worker->ports.fs->ctx, job->path,
                                FS_OPEN_READ, &job->file);
    if (fr != FS_OK) {
        te_refuse(worker, job, "READ FAILED");
        return 0;
    }
    return 1;
}

/* U9/R12: the untitled buffer. It touches no filesystem: the job opens with
 * an empty one-line document and a NULL path, and the first save creates the
 * target through the atomic temp-plus-rename. */
static int worker_texteditor_new(Worker *worker, UiPane pane)
{
    TextEditorJob *job;
    TextBufLimits limits;
    const Site *site = NULL;
    int remote = !ui_pane_is_local(pane);

    if (worker == NULL)
        return 0;
    if (worker->texteditor != NULL) {
        emit_error(worker, pane, "EDITOR BUSY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    if (remote) {
        if (!worker->connected) {
            emit_error(worker, pane, "NOT CONNECTED", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            return 0;
        }
        if (worker->connecting_valid)
            site = &worker->connecting_site;
        else if (worker->last_site_index >= 0)
            site = site_book_at(&worker->book,
                                (unsigned)worker->last_site_index);
        if (site == NULL) {
            emit_error(worker, pane, "SITE NOT FOUND", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
            return 0;
        }
    }

    job = calloc(1, sizeof(*job));
    if (job == NULL) {
        emit_error(worker, pane, "NO MEMORY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    job->io = malloc(64u * 1024u);
    textbuf_limits_default(&limits, remote);
    job->buf = textbuf_open_begin(&limits);
    if (job->io == NULL || job->buf == NULL ||
        textbuf_open_finish(job->buf) != TEXTBUF_OK) {
        free(job->io);
        if (job->buf != NULL)
            textbuf_free(job->buf);
        free(job);
        emit_error(worker, pane, "NO MEMORY", OP_CAUSE_APP, OP_STAGE_COMMAND);
        return 0;
    }
    job->stage = TE_READY;
    job->pane = pane;
    job->save = UI_TEXTEDITOR_SAVE_NONE;
    job->new_file = 1;
    if (remote) {
        job->remote = 1;
        job->site = *site;
        editplan_claims_init(&job->claims);
    }
    worker->texteditor = job;
    te_message(job, "");
    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
    return 1;
}

/* U6/R13: L and R step the held find without searching from a new term. The
 * scan restarts at line 0 so a previous match is reachable; the cursor is put
 * back when nothing lies in that direction. */
static TextBufResult te_find_step(TextBuf *buf, const char *term, int match_case,
                                  int direction, TextBufPos *out)
{
    TextBufPos origin;
    TextBufPos pos;
    TextBufPos best = {0, 0};
    int found = 0;
    size_t term_len = strlen(term);

    if (buf == NULL || term == NULL || term[0] == '\0')
        return TEXTBUF_ERR_NOT_FOUND;
    origin.line = textbuf_cursor_line(buf);
    origin.column = textbuf_cursor_column(buf);
    if (direction < 0)
        (void)textbuf_cursor_set(buf, 0, 0);
    while (textbuf_find(buf, term, match_case, &pos) == TEXTBUF_OK) {
        int before = pos.line < origin.line ||
                     (pos.line == origin.line && pos.column < origin.column);
        int after = pos.line > origin.line ||
                    (pos.line == origin.line && pos.column > origin.column);

        if (direction > 0) {
            if (after) {
                best = pos;
                found = 1;
                break;
            }
        } else {
            if (before) {
                best = pos;
                found = 1;
            } else {
                break;
            }
        }
        if (textbuf_cursor_set(buf, pos.line,
                               pos.column + (uint32_t)term_len) != TEXTBUF_OK)
            break;
    }
    if (found)
        (void)textbuf_cursor_set(buf, best.line, best.column);
    else
        (void)textbuf_cursor_set(buf, origin.line, origin.column);
    if (out != NULL)
        *out = best;
    return found ? TEXTBUF_OK : TEXTBUF_ERR_NOT_FOUND;
}

int worker_texteditor_command(Worker *worker, const UiCommand *command)
{
    TextEditorJob *job;
    TextBuf *buf;
    TextBufResult tr;

    if (worker == NULL || command == NULL)
        return 0;
    if (command->type == UI_CMD_TEXTEDIT_NEW)
        return worker_texteditor_new(worker, (UiPane)command->pane);
    if (command->type == UI_CMD_TEXTEDIT_OPEN) {
        TextEditorJob *current = worker->texteditor;
        if (current != NULL && current->remote &&
            current->remote_stage == TE_REMOTE_ASK_OPEN) {
            if (command->value) {
                current->open_size_ok = 1;
                current->remote_stage = TE_REMOTE_START_DOWNLOAD;
            } else {
                te_teardown(worker, current);
            }
            return 1;
        }
        return worker_texteditor_open(worker, command->path,
                                      (UiPane)command->pane);
    }

    job = worker->texteditor;
    if (job == NULL)
        return 0;
    buf = job->buf;

    /* R30/KTD3: the local save stream walks the live line list, so a mutation
     * applied while it runs would tear the write and mark unwritten edits
     * saved. Refuse text changes for the duration of the stream; edits before
     * it (check/backup) are captured by the generation taken at its start. */
    if (job->stage == TE_SAVING &&
        (command->type == UI_CMD_TEXTEDIT_EDIT ||
         command->type == UI_CMD_TEXTEDIT_INSERT ||
         command->type == UI_CMD_TEXTEDIT_DELETE ||
         command->type == UI_CMD_TEXTEDIT_REVERT ||
         command->type == UI_CMD_TEXTEDIT_REPLACE ||
         command->type == UI_CMD_TEXTEDIT_REPLACE_ALL)) {
        te_message(job, "SAVE IN PROGRESS");
        te_publish(worker, job, UI_TEXTEDITOR_SAVING);
        return 1;
    }

    switch (command->type) {
    case UI_CMD_TEXTEDIT_EDIT:
        tr = textbuf_edit_line(buf, (uint32_t)command->index, command->text,
                               strlen(command->text));
        if (tr != TEXTBUF_OK) {
            te_message(job, textbuf_result_reason(tr));
        } else {
            job->find_term[0] = '\0';
            job->save = UI_TEXTEDITOR_SAVE_NONE;
            job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
            job->close_after_save = 0;
            te_message(job, "");
        }
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_INSERT:
        tr = textbuf_insert_line(buf, (uint32_t)command->index);
        if (tr == TEXTBUF_OK) {
            job->find_term[0] = '\0';
            job->save = UI_TEXTEDITOR_SAVE_NONE;
            job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
            job->close_after_save = 0;
            te_message(job, "");
        } else {
            te_message(job, textbuf_result_reason(tr));
        }
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_DELETE:
        tr = textbuf_delete_line(buf, (uint32_t)command->index);
        if (tr == TEXTBUF_OK) {
            job->find_term[0] = '\0';
            job->save = UI_TEXTEDITOR_SAVE_NONE;
            job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
            job->close_after_save = 0;
            te_message(job, "");
        } else {
            te_message(job, textbuf_result_reason(tr));
        }
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_FIND: {
        TextBufPos pos;
        fmt_copy(job->find_term, sizeof(job->find_term), command->text);
        job->find_case = command->value ? 1 : 0;
        if (command->index != 0) {
            tr = te_find_step(buf, job->find_term, job->find_case,
                              command->index, &pos);
        } else {
            tr = textbuf_find(buf, job->find_term, job->find_case, &pos);
        }
        te_message(job, tr == TEXTBUF_OK ? "" : "NOT FOUND");
        if (tr != TEXTBUF_OK)
            job->find_term[0] = '\0';
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    }
    case UI_CMD_TEXTEDIT_REPLACE:
    case UI_CMD_TEXTEDIT_REPLACE_ALL: {
        uint32_t count = 0;
        if (job->find_term[0] == '\0') {
            te_message(job, "NOT FOUND");
        } else if (command->type == UI_CMD_TEXTEDIT_REPLACE) {
            tr = textbuf_replace_current(buf, job->find_term, job->find_case,
                                         command->text, &count);
            te_message(job, tr == TEXTBUF_OK ? "REPLACED" : "NOT FOUND");
            if (tr == TEXTBUF_OK)
                job->save = UI_TEXTEDITOR_SAVE_NONE;
        } else {
            tr = textbuf_replace_all(buf, job->find_term, job->find_case,
                                     command->text, &count);
            te_message(job, tr == TEXTBUF_OK ? "REPLACED ALL" : "NOT FOUND");
            if (tr == TEXTBUF_OK)
                job->save = UI_TEXTEDITOR_SAVE_NONE;
        }
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    }
    case UI_CMD_TEXTEDIT_SAVE:
        /* R12: the first save of an untitled buffer carries the typed name in
         * `text` and the close-after flag in `value`. The worker normalizes
         * the `.txt` suffix, checks the target, and only then starts the
         * atomic save. */
        if (job->new_file && command->text[0] != '\0' &&
            job->path[0] == '\0') {
            char why[128];
            job->close_after_save = command->value ? 1 : 0;
            if (!te_new_file_target(worker, job, command->text, why,
                                    sizeof(why))) {
                job->save = UI_TEXTEDITOR_SAVE_FAILED;
                job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
                te_message(job, why);
                te_publish(worker, job, UI_TEXTEDITOR_OPEN);
                return 1;
            }
            if (job->remote) {
                if (job->remote_lost) {
                    te_untitle_new_file(job);
                    te_message(job, "SESSION LOST");
                    te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
                    return 1;
                }
                job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
                job->stat_started = 0;
                job->stat_retry_size = 0;
                job->save = UI_TEXTEDITOR_SAVE_QUEUED;
                job->remote_stage = TE_REMOTE_SAVE_STAT;
                te_message(job, "SAVING");
                te_publish(worker, job, UI_TEXTEDITOR_SAVING);
                return 1;
            }
            {
                FsEntry entry;
                FsResult fr = worker->ports.fs->stat(worker->ports.fs->ctx,
                                                     job->path, &entry);
                if (fr == FS_OK) {
                    job->save_prompt = UI_TEXTEDITOR_PROMPT_FILE_CHANGED;
                    job->save = UI_TEXTEDITOR_SAVE_NONE;
                    job->stage = TE_READY;
                    te_message(job, "FILE EXISTS");
                    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
                    te_prompt(worker, job,
                              UI_TEXTEDITOR_PROMPT_FILE_CHANGED, "FILE EXISTS");
                    return 1;
                }
                if (fr != FS_NOT_FOUND) {
                    te_save_failed(worker, job, "SAVE FAILED");
                    return 1;
                }
            }
            te_begin_save(worker, job, 1);
            return 1;
        }
        if (job->remote) {
            if (job->remote_lost) {
                te_message(job, "SESSION LOST");
                te_publish(worker, job, UI_TEXTEDITOR_SESSION_LOST);
                return 1;
            }
            if (job->remote_stage == TE_REMOTE_SAVE_ASK) {
                if (command->value) {
                    job->save_overwrite_ok = 1;
                    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
                    /* R12: a new file skips the staleness walk; it has no
                     * captured facts to compare. */
                    job->remote_stage = job->new_file
                                            ? TE_REMOTE_SAVE_BACKUP
                                            : TE_REMOTE_START_REFRESH;
                    job->save = UI_TEXTEDITOR_SAVE_QUEUED;
                    te_message(job, "SAVING");
                    te_publish(worker, job, UI_TEXTEDITOR_SAVING);
                } else {
                    job->remote_stage = TE_REMOTE_NONE;
                    job->open_size_ok = 0;
                    job->save_overwrite_ok = 0;
                    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
                    job->save = UI_TEXTEDITOR_SAVE_NONE;
                    job->close_after_save = 0;
                    te_untitle_new_file(job);
                    te_message(job, "SAVE CANCELLED");
                    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
                }
                return 1;
            }
            if (job->remote_stage != TE_REMOTE_NONE || job->stage != TE_READY) {
                te_message(job, "SAVE IN PROGRESS");
                te_publish(worker, job, UI_TEXTEDITOR_SAVING);
                return 1;
            }
            if (!textbuf_dirty(buf)) {
                te_message(job, "NO CHANGES");
                te_publish(worker, job, UI_TEXTEDITOR_OPEN);
                return 1;
            }
            /* U6/R10: a rail SAVE never closes; only the dirty-close card's
             * SAVE sets close_after_save. A failed close-save therefore
             * leaves a retry saving in place, not closing behind the user. */
            job->close_after_save = 0;
            te_remote_save_begin(worker, job);
            return 1;
        }
        if (job->stage == TE_READY) {
            if (job->save_prompt == UI_TEXTEDITOR_PROMPT_FILE_CHANGED) {
                if (command->value) {
                    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
                    te_begin_save(worker, job, 1);
                } else {
                    job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
                    job->close_after_save = 0;
                    te_untitle_new_file(job);
                    te_message(job, "SAVE CANCELLED");
                    job->save = UI_TEXTEDITOR_SAVE_NONE;
                    te_publish(worker, job, UI_TEXTEDITOR_OPEN);
                }
                return 1;
            }
            if (textbuf_dirty(buf)) {
                job->close_after_save = 0;
                te_begin_save(worker, job, 0);
            } else {
                te_message(job, "NO CHANGES");
                te_publish(worker, job, UI_TEXTEDITOR_OPEN);
            }
        } else {
            te_message(job, "SAVE IN PROGRESS");
            te_publish(worker, job, te_state(job));
        }
        return 1;
    case UI_CMD_TEXTEDIT_REVERT:
        if (textbuf_revert(buf) == TEXTBUF_OK) {
            job->find_term[0] = '\0';
            job->save = UI_TEXTEDITOR_SAVE_NONE;
            job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
            job->close_after_save = 0;
            te_message(job, "REVERTED");
        } else {
            te_message(job, "REVERT FAILED");
        }
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_CLOSE:
        if (job->remote) {
            /* U7/R30: a close while the save is still queued keeps the job
             * and closes at the save's terminal; an upload already moving
             * refuses. A download or read is not a save and also refuses. */
            if (job->remote_stage == TE_REMOTE_SAVE_STAT ||
                job->remote_stage == TE_REMOTE_START_REFRESH ||
                job->remote_stage == TE_REMOTE_SAVE_REFRESH ||
                job->remote_stage == TE_REMOTE_SAVE_BACKUP ||
                job->remote_stage == TE_REMOTE_SAVE_SPOOL ||
                job->remote_stage == TE_REMOTE_SAVE_PROBE ||
                job->remote_stage == TE_REMOTE_SAVE_ASK ||
                job->remote_stage == TE_REMOTE_START_UPLOAD) {
                job->close_after_save = 1;
                te_message(job, "SAVING");
                te_publish(worker, job, UI_TEXTEDITOR_SAVING);
                return 1;
            }
            if (job->remote_stage == TE_REMOTE_DOWNLOAD ||
                job->remote_stage == TE_REMOTE_READ ||
                job->remote_stage == TE_REMOTE_UPLOAD ||
                job->remote_stage == TE_REMOTE_START_RENAME ||
                job->remote_stage == TE_REMOTE_RENAME ||
                job->remote_stage == TE_REMOTE_START_CLEANUP ||
                job->remote_stage == TE_REMOTE_CLEANUP) {
                te_message(job, "SAVE IN PROGRESS");
                te_publish(worker, job, UI_TEXTEDITOR_SAVING);
                return 1;
            }
            if (textbuf_dirty(buf) && command->value) {
                job->close_after_save = 1;
                te_remote_save_begin(worker, job);
                return 1;
            }
            te_close(worker, job);
            return 1;
        }
        if (job->stage == TE_SAVING || job->stage == TE_SAVE_CHECK ||
            job->stage == TE_SAVE_BACKUP) {
            te_message(job, "SAVE IN PROGRESS");
            te_publish(worker, job, UI_TEXTEDITOR_SAVING);
            return 1;
        }
        if (textbuf_dirty(buf) && command->value) {
            job->close_after_save = 1;
            te_begin_save(worker, job, 0);
            return 1;
        }
        te_close(worker, job);
        return 1;
    case UI_CMD_TEXTEDIT_CANCEL_SAVE:
        if (job->remote) {
            if (job->remote_stage == TE_REMOTE_SAVE_STAT ||
                job->remote_stage == TE_REMOTE_START_REFRESH ||
                job->remote_stage == TE_REMOTE_SAVE_REFRESH ||
                job->remote_stage == TE_REMOTE_SAVE_BACKUP ||
                job->remote_stage == TE_REMOTE_SAVE_SPOOL ||
                job->remote_stage == TE_REMOTE_SAVE_PROBE ||
                job->remote_stage == TE_REMOTE_SAVE_ASK ||
                job->remote_stage == TE_REMOTE_START_UPLOAD) {
                worker->ports.fs->remove(
                    worker->ports.fs->ctx,
                    PATH_EDITOR_SPOOL_SAVE);
                job->remote_stage = TE_REMOTE_NONE;
                job->open_size_ok = 0;
                job->save_overwrite_ok = 0;
                job->save = UI_TEXTEDITOR_SAVE_NONE;
                job->close_after_save = 0;
                te_untitle_new_file(job);
                te_message(job, "SAVE CANCELLED");
                te_publish(worker, job, UI_TEXTEDITOR_OPEN);
                return 1;
            }
            if (job->remote_stage == TE_REMOTE_UPLOAD ||
                job->remote_stage == TE_REMOTE_START_RENAME ||
                job->remote_stage == TE_REMOTE_RENAME ||
                job->remote_stage == TE_REMOTE_START_CLEANUP ||
                job->remote_stage == TE_REMOTE_CLEANUP) {
                te_message(job, "SAVE IN PROGRESS");
                te_publish(worker, job, UI_TEXTEDITOR_SAVING);
                return 1;
            }
            return 1;
        }
        if (job->stage == TE_SAVING || job->stage == TE_SAVE_CHECK ||
            job->stage == TE_SAVE_BACKUP) {
            te_message(job, "SAVE IN PROGRESS");
            te_publish(worker, job, UI_TEXTEDITOR_SAVING);
            return 1;
        }
        job->save_prompt = UI_TEXTEDITOR_PROMPT_NONE;
        job->close_after_save = 0;
        job->save = UI_TEXTEDITOR_SAVE_NONE;
        job->stage = TE_READY;
        te_untitle_new_file(job);
        te_message(job, "SAVE CANCELLED");
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_CANCEL_OPEN:
        if (job->remote &&
            (job->remote_stage == TE_REMOTE_QUEUED_OPEN ||
             job->remote_stage == TE_REMOTE_ASK_OPEN)) {
            te_teardown(worker, job);
            return 1;
        }
        if (job->remote &&
            (job->remote_stage == TE_REMOTE_DOWNLOAD ||
             job->remote_stage == TE_REMOTE_READ)) {
            te_message(job, "TRANSFER IN PROGRESS");
            te_publish(worker, job, UI_TEXTEDITOR_OPENING);
            return 1;
        }
        if (job->stage == TE_OPENING) {
            te_teardown(worker, job);
            return 1;
        }
        te_message(job, "SAVE IN PROGRESS");
        te_publish(worker, job, te_state(job));
        return 1;
    case UI_CMD_TEXTEDIT_CURSOR:
        (void)textbuf_cursor_set(buf, (uint32_t)command->index,
                                 (uint32_t)command->value);
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_PAN:
        job->first_line = (uint32_t)command->index;
        if (command->value != 0) {
            uint32_t columns = (uint32_t)(command->value < 0
                                              ? -command->value
                                              : command->value);
            job->horizontal = textbuf_pan(job->buf, job->horizontal, columns,
                                          command->value < 0 ? -1 : 1);
        }
        te_publish(worker, job, UI_TEXTEDITOR_OPEN);
        return 1;
    case UI_CMD_TEXTEDIT_HOLD:
        job->hold = command->value ? 1 : 0;
        return 1;
    case UI_CMD_TEXTEDIT_RECONNECT:
        return texteditor_reconnect(worker, job);
    default:
        return 0;
    }
}

static void handle_command(Worker *worker, const UiCommand *command)
{
    if (command->type >= UI_CMD_TEXTEDIT_NEW &&
        command->type <= UI_CMD_TEXTEDIT_RECONNECT) {
        (void)worker_texteditor_command(worker, command);
        return;
    }
    switch (command->type) {
    case UI_CMD_OPEN_PATH:
        if (ui_pane_is_local(command->pane)) {
            worker_list_local(worker, (UiPane)command->pane, command->path);
        } else if (worker->folder_job != NULL) {
            /* R3: a remote folder open is dim while the job owns the lane. */
            emit_error(worker, ui_pane_remote_view(), "TRANSFER IN PROGRESS",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
        } else if (!worker->connected) {
            emit_error(worker, ui_pane_remote_view(), "NOT CONNECTED",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
        } else {
            FtpClientResult result =
                ftp_client_cwd(worker->client, command->path);
            if (result != FTP_CLIENT_OK)
                emit_error(worker, ui_pane_remote_view(),
                           result == FTP_CLIENT_BUSY ? "BUSY - TRY AGAIN"
                                                     : "NOT CONNECTED",
                           OP_CAUSE_APP, OP_STAGE_COMMAND);
        }
        break;
    case UI_CMD_GO_PARENT:
        if (ui_pane_is_local(command->pane)) {
            UiPane pane = (UiPane)command->pane;
            const char *path = worker->local_path[local_index(pane)];
            if (strcmp(path, "*") == 0) {
                worker_list_root(worker, pane);
            } else if (path_is_volume_root(path)) {
                worker_list_root(worker, pane);
            } else {
                Path parent;
                if (path_parent(path, &parent) == PATH_OK)
                    worker_list_local(worker, pane, parent.text);
                else
                    worker_list_local(worker, pane, path);
            }
        } else if (worker->folder_job != NULL) {
            emit_error(worker, ui_pane_remote_view(), "TRANSFER IN PROGRESS",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
        } else if (!worker->connected) {
            emit_error(worker, ui_pane_remote_view(), "NOT CONNECTED",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
        } else {
            char parent[PATH_MAX_LEN];
            const char *cwd = ftp_client_cwd_text(worker->client);
            if (remote_parent(cwd, parent, sizeof(parent))) {
                FtpClientResult result =
                    ftp_client_cwd(worker->client, parent);
                if (result != FTP_CLIENT_OK)
                    emit_error(worker, ui_pane_remote_view(),
                               result == FTP_CLIENT_BUSY ? "BUSY - TRY AGAIN"
                                                         : "NOT CONNECTED",
                               OP_CAUSE_APP, OP_STAGE_COMMAND);
            }
        }
        break;
    case UI_CMD_PROBE_WRITE:
        /* The probe waits one step so an immediate ledger action wins. */
        worker->probe_pending = 1;
        worker->probe_wait_step = 1;
        break;
    case UI_CMD_REFRESH:
        if (ui_pane_is_local(command->pane)) {
            UiPane pane = (UiPane)command->pane;
            worker_list_local(worker, pane,
                              worker->local_path[local_index(pane)]);
        } else if (!worker->connected)
            emit_error(worker, ui_pane_remote_view(), "NOT CONNECTED",
                       OP_CAUSE_APP, OP_STAGE_COMMAND);
        else {
            /* R18: a refresh recomputes the folder's capability. */
            remote_perm_clear(worker, 1);
            worker->remote_perm_pending = 1;
            if (worker->transfer_active || xfer_busy(&worker->queue) ||
                ftp_server_busy(worker->server) ||
                worker->folder_job != NULL || worker_walk_active(worker) ||
                worker->probe_active)
                /* Latch it; worker_step re-issues once the lanes are idle. */
                worker->refresh_remote = 1;
            else if (remote_list(worker, ui_pane_remote_view()) !=
                     FTP_CLIENT_OK)
                emit_error(worker, UI_PANE_REMOTE, "BUSY - TRY AGAIN",
                           OP_CAUSE_APP, OP_STAGE_COMMAND);
        }
        break;
    case UI_CMD_CONNECT_SITE:
        handle_connect(worker, command);
        break;
    case UI_CMD_RECONNECT:
        if (worker->last_site_index >= 0) {
            UiCommand reconnect = *command;
            reconnect.index = worker->last_site_index;
            handle_connect(worker, &reconnect);
        } else {
            emit_error(worker, UI_PANE_REMOTE, "SITE NOT FOUND",
                       OP_CAUSE_APP, OP_STAGE_CONNECT);
        }
        break;
    case UI_CMD_TRANSFER:
        handle_transfer(worker, command);
        break;
    case UI_CMD_CANCEL_TRANSFER:
        cancel_current_transfer(worker);
        break;
    case UI_CMD_CANCEL_NETWORK:
        cancel_network_transfer(worker);
        break;
    case UI_CMD_CANCEL_LOCAL:
        cancel_local_lane(worker);
        break;
    case UI_CMD_CLEAR_QUEUE:
        worker->upload_stat_ready = 0;
        worker->upload_stat_active = 0;
        xfer_clear_queued(&worker->queue);
        if (worker->batch_total > 0)
            worker->batch_total = worker->batch_done > 0 ? worker->batch_done : 0;
        batch_finish(worker);
        break;
    case UI_CMD_PREVIEW_BEGIN:
    case UI_CMD_PREVIEW_CANCEL:
    case UI_CMD_PREVIEW_FETCH:
    case UI_CMD_PREVIEW_BACK:
    case UI_CMD_PREVIEW_ENTRY:
        preview_command(worker, command);
        break;
    case UI_CMD_INSTALL_PREFLIGHT:
        handle_install_preflight(worker, command);
        break;
    case UI_CMD_INSTALL:
        handle_install(worker, command);
        break;
    case UI_CMD_INSTALL_CANCEL:
        worker->install_card_count = 0;
        worker->install_card_batch = 0;
        worker->install_confirm_count = 0;
        break;
    case UI_CMD_ARCHIVE_EXTRACT: {
        /* KTD8/R11: the card closed before this command; the worker reopens
         * the archive and resolves the flat row index at the stated depth. */
        ArchiveExtractRequest request;
        memset(&request, 0, sizeof(request));
        request.pane = command->pane;
        request.archive_path = command->path;
        request.row_index = command->index;
        request.depth = command->value;
        request.whole_archive = 0;
        (void)worker_archive_extract_begin(worker, &request);
        break;
    }
    case UI_CMD_PASSWORD_SUBMIT:
        /* U11: the token decides which paused read owns the value. Only one
         * card is drawn, but an extraction and a preview can both be paused;
         * the token picks the owner and a stale one matches neither. */
        if (worker->archive_job != NULL &&
            worker->archive_job->awaiting_password &&
            worker->archive_job->password_token == command->prompt_id)
            archive_job_answer_password(worker, command);
        else
            preview_password_submit(worker, command);
        break;
    case UI_CMD_PASSWORD_CANCEL:
        if (worker->archive_job != NULL &&
            worker->archive_job->awaiting_password &&
            worker->archive_job->password_token == command->prompt_id)
            archive_job_cancel_password(worker, command);
        else
            preview_password_cancel(worker, command);
        break;
    case UI_CMD_EDIT_SITE: {
        const Site *site = site_book_at(&worker->book,
                                        (unsigned)command->index);
        if (site != NULL) {
            HandoffEvent event;
            event_init(&event, HANDOFF_EVT_EDIT_SITE);
            event.site = *site;
            emit(worker, &event);
        }
        break;
    }
    case UI_CMD_SAVE_SITE:
        handle_save_site(worker, command);
        break;
    case UI_CMD_DELETE_SITE:
        handle_delete_site(worker, command);
        break;
    case UI_CMD_RUN_ACTION:
        handle_action(worker, command);
        break;
    case UI_CMD_CONFIRM:
        if (worker->pending.valid &&
            command->prompt_id == worker->pending.prompt_id) {
            PendingWork pending = worker->pending;
            worker->pending.valid = 0;
            switch (pending.kind) {
            case PENDING_FOLDER_CONFLICT: {
                FolderJob *job = worker->folder_job;
                if (command->choice == UI_CHOICE_CANCEL || job == NULL) {
                    if (job != NULL)
                        folder_job_end(worker, 0, 1, "CANCELLED",
                                       OP_CAUSE_APP, OP_STAGE_TRANSFER,
                                       XFER_PHASE_SCAN);
                } else {
                    if (command->choice == UI_CHOICE_SKIP) {
                        /* R4: SKIP EXISTING applies per file and a skipped
                         * source is never deleted by a move. */
                        job->conflict_skip = 1;
                        for (int i = 0; i < job->plan->entry_count; ++i) {
                            if (job->plan->entries[i].type != XFER_ENTRY_FILE ||
                                !job->plan->entries[i].dest_existed ||
                                job->plan->entries[i].status ==
                                    XFER_STATUS_SKIPPED)
                                continue;
                            (void)xfer_plan_skip_entry(job->plan, i,
                                                       XFER_SKIP_EXISTING);
                        }
                        (void)xfer_plan_finalize(job->plan);
                        job->entry_total =
                            job->plan->file_count + job->plan->dir_count;
                        job->skips = job->plan->skipped_count;
                    }
                    folder_job_after_conflict(worker);
                }
                break;
            }
            case PENDING_FOLDER_MOVE:
                if (command->choice == UI_CHOICE_MOVE &&
                    worker->folder_job != NULL) {
                    if (worker->folder_job->move_asked)
                        folder_job_copy_begin(worker);
                } else if (worker->folder_job != NULL) {
                    folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                                   OP_STAGE_TRANSFER, XFER_PHASE_SCAN);
                }
                break;
            case PENDING_FOLDER_BUSY: {
                FolderJob *job = worker->folder_job;
                if (job == NULL)
                    break;
                job->busy_prompt = 0;
                if (command->choice == UI_CHOICE_WAIT) {
                    job->busy_wait = 1;
                } else if (command->choice == UI_CHOICE_SKIP) {
                    (void)xfer_plan_skip_entry(job->plan, job->busy_root,
                                               XFER_SKIP_PATH_BUSY);
                    job->reserve_index = job->busy_root + 1;
                    job->busy_wait = 0;
                } else {
                    folder_job_end(worker, 0, 1, "CANCELLED", OP_CAUSE_APP,
                                   OP_STAGE_PLAN, XFER_PHASE_SCAN);
                }
                break;
            }
            case PENDING_ARCHIVE_CONFLICT: {
                ArchiveJob *job = worker->archive_job;
                if (job == NULL)
                    break;
                if (command->choice == UI_CHOICE_CANCEL) {
                    archive_job_terminal(worker, job, 0, 1, "CANCELLED",
                                         OP_CAUSE_USER, OP_STAGE_COMMAND);
                } else {
                    if (command->choice == UI_CHOICE_SKIP)
                        job->skip_all = 1;
                    else
                        job->overwrite_all = 1;
                    job->stage = ARCHIVE_STAGE_WRITE;
                }
                break;
            }
            case PENDING_CREATE_TARGET: {
                /* Latch the answer; create_job_pump applies it from the step
                 * frame so no filesystem work nests inside handle_action. */
                CreateJob *job = worker->create_job;
                if (job != NULL && job->stage == CREATE_STAGE_TARGET) {
                    job->target_choice = (int)command->choice;
                    job->stage = CREATE_STAGE_TARGET_ANSWER;
                }
                break;
            }
            case PENDING_TRANSFER:
                if (command->choice == UI_CHOICE_CANCEL) {
                    /* CANCEL ends the batch, not just the item in the prompt. */
                    xfer_init(&worker->queue);
                    batch_reset(worker);
                    HandoffEvent cancelled;
                    event_init(&cancelled, HANDOFF_EVT_TRANSFER_CANCELLED);
                    cancelled.batch_id = worker->transfer_batch_id;
                    emit(worker, &cancelled);
                } else if (command->choice == UI_CHOICE_OVERWRITE) {
                    worker->batch_conflict_decided = 1;
                    worker->batch_conflict = XFER_CONFLICT_OVERWRITE_ALL;
                    /* Let pump_queue re-check the client; a keepalive may be
                     * in flight while the prompt is open. */
                    pump_queue(worker);
                } else if (command->choice == UI_CHOICE_SKIP) {
                    worker->batch_conflict_decided = 1;
                    worker->batch_conflict = XFER_CONFLICT_SKIP_EXISTING;
                    xfer_release(&worker->queue, NULL);
                    worker->batch_done++;
                    batch_finish(worker);
                    pump_queue(worker);
                }
                break;
            case PENDING_BATCH_CONFLICT:
                if (command->choice == UI_CHOICE_CANCEL) {
                    worker->local_conflict_set = 0;
                    local_batch_cancel(worker);
                } else {
                    worker->local_conflict =
                        command->choice == UI_CHOICE_OVERWRITE
                            ? FSOP_CONFLICT_OVERWRITE
                            : command->choice == UI_CHOICE_SAVE_DUPLICATE
                                  ? FSOP_CONFLICT_DUPLICATE
                                  : FSOP_CONFLICT_SKIP;
                    worker->local_conflict_set = 1;
                    local_batch_execute(worker);
                }
                break;
            case PENDING_LOCAL_CONFLICT: {
                /* The prompt freed the plan, so the answer rebuilds it with the
                 * chosen decision. A refusal is a failed item, never a silent
                 * drop: no run and no new prompt means the planner said no. */
                if (command->choice == UI_CHOICE_CANCEL) {
                    worker->local_conflict_set = 0;
                    local_batch_cancel(worker);
                } else {
                    FsOpConflict conflict;
                    if (command->choice == UI_CHOICE_OVERWRITE)
                        conflict = FSOP_CONFLICT_OVERWRITE;
                    else if (command->choice == UI_CHOICE_SAVE_DUPLICATE)
                        conflict = FSOP_CONFLICT_DUPLICATE;
                    else
                        conflict = FSOP_CONFLICT_SKIP;
                    worker->local_conflict = conflict;
                    worker->local_conflict_set = 1;
                    execute_action(worker, &pending.command, conflict);
                    if (!local_lane_busy(worker) && !worker->pending.valid &&
                        worker->local_batch.active)
                        worker->local_batch.failed++;
                }
                break;
            }
            case PENDING_REMOTE_WAIT:
                {
                XferItem item = pending.item;
                if (command->choice == UI_CHOICE_WAIT) {
                    worker->network_waiting = 1;
                } else if (command->choice == UI_CHOICE_SKIP) {
                    xfer_release(&worker->queue, NULL);
                    worker->batch_done++;
                    batch_finish(worker);
                    pump_queue(worker);
                } else {
                    xfer_init(&worker->queue);
                    batch_reset(worker);
                    worker->network_waiting = 0;
                    HandoffEvent cancelled;
                    event_init(&cancelled, HANDOFF_EVT_TRANSFER_CANCELLED);
                    cancelled.direction = item.direction;
                    cancelled.direction_known = 1;
                    cancelled.batch_id = worker->transfer_batch_id;
                    emit(worker, &cancelled);
                }
                }
                break;
            case PENDING_BUSY:
                if (command->choice == UI_CHOICE_WAIT) {
                    worker->busy_waiting = 1;
                } else if (command->choice == UI_CHOICE_SKIP) {
                    UiCommand command_copy = worker->busy_command;
                    local_wait_drop(worker);
                    local_batch_skip_item(worker, &command_copy);
                } else {
                    local_wait_drop(worker);
                    local_batch_cancel(worker);
                }
                break;
            case PENDING_NONE:
                break;
            }
        } else if (command->confirm == UI_CONFIRM_CANCEL_XFER &&
                   command->choice == UI_CHOICE_CANCEL) {
            cancel_current_transfer(worker);
        } else if (command->confirm == UI_CONFIRM_DELETE_SITE &&
                   command->choice == UI_CHOICE_DELETE) {
            handle_delete_site(worker, command);
        } else if (command->confirm == UI_CONFIRM_STOP_SERVER &&
                   command->choice == UI_CHOICE_STOP) {
            ftp_server_stop(worker->server);
            worker->server_transfer_active = 0;
            emit_server_state(worker, UI_SERVER_OFF, 0);
        }
        break;
    case UI_CMD_START_SERVER: {
        NetLink link;
        memset(&link, 0, sizeof(link));
        if (worker->ports.net->link(worker->ports.net->ctx, &link) != NET_OK ||
            !link.up) {
            emit_error(worker, UI_PANE_REMOTE, "NO NETWORK - CONNECT TO WI-FI",
                       OP_CAUSE_NETWORK, OP_STAGE_CONNECT);
            emit_server_state_full(worker, UI_SERVER_OFF, 0,
                                   "NO NETWORK - CONNECT TO WI-FI",
                                   UI_SERVER_FOCUS_START);
            break;
        }
        FtpServerResult result = ftp_server_start(
            worker->server, (uint16_t)worker->settings.server_port);
        if (result == FTP_SERVER_NO_NETWORK) {
            emit_error(worker, UI_PANE_REMOTE, "NO NETWORK - CONNECT TO WI-FI",
                       OP_CAUSE_NETWORK, OP_STAGE_CONNECT);
            emit_server_state_full(worker, UI_SERVER_OFF, 0,
                                   "NO NETWORK - CONNECT TO WI-FI",
                                   UI_SERVER_FOCUS_START);
        } else if (result == FTP_SERVER_BIND_FAILED) {
            char text[96];
            snprintf(text, sizeof(text),
                     "PORT %d BUSY - ANOTHER SERVER MAY USE IT",
                     worker->settings.server_port);
            emit_error(worker, UI_PANE_REMOTE, text, OP_CAUSE_APP,
                       OP_STAGE_CONNECT);
            emit_server_state_full(worker, UI_SERVER_OFF, 0, text,
                                   UI_SERVER_FOCUS_PORT);
        } else if (result == FTP_SERVER_INVALID) {
            /* The editor and the settings loader refuse this range, so the
             * answer is a backstop: say why, and leave the server OFF. */
            char text[96];
            snprintf(text, sizeof(text), "PORT %d MUST BE %d-%d",
                     (int)worker->settings.server_port,
                     WORKER_SERVER_PORT_MIN, WORKER_SERVER_PORT_MAX);
            emit_error(worker, UI_PANE_REMOTE, text, OP_CAUSE_APP,
                       OP_STAGE_CONNECT);
            emit_server_state_full(worker, UI_SERVER_OFF, 0, text,
                                   UI_SERVER_FOCUS_PORT);
        } else {
            /* ftp_server_start already emitted BINDING and ON. Do not emit a
             * second STARTING here: it would arrive after ON and overwrite it,
             * including the address. */
            if (worker->ports.log != NULL) {
                LogRecord record;
                logev_init(&record, LOGEV_SERVER_START);
                char address[32];
                address[0] = '\0';
                NetAddress lan = ftp_server_lan_address(worker->server);
                if (lan.addr != 0) {
                    snprintf(address, sizeof(address), "%u.%u.%u.%u",
                             (unsigned)((lan.addr >> 24) & 0xFF),
                             (unsigned)((lan.addr >> 16) & 0xFF),
                             (unsigned)((lan.addr >> 8) & 0xFF),
                             (unsigned)(lan.addr & 0xFF));
                    record.host = address;
                }
                record.port = (int)ftp_server_control_port(worker->server);
                record.detail = "start";
                record.cls = "app";
                (void)logev_emit(worker->ports.log, now_ms(worker), &record);
            }
        }
        break;
    }
    case UI_CMD_STOP_SERVER:
        ftp_server_stop(worker->server);
        worker->server_transfer_active = 0;
        emit_server_state(worker, UI_SERVER_OFF, 0);
        log_event(worker, LOGEV_SERVER_STOP, NULL, NULL, NULL, "stop", "app", 0,
                  0);
        break;
    case UI_CMD_EDIT_PORT:
        if (command->value < WORKER_SERVER_PORT_MIN ||
            command->value > WORKER_SERVER_PORT_MAX) {
            char text[64];
            snprintf(text, sizeof(text), "PORT MUST BE %d-%d",
                     WORKER_SERVER_PORT_MIN, WORKER_SERVER_PORT_MAX);
            emit_error(worker, UI_PANE_REMOTE, text, OP_CAUSE_APP,
                       OP_STAGE_PLAN);
            break;
        }
        if (ftp_server_state(worker->server) != FTP_SERVER_OFF) {
            emit_error(worker, UI_PANE_REMOTE, "STOP THE SERVER FIRST",
                       OP_CAUSE_APP, OP_STAGE_PLAN);
            break;
        }
        worker->settings.server_port = (uint16_t)command->value;
        worker->settings_dirty = 1;
        emit_server_state(worker, UI_SERVER_OFF, 0);
        break;
    case UI_CMD_QUIT:
        log_detail(worker, LOGEV_APP_STOP, "quit");
        worker_password_clear_all(worker);
        __atomic_store_n(&worker->done, 1, __ATOMIC_RELEASE);
        ftp_server_stop(worker->server);
        if (worker->folder_job != NULL)
            folder_job_end(worker, 0, 1, "QUIT", OP_CAUSE_APP,
                           OP_STAGE_TRANSFER, XFER_PHASE_NONE);
        if (worker->transfer_active)
            (void)ftp_client_cancel(worker->client);
        (void)ftp_client_quit(worker->client);
        save_settings(worker);
        break;
    case UI_CMD_DISMISS_ERROR:
        worker->last_error[0] = '\0';
        break;
    default:
        break;
    }
}

/* --- lifecycle --------------------------------------------------------- */

const PowerPort *worker_power_port(const Worker *worker)
{
    return worker != NULL ? worker->ports.power : NULL;
}

int worker_power_held(const Worker *worker)
{
    return worker != NULL &&
           __atomic_load_n(&worker->power_held, __ATOMIC_ACQUIRE);
}

Worker *worker_create(const WorkerPorts *ports, Handoff *handoff)
{
    if (ports == NULL || ports->fs == NULL || ports->net == NULL ||
        ports->clock == NULL || ports->power == NULL ||
        ports->promoter == NULL || handoff == NULL)
        return NULL;

    Worker *worker = calloc(1, sizeof(*worker));
    if (worker == NULL)
        return NULL;

    worker->ports = *ports;
    worker->handoff = handoff;
    worker->reserve = reserve_create();
    if (worker->reserve == NULL) {
        /* U5: a failed allocation refuses both lanes with one record instead of
         * running unguarded or looking like a crash. */
        if (ports->log != NULL) {
            LogRecord record;
            logev_init(&record, LOGEV_LOG);
            record.detail = "worker: reservation allocation failed";
            record.cls = "app";
            (void)logev_emit(ports->log,
                             ports->clock->now_ms(ports->clock->ctx), &record);
        }
        free(worker);
        return NULL;
    }
    worker->last_site_index = -1;
    worker->collect_pane = ui_pane_remote_view();
    worker->listing_pane = ui_pane_remote_view();
    worker->rows = calloc((size_t)UI_PANE_COUNT * HANDOFF_LIST_GENS *
                              WORKER_LIST_CAP,
                          sizeof(UiRow));
    if (worker->rows == NULL) {
        reserve_destroy(worker->reserve);
        free(worker);
        return NULL;
    }

    worker->client = ftp_client_create(ports->net, ports->fs, ports->clock,
                                       client_event, worker);
    worker->server = ftp_server_create(ports->net, ports->fs, ports->clock,
                                       server_event, worker);
    if (worker->server != NULL) {
        ftp_server_set_guard(worker->server, server_path_guard, worker);
        ftp_server_set_trace(worker->server, server_trace_line, worker);
    }
    if (worker->client == NULL || worker->server == NULL) {
        ftp_client_destroy(worker->client);
        ftp_server_destroy(worker->server);
        free(worker->rows);
        reserve_destroy(worker->reserve);
        free(worker);
        return NULL;
    }

    xfer_init(&worker->queue);
    fmt_copy(worker->store_dir, sizeof(worker->store_dir), ports->store_dir != NULL ? ports->store_dir : STORE_DIR);

    /* U8: the preview's mirror and sinks are one heap budget. A failed
     * allocation leaves previews unavailable rather than the app dead. */
    worker->preview = calloc(1, sizeof(*worker->preview));
    if (worker->preview != NULL) {
        Preview *preview = worker->preview;
        preview->mirror = malloc(PREVIEW_MIRROR_BYTES);
        preview->scratch = malloc(PREVIEW_PROBE_BYTES);
        preview->sector = malloc(PREVIEW_PROBE_BYTES);
        preview->peek_rows =
            malloc((size_t)WORKER_PREVIEW_ENTRIES * sizeof(UiPreviewEntry));
        preview->level_rows =
            malloc((size_t)WORKER_PREVIEW_ENTRIES * sizeof(UiPreviewEntry));
        preview->level_map =
            malloc((size_t)WORKER_PREVIEW_ENTRIES * sizeof(int));
        preview->archive_rows =
            malloc((size_t)WORKER_LIST_CAP * sizeof(ArchiveEntry));
        if (preview->mirror == NULL || preview->scratch == NULL ||
            preview->sector == NULL || preview->peek_rows == NULL ||
            preview->level_rows == NULL || preview->level_map == NULL ||
            preview->archive_rows == NULL) {
            free(preview->mirror);
            free(preview->scratch);
            free(preview->sector);
            free(preview->peek_rows);
            free(preview->level_rows);
            free(preview->level_map);
            free(preview->archive_rows);
            free(preview);
            worker->preview = NULL;
            if (worker->ports.log != NULL) {
                LogRecord record;
                logev_init(&record, LOGEV_LOG);
                record.detail = "worker: preview allocation failed";
                record.cls = "app";
                (void)logev_emit(worker->ports.log,
                                 now_ms(worker), &record);
            }
        }
    }
    return worker;
}

void worker_destroy(Worker *worker)
{
    if (worker != NULL) {
        /* U8: an extraction still holding the lane owns a temp and a source
         * handle; release them before the lane's union is cleared. */
        if (worker->archive_job != NULL)
            archive_job_free(worker, worker->archive_job);
        /* U9: a creation still holding the lane owns a temp, a writer, and up
         * to WORKER_CREATE_DEPTH listing handles; release them before the
         * lane's union is cleared. */
        if (worker->create_job != NULL)
            create_job_free(worker, worker->create_job);
        if (worker->install_job != NULL)
            install_job_free(worker, worker->install_job);
        if (worker->texteditor != NULL)
            texteditor_job_free(worker, worker->texteditor);
        if (__atomic_load_n(&worker->power_held, __ATOMIC_ACQUIRE) &&
            worker->ports.power != NULL) {
            worker->ports.power->set_hold(worker->ports.power->ctx, 0);
            __atomic_store_n(&worker->power_held, 0, __ATOMIC_RELEASE);
        }
        worker_password_clear_all(worker);
        if (worker->preview != NULL) {
            Preview *preview = worker->preview;
            preview_archive_close(worker);
            /* A shutdown during a fetch leaves the client's temp behind; the
             * next launch sweeps it, but this app owns the slot now. */
            preview_spool_clear(worker);
            preview_snapshots_free(worker);
            free(preview->mirror);
            free(preview->scratch);
            free(preview->sector);
            free(preview->peek_rows);
            free(preview->level_rows);
            free(preview->level_map);
            free(preview->archive_rows);
            free(preview);
            worker->preview = NULL;
        }
        if (worker->local_lane.kind == LOCAL_JOB_RUN) {
            FsOpRun *run = worker->local_lane.owner.run;
            fsop_run_abort(run, worker->ports.fs);
            fsop_run_destroy(run);
        } else if (worker->local_lane.kind == LOCAL_JOB_WAIT) {
            free(worker->local_lane.owner.waiting);
        }
        /* U8/U9 own their archive job's heap release before this clear. */
        local_lane_clear(worker);
        free(worker->local_plan);
        worker->local_plan = NULL;
        if (worker->folder_job != NULL) {
            xfer_plan_free(worker->folder_job->plan);
            free(worker->folder_job);
            worker->folder_job = NULL;
        }
    }
    if (worker == NULL)
        return;
    ftp_client_destroy(worker->client);
    ftp_server_destroy(worker->server);
    reserve_destroy(worker->reserve);
    free(worker->rows);
    free(worker);
}

static void pick_local_path(Worker *worker)
{
    const char *candidates[4] = {worker->settings.last_local, "ux0:data", "ux0:",
                                 NULL};
    FsEntry entry;
    for (int i = 0; i < 4; ++i) {
        const char *path = candidates[i];
        if (path == NULL || path[0] == '\0')
            continue;
        if (worker->ports.fs->stat(worker->ports.fs->ctx, path, &entry) ==
                FS_OK &&
            entry.type == FS_ENTRY_DIR) {
            fmt_copy(worker->local_path[UI_PANE_LOCAL],
                     sizeof(worker->local_path[UI_PANE_LOCAL]), path);
            return;
        }
    }

    for (int v = 0; v < VOLUME_COUNT; ++v) {
        const char *name = path_volume_name((Volume)v);
        if (worker->ports.fs->stat(worker->ports.fs->ctx, name, &entry) ==
                FS_OK &&
            entry.type == FS_ENTRY_DIR) {
            fmt_copy(worker->local_path[UI_PANE_LOCAL],
                     sizeof(worker->local_path[UI_PANE_LOCAL]), name);
            return;
        }
    }
    snprintf(worker->local_path[UI_PANE_LOCAL],
             sizeof(worker->local_path[UI_PANE_LOCAL]), "ux0:data");
}

void worker_start(Worker *worker)
{
    if (worker == NULL)
        return;

    (void)worker->ports.fs->mkdir(worker->ports.fs->ctx, worker->store_dir);
    /* R16: the spool folder is emptied at every launch, before input. */
    preview_spool_sweep(worker);
    (void)editplan_ensure_dirs(worker->ports.fs);
    (void)editplan_sweep_spool(worker->ports.fs, NULL);
    (void)editplan_sweep_backups(worker->ports.fs, NULL);

    if (worker->ports.log != NULL && worker->ports.log->append != NULL) {
        char font_line[128];
        snprintf(font_line, sizeof(font_line),
                 "font: ready=%d native=%.1f ascent=%.1f face=%s",
                 draw_text_ready(), draw_text_native_height(),
                 draw_text_native_ascent(), draw_text_face_name());
        (void)worker->ports.log->append(worker->ports.log->ctx, font_line,
                                        strlen(font_line));
    }

    settings_init(&worker->settings);
    site_book_init(&worker->book);

    StoreResult sites = store_load_sites(worker->ports.fs, worker->store_dir,
                                         &worker->book);
    if (sites != STORE_OK && sites != STORE_PARTIAL) {
        site_book_init(&worker->book);
    }
    if (site_book_count(&worker->book) == 0)
        site_book_seed_example(&worker->book);

    if (store_load_settings(worker->ports.fs, worker->store_dir,
                            &worker->settings) != STORE_OK) {
        settings_init(&worker->settings);
    }
    if (worker->settings.server_port < WORKER_SERVER_PORT_MIN ||
        worker->settings.server_port > WORKER_SERVER_PORT_MAX)
        worker->settings.server_port = 1337;

    pick_local_path(worker);
    /* Both local views open at ALL DRIVES. The right local view is listed at
     * start too, so its first switch already has rows (KTD1). */
    for (int n = 0; n < local_view_count(); ++n) {
        UiPane view = local_view_at(n);
        fmt_copy(worker->local_path[view], sizeof(worker->local_path[view]),
                 "*");
    }
    snprintf(worker->settings.last_local,
             sizeof(worker->settings.last_local), "%s",
             worker->local_path[UI_PANE_LOCAL]);

    worker->ready = 1;
    worker->initial_list = 1;
    worker->site_dirty = 1;
    worker->settings_dirty = 1;

    if (worker->ports.log != NULL) {
        LogRecord record;
        logev_init(&record, LOGEV_APP_START);
        record.version = VFTPSHELL_VERSION;
        record.build = VFTPSHELL_BUILD;
        record.detail = "ready";
        record.port = worker->settings.server_port;
        record.clients = (int)site_book_count(&worker->book);
        (void)logev_emit(worker->ports.log, now_ms(worker), &record);
    }
}

void worker_step(Worker *worker)
{
    if (worker == NULL || !worker->ready)
        return;

    drain_ui_log(worker);
    int user_command_seen = 0;

    for (int i = 0; i < WORKER_CMD_BUDGET; ++i) {
        UiCommand *command = &worker->step_command;
        if (!handoff_command_pop(worker->handoff, command))
            break;
        log_command_received(worker, command);
        if (command->type != UI_CMD_PROBE_WRITE)
            user_command_seen = 1;
        handle_command(worker, command);
        /* U11/R25: the command's own copy is a passphrase copy too. */
        if (command->type == UI_CMD_PASSWORD_SUBMIT)
            worker_zero(command, sizeof(*command));
    }

    if (__atomic_load_n(&worker->done, __ATOMIC_ACQUIRE))
        return;

    if (worker->initial_list) {
        worker->initial_list = 0;
        for (int n = 0; n < local_view_count(); ++n) {
            UiPane view = local_view_at(n);
            worker_list_local(worker, view, worker->local_path[view]);
        }
    }

    unsigned net_wait = worker_local_net_wait_ms(worker);
    ftp_client_tick(worker->client, net_wait);
    ftp_server_tick(worker->server, net_wait);
    /* The folder probe goes first after a connect, a navigation, or a refresh,
     * so the pane learns the write facts before the new rows are acted on. */
    remote_perm_pump(worker);
    if (worker->probe_pending && !worker->probe_active) {
        if (user_command_seen) {
            /* A ledger action is already queued: the probe would only delay
             * it, and the folder stays unknown until the next ACTIONS open. */
            worker->probe_pending = 0;
            worker->probe_wait_step = 0;
        } else if (worker->probe_wait_step) {
            worker->probe_wait_step = 0;
        } else {
            probe_start(worker);
        }
    }
    probe_pump(worker);
    /* U8: the card's job starts, queues, or advances before the queue pump can
     * claim the lane; a preview that already owns it makes that pump yield. */
    texteditor_pump(worker);
    preview_pump(worker);
    /* U2: a running walk owns the listing stream; a latched pane refresh waits
     * for its terminal instead of publishing rows over it. */
    worker_walk_pump(worker);
    /* U3: the job pump runs before the command pumps; while it exists both
     * return, so nothing else claims the lane. */
    folder_job_pump(worker);
    /* U8: the extraction job owns the local lane; its pump runs before the
     * queue so a queued network item never takes this step's local slice. */
    archive_job_pump(worker);
    /* U9: the creation job owns the same local lane. Its pump runs beside the
     * extraction pump, before the queue can take this step's local slice. */
    create_job_pump(worker);
    /* U5: one install or batch owns the local lane and the promoter. */
    install_job_pump(worker);
    if (worker->refresh_remote && worker->connected &&
        !worker_walk_active(worker) && worker->folder_job == NULL &&
        !worker->transfer_active &&
        !xfer_busy(&worker->queue) && !ftp_server_busy(worker->server) &&
        !ftp_client_busy(worker->client)) {
        worker->refresh_remote = 0;
        if (remote_list(worker, ui_pane_remote_view()) != FTP_CLIENT_OK)
            emit_error(worker, UI_PANE_REMOTE, "LIST FAILED", OP_CAUSE_APP,
                       OP_STAGE_COMMAND);
    }
    pump_remote_actions(worker);
    pump_queue(worker);
    drain_pending_actions(worker);
    busy_retry(worker);
    local_run_pump(worker);
    local_batch_advance(worker);
    local_batch_flush(worker);
    publish_site_book(worker);
    save_settings(worker);
    worker_power_sync(worker);
}

int worker_quit(const Worker *worker)
{
    return worker != NULL &&
           __atomic_load_n(&worker->done, __ATOMIC_ACQUIRE) != 0;
}

const Settings *worker_settings(const Worker *worker)
{
    return worker != NULL ? &worker->settings : NULL;
}

const SiteBook *worker_sites(const Worker *worker)
{
    return worker != NULL ? &worker->book : NULL;
}
