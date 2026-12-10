/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_UIACT_H
#define VFTP_CORE_UIACT_H

#include <stdint.h>

#include "core/path.h"
#include "platform/ime.h"
#include "core/site.h"

/*
 * The command vocabulary the reducer emits and the worker consumes. A command
 * is a value, never a callback: the UI never calls the engine directly.
 */

/*
 * The view key, not the slot. UI_PANE_LOCAL is the left slot and is always
 * local; the right slot shows either UI_PANE_REMOTE or UI_PANE_LOCAL_RIGHT,
 * selected by UiState.right_view (KTD1). The left keeps index 0 so every
 * existing local reference keeps its meaning.
 */
typedef enum {
    UI_PANE_LOCAL = 0,
    UI_PANE_REMOTE,
    UI_PANE_LOCAL_RIGHT,
    UI_PANE_COUNT
} UiPane;

typedef enum {
    UI_SCREEN_WORKSPACE = 0,
    UI_SCREEN_SITES,
    UI_SCREEN_SITE_EDITOR,
    UI_SCREEN_SERVER,
    UI_SCREEN_ACTIONS,
    UI_SCREEN_CONFIRM,
    UI_SCREEN_TEXT_ENTRY,
    /* U11/R25: the one-field archive read prompt. It is a screen so the
     * system IME result routes by screen and field; the preview or the
     * extraction stays behind it as workspace state. */
    UI_SCREEN_PASSWORD,
    /* U6/R1: the ninth full-screen surface. It owns the header, the line list,
     * and the command rail; the dock and legend stay shared. */
    UI_SCREEN_TEXT_EDITOR
} UiScreen;

typedef enum {
    UI_ACTION_COPY = 0,
    UI_ACTION_MOVE,
    UI_ACTION_PASTE,
    UI_ACTION_CLEAR_CLIPBOARD,
    UI_ACTION_UPLOAD,
    UI_ACTION_DOWNLOAD,
    UI_ACTION_NEW_FOLDER,
    UI_ACTION_RENAME,
    UI_ACTION_DELETE,
    UI_ACTION_REFRESH,
    UI_ACTION_DISCONNECT,
    UI_ACTION_SWITCH_LOCAL,
    UI_ACTION_SWITCH_REMOTE,
    /* R2: the ledger's way into the preview card. It follows the cursor row,
     * never the marks, and never sends. */
    UI_ACTION_PREVIEW,
    /* U6/R3: the ledger's way into the full-screen text editor. It follows the
     * cursor row, never the marks. The row is absent on a folder, `..`, the
     * ALL DRIVES root, a package, and an archive; it dims with the path
     * refusal otherwise. */
    UI_ACTION_EDIT_TEXT,
    /* R1/R10: the whole-archive unpack. It follows the cursor row, never the
     * marks, and the worker owns the archive check. */
    UI_ACTION_EXTRACT,
    /* R13/R21: one ZIP from the marks in the current folder, or the cursor
     * file or folder. The derived name is shown, never edited. */
    UI_ACTION_COMPRESS,
    /* U6/R1-R2: install the cursor VPK, or the marked VPKs. */
    UI_ACTION_INSTALL,
    UI_ACTION_INSTALL_ALL,
    /* U2/R4: the lost remote session's only recovery row; the workspace's
     * Cross does the same. */
    UI_ACTION_RECONNECT,
    UI_ACTION_COUNT
} UiAction;

