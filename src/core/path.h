/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_PATH_H
#define VFTP_CORE_PATH_H

#include <stddef.h>

/*
 * One path module for the client, the server, and the local manager.
 *
 * Canonical form: lowercase volume prefix, no leading slash after the colon,
 * no `.` or empty segments, collapsed separators, and `..` clamped at the
 * volume root. A backslash is refused for every role, so one spelling the
 * platform might fold cannot bypass a denial. Segment bytes are preserved and
 * passed to the filesystem as written; the denial and risk tables compare
 * case-insensitively, because the exposed volumes are case-insensitive and a
 * case variant must not slip past.
 */

#define PATH_MAX_LEN 1024
#define PATH_NAME_MAX 256

/*
 * The app's private data root and the installer's staging leaf (KTD5). They
 * live here, with the other path facts, so the server denial and the store
 * share one spelling; `STORE_DIR` and `STORE_INSTALL_DIR` alias them.
 */
#define PATH_APP_DATA_DIR "ux0:data/vitaFTPShell"
#define PATH_INSTALL_DIR PATH_APP_DATA_DIR "/install"
/* The editor's private tree: the remote backups and the transient spool. The
 * server is denied every access, like the installer staging leaf (KTD4). */
#define PATH_EDITOR_DIR PATH_APP_DATA_DIR "/editor"
#define PATH_EDITOR_BACKUP_DIR PATH_EDITOR_DIR "/backups"
#define PATH_EDITOR_SPOOL_DIR PATH_EDITOR_DIR "/spool"
#define PATH_EDITOR_SPOOL_OPEN PATH_EDITOR_SPOOL_DIR "/open.bin"
#define PATH_EDITOR_SPOOL_REFRESH PATH_EDITOR_SPOOL_DIR "/refresh.bin"
#define PATH_EDITOR_SPOOL_SAVE PATH_EDITOR_SPOOL_DIR "/save.bin"

typedef enum {
    VOLUME_UX0 = 0,
    VOLUME_UR0,
    VOLUME_UMA0,
    VOLUME_IMC0,
    VOLUME_GRO0,
    VOLUME_GRW0,
    VOLUME_APP0,
    /* R57: the ten rows after the seven existing ones keep their own order;
     * no existing row moves. */
    VOLUME_OS0,
    VOLUME_VS0,
    VOLUME_SA0,
    VOLUME_PD0,
    VOLUME_VD0,
    VOLUME_TM0,
    VOLUME_UD0,
    VOLUME_SD0,
    VOLUME_XMC0,
    VOLUME_HOST0,
    VOLUME_COUNT
} Volume;

typedef enum {
    PATH_OK = 0,
    PATH_INVALID,
    PATH_DENIED,
    PATH_PROTECTED,
    PATH_READ_ONLY
} PathResult;

typedef enum {
    PATH_RISK_NORMAL = 0,
    PATH_RISK_HIGH
} PathRisk;

typedef struct {
    char text[PATH_MAX_LEN];
} Path;

PathResult path_canonicalize(const char *input, Path *out);
PathResult path_join(const char *base, const char *name, Path *out);
PathResult path_parent(const char *path, Path *out);

int path_is_volume_root(const char *path);
int path_volume(const char *path, Volume *out);
const char *path_volume_name(Volume volume);
/* A token without its colon, as the server's virtual path carries it. */
int path_volume_from_token(const char *token, size_t len, Volume *out);
int path_volume_is_server_exposed(Volume volume);
int path_volume_is_read_only(Volume volume);

/* Server reads deny boot_config.txt and the install staging leaf; the app data
 * folder itself stays served (D87). The tai folders remain readable. The local
 * manager may read boot_config.txt. */
PathResult path_check_read(const char *path, int server_role, PathRisk *risk);
/* Write/create at `path` (files and directories). */
PathResult path_check_write(const char *path, int server_role, PathRisk *risk);
/* Delete at `path`; protected roots and directories are refused. */
PathResult path_check_delete(const char *path, int server_role, PathRisk *risk);
/* Rename checks both operands. */
PathResult path_check_rename(const char *from, const char *to, int server_role,
                             PathRisk *risk);

