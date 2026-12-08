/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <archive.h>
#include <archive_entry.h>

/*
 * libarchive spells its success code 0, which is also this layer's enum
 * value 0. Drop the macros anyway so the public enum is the only OK in the
 * file, and compare library results against WRITE_LIB_OK; the reader keeps
 * the same discipline in archive.c.
 */
#undef ARCHIVE_OK
#undef ARCHIVE_FAILED

#include "decode/archive_write.h"

/*
 * The only writer that owns libarchive (KTD3, U5). No path is opened here:
 * every byte goes through the caller's sink, so the creation job keeps the
 * sidecar temp and commits it only after archive_writer_close succeeds (R18).
 */

#define WRITE_LIB_OK 0

/* Short static reasons for the worker's one log line. */
#define WRITE_REASON_UNAVAILABLE "ARCHIVE UNAVAILABLE"
#define WRITE_REASON_INVALID "INVALID WRITE"
#define WRITE_REASON_SIZE "SIZE CHANGED"
#define WRITE_REASON_ENCRYPTION "ENCRYPTION UNAVAILABLE"
#define WRITE_REASON_SINK "WRITE FAILED"
#define WRITE_REASON_CLOSE "CLOSE FAILED"
#define WRITE_REASON_FAILED "ARCHIVE FAILED"

struct ArchiveWriter {
    struct archive *a;
    ArchiveSink sink;
    int entry_open;
    int entry_is_dir;
    int sink_closed;
    int sink_close_failed;
    int sink_failed;
    int size_known;
    uint64_t declared;
    uint64_t written;
};

static ArchiveWriteResult fail(const char **reason,
                               ArchiveWriteResult result, const char *text)
{
    if (reason != NULL)
        *reason = text;
    return result;
}

static void secure_zero(char *text, size_t len)
{
    volatile char *at = text;

    if (at == NULL)
        return;
    while (len > 0) {
        *at++ = 0;
        len--;
    }
}

/* The library copies the passphrase, so this copy lives only until the setter
 * returns; zero it before freeing it. */
static void free_passphrase(char *text, size_t len)
{
    if (text == NULL)
        return;
    secure_zero(text, len);
    free(text);
}

/* Call the sink's close at most once, even when libarchive skips its close
 * after a fatal write error. Returns the sink's result, 0 when it was already
 * closed successfully or has no close callback.
 *
 * A failure is remembered: libarchive may call the client close itself and
 * still return OK (Ubuntu's libarchive does), so forgetting the callback's
 * result here would let archive_writer_close report success on a failed
 * sink and commit an invalid archive. */
static int close_sink(ArchiveWriter *writer)
{
    int rc;

    if (writer == NULL)
        return 0;
    if (writer->sink_closed)
        return writer->sink_close_failed ? -1 : 0;
    writer->sink_closed = 1;
    if (writer->sink.close == NULL)
        return 0;
    rc = writer->sink.close(writer->sink.ctx);
    if (rc != 0) {
        writer->sink_close_failed = 1;
        return -1;
    }
    return 0;
}

static la_ssize_t sink_write(struct archive *a, void *data,
                             const void *buffer, size_t length)
{
    ArchiveWriter *writer = data;

    (void)a;
    if (writer == NULL || writer->sink.write == NULL)
        return -1;
    if (writer->sink.write(writer->sink.ctx, buffer, length) != 0) {
        writer->sink_failed = 1;
        return -1;
    }
    return (la_ssize_t)length;
}

static int sink_close(struct archive *a, void *data)
{
    ArchiveWriter *writer = data;

    (void)a;
    return close_sink(writer) == 0 ? WRITE_LIB_OK : -1;
}

static ArchiveWriteResult setup_passphrase(ArchiveWriter *writer,
                                           const char *passphrase,
                                           size_t passphrase_len,
                                           const char **reason)
{
    char *copy;
    int rc;

    copy = malloc(passphrase_len + 1);
    if (copy == NULL)
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_UNAVAILABLE);
    memcpy(copy, passphrase, passphrase_len);
    copy[passphrase_len] = '\0';

    rc = archive_write_set_passphrase(writer->a, copy);
    free_passphrase(copy, passphrase_len + 1);
    if (rc != WRITE_LIB_OK)
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);

    /*
     * The option set is where libarchive proves its AES-256 cryptor. A
     * refusal is final: there is no ZipCrypto fallback (R23). This runs
     * before the stream opens, so a refusal writes no bytes.
     */
    if (archive_write_set_options(writer->a, "zip:encryption=aes256") !=
        WRITE_LIB_OK)
        return fail(reason, ARCHIVE_WRITE_ENCRYPTION,
                    WRITE_REASON_ENCRYPTION);
    return ARCHIVE_WRITE_OK;
}