typedef enum {
    UI_CONFIRM_NONE = 0,
    UI_CONFIRM_DELETE,
    UI_CONFIRM_CONFLICT,
    UI_CONFIRM_CANCEL_XFER,
    UI_CONFIRM_STOP_SERVER,
    UI_CONFIRM_DISCARD,
    UI_CONFIRM_DELETE_SITE,
    UI_CONFIRM_PATH_BUSY,
    UI_CONFIRM_CANCEL_LANES,
    /* A same-folder paste asks SAVE DUPLICATES or CANCEL (R16, KTD6). */
    UI_CONFIRM_DUPLICATE,
    /* A cross-pane move asks once before it starts (R15). */
    UI_CONFIRM_MOVE,
    /* KTD12: a remote preview over 5 MB asks before any byte moves (R14). */
    UI_CONFIRM_PREVIEW_SIZE,
    /* U6/R1-R8: the real install card. CANCEL is first; INSTALL, UPDATE, or
     * INSTALL ALL is the committing answer. */
    UI_CONFIRM_INSTALL,
    /* U6/R9: a `.pkg` row or a refused preflight, with one CLOSE. */
    UI_CONFIRM_INSTALL_REFUSAL,
    /* U8/R5: one answer covers every file an extraction would replace.
     * CANCEL is first; SKIP ALL keeps them; OVERWRITE ALL replaces them. */
    UI_CONFIRM_ARCHIVE_CONFLICT,
    /* U9/R16: a derived creation target already exists. CANCEL is first;
     * REPLACE swaps only at commit; KEEP BOTH uses the copy-name rule. */
    UI_CONFIRM_ARCHIVE_TARGET,
    /* U9/R22: after the target is settled. NO PASSWORD is first; SET is
     * refused with ENCRYPTION UNAVAILABLE until the SDK can create AES
     * (R23), so no two-field creation card is built. */
    UI_CONFIRM_ARCHIVE_PASSWORD,
    /*
     * U6/R10: the editor's own questions. CLOSE and REVERT are reducer-local
     * choices; the remaining prompts mirror the worker's
     * UiTextEditorPrompt. The FIND and REPLACE stages are field-focus cards
     * that reuse the three-choice shell (KTD9).
     */
    UI_CONFIRM_TEXTEDIT_CLOSE,
    UI_CONFIRM_TEXTEDIT_REVERT,
    UI_CONFIRM_TEXTEDIT_SIZE,
    UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED,
    UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN,
    UI_CONFIRM_TEXTEDIT_FILE_CHANGED,
    UI_CONFIRM_TEXTEDIT_BACKUP_FAILED,
    UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED,
    UI_CONFIRM_TEXTEDIT_PATH_BUSY,
    UI_CONFIRM_TEXTEDIT_RECONNECT,
    UI_CONFIRM_TEXTEDIT_FIND,
    UI_CONFIRM_TEXTEDIT_REPLACE
} UiConfirmKind;

typedef enum {
    UI_CHOICE_CANCEL = 0,
    UI_CHOICE_SKIP,
    UI_CHOICE_OVERWRITE,
    UI_CHOICE_DELETE,
    UI_CHOICE_KEEP,
    UI_CHOICE_DISCARD,
    UI_CHOICE_STOP,
    UI_CHOICE_WAIT,
    UI_CHOICE_CANCEL_NETWORK,
    UI_CHOICE_CANCEL_LOCAL,
    UI_CHOICE_SAVE_DUPLICATE,
    UI_CHOICE_MOVE,
    /* R14: the committing answer of the preview-size confirm. */
    UI_CHOICE_PREVIEW,
    /* R24: the only answer of the install refusal. */
    UI_CHOICE_CLOSE,
    /* U9/R22: the creation password question. NO PASSWORD is focused first,
     * so an accidental Cross writes an unprotected ZIP, never a silent AES
     * refusal; SET is answered by the worker with ENCRYPTION UNAVAILABLE
     * while the SDK has no AES writer. */
    UI_CHOICE_NO_PASSWORD,
    UI_CHOICE_SET_PASSWORD,
    /* U6/R6: the install card's committing answers. */
    UI_CHOICE_INSTALL,
    UI_CHOICE_UPDATE,
    UI_CHOICE_INSTALL_ALL,
    /* U6/R10-R14: the editor's own answers. */
    UI_CHOICE_SAVE,
    UI_CHOICE_REVERT,
    UI_CHOICE_RECONNECT,
    UI_CHOICE_EDIT,
    UI_CHOICE_FIND,
    UI_CHOICE_REPLACE,
    UI_CHOICE_REPLACE_ALL
} UiChoice;

typedef enum {
    UI_FIELD_NAME = 0,
    UI_FIELD_HOST,
    UI_FIELD_PORT,
    UI_FIELD_ANONYMOUS,
    UI_FIELD_USERNAME,
    UI_FIELD_PASSWORD,
    UI_FIELD_COUNT
} UiField;

/*
 * U11/R25: the archive password card's own field id. It sits outside
 * UI_FIELD_COUNT on purpose: the site editor's field table and its six-row
 * loop must not grow a seventh field, and IME routing can still tell the two
 * masked fields apart by this id as well as by screen.
 */
#define UI_FIELD_ARCHIVE_PASSWORD ((UiField)100)
/*
 * U6/R7: the editor's field ids. They sit outside UI_FIELD_COUNT for the same
 * reason as the password card: the site editor's six-field loop must not grow,
 * and IME routing still tells each editor field apart. The dialog is opened
 * multiline with the 2,048-unit maximum for all three.
 */
#define UI_FIELD_TEXTEDIT_LINE ((UiField)101)
#define UI_FIELD_TEXTEDIT_TERM ((UiField)102)
#define UI_FIELD_TEXTEDIT_REPLACEMENT ((UiField)103)

