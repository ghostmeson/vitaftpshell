/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_EDITPLAN_H
#define VFTP_CORE_EDITPLAN_H

#include <stddef.h>
#include <stdint.h>

#include "core/ftp/ftp.h"
#include "core/path.h"
#include "core/site.h"
#include "platform/fs.h"

/*
 * The editor's storage policy (U2; R17-R23, R27-R29, R31; KTD2, KTD4, KTD6).
 *
 * One home for the backup scope and name, the remote backup and temp names,
 * the private leaf, staleness, the atomic write, and the remote claim table.
 * Nothing here draws or reads a socket; the worker supplies the stream.
 */

/* Total bytes kept in the private backup leaf. Oldest entries are evicted at
 * launch; the active path is never evicted. */
#define EDITPLAN_BACKUP_TOTAL_MAX (32u * 1024u * 1024u)
#define EDITPLAN_BACKUP_SCAN_MAX 64
#define EDITPLAN_REMOTE_CLAIMS 4
#define EDITPLAN_REMOTE_NAME_TRIES 16
#define EDITPLAN_REMOTE_PART ".vtps.part"

typedef enum {
    EDITPLAN_OK = 0,
    EDITPLAN_ERR_INVALID,
    EDITPLAN_ERR_NAME_TOO_LONG,
    EDITPLAN_ERR_COLLISION,
    EDITPLAN_ERR_NO_MEMORY,
    EDITPLAN_ERR_IO
} EditPlanResult;

typedef enum {
    EDITPLAN_STALE_SAME = 0,
    EDITPLAN_STALE_CHANGED,
    EDITPLAN_STALE_UNKNOWN
} EditPlanStale;

/* The captured or current size/mtime facts. A fact the server cannot report
 * stays unknown; the comparison uses only the facts both sides know. */
typedef struct {
    uint64_t size;
    uint32_t mtime;
    int size_known;
    int mtime_known;
} EditPlanFacts;

/* One remote claim: the captured site and path. */
typedef struct {
    char host[SITE_HOST_MAX];
    int port;
    char username[SITE_USER_MAX];
    char path[PATH_MAX_LEN];
    int used;
} EditPlanClaim;

typedef struct {
    EditPlanClaim items[EDITPLAN_REMOTE_CLAIMS];
} EditPlanClaims;

/* The stream the atomic write drains: 1 = wrote bytes, 0 = done, -1 = error. */
typedef int (*EditPlanNextFn)(void *ctx, char *out, size_t cap, size_t *len);

/* True for a `ur0:` file or a file inside `ur0:tai`/`ux0:tai` on a writable
 * volume. The editor's own private tree and sidecars never qualify. */
int editplan_backup_required(const char *path);

/* The reserved sibling name `<leaf>.vtps.bkp`; NAME TOO LONG when the leaf
 * cannot carry the suffix. */
EditPlanResult editplan_backup_name(char *out, size_t cap, const char *path);

/* One bounded, separator-free component for a remote original. Host and path
 * are percent-escaped, truncated on an escape boundary, and suffixed with a
 * 64-bit FNV-1a hash, the original length, and an optional collision counter. */
EditPlanResult editplan_remote_component(char *out, size_t cap,
                                         const char *host, const char *path,
                                         unsigned counter);

/* The private backup path for one remote original, probing for a collision. */
EditPlanResult editplan_remote_backup_path(FsPort *fs, const char *host,
                                           const char *path, Path *out);

/* The remote temp leaf `<name>.vtps.part`, with `-<counter>` when needed. */
EditPlanResult editplan_remote_temp_name(char *out, size_t cap,
                                         const char *remote_path,
                                         unsigned counter);

/* 1 when a listing name is one of the editor's remote save temps, so the
 * remote pane can hide it (R27, M82). Matches `<leaf>.vtps.part` and
 * `<leaf>.vtps.part-<digits>`. */
int editplan_remote_temp_is(const char *name);

/* Create the private editor tree. FS_EXISTS is success. */
FsResult editplan_ensure_dirs(FsPort *fs);

/* Write one buffer through the same atomic temp-sync-rename path. */
FsResult editplan_write_file(FsPort *fs, const char *target, const void *data,
                             size_t len);

/* Write the pre-edit copy from the checkpoint. A missing original or a path
 * outside the backup scope skips with *skipped = 1. */
FsResult editplan_write_backup(FsPort *fs, const char *target,
                               const void *data, size_t len, int *skipped);

/* Stream a local save through FtpTempWrite (temp, sync, close, commit). */
FsResult editplan_save_local(FsPort *fs, const char *target,
                             EditPlanNextFn next, void *ctx,
                             FtpCommitStep *step);

/* Copy a file through the same atomic write. */
FsResult editplan_copy_file(FsPort *fs, const char *source,
                            const char *target);

/* Remove every file in the spool except `keep` (which may be NULL). */
FsResult editplan_sweep_spool(FsPort *fs, const char *keep);

/* Evict the oldest backups past the total-byte cap; never evict `keep`. */
FsResult editplan_sweep_backups(FsPort *fs, const char *keep);

/* Compare the captured facts with the current facts. */
EditPlanStale editplan_stale(const EditPlanFacts *captured,
                             const EditPlanFacts *current);

void editplan_claims_init(EditPlanClaims *claims);
/* 1 when the claim was added or was already held; 0 when the table is full. */
int editplan_remote_claim(EditPlanClaims *claims, const Site *site,
                          const char *path);
void editplan_remote_release(EditPlanClaims *claims, const Site *site,
                             const char *path);
int editplan_remote_held(const EditPlanClaims *claims, const Site *site,
                         const char *path);

const char *editplan_result_reason(EditPlanResult result);

#endif
