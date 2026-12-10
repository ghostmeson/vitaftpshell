/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_UISTATE_H
#define VFTP_CORE_UISTATE_H

#include <stddef.h>
#include <stdint.h>

#include "core/input.h"
#include "core/install.h"
#include "core/path.h"
#include "core/site.h"
#include "core/textbuf.h"
#include "core/uiact.h"
#include "core/xfer.h"

/*
 * The one writer of UiState (U9). The reducer applies an input or engine event
 * and emits commands; it never draws and never calls the filesystem or the
 * network. Tests assert the state field by field after a scripted sequence.
 *
 * Rows and mark storage are owned by the caller and referenced here, so the
 * reducer allocates nothing and the listing arena can replace a generation
 * without copying every row through the UI.
 */

/* R3/R4: the pane's drawn window and the reducer's scroll step are one value.
 * Nine 32 px rows clear the 352 px pane's floor by 12 px after the 52 px band;
 * the tenth row scrolls. */
#define UI_ROWS_VISIBLE 9
/* KTD5: ten single-line rows; the drawn window and the scroll step are one
 * value. */
#define UI_ACTIONS_VISIBLE 10
#define UI_SITES_VISIBLE 6
#define UI_CONFIRM_VIEW 5
#define UI_CONFIRM_MAX 64
#define UI_CLIP_MAX 64

/*
 * U11/R25: the password card's value. This is the same bound as the worker's
 * WORKER_PASSWORD_MAX; the policy layer may not include app/worker.h, so the
 * two constants are kept equal by this comment and the integration suite.
 */
#define UI_PASSWORD_MAX 128
/* The card's footer error text, long enough for every settled word. */
#define UI_PASSWORD_ERROR_MAX 32

typedef enum {
    UI_CLIP_NONE = 0,
    UI_CLIP_COPY,
    UI_CLIP_MOVE
} UiClipMode;

/* D106: one clipboard, tagged with where its entries live. A remote set can
 * only be a COPY set (D107), so a paste of it can never delete its source. */
typedef enum {
    UI_CLIP_ORIGIN_LOCAL = 0,
    UI_CLIP_ORIGIN_REMOTE
} UiClipOrigin;

typedef enum {
    UI_ROW_FILE = 0,
    UI_ROW_DIR,
    UI_ROW_UP,
    UI_ROW_VOLUME
} UiRowType;

typedef struct {
    char name[PATH_NAME_MAX];
    uint8_t type;
    uint8_t risk;
    uint8_t unsafe; /* a remote name with a separator or dot segment */
    uint8_t debris; /* a kept .vftp.old copy, not the user's file (D81) */
    uint8_t readonly; /* a read-only mount row (R2) */
    uint64_t size;
    int size_known;
} UiRow;

typedef struct {
    Path path;
    uint64_t size;
    int size_known;
    uint8_t type; /* UI_ROW_FILE or UI_ROW_DIR; remote delete needs it */
} UiMark;

/* U3/R6: each folder remembers the row its cursor last held. The entries are
 * MRU-ordered and the pane keeps at most eight; the name is re-found in the
 * new listing so a vanished row keeps the clamped index. */
#define UI_CURSOR_MEMORY 8

typedef struct {
    char path[PATH_MAX_LEN];
    char name[PATH_NAME_MAX];
} UiCursorMemory;

typedef struct {
    char path[PATH_MAX_LEN];
    char pending_path[PATH_MAX_LEN];
    int connected;
    int loading;
    int empty;
    int session_lost;
    int truncated;
    char error[128];
    char site[SITE_NAME_MAX];
    char free_text[32];
    int free_known;
    /* The current remote folder's write capability, learned from perm facts
     * (R18). Unknown stays enabled; a new session clears it. */
    int perm_known;
    int perm_mask;

    const UiRow *rows;
    int row_count;
    int selected;
    int scroll;

    /* U3/R6: the per-folder cursor memory, most recent first. */
    UiCursorMemory cursor_mem[UI_CURSOR_MEMORY];
    int cursor_mem_count;

    UiMark *marks;
    int mark_count;
    int mark_cap;
    uint64_t marked_bytes;
    int marked_bytes_known;
} UiPaneState;

