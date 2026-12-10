/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_HANDOFF_H
#define VFTP_CORE_HANDOFF_H

#include <stddef.h>
#include <pthread.h>
#include <stdint.h>

#include "core/cause.h"
#include "core/install.h"
#include "core/uiact.h"
#include "core/textbuf.h"
#include "core/uistate.h"

/*
 * The cross-thread protocol (U15): fixed-record command and event rings,
 * latched terminal facts, three listing generations per pane, and one bulk
 * lane for the site book. Policy only; no platform call.
 *
 * Indices use release/acquire so the consumer sees a published record, not a
 * half-written one. The command ring may overflow (the lost count says so),
 * but a server stop and each lane's cancel have dedicated slots and are never
 * lost; two cancels queued before the worker reads both survive.
 */

#define HANDOFF_CMD_CAP 64
#define HANDOFF_EVT_CAP 128
#define HANDOFF_LIST_GENS 3
#define HANDOFF_BULK_BYTES 16384
#define HANDOFF_CONFIRM_ITEMS 16
#define HANDOFF_LOG_CAP 96

typedef struct {
    UiCommand command;
    uint32_t seq;
} HandoffCommand;

/* The two cancel lanes. The single-lane answer (CANCEL_TRANSFER) is kept in
 * its own slot because the worker resolves it against the lane that is
 * running; a per-lane answer from the two-lane prompt must not overwrite it. */
typedef enum {
    HANDOFF_CANCEL_NETWORK = 0,
    HANDOFF_CANCEL_LOCAL = 1
} HandoffCancelLane;

#define HANDOFF_CANCEL_LANE_COUNT 2

typedef enum {
    HANDOFF_EVT_PROGRESS = 0,
    HANDOFF_EVT_STATE,
    HANDOFF_EVT_TRANSFER_STARTED,
    HANDOFF_EVT_TRANSFER_DONE,
    HANDOFF_EVT_SERVER_STATE,
    HANDOFF_EVT_ERROR,
    HANDOFF_EVT_SESSION,
    HANDOFF_EVT_LISTING_BEGIN,
    HANDOFF_EVT_LISTING_END,
    HANDOFF_EVT_SITE_BOOK,
    HANDOFF_EVT_SERVER_CLIENT,
    HANDOFF_EVT_TRANSFER_CANCELLED,
    HANDOFF_EVT_BATCH_DONE,
    HANDOFF_EVT_EDIT_SITE,
    /* The current remote folder's write-capability facts (R18). */
    HANDOFF_EVT_REMOTE_PERM,
    /* U6: the worker finished an install preflight. `ok` is 0 for a refusal
     * and the lane carries the reason; `item_total` is the package count.
     * The snapshot itself rides the install lane, never this ring. */
    HANDOFF_EVT_INSTALL_INFO,
    /* U11/R25: a paused read needs a passphrase. `token` is echoed by the
     * answer, `again` is 1 after a wrong value, `origin` is a
     * UiPasswordOrigin, `remote` says the key is site plus remote path, and
     * `path`/`detail`/`pane` name the archive. The value is never in this
     * event. */
    HANDOFF_EVT_PASSWORD_REQUIRED,
    /* U4: the editor asks its origin or screen to open a prompt. `value` is a
     * UiTextEditorPrompt, `ok` is 0 when the prompt is a refusal, and `detail`
     * names the reason. */
    HANDOFF_EVT_TEXTEDIT
} HandoffEventKind;

