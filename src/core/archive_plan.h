/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_ARCHIVE_PLAN_H
#define VFTP_CORE_ARCHIVE_PLAN_H

#include <stddef.h>
#include <stdint.h>

#include "core/path.h"

/*
 * The archive jobs' pure policy: stored-path screening, wrapper and creation
 * naming, the scan summary the write pass collapses by, the skip rows, and the
 * case-folded collision key. Nothing here opens a file or includes the decode
 * layer's header; the worker copies a scan result into ArchiveScanEntry.
 *
 * The screen is the security boundary (KTD4): a stored path is split on `/`
 * and every component is checked before any join, then the final path must
 * stay under the wrapper and pass path_check_write. An archive byte stream is
 * untrusted and must never name a path the app would not have created.
 */

typedef enum {
    ARCHIVE_ENTRY_FILE = 0,
    ARCHIVE_ENTRY_DIR,
    ARCHIVE_ENTRY_LINK,
    ARCHIVE_ENTRY_OTHER
} ArchiveEntryKind;

typedef struct {
    const char *path;
    size_t path_len;
    ArchiveEntryKind kind;
    uint64_t size;
    int size_known;
    int encrypted;
} ArchiveScanEntry;

/* --- stored-path screen ------------------------------------------------- */

typedef enum {
    ARCHIVE_PATH_OK = 0,
    ARCHIVE_PATH_EMPTY,
    ARCHIVE_PATH_ABSOLUTE,
    ARCHIVE_PATH_DRIVE,
    ARCHIVE_PATH_BACKSLASH,
    ARCHIVE_PATH_NUL,
    ARCHIVE_PATH_DOT,
    ARCHIVE_PATH_DOTDOT,
    ARCHIVE_PATH_EMPTY_SEGMENT,
    ARCHIVE_PATH_COMPONENT_TOO_LONG,
    ARCHIVE_PATH_TOO_LONG,
    ARCHIVE_PATH_SIDECAR,
    ARCHIVE_PATH_DENIED,
    ARCHIVE_PATH_ESCAPE
} ArchivePathResult;

/* The report's reason text; every refusal category has its own string. */
const char *archive_path_reason(ArchivePathResult result);

/* Screen a stored path, byte length included so a NUL is visible. A single
 * trailing `/` is a directory marker, not an empty segment. */
ArchivePathResult archive_path_screen(const char *stored, size_t len);

/*
 * Screen, join under `wrapper`, prove the result is still below it, and pass
 * path_check_write. `out` is set only on ARCHIVE_PATH_OK.
 */
ArchivePathResult archive_path_target(const char *wrapper, const char *stored,
                                      size_t len, Path *out);

/* --- wrapper and stream names ------------------------------------------- */

typedef enum {
    ARCHIVE_CONTAINER_WRAPPER = 0,
    ARCHIVE_CONTAINER_STREAM
} ArchiveContainerKind;

typedef struct {
    char stem[PATH_NAME_MAX];
    size_t stem_len;
    ArchiveContainerKind kind;
} ArchiveStem;

/*
 * The name families the worker must tell apart after a scan fails or falls
 * back to the raw format: a ZIP that can resynchronise, a stream-compressed
 * tar that cannot, a 7z/RAR this build can recognise but never decrypt, and
 * a lone compression suffix that is a single-file stream (R4, R25-R27).
 * `ARCHIVE_NAME_OTHER` covers every name, a plain file, and `.zip` itself:
 * a suffix is only a type when something precedes it.
 */
typedef enum {
    ARCHIVE_NAME_OTHER = 0,
    ARCHIVE_NAME_ZIP,
    ARCHIVE_NAME_COMPRESSED_TAR,
    ARCHIVE_NAME_UNDECRYPTABLE,
    ARCHIVE_NAME_STREAM
} ArchiveNameKind;

ArchiveNameKind archive_name_classify(const char *path);

typedef enum {
    ARCHIVE_STEM_OK = 0,
    ARCHIVE_STEM_NO_NAME,
    ARCHIVE_STEM_UNSAFE,
    ARCHIVE_STEM_TOO_LONG,
    ARCHIVE_STEM_DENIED
} ArchiveStemResult;

const char *archive_stem_reason(ArchiveStemResult result);

/*
 * Derive the output name from the archive's name (R3, R4). A `.tar.gz`,
 * `.tar.bz2`, `.tar.zst`, `.tgz`, ZIP-family, `.vpk`, `.iso`, or `.lha` gets a
 * wrapper stem; a lone `.gz`, `.bz2`, or `.zst` is a single-file stream and
 * has no wrapper. `notes.txt.gz` reduces to `notes`.
 */
ArchiveStemResult archive_stem(const char *archive_path, ArchiveStem *out);

/*
 * The wrapper directory (or, for a stream, the output file) beside the
 * archive. The stem is screened with archive_path_screen and the target passes
 * path_check_write before any merge or create.
 */