typedef enum {
    UI_DOCK_IDLE = 0,
    UI_DOCK_ACTIVE,
    UI_DOCK_DONE,
    UI_DOCK_FAILED
} UiDockState;

typedef enum {
    UI_DOCK_LANE_NETWORK = 0,
    UI_DOCK_LANE_LOCAL
} UiDockLane;

typedef struct {
    int active;
    int queued; /* items behind the active one, from the worker's batch */
    int focused;
    int waiting;
    UiDockState state;
    XferDirection direction;
    char name[PATH_NAME_MAX];
    uint64_t done;
    uint64_t total;
    int total_known;
    char message[128];
    int item_index; /* 1-based, 0 when unknown */
    int item_total;
    uint64_t elapsed_ms;
    int elapsed_known;
    uint64_t rate;
    int rate_known;
    int file_kept;
    /* A success that left debris; `message` carries the notice text. */
    int notice;
    /* KTD5: the folder job's phase and move flag; the move turns the done word
     * into MOVED and the phase hides the bar while it scans or checks. */
    int phase;
    int phase_known;
    int phase_count;
    int phase_count_known;
    int move;
    /* U7: the install terminal's UPDATE fact, carried as a flag rather than
     * recovered from the display word. */
    int updated;
    int skipped;
    int failed;
    int cancelled;
} UiDock;

typedef struct {
    const char *name;
    uint64_t size;
    int size_known;
    /* Named in a mixed conflict but already in the destination, so it stays
     * (R19). */
    int stays;
    /* U7/R38: a batch package whose eboot names full permissions. */
    int full;
} UiConfirmItem;

typedef struct {
    UiConfirmKind kind;
    int pane;
    unsigned prompt_id;
    const UiConfirmItem *items;
    int item_count;
    /* The true count the visible list stands for; greater than item_count
     * when the 16-row list is capped (the archive replacement prompt). */
    int item_total;
    int item_scroll;
    UiChoice choices[3];
    int choice_count;
    int choice_focus;
    int existing_count;
    char title[64];
    /* A leading label drawn in the stencil before the context data (the
     * STOP THE SERVER "UPLOAD"/"DOWNLOAD" prefix); empty when none. */
    char context_label[16];
    char context[128];
    char warning[160];
    /* Reducer-owned item storage, so a local confirmation never points at a
     * caller buffer that has gone out of scope. */
    UiConfirmItem local_items[UI_CONFIRM_MAX];
    char local_names[UI_CONFIRM_MAX][PATH_NAME_MAX];
    char local_paths[UI_CONFIRM_MAX][PATH_MAX_LEN];
    /* U7: the install snapshot the dedicated body reads. The caller owns the
     * pointed-to array; it lives in UiState.install. */
    const InstallInfo *install_items;
    int install_count;
    int install_full_count;
} UiConfirm;

#define UI_SITES_MAX SITE_BOOK_MAX

typedef struct {
    char name[SITE_NAME_MAX];
    char host[SITE_HOST_MAX];
    uint16_t port;
    int anonymous;
    int password_set;
    char username[SITE_USER_MAX];
} UiSiteRow;

typedef struct {
    int count;
    int selected;
    int first;
    int save_unavailable;
    int login_failed;
    int connecting;
    /* Set when the attempt started on SITES. It decides whether a success
     * returns to the workspace and whether a failure belongs on this card
     * (KTD4); it clears on every outcome. */
    int connect_from_sites;
    char reply[160];
    UiSiteRow rows[UI_SITES_MAX];
} UiSiteList;

/* The worker's site-book view for the UI. Small enough for the handoff bulk
 * lane, and deliberately without passwords. */
typedef struct {
    int count;
    int save_unavailable;
    UiSiteRow rows[UI_SITES_MAX];
} UiSiteSnapshot;

typedef struct {
    int field;
    int dirty;
    int anonymous;
    int port;
    char name[64];
    char host[256];
    char username[64];
    char password[128];
    char error[128];
    int password_set;
    int new_site;
} UiEditor;