typedef struct {
    HandoffEventKind kind;
    uint32_t seq;
    uint64_t bytes;
    uint64_t total;
    int total_known;
    int ok;
    /* U11/R14: where a server-state answer moves the focus; KEEP is a status
     * tick or a saved edit. */
    UiServerFocus focus;
    UiServerRun server_run;
    int clients;
    OpCause cause;
    OpStage stage;
    char path[PATH_MAX_LEN];
    char detail[128];
    UiPane pane;
    int truncated;
    int connected;
    /* The current remote folder's write-capability facts (R18): an MLSD
     * cdir/pdir row or an MLST. An unknown folder stays enabled. */
    int perm_known;
    int perm_mask;
    char op[32];
    int item_index;
    int item_total;
    /* U1/KTD1: the batch the terminal belongs to, echoed from the command so
     * the reducer can clear the state of the operation that just ended
     * without touching a newer batch on the same lane. 0 when the event is
     * not a batch terminal. */
    unsigned batch_id;
    int batch_skipped;
    int batch_failed;
    int batch_cancelled;
    uint64_t rate;
    int rate_known;
    /* A failed download whose complete file stays at its destination. */
    int file_kept;
    /* A success that left debris worth naming; `detail` carries the text. */
    int notice;
    uint64_t elapsed_ms;
    int elapsed_known;
    uint64_t free_bytes;
    int free_known;
    int port;
    XferDirection direction;
    int direction_known;
    /* KTD5: the folder job's phase and move flag. `phase_known` is 0 for a
     * single-file transfer and for a terminal that names only its word. */
    XferPhase phase;
    int phase_known;
    /* The phase's own count: folders found while SCANNING, sources removed
     * while DELETING (DESIGN's `n FOLDERS` / `n SOURCES`), never a byte. */
    int phase_count;
    int phase_count_known;
    int move;
    int value;
    char address[32];
    int address_known;
    Site site;
    /* U11/R25: the archive password request. The value deliberately rides the
     * command lane only; no event carries a passphrase. */
    unsigned token;
    int again;
    int password_origin;
    int remote;
} HandoffEvent;

typedef struct {
    char name[PATH_NAME_MAX];
    uint64_t size;
    int size_known;
    /* An already-here item in a mixed batch: named so the user sees it, but
     * nothing is copied or replaced (R19, KTD6). */
    int stays;
} HandoffConfirmItem;

typedef struct {
    int valid;
    UiConfirmKind kind;
    /* The lane the prompt belongs to; UI_PANE_REMOTE for a network item. */
    int pane;
    /* Unique per request; the answer must echo it. */
    unsigned id;
    int item_count;
    /* The true count the capped item list stands for (an archive with more
     * replacements than the 16-row list holds). Never smaller than
     * `item_count`; `handoff_confirm_request` repairs a zero from older
     * callers. */
    int item_total;
    int existing_count;
    char context[128];
    HandoffConfirmItem items[HANDOFF_CONFIRM_ITEMS];
} HandoffConfirm;

typedef enum {
    HANDOFF_LOG_SCREEN = 0,
    HANDOFF_LOG_KEY,
    HANDOFF_LOG_COMMAND,
    HANDOFF_LOG_IME
} HandoffLogKind;

typedef struct {
    HandoffLogKind kind;
    char screen[24];
    char key[16];
    char command[24];
    char path[PATH_MAX_LEN];
    char detail[96];
    int repeat;
    int masked;
    int value;
    int value_set;
} HandoffLogRecord;

typedef struct {
    HandoffLogRecord records[HANDOFF_LOG_CAP];
    uint32_t head;
    uint32_t tail;
    unsigned lost;
    uint32_t seq;
} HandoffLog;

typedef struct {
    const void *rows;
    int row_count;
    uint32_t generation;
    int published;
    int held;
    int writing;
} HandoffListing;

typedef struct {
    HandoffListing slots[HANDOFF_LIST_GENS];
    uint32_t next_generation;
    int reader_slot;
    unsigned lost;
} HandoffListings;

typedef struct {
    unsigned char data[HANDOFF_BULK_BYTES];
    size_t len;
    uint32_t generation;
    int valid;
} HandoffBulk;

/*
 * The preview payload lane (KTD2): one tagged record carries what the card
 * draws. The writer owns the bytes and keeps them alive until the reader
 * releases the slot; the lane carries only the pointer.
 */
typedef enum {
    HANDOFF_PREVIEW_NONE = 0,
    HANDOFF_PREVIEW_PIXELS,
    HANDOFF_PREVIEW_TEXT,
    HANDOFF_PREVIEW_HEX,
    HANDOFF_PREVIEW_ENTRIES,
    HANDOFF_PREVIEW_STATE
} HandoffPreviewTag;

#define HANDOFF_PREVIEW_SLOTS 2

typedef struct {
    HandoffPreviewTag tag;
    UiPane pane;
    uint32_t generation;
    const void *data;
    size_t len;
    int width;
    int height;
    /* Entries: the row count. Text/hex: the body exceeds the card. */
    int count;
    int scrolling;
    int truncated;
    char path[PATH_MAX_LEN];
} HandoffPreview;

typedef struct {
    HandoffPreview preview;
    int published;
    int held;
    int writing;
} HandoffPreviewSlot;