ArchiveWriteResult archive_writer_open(const ArchiveSink *sink,
                                       const char *passphrase,
                                       size_t passphrase_len,
                                       ArchiveWriter **out,
                                       const char **reason)
{
    ArchiveWriter *writer;
    ArchiveWriteResult result;

    if (reason != NULL)
        *reason = NULL;
    if (out == NULL)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    *out = NULL;

    if (sink == NULL || sink->write == NULL)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);

    writer = calloc(1, sizeof(*writer));
    if (writer == NULL) {
        /* The sink is owned from here, so a failed allocation still closes
         * it rather than leaking the caller's temp. */
        if (sink->close != NULL)
            (void)sink->close(sink->ctx);
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_UNAVAILABLE);
    }
    writer->sink = *sink;

    /* From here the writer owns the sink, including every failure path. */
    if (passphrase == NULL)
        passphrase_len = 0;
    if (passphrase_len != 0 &&
        (passphrase == NULL ||
         memchr(passphrase, '\0', passphrase_len) != NULL)) {
        close_sink(writer);
        free(writer);
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    }

    writer->a = archive_write_new();
    if (writer->a == NULL) {
        close_sink(writer);
        free(writer);
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_UNAVAILABLE);
    }

    result = ARCHIVE_WRITE_OK;
    if (archive_write_set_format_zip(writer->a) != WRITE_LIB_OK ||
        archive_write_set_options(writer->a, "zip:compression=deflate") !=
            WRITE_LIB_OK)
        result = fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
    /* libarchive pads the final 10 KiB block by default. A ZIP is a file, not
     * a tape image: one byte per block disables the padding so a small
     * archive is its real size and other tools do not warn about a tail. */
    if (result == ARCHIVE_WRITE_OK &&
        archive_write_set_bytes_in_last_block(writer->a, 1) != WRITE_LIB_OK)
        result = fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
    if (result == ARCHIVE_WRITE_OK && passphrase_len != 0)
        result = setup_passphrase(writer, passphrase, passphrase_len, reason);

    if (result != ARCHIVE_WRITE_OK) {
        archive_write_free(writer->a);
        writer->a = NULL;
        close_sink(writer);
        free(writer);
        return result;
    }

    if (archive_write_open(writer->a, writer, NULL, sink_write, sink_close) !=
        WRITE_LIB_OK) {
        archive_write_free(writer->a);
        close_sink(writer);
        free(writer);
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
    }

    *out = writer;
    return ARCHIVE_WRITE_OK;
}

ArchiveWriteResult archive_writer_entry_begin(ArchiveWriter *writer,
                                              const char *path, int is_dir,
                                              uint64_t size, int size_known,
                                              const char **reason)
{
    struct archive_entry *entry;

    if (reason != NULL)
        *reason = NULL;
    if (writer == NULL || writer->a == NULL || writer->entry_open)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    if (path == NULL || path[0] == '\0')
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    if (is_dir && size_known && size != 0)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    /* A regular file named with a trailing slash would read back as a
     * directory; refuse the contradiction instead of storing it. */
    if (!is_dir && path[strlen(path) - 1] == '/')
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    /* The library's field is signed 64-bit; a selection cannot be larger on
     * a Vita volume, so this is a caller bug rather than a job failure. */
    if (!is_dir && size_known && size > (uint64_t)INT64_MAX)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);

    entry = archive_entry_new();
    if (entry == NULL)
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_UNAVAILABLE);

    /*
     * Store the caller's UTF-8 bytes as given, without hdrcharset. That
     * option makes libarchive treat the pathname as locale-encoded. [C] The
     * Vita's "C" locale is assumed to replace non-ASCII bytes there; that is
     * not yet observed on hardware. The ZIP UTF-8 flag it sets makes the
     * committed reader return an empty path because it converts the name
     * before returning it (host probe, U5). Raw bytes round-trip unchanged
     * through that reader.
     */
    archive_entry_set_pathname(entry, path);
    if (is_dir) {
        archive_entry_set_filetype(entry, AE_IFDIR);
        archive_entry_set_perm(entry, 0755);
        archive_entry_unset_size(entry);
    } else {
        archive_entry_set_filetype(entry, AE_IFREG);
        archive_entry_set_perm(entry, 0644);
        if (size_known)
            archive_entry_set_size(entry, (la_int64_t)size);
        else
            archive_entry_unset_size(entry);
    }

    if (archive_write_header(writer->a, entry) != WRITE_LIB_OK) {
        archive_entry_free(entry);
        if (writer->sink_failed)
            return fail(reason, ARCHIVE_WRITE_SINK, WRITE_REASON_SINK);
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
    }
    archive_entry_free(entry);

    writer->entry_open = 1;
    writer->entry_is_dir = is_dir != 0;
    writer->size_known = size_known != 0 && !is_dir;
    writer->declared = writer->size_known ? size : 0;
    writer->written = 0;
    return ARCHIVE_WRITE_OK;
}