typedef enum {
    UI_SERVER_OFF = 0,
    UI_SERVER_STARTING,
    UI_SERVER_ON
} UiServerRun;

/* U11/R14: where a server-state answer moves the focus. KEEP leaves it alone
 * (a status tick, a stop, a saved port edit); START returns it to the START
 * row (a no-network refusal); PORT moves it to the port row (a bind or range
 * refusal) so the value can be corrected. */
typedef enum {
    UI_SERVER_FOCUS_KEEP = 0,
    UI_SERVER_FOCUS_START,
    UI_SERVER_FOCUS_PORT
} UiServerFocus;

typedef struct {
    /* U6: the confirmed snapshot the card draws. A batch keeps every item in
     * submission order; the worker reorders a self-update in the job. */
    int valid;
    int batch;
    int count;
    int pending; /* a post-download card waits for the workspace (R10) */
    int error_pending; /* a refusal waits behind an open confirm */
    char error[160];
    InstallInfo items[INSTALL_BATCH_MAX];
} UiInstall;

typedef struct {
    UiServerRun run;
    int clients;
    int port;
    int focus_start;
    char error[128];
    char address[32];
    int address_known;
    int client_active;
    char client_addr[32];
    char client_op[32];
    char client_path[PATH_MAX_LEN];
    uint64_t client_bytes;
    uint64_t client_total;
    int client_total_known;
} UiServer;

typedef struct {
    int selected;
    int marked;
    int has_selection;
    /* The selected source is a volume root or a protected path; the screen
     * reads this flag instead of matching the display strings. */
    int protected_root;
    int enabled[UI_ACTION_COUNT];
    char reason[UI_ACTION_COUNT][40];
    char path[PATH_MAX_LEN];
    /* The selected source's facts, resolved once with `path` so a listing that
     * lands while the ledger is open cannot pair one row's path with another
     * row's type (D106). */
    int source_type;
    uint64_t source_size;
    int source_size_known;
    char dest[PATH_MAX_LEN];
    char other[PATH_MAX_LEN];
    /* U10/R1: EXTRACT reads the cursor archive even while marks are armed.
     * The path is resolved once with the same join the apply path uses. */
    char extract_path[PATH_MAX_LEN];
    int extract_type;
    uint64_t extract_size;
    int extract_size_known;
    /* U10/R13: COMPRESS reads the marked set in this folder, or the cursor.
     * `compress_name` is the derived ZIP name the target panel shows. */
    char compress_path[PATH_MAX_LEN];
    char compress_name[PATH_NAME_MAX];
    int compress_count;
    uint64_t compress_bytes;
    int compress_bytes_known;
    int pane;
    int visible[UI_ACTION_COUNT];
    int visible_count;
    /* KTD6: the first visible row. Every ledger scrolls in whole rows; the
     * window starts at the top and follows the selection. */
    int first;
} UiActions;

typedef struct {
    int open;
    UiField field;
    char title[64];
    char value[256];
    int masked;
    int max;
    int unavailable;
} UiTextEntry;

/* U11/R25: where the reading prompt returns. The preview card is workspace
 * state, so both origins land on the workspace; the flag only decides whether
 * the preview card is expected to be behind the prompt. */
typedef enum {
    UI_PASSWORD_ORIGIN_EXTRACT = 0,
    UI_PASSWORD_ORIGIN_PREVIEW
} UiPasswordOrigin;

/* The footer's reason as a state, so the renderer's color does not depend on
 * the wording it draws. NONE is the clear value; memset leaves it. */
typedef enum {
    UI_PASSWORD_ERROR_NONE = 0,
    UI_PASSWORD_ERROR_REQUIRED,
    UI_PASSWORD_ERROR_WRONG,
    UI_PASSWORD_ERROR_TOO_LONG,
    UI_PASSWORD_ERROR_IME_UNAVAILABLE
} UiPasswordError;

/*
 * U11: one masked field for an encrypted archive. The value is the only
 * password copy the reducer owns; every clear zeroes it, the archive name,
 * the path, the token, and the footer. `wrong` keeps the footer's required
 * versus wrong wording across an IME cancel or retry. `error_kind` names the
 * footer's color state and `error` carries the drawn words.
 */
