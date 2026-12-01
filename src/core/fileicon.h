/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#ifndef VFTP_CORE_FILEICON_H
#define VFTP_CORE_FILEICON_H

#include "core/uistate.h"

/*
 * The row's type mark (D105, R22-R28). The enum is policy: fileicon.c maps a
 * name and row type to one value, and the renderer draws the matching mask.
 * No platform, renderer, or file handle type appears here.
 */
typedef enum {
    FILE_ICON_UP = 0,
    FILE_ICON_FOLDER,
    FILE_ICON_TEXT,
    FILE_ICON_IMAGE,
    FILE_ICON_AUDIO,
    FILE_ICON_VIDEO,
    FILE_ICON_ARCHIVE,
    FILE_ICON_CODE,
    FILE_ICON_BINARY,
    FILE_ICON_PLUGIN,
    FILE_ICON_PACKAGE,
    FILE_ICON_GAME,
    FILE_ICON_DISC,
    FILE_ICON_EXE,
    FILE_ICON_GENERIC,
    FILE_ICON_UNKNOWN,
    FILE_ICON_CARD,
    FILE_ICON_DRIVE,
    FILE_ICON_GAME_CARD,
    FILE_ICON_COUNT
} FileIcon;

/*
 * The row's mark from its name and type (R23, R28). Case-insensitive, the last
 * extension; `..`, directories, and volumes never consult the extension table.
 * A kept `.vftp.old` aside with `debris` set uses the underlying name's icon.
 */
FileIcon file_icon_for(const char *name, UiRowType type, int debris);

#endif