ArchiveWriteResult archive_writer_data(ArchiveWriter *writer,
                                       const void *data, size_t len,
                                       const char **reason)
{
    size_t total = 0;

    if (reason != NULL)
        *reason = NULL;
    if (writer == NULL || writer->a == NULL || !writer->entry_open ||
        writer->entry_is_dir)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    if (data == NULL && len != 0)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);

    /* libarchive truncates data beyond a declared size instead of refusing
     * it; stop before the library can drop the caller's bytes (R19). */
    if (writer->size_known && len > writer->declared - writer->written)
        return fail(reason, ARCHIVE_WRITE_SIZE, WRITE_REASON_SIZE);

    while (total < len) {
        la_ssize_t got = archive_write_data(writer->a,
                                            (const unsigned char *)data + total,
                                            len - total);

        if (got <= 0) {
            if (writer->sink_failed)
                return fail(reason, ARCHIVE_WRITE_SINK, WRITE_REASON_SINK);
            return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
        }
        if ((size_t)got > len - total)
            return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
        total += (size_t)got;
    }

    writer->written += total;
    return ARCHIVE_WRITE_OK;
}

ArchiveWriteResult archive_writer_entry_end(ArchiveWriter *writer,
                                            const char **reason)
{
    if (reason != NULL)
        *reason = NULL;
    if (writer == NULL || writer->a == NULL || !writer->entry_open)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);

    /* A short entry would be finished with whatever bytes arrived, and the
     * archive would claim a size the source no longer has (R19). */
    if (writer->size_known && writer->written != writer->declared)
        return fail(reason, ARCHIVE_WRITE_SIZE, WRITE_REASON_SIZE);

    if (archive_write_finish_entry(writer->a) != WRITE_LIB_OK) {
        writer->entry_open = 0;
        if (writer->sink_failed)
            return fail(reason, ARCHIVE_WRITE_SINK, WRITE_REASON_SINK);
        return fail(reason, ARCHIVE_WRITE_FAILED, WRITE_REASON_FAILED);
    }

    writer->entry_open = 0;
    writer->entry_is_dir = 0;
    writer->size_known = 0;
    writer->declared = 0;
    writer->written = 0;
    return ARCHIVE_WRITE_OK;
}

ArchiveWriteResult archive_writer_close(ArchiveWriter *writer,
                                        const char **reason)
{
    ArchiveWriteResult result = ARCHIVE_WRITE_OK;

    if (reason != NULL)
        *reason = NULL;
    if (writer == NULL)
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    if (writer->entry_open) {
        archive_writer_abort(writer);
        return fail(reason, ARCHIVE_WRITE_INVALID, WRITE_REASON_INVALID);
    }

    if (archive_write_close(writer->a) != WRITE_LIB_OK) {
        if (writer->sink_failed)
            result = fail(reason, ARCHIVE_WRITE_SINK, WRITE_REASON_SINK);
        else
            result = fail(reason, ARCHIVE_WRITE_CLOSE, WRITE_REASON_CLOSE);
    }

    archive_write_free(writer->a);
    writer->a = NULL;
    /* A fatal write error makes libarchive skip its client close. Closing the
     * sink here keeps the caller's temp from leaking, and a failed sink close
     * still invalidates the output. */
    if (close_sink(writer) != 0 && result == ARCHIVE_WRITE_OK)
        result = fail(reason, ARCHIVE_WRITE_CLOSE, WRITE_REASON_CLOSE);
    free(writer);
    return result;
}

void archive_writer_abort(ArchiveWriter *writer)
{
    if (writer == NULL)
        return;
    if (writer->a != NULL) {
        /* archive_write_free closes a non-fatal stream, so the central
         * directory may still reach the sink. The caller discards it. */
        archive_write_free(writer->a);
        writer->a = NULL;
    }
    close_sink(writer);
    free(writer);
}