typedef struct {
    char value[UI_PASSWORD_MAX + 1];
    size_t len;
    char archive[PATH_NAME_MAX];
    char path[PATH_MAX_LEN];
    UiPane pane;
    int remote;
    UiPasswordOrigin origin;
    unsigned token;
    int wrong;
    UiPasswordError error_kind;
    char error[UI_PASSWORD_ERROR_MAX];
    int ime_open;
} UiPassword;

typedef enum {
    UI_FOCUS_LIST = 0,
    UI_FOCUS_DOCK,
    UI_FOCUS_SITES,
    UI_FOCUS_EDITOR,
    UI_FOCUS_SERVER,
    UI_FOCUS_ACTIONS,
    UI_FOCUS_CONFIRM,
    /* U6: the text editor is one focus; the reducer's rail flag says which of
     * its two zones owns the d-pad. */
    UI_FOCUS_TEXT_EDITOR
} UiFocus;

/*
 * The preview card's closed state table (R21). A card state is one row of
 * that table and only those rows exist; the reducer routes keys by it and the
 * renderer draws its body. UI_PREVIEW_CLOSED is the only state with no card.
 */
typedef enum {
    UI_PREVIEW_CLOSED = 0,
    UI_PREVIEW_DECODING,
    UI_PREVIEW_READING,
    UI_PREVIEW_QUEUED,
    UI_PREVIEW_FETCHING_TEXT,
    UI_PREVIEW_FETCHING_IMAGE,
    UI_PREVIEW_TRUNCATED,
    UI_PREVIEW_IMAGE,
    UI_PREVIEW_TEXT,
    UI_PREVIEW_HEX,
    UI_PREVIEW_EMPTY,
    UI_PREVIEW_FOLDER,
    UI_PREVIEW_UP,
    UI_PREVIEW_EMPTY_FOLDER,
    UI_PREVIEW_ARCHIVE_SUB,
    UI_PREVIEW_ARCHIVE_ROOT,
    UI_PREVIEW_ARCHIVE_ENTRY,
    UI_PREVIEW_ARCHIVE_EMPTY,
    UI_PREVIEW_PACKAGE,
    UI_PREVIEW_PACKAGE_UNLISTABLE,
    UI_PREVIEW_REFUSED,
    UI_PREVIEW_FAILURE
} UiPreviewState;

/*
 * The editor's state (KTD9). A refused open stays on its origin; the screen
 * exists only in OPEN, SAVING, and SESSION_LOST.
 */
typedef enum {
    UI_TEXTEDITOR_CLOSED = 0,
    UI_TEXTEDITOR_OPENING,
    UI_TEXTEDITOR_QUEUED,
    UI_TEXTEDITOR_OPEN,
    UI_TEXTEDITOR_SAVING,
    UI_TEXTEDITOR_SESSION_LOST,
    UI_TEXTEDITOR_REFUSED
} UiTextEditorState;

/* The editor's save word. The dock draws SAVING/SAVED; FAILED carries its
 * reason in the window message, and UNCONFIRMED keeps the editor dirty. */
typedef enum {
    UI_TEXTEDITOR_SAVE_NONE = 0,
    UI_TEXTEDITOR_SAVE_QUEUED,
    UI_TEXTEDITOR_SAVE_RUNNING,
    UI_TEXTEDITOR_SAVE_SAVED,
    UI_TEXTEDITOR_SAVE_FAILED,
    UI_TEXTEDITOR_SAVE_UNCONFIRMED
} UiTextEditorSave;

/* The prompt the worker asks the origin or the editor to open. */
typedef enum {
    UI_TEXTEDITOR_PROMPT_NONE = 0,
    UI_TEXTEDITOR_PROMPT_EDIT,
    UI_TEXTEDITOR_PROMPT_FILE_CHANGED,
    UI_TEXTEDITOR_PROMPT_BACKUP_FAILED,
    UI_TEXTEDITOR_PROMPT_SAVE_UNCONFIRMED,
    UI_TEXTEDITOR_PROMPT_PATH_BUSY,
    UI_TEXTEDITOR_PROMPT_REMOTE_CHANGED,
    UI_TEXTEDITOR_PROMPT_STATUS_UNKNOWN,
    UI_TEXTEDITOR_PROMPT_RECONNECT
} UiTextEditorPrompt;