typedef enum {
    UI_CMD_NONE = 0,
    UI_CMD_OPEN_PATH,
    UI_CMD_GO_PARENT,
    UI_CMD_TRANSFER,
    UI_CMD_REFRESH,
    UI_CMD_CONNECT_SITE,
    UI_CMD_EDIT_SITE,
    UI_CMD_NEW_SITE,
    UI_CMD_DELETE_SITE,
    UI_CMD_SAVE_SITE,
    UI_CMD_RUN_ACTION,
    UI_CMD_CONFIRM,
    UI_CMD_OPEN_IME,
    UI_CMD_START_SERVER,
    UI_CMD_STOP_SERVER,
    UI_CMD_EDIT_PORT,
    UI_CMD_RECONNECT,
    UI_CMD_DISMISS_ERROR,
    UI_CMD_CANCEL_TRANSFER,
    UI_CMD_CANCEL_NETWORK,
    UI_CMD_CANCEL_LOCAL,
    UI_CMD_CLEAR_QUEUE,
    /* R16: the card tears its binding down before a rebind or a close. */
    UI_CMD_PREVIEW_CANCEL,
    /* R6/R13: a card bind starts its read; the worker classifies, decodes,
     * lists, or spools. `path` is the bound row, `source_type` its kind. */
    UI_CMD_PREVIEW_BEGIN,
    /* R14: the size confirm's PREVIEW answer releases the download. */
    UI_CMD_PREVIEW_FETCH,
    /* R10: Circle inside an archive asks for the parent level's listing. */
    UI_CMD_PREVIEW_BACK,
    /* R10: Cross on an archive listing asks the reader to descend or render
     * the entry at `value`. */
    UI_CMD_PREVIEW_ENTRY,
    /* KTD8/R11: Square on the card carries the archive path, the flat row
     * index in `index`, the card level in `value`, and the pane; the worker
     * reopens the archive and extracts that entry or folder. */
    UI_CMD_ARCHIVE_EXTRACT,
    /* U6: one package's preflight or confirmed install. The batch fields
     * stamp a marked set; the worker accumulates until batch_last. */
    UI_CMD_INSTALL_PREFLIGHT,
    UI_CMD_INSTALL,
    UI_CMD_INSTALL_CANCEL,
    /* U11/R25-R26: the password card's one answer. `prompt_id` echoes the
     * request token, `text` carries the value (zeroed by the worker after it
     * copies it), `path` names the archive, and `value` is the origin. */
    UI_CMD_PASSWORD_SUBMIT,
    /* U11/R25: Circle on the card. The token must match the waiting job;
     * the job ends without a wrapper. */
    UI_CMD_PASSWORD_CANCEL,
    /* U4: the text editor. Each command carries one 6 KiB string; a
     * REPLACE sends its term through FIND first, so no command needs two.
     * U6/R13 adds the match step: FIND with `index` 1 or -1 moves to the
     * next or previous match of the held term instead of searching again. */
    UI_CMD_TEXTEDIT_OPEN,
    UI_CMD_TEXTEDIT_EDIT,
    UI_CMD_TEXTEDIT_INSERT,
    UI_CMD_TEXTEDIT_DELETE,
    UI_CMD_TEXTEDIT_FIND,
    UI_CMD_TEXTEDIT_REPLACE,
    UI_CMD_TEXTEDIT_REPLACE_ALL,
    UI_CMD_TEXTEDIT_SAVE,
    UI_CMD_TEXTEDIT_REVERT,
    UI_CMD_TEXTEDIT_CLOSE,
    UI_CMD_TEXTEDIT_CANCEL_OPEN,
    UI_CMD_TEXTEDIT_CANCEL_SAVE,
    UI_CMD_TEXTEDIT_CURSOR,
    UI_CMD_TEXTEDIT_PAN,
    UI_CMD_TEXTEDIT_HOLD,
    UI_CMD_TEXTEDIT_RECONNECT,
    UI_CMD_QUIT
} UiCommandType;

typedef struct {
    UiCommandType type;
    UiPane pane;
    UiAction action;
    UiConfirmKind confirm;
    UiChoice choice;
    UiField field;
    int index;
    int value;
    int masked;
    int source_type; /* UI_ROW_FILE or UI_ROW_DIR for a remote source */
    uint64_t total;
    int total_known;
    unsigned batch_id;
    unsigned prompt_id;
    int batch_index;
    int batch_total;
    int batch_last;
    /* A remote MOVE is a DOWNLOAD that verifies and then deletes its source
     * (R12). The action stays DOWNLOAD so a plain download and a move share
     * one transfer path; this flag is the only difference. */
    int move;
    /* U8/R10: a remote INSTALL is a download that prompts after success. */
    int install_intent;
    char path[PATH_MAX_LEN];
    char path2[PATH_MAX_LEN];
    char text[IME_TEXT_MAX];
    char title[64];
    Site site; /* SAVE_SITE carries the whole site, never a pointer */
} UiCommand;

const char *ui_command_name(UiCommandType type);
const char *ui_action_context(UiAction action);

#endif
