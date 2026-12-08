/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_STORE_H
#define VFTP_CORE_STORE_H

#include "core/path.h"
#include "core/settings.h"
#include "core/site.h"
#include "platform/fs.h"

/*
 * Persistence policy. Two line-oriented text files with a version header and
 * percent-encoded fields. A save writes a temporary file in the destination
 * directory, syncs it, closes it, and renames it into place. A failed save
 * leaves the previous file byte-identical.
 */

#define STORE_DIR PATH_APP_DATA_DIR
/* U4/KTD5: the installer's private tree. The FTP server never reaches it. */
#define STORE_INSTALL_DIR PATH_INSTALL_DIR
#define STORE_SITES_NAME "sites.cfg"
#define STORE_SETTINGS_NAME "settings.cfg"
/*
 * R18: every preview spools to this one reserved slot, never to a path built
 * from the remote name. The folder is emptied at launch and the file is
 * removed when its lane item ends.
 */
#define STORE_SPOOL_DIR STORE_DIR "/spool"
#define STORE_SPOOL_NAME "preview.bin"
#define STORE_SPOOL_FILE STORE_SPOOL_DIR "/" STORE_SPOOL_NAME

typedef enum {
    STORE_OK = 0,
    STORE_NOT_FOUND,
    STORE_BAD_VERSION,
    STORE_PARTIAL,
    STORE_IO,
    STORE_NO_SPACE
} StoreResult;

StoreResult store_load_sites(FsPort *fs, const char *dir, SiteBook *book);
StoreResult store_save_sites(FsPort *fs, const char *dir, const SiteBook *book);

StoreResult store_load_settings(FsPort *fs, const char *dir,
                                Settings *settings);
StoreResult store_save_settings(FsPort *fs, const char *dir,
                                const Settings *settings);

/*
 * U4: remove `path` and everything below it. A missing path is success, so a
 * stale staging tree is cleared before the first package and after the last.
 * A failed listing or remove returns STORE_IO and stops; the caller reports it
 * rather than pretending the tree is gone.
 */
StoreResult store_remove_tree(FsPort *fs, const char *path);

#endif
