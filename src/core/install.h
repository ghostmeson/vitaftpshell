/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_INSTALL_H
#define VFTP_CORE_INSTALL_H

#include <stddef.h>
#include <stdint.h>

#include "core/archive_plan.h"
#include "core/path.h"
#include "core/sfo.h"

/* The two required package members, in the archive's stored spelling. */
#define INSTALL_SFO_PATH "sce_sys/param.sfo"
#define INSTALL_EBOOT_PATH "eboot.bin"

/*
 * The package-install policy's pure half (U1): turn a `.vpk`'s listing,
 * `param.sfo` bytes, `eboot.bin` header bytes, and the installed package's
 * `param.sfo` bytes into one validated `InstallInfo`. The caller reads every
 * byte; nothing here opens a file, writes, or asks the platform for a value.
 *
 * R21 fixes the refusal set: a non-VPK name, an unreadable archive, a missing
 * `sce_sys/param.sfo` or `eboot.bin`, a bad SFO table, a title ID that is not
 * nine uppercase alphanumerics, and an empty title. R22 adds an encrypted
 * package, refused before the archive password prompt can open. The installed
 * SFO, when present, is the single install/update signal (R27).
 */

typedef enum {
    INSTALL_PERM_STANDARD = 0,
    INSTALL_PERM_FULL,
    INSTALL_PERM_UNKNOWN
} InstallPermission;

typedef enum {
    INSTALL_STATE_NEW = 0,
    INSTALL_STATE_UPDATE
} InstallState;

typedef enum {
    INSTALL_OK = 0,
    INSTALL_NOT_VPK,
    INSTALL_NOT_ARCHIVE,
    INSTALL_ENCRYPTED,
    INSTALL_NO_SFO,
    INSTALL_NO_EBOOT,
    INSTALL_BAD_SFO,
    INSTALL_BAD_TITLE_ID,
    INSTALL_EMPTY_TITLE,
    INSTALL_BAD_EBOOT,
    INSTALL_NO_SPACE
} InstallCheck;

/* The card's short reason for a failed check. Never NULL. */
const char *install_check_text(InstallCheck check);

typedef struct {
    char title[SFO_TITLE_MAX];
    char title_id[SFO_TITLE_ID_MAX];
    char version[SFO_VERSION_MAX];
    char category[SFO_CATEGORY_MAX];
    char content_id[SFO_CONTENT_ID_MAX];
    char source[PATH_MAX_LEN];
    uint64_t source_size;
    int source_size_known;
    uint64_t source_mtime;
    int source_mtime_known;
    unsigned char sha1[20];
    int sha1_known;
    uint64_t unpacked_size;
    int unpacked_known;
    InstallPermission permission;
    InstallState state;
    char installed_version[SFO_VERSION_MAX];
    int installed_version_known;
    int restart_required;
} InstallInfo;

typedef struct {
    /* The canonical local package path, used for the `.vpk` gate and the
     * confirmation's source row. */
    const char *source_path;
    /* The archive scan's screened entries, in archive order. */
    const ArchiveScanEntry *entries;
    int entry_count;
    /* The archive reader accepted the container before this call. */
    int archive_readable;
    /* The bytes of `sce_sys/param.sfo`. */
    const unsigned char *sfo;
    size_t sfo_len;
    /* The first 0x88 bytes of `eboot.bin`; the authid sits at 0x80. */
    const unsigned char *eboot;
    size_t eboot_len;
    /* The installed package's own `param.sfo`, or NULL/0 when the title is
     * not installed. The APP_VER in these bytes is the update signal. */
    const unsigned char *installed_sfo;
    size_t installed_sfo_len;
    uint64_t source_size;
    int source_size_known;
    uint64_t source_mtime;
    int source_mtime_known;
    /* 20 bytes when the caller already hashed the source; NULL otherwise. */
    const unsigned char *sha1;
} InstallView;

/*
 * Validate the view and fill `info` on INSTALL_OK. On a refusal, `info` is
 * zeroed and the returned check names the failed rule. The SFO's missing key
 * is folded into INSTALL_BAD_SFO; the card's text then says which kind of
 * metadata failed.
 */
InstallCheck install_validate(const InstallView *view, InstallInfo *info);

/*
 * R23: the package's unpacked bytes plus the staging/target headroom. Returns
 * 0 when the unpacked size is unknown; the worker then skips the preflight
 * check rather than guessing. INSTALL_SPACE_HEADROOM is VitaShell's proven
 * `ux0:` extra-space margin; move-versus-copy in the promoter is still an
 * open console question, so the margin is deliberately conservative.
 */
#define INSTALL_SPACE_HEADROOM (40u * 1024u * 1024u)
/* R38: one batch carries at most this many packages. The UI, the worker, and
 * the handoff lane all name this one cap. */
#define INSTALL_BATCH_MAX 32
int install_space_required(const InstallInfo *info, uint64_t *out);
/* R42: fill `order` with the non-self packages first, then VFTPSHELL last. */
void install_batch_order(const InstallInfo *items, int count, int *order);
/* 1 when the check passes or free space is unknown; 0 on a known shortfall. */
int install_space_fits(const InstallInfo *info, uint64_t free_bytes,
                       int free_known, uint64_t *required);

/*
 * R21: the job's PACKAGE CHANGED guard. A field the confirmation did not know
 * cannot prove a change, so only two known values that differ refuse.
 */
int install_source_matches(const InstallInfo *confirmed, uint64_t size,
                           int size_known, uint64_t mtime, int mtime_known,
                           const unsigned char *sha1, int sha1_known);

#endif