int path_is_protected(const char *path);
int path_is_high_risk(const char *path);

/*
 * KTD5/U4: the install job's server denial. The staging leaf is denied to the
 * server for every role and every state; the target app folder is denied for
 * the job's lifetime. The worker is the single writer: it sets the target when
 * an install starts and clears it when the job ends, both on the worker
 * thread. Local callers are unaffected.
 */
void path_set_install_target(const char *target_app);
void path_clear_install_target(void);

/* ASCII case-insensitive equality and proper ancestry, shared by every path
 * consumer. `a` is a proper ancestor of `b`; a volume root qualifies without a
 * separator, and equal paths do not. */
int path_ci_equal(const char *a, const char *b);
/* ASCII case-insensitive suffix test, shared by the extension and sidecar
 * checks. A suffix longer than the text is false. */
int path_ci_ends_with(const char *text, const char *suffix);
int path_is_ancestor(const char *a, const char *b);
/*
 * The install-tree path `app0:` denotes. The platform adapter owns the value
 * because it is an unverified Vita fact; composition sets it once before any
 * thread starts. Until it is set, `app0:` keeps its own spelling and no alias
 * comparison succeeds (fail closed).
 */
void path_set_install_alias(const char *target);

/* The transfer temp and aside names. One owner: every writer builds them
 * here, and every listing can recognise them here. */
#define PATH_SIDECAR_TEMP ".vftp.part"
#define PATH_SIDECAR_ASIDE ".vftp.old"
/* The editor's pre-edit copy. It is a reserved sidecar: the app's own backup
 * write is the only creator, the server never sees it, and a local rename from
 * it restores the original (KTD4). */
#define PATH_SUFFIX_BKP ".vtps.bkp"
/* U8/R11: the server's aside for a commit whose replace-on-exists answer is
 * unknown; it never collides with the transfer sidecar. */
#define PATH_SUFFIX_EDITOR_ASIDE ".vtps.old"

typedef enum {
    PATH_SIDECAR_NONE = 0,
    PATH_SIDECAR_PART,
    PATH_SIDECAR_OLD,
    PATH_SIDECAR_EDITOR_OLD,
    PATH_SIDECAR_BKP
} PathSidecarKind;

PathSidecarKind path_sidecar_kind(const char *path);
int path_is_sidecar(const char *path);
int path_is_sidecar_of(const char *candidate, const char *base);
int path_sidecar_path(char *out, size_t cap, const char *target,
                      const char *suffix);

/*
 * The archive component screen (KTD4). A stored path is split on `/` and each
 * component is passed here with its exact length, so a NUL inside the bytes is
 * caught rather than hidden by `strlen`. The reserved sidecar suffixes join the
 * refusal set because the app's own recovery would otherwise claim the entry.
 */
typedef enum {
    PATH_COMPONENT_OK = 0,
    PATH_COMPONENT_EMPTY,
    PATH_COMPONENT_DOT,
    PATH_COMPONENT_DOTDOT,
    PATH_COMPONENT_SEPARATOR,
    PATH_COMPONENT_BACKSLASH,
    PATH_COMPONENT_DRIVE,
    PATH_COMPONENT_SIDECAR,
    PATH_COMPONENT_TOO_LONG,
    PATH_COMPONENT_NUL
} PathComponentResult;

PathComponentResult path_component_check(const char *name, size_t len);

/* The last component, after the last '/' or ':'. Never NULL; a path with no
 * separator returns itself and an empty path returns "". */
const char *path_leaf(const char *path);

/* The one user-facing refusal for a path check. The boot-config refusal needs
 * the path; every other result maps by class. */
const char *path_result_reason(PathResult result, const char *path);

/* A single component from a remote listing: no `/`, `\`, `:`, or `..`. */
int path_name_is_safe(const char *name);

#endif