/* U6: the reducer's rail rows, in the settled order (KTD7). */
typedef enum {
    UI_TEXTEDITOR_ROW_FIND = 0,
    UI_TEXTEDITOR_ROW_REPLACE,
    UI_TEXTEDITOR_ROW_SAVE,
    UI_TEXTEDITOR_ROW_REVERT,
    UI_TEXTEDITOR_ROW_INSERT,
    UI_TEXTEDITOR_ROW_DELETE,
    UI_TEXTEDITOR_ROW_COUNT
} UiTextEditorRow;

/*
 * U6/KTD1, U8/R34: the bounded window the worker publishes and the app copies
 * at the frame boundary. These bounds match the handoff record; the handoff
 * header derives its macros from them so the two cannot drift. The viewport is
 * fifteen rows: at the 22 px pitch the last row's bottom clears the 428 floor
 * by 22 px.
 */
#define UI_TEXTEDITOR_LINES 15
#define UI_TEXTEDITOR_LINE_MAX 192
#define UI_TEXTEDITOR_MATCHES 8

typedef struct {
    uint32_t start;
    uint32_t end;
} UiTextEditorMatch;

typedef struct {
    char text[UI_TEXTEDITOR_LINE_MAX];
    uint16_t len;
    uint16_t match_count;
    UiTextEditorMatch matches[UI_TEXTEDITOR_MATCHES];
} UiTextEditorLine;

typedef struct {
    /* The lane's generation; the reducer keeps its own cursor and pan when an
     * older record is copied again at the next frame boundary. */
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
    /* The current line's full text only when it fits the IME carrier. */
    char current_line[TEXTBUF_IME_MAX];
    uint32_t current_len;
    int visible_lines;
    UiTextEditorLine lines[UI_TEXTEDITOR_LINES];
} UiTextEditorView;

/*
 * U6/KTD9: the reducer's editor state. The view is a copy, never a pointer
 * into the lane; the reducer's cursor, pan, rail, and find facts survive a
 * save or a hidden close and are re-synced only when a newer record lands.
 */
typedef struct {
    UiTextEditorState state;
    int pane;
    /* Where the editor returns when it closes; set when it opens. */
    UiScreen origin_screen;
    char path[PATH_MAX_LEN];
    char message[128];

    uint32_t cursor_line;
    uint32_t cursor_column;
    uint32_t first_line;
    uint32_t horizontal;

    int rail_focus;
    int rail_index;

    int dirty;
    int overlong;
    int queued_save;
    int hidden;
    /* U9/R12: the untitled buffer waits for a name on its first save. The
     * name is kept so a failed first save can be retried without retyping. */
    int new_file;
    int name_prompt;
    int name_prompt_close;
    char new_name[PATH_NAME_MAX];
    /* U7/R12: the last hold the worker was told about. True while the editor
     * is dirty or the system dialog is open. */
    int hold;

    int find_active;
    int match_case;
    int find_focus;
    int find_slab;
    uint32_t ime_line;
    char find_term[TEXTBUF_IME_MAX];
    char replace_text[TEXTBUF_IME_MAX];

    /* A queued remote open keeps its origin card; the state is restored when
     * the open is cancelled or refused. */
    int origin_preview_valid;
    UiPreviewState origin_preview_state;

    UiTextEditorView view;
    int view_valid;
} UiTextEditor;

/*
 * The card's drawn payload (KTD2). The renderer only reads it; the worker
 * fills it from the preview lane and keeps the pointed-to buffers alive for
 * the frame. For an entry listing, the row names keep the path the archive
 * stores, so the card can derive the breadcrumb of the folder it lists; an
 * archive entry's content payload keeps the listing's `entries` attached, so
 * the breadcrumb and the entry's facts survive while its body draws. The
 * other payloads carry RGBA pixels, wrapped UTF-8 text, or raw hex bytes; a
 * body with no pixel size draws as text when its bytes are valid UTF-8 and as
 * hex otherwise.
 */