typedef struct {
    HandoffPreviewSlot slots[HANDOFF_PREVIEW_SLOTS];
    uint32_t next_generation;
    int reader_slot;
    unsigned lost;
    /* The lane has two threads: the worker publishes, the app invalidates and
     * adopts. One lock serializes the record bytes and the generation. */
    pthread_mutex_t lock;
} HandoffPreviewLane;

/*
 * U6: the install preflight snapshot. The worker writes it under a lock and
 * then emits HANDOFF_EVT_INSTALL_INFO; the app copies it into UiState. One
 * install runs at a time, so one lane is enough.
 */
typedef struct {
    pthread_mutex_t lock;
    int valid;
    int batch;
    int count;
    char detail[160];
    InstallInfo items[INSTALL_BATCH_MAX];
} HandoffInstall;

/* U4: the editor window record. The worker owns the document; the app copies
 * this bounded window at the frame boundary. The bounds are the UI's, so the
 * copied view and the lane record cannot drift. */
#define HANDOFF_TEXTEDITOR_LINES UI_TEXTEDITOR_LINES
#define HANDOFF_TEXTEDITOR_LINE_MAX UI_TEXTEDITOR_LINE_MAX
#define HANDOFF_TEXTEDITOR_MATCHES UI_TEXTEDITOR_MATCHES
#define HANDOFF_TEXTEDITOR_SLOTS 2

typedef UiTextEditorMatch HandoffTextMatch;
typedef UiTextEditorLine HandoffTextLine;

typedef struct {
    /* U6: the published generation, so the reducer ignores a re-adopted older
     * record and keeps its own cursor and pan. */
    uint32_t generation;
    UiTextEditorState state;
    UiTextEditorSave save;
    UiTextEditorPrompt prompt;
    char path[PATH_MAX_LEN];
    uint32_t line_count;
    uint32_t cursor_line;
    uint32_t cursor_column;
    uint32_t first_line;
    uint32_t horizontal;
    int dirty;
    int overlong;
    int queued_save;
    char message[64];
    /* The current line's full text when it fits the IME carrier, else empty. */
    char current_line[TEXTBUF_IME_MAX];
    uint32_t current_len;
    int line_count_visible;
    HandoffTextLine lines[HANDOFF_TEXTEDITOR_LINES];
} HandoffTextEditor;

typedef struct {
    HandoffTextEditor editor;
    uint32_t generation;
    int published;
    int held;
    int writing;
} HandoffTextEditorSlot;

typedef struct {
    HandoffTextEditorSlot slots[HANDOFF_TEXTEDITOR_SLOTS];
    uint32_t next_generation;
    int reader_slot;
    unsigned lost;
    pthread_mutex_t lock;
} HandoffTextEditorLane;

typedef struct {
    HandoffCommand commands[HANDOFF_CMD_CAP];
    uint32_t cmd_head;
    uint32_t cmd_tail;
    unsigned cmd_lost;
    uint32_t cmd_seq;

    int critical_stop_valid;
    HandoffCommand critical_stop;
    int critical_cancel_any_valid;
    HandoffCommand critical_cancel_any;
    int critical_cancel_lane_valid[HANDOFF_CANCEL_LANE_COUNT];
    HandoffCommand critical_cancel_lane[HANDOFF_CANCEL_LANE_COUNT];

    HandoffEvent events[HANDOFF_EVT_CAP];
    uint32_t evt_head;
    uint32_t evt_tail;
    unsigned evt_lost;
    uint32_t evt_seq;

    /* Progress is a latch, not a ring entry: the newest sample wins. */
    HandoffEvent progress;
    uint32_t progress_seq; /* seqlock: odd while the producer writes */

    int server_valid;
    UiServerRun server_run;
    int server_clients;

    HandoffListings listings[UI_PANE_COUNT];
    HandoffBulk bulk;
    HandoffPreviewLane preview;
    HandoffTextEditorLane texteditor;

    HandoffLog log;
    int confirm_valid;
    HandoffConfirm confirm;

    HandoffInstall install;
} Handoff;

void handoff_init(Handoff *handoff);

int handoff_command_push(Handoff *handoff, const UiCommand *command);
/* The queued cancel type for one lane, or UI_CMD_NONE. A single-lane
 * CANCEL_TRANSFER answers for either lane; an explicit lane answer wins. */
