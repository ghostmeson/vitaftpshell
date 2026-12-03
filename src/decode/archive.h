/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_DECODE_ARCHIVE_H
#define VFTP_DECODE_ARCHIVE_H

#include <stddef.h>
#include <stdint.h>

#include "platform/fs.h"

/*
 * The archive reader (KTD5, U6): a flat listing and per-entry reads over a
 * random-access byte source. Nothing is extracted: an entry's bytes land in a
 * caller-owned buffer and no path here touches a filesystem. The io callback
 * is the only way in, so the same reader serves a local file and the app's own
 * spool.
 *
 * Failures are classified for the card: a container or compression method the
 * library cannot read is ARCHIVE_UNSUPPORTED, while a recognized archive whose
 * bytes are damaged is ARCHIVE_FAILED. Neither is an empty listing.
 */

typedef struct {
    void *ctx;
    /*
     * Read `cap` bytes at an absolute `offset`. Returns 0 and sets *got; *got
     * is 0 at or past the end. A nonzero return means the read failed and *got
     * must not be used. The callback never sees the caller's position.
     */
    int (*read_at)(void *ctx, uint64_t offset, void *buf, size_t cap,
                   size_t *got);
    uint64_t size;
} ArchiveIo;

typedef enum {
    ARCHIVE_OK = 0,
    ARCHIVE_UNSUPPORTED,
    ARCHIVE_TOO_LARGE,
    ARCHIVE_FAILED
} ArchiveResult;

typedef struct {
    char name[FS_NAME_MAX];
    int is_dir;
    uint64_t size;
    int size_known;
} ArchiveEntry;

typedef struct ArchiveReader ArchiveReader;

/*
 * Validate that the source is an archive this build can read. `*reason` is a
 * short static string for the worker's one log line, NULL on success. `*out`
 * is NULL on every failure. A zero-length source is not an archive.
 */
ArchiveResult archive_open(const ArchiveIo *io, ArchiveReader **out,
                           const char **reason);

/*
 * Flat listing in archive order. Copies at most `cap` rows and always reports
 * the true total, so the card can say how many entries exist without holding
 * them all. `rows` may be NULL only when `cap` is zero.
 */
ArchiveResult archive_list(ArchiveReader *reader, ArchiveEntry *rows, int cap,
                           int *count, int *total, const char **reason);

/*
 * Read entry `index` from its start into `buf`. Refuses an entry larger than
 * either `cap` or PREVIEW_ENTRY_MAX with ARCHIVE_TOO_LARGE before writing. On
 * every failure *len is 0; the bytes in `buf` are then unspecified, so the
 * caller must ignore them. Entry names are copied as the archive stores them,
 * truncated on a byte boundary when they exceed the field.
 */
ArchiveResult archive_read_entry(ArchiveReader *reader, int index,
                                 unsigned char *buf, size_t cap, size_t *len,
                                 int *too_large, const char **reason);

void archive_close(ArchiveReader *reader);

#endif