typedef struct {
    char name[PATH_NAME_MAX];
    uint64_t size;
    int size_known;
    int is_dir;
    /* KTD8: the flat index in the archive's own entry list. A card extraction
     * sends this index, never the drawn name, so a stored path longer than the
     * 256-byte name field still resolves in the worker. Zero for a peek. */
    int flat_index;
} UiPreviewEntry;

typedef struct {
    const unsigned char *data; /* RGBA pixels, wrapped text, or raw hex bytes */
    size_t len;
    /* 1 for a TEXT payload, 0 for HEX; the archive-entry body needs it. */
    int is_text;
    int width;
    int height;
    int scrolling;
    int truncated;
    const UiPreviewEntry *entries;
    int entry_count;
    int entry_total;
} UiPreviewPayload;

/*
 * KTD1/KTD3: the card is workspace state, not a screen. The subject is
 * captured once when the card binds, so the renderer never re-reads the
 * listing arena; `folder` is the pane folder the bind happened in and decides
 * when a path change invalidates the card. The entry cursor and scroll belong
 * to the card body, never to the pane.
 */
typedef struct {
    UiPreviewState state;
    UiPane pane;
    char name[PATH_NAME_MAX];
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    uint8_t type;
    char reason[128];
    uint64_t size;
    int size_known;
    /* The archive level: 0 is the archive root, >0 a subfolder (R10). */
    int archive_depth;
    int entry_count;
    int entry_selected;
    int scroll;
    /* 0 means the body fits; the stick is inert then (R7, R22). */
    int scroll_max;
    UiPreviewPayload payload;
} UiPreview;

typedef struct {
    UiScreen screen;
    UiScreen return_screen;
    UiScreen confirm_return;
    UiScreen editor_return;
    UiPane active_pane;
    /* Which view the right slot shows. The left slot is always UI_PANE_LOCAL;
     * active_pane is either the left or this value (KTD1). */
    UiPane right_view;
    UiFocus focus;

    UiPaneState panes[UI_PANE_COUNT];

    /* R13: the live mount set, captured from the last local root listing so
     * the SERVER idle panel can name only volumes the console actually has
     * (a bit per Volume). `mounts_known` separates "no listing yet" from "the
     * root listed and this is the set". */
    uint32_t mounts;
    int mounts_known;

    UiDock dock;
    /* The local lane is background: it takes the full dock when it is alone and
     * collapses to a badge while the network lane runs (D72, KTD22). */
    UiDock local_dock;
    int local_shown;
    UiDockLane dock_primary;
    unsigned batch_seq;
    /* U1/KTD1: the batch whose terminal clears the marks it consumed, and the
     * paste batch with the clipboard generation it captured. A terminal whose
     * id does not match leaves the newer operation's state alone. */
    unsigned marks_batch;
    unsigned clip_batch;
    unsigned clip_gen;
    unsigned clip_paste_gen;
    UiConfirm confirm;
    UiSiteList sites;
    UiEditor editor;
    UiServer server;
    UiActions actions;
    UiTextEntry text;
    UiPassword password;
    UiPreview preview;
    UiTextEditor texteditor;

    /* One clipboard. The paths are frozen when COPY or MOVE is chosen; the
     * current folder becomes the destination at PASTE. The origin and the
     * per-entry facts travel with the paths, because a remote folder has no
     * local stat to re-read and a remote source pastes as a download (D106,
     * D108). */
    UiClipMode clip_mode;
    UiClipOrigin clip_origin;
    /* The set was armed from marks, so the paste terminal that consumes the
     * clipboard also clears those marks (AE1). */
    int clip_from_marks;
    int clip_count;
    Path clip_paths[UI_CLIP_MAX];
    uint8_t clip_types[UI_CLIP_MAX];
    uint64_t clip_sizes[UI_CLIP_MAX];
    uint8_t clip_size_known[UI_CLIP_MAX];

    char status[128];
    int quit;
    /* D113: 0 while the PGF face is unavailable; every writer refuses. */
    int font_ready;

    char site_name[SITE_NAME_MAX];
    char site_host[SITE_HOST_MAX];
    int site_port;
    int site_known;

    UiInstall install;
    int confirm_from_worker;
    int pending_action_valid;
    UiAction pending_action;
    UiPane pending_pane;
    int pending_source_type;
    Path pending_path;
    Path pending_dest;
} UiState;