int handoff_cancel_type(const Handoff *handoff, HandoffCancelLane lane);
/* Drop a cancel that the local executor already observed by peeking. */
int handoff_cancel_consume(Handoff *handoff, HandoffCancelLane lane);
int handoff_command_pop(Handoff *handoff, UiCommand *out);
unsigned handoff_command_lost(const Handoff *handoff);

int handoff_event_push(Handoff *handoff, const HandoffEvent *event);
int handoff_event_pop(Handoff *handoff, HandoffEvent *out);
unsigned handoff_event_lost(const Handoff *handoff);

void handoff_latch_server(Handoff *handoff, UiServerRun run, int clients);
int handoff_server_state(Handoff *handoff, UiServerRun *run, int *clients);

/* The writer reserves a slot, fills it, then publishes. -1 when all are held. */
int handoff_listing_begin(Handoff *handoff, UiPane pane);
int handoff_listing_publish(Handoff *handoff, UiPane pane, int slot,
                            const void *rows, int row_count);
/* The reader keeps one generation until it releases it at a frame boundary. */
int handoff_listing_acquire(Handoff *handoff, UiPane pane, const void **rows,
                            int *row_count, uint32_t *generation);
/* Keep the held generation, or adopt the newest published one when it is
 * newer. The old slot is released in the same step, so the UI's row pointer
 * never points at a slot the worker may rewrite. */
int handoff_listing_adopt(Handoff *handoff, UiPane pane, const void **rows,
                          int *row_count, uint32_t *generation);
void handoff_listing_release(Handoff *handoff, UiPane pane);
unsigned handoff_listing_lost(const Handoff *handoff, UiPane pane);

int handoff_log_push(Handoff *handoff, const HandoffLogRecord *record);
int handoff_log_pop(Handoff *handoff, HandoffLogRecord *out);
unsigned handoff_log_lost(const Handoff *handoff);

void handoff_confirm_request(Handoff *handoff, const HandoffConfirm *confirm);
int handoff_confirm_take(Handoff *handoff, HandoffConfirm *out);

int handoff_bulk_write(Handoff *handoff, const void *data, size_t len,
                       uint32_t generation);
int handoff_bulk_read(Handoff *handoff, void *out, size_t cap, size_t *len,
                      uint32_t *generation);

/* The preview payload lane (KTD2). The writer reserves a slot, fills its own
 * bytes, then publishes the record; -1 when both slots are held. */
int handoff_preview_begin(Handoff *handoff);
int handoff_preview_publish(Handoff *handoff, int slot,
                            const HandoffPreview *preview);
/* Keep the held record, or adopt the newest published one. The old slot is
 * released only after the new claim succeeds. */
int handoff_preview_acquire(Handoff *handoff, HandoffPreview *out);
/* 1 when a live slot still references `data`; the worker frees only when 0. */
int handoff_preview_snapshot_live(Handoff *handoff, const void *data);
int handoff_preview_adopt(Handoff *handoff, HandoffPreview *out);
void handoff_preview_release(Handoff *handoff);
/* Closing the card, rebinding it, or cancelling a fetch drops both slots and
 * makes every earlier generation stale. */
void handoff_preview_invalidate(Handoff *handoff);
unsigned handoff_preview_lost(const Handoff *handoff);

/* U4: the editor window lane. The writer reserves a slot, fills it, then
 * publishes; the reader keeps one generation until it releases it at a frame
 * boundary. */
int handoff_texteditor_begin(Handoff *handoff);
int handoff_texteditor_publish(Handoff *handoff, int slot,
                               const HandoffTextEditor *editor);
int handoff_texteditor_adopt(Handoff *handoff, HandoffTextEditor *out);
void handoff_texteditor_release(Handoff *handoff);
void handoff_texteditor_invalidate(Handoff *handoff);
unsigned handoff_texteditor_lost(const Handoff *handoff);

/* U6: publish or read the install snapshot. A publish replaces the previous
 * one whole; a refused preflight publishes valid 0 with its reason. */
void handoff_install_publish(Handoff *handoff, int batch,
                             const InstallInfo *items, int count);
void handoff_install_publish_error(Handoff *handoff, const char *detail);
int handoff_install_copy(Handoff *handoff, int *batch, int *valid,
                         InstallInfo *items, int *count, char *detail,
                         size_t cap);

#endif
