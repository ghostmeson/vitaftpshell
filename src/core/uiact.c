/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/uiact.h"

const char *ui_action_context(UiAction action)
{
    switch (action) {
    case UI_ACTION_MOVE:
        return "MOVE";
    case UI_ACTION_RENAME:
        return "RENAME";
    case UI_ACTION_NEW_FOLDER:
        return "NEW FOLDER";
    case UI_ACTION_DELETE:
        return "DELETE";
    case UI_ACTION_UPLOAD:
    case UI_ACTION_DOWNLOAD:
        return "TRANSFER";
    case UI_ACTION_PREVIEW:
        return "PREVIEW";
    case UI_ACTION_EDIT_TEXT:
        return "EDIT";
    case UI_ACTION_EXTRACT:
        return "EXTRACT";
    case UI_ACTION_COMPRESS:
        return "COMPRESS";
    case UI_ACTION_INSTALL:
    case UI_ACTION_INSTALL_ALL:
        return "INSTALL";
    default:
        return "COPY";
    }
}

const char *ui_command_name(UiCommandType type)
{
    switch (type) {
    case UI_CMD_OPEN_PATH:
        return "open_path";
    case UI_CMD_GO_PARENT:
        return "go_parent";
    case UI_CMD_TRANSFER:
        return "transfer";
    case UI_CMD_REFRESH:
        return "refresh";
    case UI_CMD_PROBE_WRITE:
        return "probe_write";
    case UI_CMD_CONNECT_SITE:
        return "connect_site";
    case UI_CMD_EDIT_SITE:
        return "edit_site";
    case UI_CMD_NEW_SITE:
        return "new_site";
    case UI_CMD_DELETE_SITE:
        return "delete_site";
    case UI_CMD_SAVE_SITE:
        return "save_site";
    case UI_CMD_RUN_ACTION:
        return "run_action";
    case UI_CMD_CONFIRM:
        return "confirm";
    case UI_CMD_OPEN_IME:
        return "open_ime";
    case UI_CMD_START_SERVER:
        return "start_server";
    case UI_CMD_STOP_SERVER:
        return "stop_server";
    case UI_CMD_EDIT_PORT:
        return "edit_port";
    case UI_CMD_RECONNECT:
        return "reconnect";
    case UI_CMD_DISMISS_ERROR:
        return "dismiss_error";
    case UI_CMD_CANCEL_TRANSFER:
        return "cancel_transfer";
    case UI_CMD_CANCEL_NETWORK:
        return "cancel_network";
    case UI_CMD_CANCEL_LOCAL:
        return "cancel_local";
    case UI_CMD_CLEAR_QUEUE:
        return "clear_queue";
    case UI_CMD_PREVIEW_CANCEL:
        return "preview_cancel";
    case UI_CMD_PREVIEW_BEGIN:
        return "preview_begin";
    case UI_CMD_PREVIEW_FETCH:
        return "preview_fetch";
    case UI_CMD_PREVIEW_BACK:
        return "preview_back";
    case UI_CMD_PREVIEW_ENTRY:
        return "preview_entry";
    case UI_CMD_ARCHIVE_EXTRACT:
        return "archive_extract";
    case UI_CMD_INSTALL_PREFLIGHT:
        return "install_preflight";
    case UI_CMD_INSTALL:
        return "install";
    case UI_CMD_INSTALL_CANCEL:
        return "install_cancel";
    case UI_CMD_PASSWORD_SUBMIT:
        /* The command name is fixed chrome; the value is never part of it. */
        return "password_submit";
    case UI_CMD_PASSWORD_CANCEL:
        return "password_cancel";
    case UI_CMD_TEXTEDIT_NEW:
        return "textedit_new";
    case UI_CMD_TEXTEDIT_OPEN:
        return "textedit_open";
    case UI_CMD_TEXTEDIT_EDIT:
        return "textedit_edit";
    case UI_CMD_TEXTEDIT_INSERT:
        return "textedit_insert";
    case UI_CMD_TEXTEDIT_DELETE:
        return "textedit_delete";
    case UI_CMD_TEXTEDIT_FIND:
        return "textedit_find";
    case UI_CMD_TEXTEDIT_REPLACE:
        return "textedit_replace";
    case UI_CMD_TEXTEDIT_REPLACE_ALL:
        return "textedit_replace_all";
    case UI_CMD_TEXTEDIT_SAVE:
        return "textedit_save";
    case UI_CMD_TEXTEDIT_REVERT:
        return "textedit_revert";
    case UI_CMD_TEXTEDIT_CLOSE:
        return "textedit_close";
    case UI_CMD_TEXTEDIT_CANCEL_OPEN:
        return "textedit_cancel_open";
    case UI_CMD_TEXTEDIT_CANCEL_SAVE:
        return "textedit_cancel_save";
    case UI_CMD_TEXTEDIT_CURSOR:
        return "textedit_cursor";
    case UI_CMD_TEXTEDIT_PAN:
        return "textedit_pan";
    case UI_CMD_TEXTEDIT_HOLD:
        return "textedit_hold";
    case UI_CMD_TEXTEDIT_RECONNECT:
        return "textedit_reconnect";
    case UI_CMD_QUIT:
        return "quit";
    case UI_CMD_NONE:
    default:
        return "none";
    }
}