_Static_assert(VOLUME_COUNT <= 32, "mounts is a 32-bit set");

typedef enum {
    UI_EVT_KEY = 0,
    UI_EVT_STICK,
    UI_EVT_LISTING_BEGIN,
    UI_EVT_SET_ROWS,
    UI_EVT_LISTING_END,
    UI_EVT_SESSION_LOST,
    UI_EVT_SESSION_OK,
    UI_EVT_ERROR,
    UI_EVT_TRANSFER_STARTED,
    UI_EVT_TRANSFER_PROGRESS,
    UI_EVT_TRANSFER_DONE,
    UI_EVT_TRANSFER_FAILED,
    UI_EVT_BATCH_DONE,
    UI_EVT_SERVER_STATE,
    UI_EVT_CONFIRM_REQUEST,
    /* U6: the worker finished an install preflight; the snapshot has already
     * been copied into UiState.install by the app. */
    UI_EVT_INSTALL_INFO,
    UI_EVT_IME_RESULT,
    UI_EVT_SITE_SAVED,
    UI_EVT_SITES,
    UI_EVT_IME_UNAVAILABLE,
    UI_EVT_SERVER_CLIENT,
    UI_EVT_TRANSFER_CANCELLED,
    UI_EVT_PANE_INFO,
    UI_EVT_EDIT_SITE,
    /* The current remote folder's write-capability facts (R18). */
    UI_EVT_REMOTE_PERM,
    /* U11/R25: the worker paused a read and needs a passphrase. `prompt_id`
     * is the request token, `value` is the UiPasswordOrigin, `path`/`text`
     * name the archive, `ok` is 0 for a wrong-password re-request, and
     * `remote` says the key is site plus remote path. */
    UI_EVT_PASSWORD_REQUIRED,
    /* U6: the worker asks the editor or its origin to open one prompt.
     * `value` is a UiTextEditorPrompt and `text` carries the reason word
     * (FILE CHANGED, BACKUP FAILED, SAVE UNCONFIRMED, PATH BUSY, REMOTE
     * CHANGED, REMOTE STATUS UNKNOWN, SESSION LOST, or SIZE UNKNOWN). */
    UI_EVT_TEXTEDIT
} UiStateEventKind;

typedef struct {
    UiStateEventKind kind;
    int pane; /* UiPane, or -1 for a pane-less error */
    UiKey key;
    int repeat;
    int stick_x; /* signed column step, -5..5 */
    int stick_y; /* signed row step, -5..5 */
    int ok;
    UiServerFocus focus;
    char path[PATH_MAX_LEN];
    char text[256];
    /* KTD5: the IME result is a transient pointer valid only during feed. */
    const char *ime_text;
    size_t ime_len;
    const UiRow *rows;
    int row_count;
    int truncated;
    UiConfirmKind confirm;
    const UiConfirmItem *items;
    int item_count;
    /* U6: the install snapshot the event names; the reducer copies it. */
    const InstallInfo *install_items;
    int install_count;
    int install_batch;
    int install_ok;
    int value;
    int clients;
    uint64_t bytes;
    uint64_t total;
    int total_known;
    const UiSiteRow *site_rows;
    int site_count;
    int save_unavailable;
    char site[SITE_NAME_MAX];
    char host[SITE_HOST_MAX];
    int port;
    char address[32];
    int address_known;
    char op[32];
    int item_index;
    /* The dock's item count, or a confirm request's true item count when its
     * visible list is capped. */
    int item_total;
    unsigned batch_id;
    uint64_t elapsed_ms;
    int elapsed_known;
    uint64_t rate;
    int rate_known;
    int file_kept;
    int notice;
    int perm_known;
    int perm_mask;
    int direction;
    int direction_known;
    /* U11/R25: UI_EVT_PASSWORD_REQUIRED's key kind. */
    int remote;
    /* KTD5: the folder job's phase and move flag (see HandoffEvent). */
    int phase;
    int phase_known;
    int phase_count;
    int phase_count_known;
    int move;
    unsigned prompt_id;
    int existing_count;
    int batch_skipped;
    int batch_failed;
    int batch_cancelled;
    Site edit_site;
} UiStateEvent;