ArchiveStemResult archive_destination(const char *archive_path, Path *out,
                                      ArchiveContainerKind *kind);

/* --- creation names ----------------------------------------------------- */

typedef struct {
    const char *source;
    int is_dir;
} ArchiveSelectionItem;

typedef enum {
    ARCHIVE_CREATE_OK = 0,
    ARCHIVE_CREATE_NOTHING,
    ARCHIVE_CREATE_UNSAFE,
    ARCHIVE_CREATE_TOO_LONG,
    ARCHIVE_CREATE_TARGET_INSIDE_SELECTION,
    ARCHIVE_CREATE_DENIED
} ArchiveCreateResult;

const char *archive_create_reason(ArchiveCreateResult result);

/*
 * Derive one ZIP name without a prompt (R14, R15): one file uses its stem,
 * one folder its whole name, several marks the pane folder's name, and a
 * volume-root pane `ARCHIVE.zip`. When the target is one of the inputs the
 * existing fsop_copy_name rule supplies `... copy.zip`; a target below a
 * selected folder refuses with TARGET INSIDE SELECTION.
 */
ArchiveCreateResult archive_creation_name(const char *pane_folder,
                                          const ArchiveSelectionItem *items,
                                          int count, char *out, size_t cap);

/* The same name joined under the pane folder and write-checked. */
ArchiveCreateResult archive_creation_target(const char *pane_folder,
                                            const ArchiveSelectionItem *items,
                                            int count, Path *out);

/* --- scan summary ------------------------------------------------------- */

typedef enum {
    ARCHIVE_LAYOUT_EMPTY = 0,
    ARCHIVE_LAYOUT_FLAT,
    ARCHIVE_LAYOUT_SINGLE_ROOT
} ArchiveLayout;

typedef struct {
    ArchiveLayout layout;
    char root[PATH_NAME_MAX];
    size_t root_len;
    int entry_count;
    int safe_count;
    uint64_t declared_bytes;
    int any_unknown;
    int any_encrypted;
} ArchiveScanSummary;

/*
 * Summarise a scan (KTD11). Only entries that pass the path screen decide the
 * layout and the declared-size sum: an entry the job will skip must not change
 * where the others land. `entry_count` still counts every scanned entry, so an
 * all-unsafe archive is flat, never empty.
 */
void archive_scan_summary(const ArchiveScanEntry *entries, int count,
                          ArchiveScanSummary *out);

/* --- skip rows and report tail ------------------------------------------ */

#define ARCHIVE_SKIP_ROWS 1000
#define ARCHIVE_SKIP_REASON_MAX 32

typedef struct {
    char path[PATH_MAX_LEN];
    char reason[ARCHIVE_SKIP_REASON_MAX];
} ArchiveSkipRow;

typedef struct {
    ArchiveSkipRow *rows; /* heap; owned and released by the list */
    int count;
    int total;
    int cap;
} ArchiveSkipList;

/*
 * Allocate the bounded row table. A failed allocation leaves an empty table
 * that still counts skips, so the report can say `N MORE SKIPPED`. The cap is
 * the report's 1,000 rows; a caller may pass a smaller one for a test.
 */
int archive_skip_list_init(ArchiveSkipList *list, int cap);
/* The one terminal: releases the heap and zeroes the list. */
void archive_skip_list_free(ArchiveSkipList *list);
void archive_skip_list_add(ArchiveSkipList *list, const char *path,
                           const char *reason);
int archive_skip_list_more(const ArchiveSkipList *list);
/* `N MORE SKIPPED`; returns 0 when there is no tail. */
int archive_skip_tail(char *out, size_t cap, int more);

/* --- duplicate index key ------------------------------------------------ */

/*
 * Fold ASCII case and drop a directory's trailing slash, matching the
 * console's case-folded name rule. UTF-8 beyond ASCII is not folded; the
 * platform's comparison is the authority and this key only fronts it.
 */
int archive_collision_key(const char *path, size_t len, char *out, size_t cap);
int archive_collision_same(const char *a, size_t a_len, const char *b,
                           size_t b_len);

/*
 * KTD11: mark the later copy of a case-folded stored path. `later` is one
 * byte per entry and starts all zero; entry `i` is set to 1 when an earlier
 * *safe* entry has the same folded path, so the collision prompt can answer
 * the archive's own duplicate before the write pass reaches it. Unsafe entries
 * never match: the job skips them and they cannot own a destination.
 *
 * The table is private and heap-sized to the entry count; a failed allocation
 * returns 0 and leaves no marks, which is safe because a later duplicate then
 * simply finds the first copy on disk and is skipped rather than replaced.
 * The caller passes the entries it will write, in archive order.
 */
int archive_scan_duplicate_marks(const ArchiveScanEntry *entries, int count,
                                 unsigned char *later);

#endif
