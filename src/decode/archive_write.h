/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_DECODE_ARCHIVE_WRITE_H
#define VFTP_DECODE_ARCHIVE_WRITE_H

#include <stddef.h>
#include <stdint.h>

/*
 * The ZIP writer (KTD3, U5): one deflated ZIP with UTF-8 names and known
 * sizes, written through a caller-owned sink. The caller owns the file or
 * buffer; this layer never opens a path, so the creation job writes its
 * sidecar temp and commits with the aside rename only after a successful
 * close (R18).
 *
 * A passphrase selects WinZip AES-256. There is no fallback: if the library
 * cannot provide AES, open refuses with ARCHIVE_WRITE_ENCRYPTION and the
 * caller must not create the archive (R23). With no passphrase the library's
 * passphrase setter is never called.
 */

typedef struct {
    void *ctx;
    /* Append exactly `len` bytes. Returns 0 on success, nonzero on failure. */
    int (*write)(void *ctx, const void *data, size_t len);
    /*
     * Optional. Called exactly once after the writer takes ownership of the
     * sink; 0 on success. A failed close means the output is not trustworthy.
     */
    int (*close)(void *ctx);
} ArchiveSink;

typedef enum {
    ARCHIVE_WRITE_OK = 0,
    /* Misuse: a missing sink, an empty path, an entry already open, ... */
    ARCHIVE_WRITE_INVALID,
    /*
     * The bytes supplied did not match the declared size. The library would
     * otherwise truncate the excess or finish a short entry silently (R19).
     */
    ARCHIVE_WRITE_SIZE,
    /* AES was requested and the library refused it (R23). */
    ARCHIVE_WRITE_ENCRYPTION,
    /* The sink's write callback failed. */
    ARCHIVE_WRITE_SINK,
    /* The final close failed; the output is not a valid archive (R18). */
    ARCHIVE_WRITE_CLOSE,
    /* The library failed to build the archive. */
    ARCHIVE_WRITE_FAILED
} ArchiveWriteResult;

typedef struct ArchiveWriter ArchiveWriter;

/*
 * Create the writer over `sink`. `passphrase_len` counts bytes; a NULL or
 * zero-length passphrase writes an unprotected ZIP. The bytes are not assumed
 * NUL-terminated, and an embedded NUL is refused because the library's setter
 * takes a C string. `*reason` is a short static string for the worker's log
 * line, NULL on success. `*out` is NULL on every failure.
 *
 * A valid sink passed with a writer slot is owned from that call onward: its
 * close callback runs exactly once whether that call succeeds, the writer
 * later closes or aborts, or the archive cannot be set up. A NULL sink or one
 * without a write callback is refused before it is touched. `sink->ctx` must
 * stay valid until the writer is closed or aborted.
 */
ArchiveWriteResult archive_writer_open(const ArchiveSink *sink,
                                       const char *passphrase,
                                       size_t passphrase_len,
                                       ArchiveWriter **out,
                                       const char **reason);

/*
 * Begin one entry. `path` is the stored UTF-8 path; the library appends a
 * directory's trailing slash. A regular file may declare a known size; the
 * writer then refuses more or fewer bytes than declared. Only regular files
 * and directories are representable. One entry is open at a time.
 */
ArchiveWriteResult archive_writer_entry_begin(ArchiveWriter *writer,
                                              const char *path, int is_dir,
                                              uint64_t size, int size_known,
                                              const char **reason);

/* Append body bytes to the open regular-file entry. */
ArchiveWriteResult archive_writer_data(ArchiveWriter *writer,
                                       const void *data, size_t len,
                                       const char **reason);

/* Finish the open entry. A declared size must have been met exactly. */
ArchiveWriteResult archive_writer_entry_end(ArchiveWriter *writer,
                                            const char **reason);

/*
 * Finish the archive and close the sink. The writer is freed on every return.
 * A nonzero result invalidates the output (R18); the caller removes its temp
 * and never commits it.
 */
ArchiveWriteResult archive_writer_close(ArchiveWriter *writer,
                                        const char **reason);

/*
 * Free the writer without promising a valid archive. The sink still receives
 * its close callback exactly once, so the caller's temp is never left open.
 */
void archive_writer_abort(ArchiveWriter *writer);

#endif
