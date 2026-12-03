/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_DECODE_ARCHIVE_H
#define VFTP_DECODE_ARCHIVE_H

#include <stddef.h>
#include <stdint.h>

#include "core/path.h"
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
    ARCHIVE_FAILED,
    /* The scan reached the end of the archive; no entry was returned. */
    ARCHIVE_END,
    /* A ZIP entry is encrypted and no passphrase was supplied. */
    ARCHIVE_PASSWORD_REQUIRED,
    /* A passphrase was supplied and the encrypted entry refused it. */
    ARCHIVE_PASSWORD_WRONG,
    /* The format is encrypted in a way this build cannot decrypt (R27). */
    ARCHIVE_ENCRYPTION_UNSUPPORTED
} ArchiveResult;

typedef struct {
    char name[FS_NAME_MAX];
    int is_dir;
    uint64_t size;
    int size_known;
} ArchiveEntry;

typedef enum {
    ARCHIVE_STREAM_FILE = 0,
    ARCHIVE_STREAM_DIR,
    ARCHIVE_STREAM_LINK,
    ARCHIVE_STREAM_OTHER
} ArchiveStreamKind;

/*
 * One forward-scan header. The job reader must not reuse the card's
 * FS_NAME_MAX row: a stored path may be longer than one component, and R7
 * screens the whole path. `path_len` is the stored length before any
 * truncation, so a path of PATH_MAX_LEN or more is still recognisable as too
 * long even though `path` holds only a prefix. The caller owns the record; the
 * scan overwrites it on the next call, so a path kept beyond that call must be
 * copied.
 */
typedef struct {
    char path[PATH_MAX_LEN];
    size_t path_len;
    ArchiveStreamKind kind;
    uint64_t size;
    int size_known;
    int encrypted;
} ArchiveStreamEntry;

/*
 * The header pass totals, accumulated as entries are returned. `declared_size`
 * sums the known sizes of regular files only (a directory or link consumes no
 * extracted bytes) and saturates at UINT64_MAX; `single_root` is set when every
 * entry lives under one shared top-level directory, or is that directory's own
 * entry, which is the collapse condition R4 describes. It is a raw stored-path
 * hint: the core still screens each path before it joins anything.
 */
typedef struct {
    uint64_t declared_size;
    int entries;
    int single_root;
    int encrypted;
} ArchiveScanTotals;

typedef struct ArchiveReader ArchiveReader;
typedef struct ArchiveScan ArchiveScan;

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

/*
 * The streaming reader (KTD3, U4). A scan is a forward iterator over stored
 * headers with a chunked body read. It is deliberately separate from the
 * card's random-access reader: no entry is truncated to a card field and no
 * preview cap applies (R8). Open validates the container like archive_open;
 * `*out` is NULL on every failure. `cancelled` may be NULL; when it returns
 * nonzero the read callback stops the stream and the scan reports
 * ARCHIVE_FAILED with the CANCELLED reason (KTD11).
 *
 * Raw format is enabled for the scan only, so a lone gzip, bzip2, or zstd
 * stream is one entry (R4). libarchive names that entry `data` and leaves its
 * size unknown; the job uses the archive's stem and streams to EOF. The card
 * reader does not enable raw and keeps its stricter format list.
 */
ArchiveResult archive_scan_open(const ArchiveIo *io,
                                int (*cancelled)(void *ctx), void *cancel_ctx,
                                ArchiveScan **out, const char **reason);

/*
 * Supply or clear the passphrase. An empty string is treated as no passphrase
 * and is never handed to libarchive. Any call restarts the iterator from the
 * first header on the next archive_scan_next; the previous copy is zeroed.
 */
ArchiveResult archive_scan_set_passphrase(ArchiveScan *scan,
                                          const char *passphrase,
                                          const char **reason);

/*
 * Advance to the next stored header. Returns ARCHIVE_END at the end. A failed
 * entry body does not necessarily end the scan: for a ZIP, the next call
 * resynchronises and returns the following entry. A stream-compressed TAR
 * cannot resynchronise, so its read failure becomes the scan's terminal
 * result and a later call only reports the end.
 */
ArchiveResult archive_scan_next(ArchiveScan *scan, ArchiveStreamEntry *entry,
                                const char **reason);

/*
 * Read the current entry's body into `buf`; *got == 0 marks its end. The caller
 * loops until *got is zero. A corrupt or encrypted body is reported here
 * without advancing to the next entry, so the caller can record the reason and
 * then call archive_scan_next.
 */
ArchiveResult archive_scan_read(ArchiveScan *scan, void *buf, size_t cap,
                                size_t *got, const char **reason);

void archive_scan_totals(const ArchiveScan *scan, ArchiveScanTotals *out);

void archive_scan_close(ArchiveScan *scan);

#endif