/* Mark storage belongs to the caller and is one buffer per view (the same
 * shape as panes[]). */
void ui_state_init(UiState *state, UiMark *marks[UI_PANE_COUNT],
                   const int caps[UI_PANE_COUNT]);

/* D113: the fallback still browses and reads, but every write is refused. */
int ui_state_writes_allowed(const UiState *state);

/* The view key helpers. The right slot's view is state; a pane is local when
 * it is either local view, and the remote view is the one FTP session. */
UiPane ui_pane_right_view(const UiState *state);
int ui_pane_is_local(UiPane pane);
UiPane ui_pane_remote_view(void);

int ui_state_handle(UiState *state, const UiStateEvent *event, UiCommand *out,
                    int max);

void ui_state_set_rows(UiState *state, UiPane pane, const UiRow *rows,
                       int count, int truncated);
/* Copy the card's drawn payload. The struct is copied; its pointers stay
 * caller-owned and must remain valid for the frame that draws them. */
void ui_state_set_preview_payload(UiState *state,
                                  const UiPreviewPayload *payload);
/* U6/KTD1: copy the worker's bounded editor window at the frame boundary. The
 * reducer enters the editor on the first OPEN/SAVING/SESSION_LOST record,
 * leaves it on CLOSED, and keeps its own cursor, pan, and find state otherwise.
 * The struct is copied; nothing points into the lane after this call. */
void ui_state_set_texteditor_view(UiState *state,
                                  const UiTextEditorView *view);
/* U7/R12: the editor's power hold latch. Returns 1 and fills `out` only when
 * the dirty or IME fact changed, so the app can push one command after a
 * window adoption and the reducer pushes one after an event. */
int ui_state_texteditor_hold(UiState *state, UiCommand *out);
/* R2: one gate for the preview's `[□] EDIT` key and its legend. True only for
 * a text or empty file preview whose path check allows a write and whose
 * volume is writable. */
int ui_preview_can_edit(const UiState *state);
/* U10/R13: the remote band's badge predicate: every write bit is absent. */
int ui_state_pane_read_only(const UiPaneState *pane);
int ui_state_mark_count(const UiState *state, UiPane pane);
int ui_state_is_marked(const UiState *state, UiPane pane, const char *path);
/* D106: the armed set lives on the server, so its paste is a download and its
 * destination rules differ from a local set's. */
int ui_state_clip_is_remote(const UiState *state);
const UiRow *ui_state_selected_row(const UiState *state, UiPane pane);
/* U3: a `.vpk` file row is the one package Cross installs; the legend and dock
 * name INSTALL for it and OPEN for every other row. */
int ui_state_row_is_vpk(const UiRow *row);

/* Recompute which actions apply to the active pane and why a disabled one is
 * disabled. The reducer calls this when ACTIONS opens; tests may call it
 * directly against a constructed state. */
void ui_actions_prepare(UiState *state);

/*
 * U11/R25: the password card's one writer. `open` replaces any previous card
 * and zeroes it first; `clear` zeroes every copy the reducer owns and leaves
 * the screen for the workspace; `close` does the same after a submit so the
 * origin is visible while the worker validates. The value never enters a
 * command title and is never logged.
 */
void ui_state_password_clear(UiState *state);
void ui_state_password_open(UiState *state, unsigned token,
                            UiPasswordOrigin origin, UiPane pane,
                            const char *archive_path, const char *archive_name,
                            int remote, int wrong);
void ui_state_password_close(UiState *state);

#endif
