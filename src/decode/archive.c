/* SPDX-License-Identifier: GPL-3.0-only */

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <archive.h>
#include <archive_entry.h>

/*
 * libarchive spells its result 0 and -25 with the same two words this layer
 * exports as an enum. Its OK is also 0, so the numeric agreement is exact;
 * this file never compares a libarchive result against ARCHIVE_FAILED by
 * name. Drop the macros before the public contract is parsed, and keep this
 * the only file that sees both.
 */
#undef ARCHIVE_OK
#undef ARCHIVE_FAILED

#include "core/previewfmt.h"
#include "decode/archive.h"

/*
 * The only file that owns libarchive (KTD4, U6). A container is read through
 * the caller's random-access callback; no entry is ever written to a
 * filesystem. Every operation opens a fresh archive stream, so a listing stays
 * valid after a failed entry read and no half-decompressed state survives
 * between card renders.
 */

/* libarchive calls the read callback per block; the buffer lives in the
 * reader so a listing does not allocate per entry. */
#define ARCHIVE_IO_BUFFER 32768

/*
 * Short static reasons for the worker's one log line and the card's failure
 * body. libarchive's own messages stay inside this file (KTD4).
 */
#define ARCHIVE_REASON_UNAVAILABLE "ARCHIVE UNAVAILABLE"
#define ARCHIVE_REASON_UNSUPPORTED "UNSUPPORTED ARCHIVE"
#define ARCHIVE_REASON_COMPRESSION "UNSUPPORTED COMPRESSION"
#define ARCHIVE_REASON_CORRUPT "ARCHIVE CORRUPT"
#define ARCHIVE_REASON_UNREADABLE "ENTRY UNREADABLE"
#define ARCHIVE_REASON_TOO_LARGE "ENTRY TOO LARGE"
#define ARCHIVE_REASON_NO_ENTRY "NO SUCH ENTRY"
/* A listing is bounded work: a stream-compressed archive must not inflate the
 * whole stream, and a header flood must not stall the only worker. */
#define ARCHIVE_LIST_ENTRIES_MAX 4096
#define ARCHIVE_LIST_BYTES_MAX (32u * 1024u * 1024u)

struct ArchiveReader {
    ArchiveIo io;
    unsigned char buffer[ARCHIVE_IO_BUFFER];
    /* Absolute offset of the next byte libarchive asks for. The callbacks
     * track this instead of a file position because read_at is absolute. */
    uint64_t position;
};

static ArchiveResult fail(const char **reason, ArchiveResult result,
                          const char *text)
{
    if (reason != NULL)
        *reason = text;
    return result;
}

static char lower_char(char c)
{
    if (c >= 'A' && c <= 'Z')
        return (char)(c - 'A' + 'a');
    return c;
}

/*
 * libarchive reports a missing codec only as message text ("Unsupported ZIP
 * compression method", "Unsupported filter"), never as a distinct result
 * code. This is the one place that reads its wording; the [C] on the Vita
 * build's absent LZMA backend stays a console probe, not a host assertion.
 */
static int mentions_unsupported(const char *text)
{
    static const char word[] = "unsupported";

    if (text == NULL)
        return 0;
    for (const char *at = text; *at != '\0'; ++at) {
        size_t i = 0;
        while (word[i] != '\0' && at[i] != '\0' &&
               lower_char(at[i]) == word[i])
            i++;
        if (word[i] == '\0')
            return 1;
    }
    return 0;
}

/* An unreadable container: unknown format, or a format libarchive refuses. */
static ArchiveResult classify_archive(struct archive *a, const char **reason)
{
    if (mentions_unsupported(archive_error_string(a)) ||
        archive_format(a) == 0)
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_UNSUPPORTED);
    return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CORRUPT);
}

/* A header read failed or an entry's bytes would not come out. */
static ArchiveResult classify_entry(struct archive *a, const char **reason)
{
    if (mentions_unsupported(archive_error_string(a)))
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_COMPRESSION);
    return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNREADABLE);
}

static la_ssize_t io_read(struct archive *a, void *data, const void **buffer)
{
    ArchiveReader *reader = data;
    size_t got = 0;

    (void)a;
    if (reader == NULL)
        return -1;
    if (reader->io.read_at(reader->io.ctx, reader->position, reader->buffer,
                           sizeof(reader->buffer), &got) != 0)
        return -1;
    if (got > sizeof(reader->buffer))
        return -1;
    if (got == 0)
        return 0;
    if (reader->position > UINT64_MAX - (uint64_t)got)
        return -1;

    reader->position += (uint64_t)got;
    *buffer = reader->buffer;
    return (la_ssize_t)got;
}

static la_int64_t io_skip(struct archive *a, void *data, la_int64_t request)
{
    ArchiveReader *reader = data;
    uint64_t remaining;

    (void)a;
    if (reader == NULL || request <= 0)
        return 0;
    if (reader->position >= reader->io.size)
        return 0;

    remaining = reader->io.size - reader->position;
    if ((uint64_t)request > remaining)
        request = (la_int64_t)remaining;
    reader->position += (uint64_t)request;
    return request;
}

static la_int64_t io_seek(struct archive *a, void *data, la_int64_t offset,
                          int whence)
{
    ArchiveReader *reader = data;
    uint64_t base;

    (void)a;
    if (reader == NULL)
        return -1;

    switch (whence) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR:
        base = reader->position;
        break;
    case SEEK_END:
        base = reader->io.size;
        break;
    default:
        return -1;
    }

    if (offset < 0) {
        uint64_t back = (uint64_t)(-(offset + 1)) + 1;
        if (back > base)
            return -1;
        base -= back;
    } else {
        if (base > UINT64_MAX - (uint64_t)offset)
            return -1;
        base += (uint64_t)offset;
    }

    /* A seek past the end is legal; the next read reports EOF. */
    if (base > (uint64_t)INT64_MAX)
        return -1;
    reader->position = base;
    return (la_int64_t)base;
}

static int io_close(struct archive *a, void *data)
{
    (void)a;
    (void)data;
    return ARCHIVE_OK;
}

/* A fresh stream over the same bytes; reset the position so a caller that
 * lists twice (or reads after a failure) always starts at offset zero. */
static ArchiveResult reader_begin(ArchiveReader *reader, struct archive **out,
                                  const char **reason)
{
    struct archive *a;

    *out = NULL;
    reader->position = 0;

    a = archive_read_new();
    if (a == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);

    if (archive_read_support_filter_all(a) < ARCHIVE_WARN ||
        archive_read_support_format_all(a) < ARCHIVE_WARN) {
        archive_read_free(a);
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_UNSUPPORTED);
    }

    if (archive_read_set_read_callback(a, io_read) != ARCHIVE_OK ||
        archive_read_set_skip_callback(a, io_skip) != ARCHIVE_OK ||
        archive_read_set_seek_callback(a, io_seek) != ARCHIVE_OK ||
        archive_read_set_close_callback(a, io_close) != ARCHIVE_OK ||
        archive_read_set_callback_data(a, reader) != ARCHIVE_OK) {
        archive_read_free(a);
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    }

    if (archive_read_open1(a) != ARCHIVE_OK) {
        ArchiveResult result = classify_archive(a, reason);
        archive_read_free(a);
        return result;
    }

    *out = a;
    return ARCHIVE_OK;
}

static void copy_name(char *dst, size_t cap, const char *src)
{
    size_t len = 0;

    if (cap == 0)
        return;
    if (src == NULL)
        src = "";

    while (len + 1 < cap && src[len] != '\0')
        len++;
    /* A cut inside a UTF-8 sequence would hand the reading face invalid
     * bytes; back up over the continuation bytes until the prefix is whole. */
    if (src[len] != '\0') {
        while (len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80)
            len--;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void fill_entry(ArchiveEntry *row, struct archive_entry *entry)
{
    const char *name = archive_entry_pathname(entry);
    size_t name_len = name != NULL ? strlen(name) : 0;
    la_int64_t size = archive_entry_size(entry);

    memset(row, 0, sizeof(*row));
    copy_name(row->name, sizeof(row->name), name);
    row->is_dir = archive_entry_filetype(entry) == AE_IFDIR ||
                  (name_len > 0 && name[name_len - 1] == '/');
    if (!row->is_dir && archive_entry_size_is_set(entry) && size >= 0) {
        row->size = (uint64_t)size;
        row->size_known = 1;
    }
}

ArchiveResult archive_open(const ArchiveIo *io, ArchiveReader **out,
                           const char **reason)
{
    ArchiveReader *reader;
    struct archive *a = NULL;
    struct archive_entry *entry = NULL;
    ArchiveResult result;
    int rc;

    if (reason != NULL)
        *reason = NULL;
    if (out == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    *out = NULL;

    if (io == NULL || io->read_at == NULL || io->size == 0)
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_UNSUPPORTED);

    reader = calloc(1, sizeof(*reader));
    if (reader == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    reader->io = *io;

    result = reader_begin(reader, &a, reason);
    if (result != ARCHIVE_OK) {
        free(reader);
        return result;
    }

    /*
     * One header read proves the container is more than bytes libarchive
     * merely tolerates: an empty ZIP ends here with its format recorded,
     * while a damaged header fails with the format already chosen.
     */
    rc = archive_read_next_header(a, &entry);
    if (rc == ARCHIVE_EOF) {
        if (archive_format(a) == 0)
            result = fail(reason, ARCHIVE_UNSUPPORTED,
                          ARCHIVE_REASON_UNSUPPORTED);
    } else if (rc < ARCHIVE_WARN) {
        result = classify_archive(a, reason);
    }

    archive_read_free(a);
    if (result != ARCHIVE_OK) {
        free(reader);
        return result;
    }

    *out = reader;
    return ARCHIVE_OK;
}

ArchiveResult archive_list(ArchiveReader *reader, ArchiveEntry *rows, int cap,
                           int *count, int *total, const char **reason)
{
    struct archive *a = NULL;
    ArchiveResult result;
    int seen = 0;
    int kept = 0;
    uint64_t work = 0;

    if (reason != NULL)
        *reason = NULL;
    if (count != NULL)
        *count = 0;
    if (total != NULL)
        *total = 0;

    if (reader == NULL || count == NULL || total == NULL || cap < 0 ||
        (rows == NULL && cap > 0))
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);

    result = reader_begin(reader, &a, reason);
    if (result != ARCHIVE_OK)
        return result;

    for (;;) {
        struct archive_entry *entry = NULL;
        int rc = archive_read_next_header(a, &entry);

        if (rc == ARCHIVE_EOF)
            break;
        if (rc < ARCHIVE_WARN) {
            result = classify_archive(a, reason);
            break;
        }

        if (seen >= ARCHIVE_LIST_ENTRIES_MAX) {
            result = fail(reason, ARCHIVE_TOO_LARGE, "ARCHIVE TOO LARGE");
            break;
        }
        if (archive_entry_size_is_set(entry)) {
            la_int64_t size = archive_entry_size(entry);
            if (size > 0) {
                if ((uint64_t)size > ARCHIVE_LIST_BYTES_MAX - work) {
                    result =
                        fail(reason, ARCHIVE_TOO_LARGE, "ARCHIVE TOO LARGE");
                    break;
                }
                work += (uint64_t)size;
            }
        }

        if (kept < cap) {
            fill_entry(&rows[kept], entry);
            kept++;
        }
        if (seen < INT_MAX)
            seen++;

        /* Advance to the next header without materializing this entry; a ZIP
         * jumps to its next local header, so a listing never decompresses. An
         * unset size goes through a bounded discard, because a stream-compressed
         * entry has to be inflated to reach the next header. */
        int bounded = 0;
        if (archive_entry_size_is_set(entry)) {
            rc = archive_read_data_skip(a);
            if (rc < ARCHIVE_WARN) {
                result = classify_archive(a, reason);
                break;
            }
        } else {
            char discard[4096];
            for (;;) {
                la_ssize_t got = archive_read_data(a, discard, sizeof(discard));
                if (got == 0)
                    break;
                if (got < 0) {
                    result = classify_archive(a, reason);
                    bounded = 1;
                    break;
                }
                if ((uint64_t)got > ARCHIVE_LIST_BYTES_MAX - work) {
                    result =
                        fail(reason, ARCHIVE_TOO_LARGE, "ARCHIVE TOO LARGE");
                    bounded = 1;
                    break;
                }
                work += (uint64_t)got;
            }
            if (bounded)
                break;
        }
    }

    archive_read_free(a);
    if (result != ARCHIVE_OK)
        return result;

    *count = kept;
    *total = seen;
    return ARCHIVE_OK;
}

ArchiveResult archive_read_entry(ArchiveReader *reader, int index,
                                 unsigned char *buf, size_t cap, size_t *len,
                                 int *too_large, const char **reason)
{
    struct archive *a = NULL;
    struct archive_entry *entry = NULL;
    ArchiveResult result;
    size_t limit;
    size_t total = 0;

    if (reason != NULL)
        *reason = NULL;
    if (len != NULL)
        *len = 0;
    if (too_large != NULL)
        *too_large = 0;

    if (reader == NULL || len == NULL || index < 0 ||
        (buf == NULL && cap != 0))
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);

    limit = cap < PREVIEW_ENTRY_MAX ? cap : PREVIEW_ENTRY_MAX;

    result = reader_begin(reader, &a, reason);
    if (result != ARCHIVE_OK)
        return result;

    for (int i = 0; i <= index; ++i) {
        int rc = archive_read_next_header(a, &entry);

        if (rc == ARCHIVE_EOF) {
            result = fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_NO_ENTRY);
            goto done;
        }
        if (rc < ARCHIVE_WARN) {
            result = classify_archive(a, reason);
            goto done;
        }
        if (i < index) {
            rc = archive_read_data_skip(a);
            if (rc < ARCHIVE_WARN) {
                result = classify_archive(a, reason);
                goto done;
            }
        }
    }

    /* An honest header already says whether the entry can fit; refusing here
     * is what keeps a 4 MiB cap from ever allocating or inflating the body. */
    if (archive_entry_size_is_set(entry)) {
        la_int64_t declared = archive_entry_size(entry);
        if (declared >= 0 && (uint64_t)declared > (uint64_t)limit) {
            if (too_large != NULL)
                *too_large = 1;
            result = fail(reason, ARCHIVE_TOO_LARGE,
                          ARCHIVE_REASON_TOO_LARGE);
            goto done;
        }
    }

    for (;;) {
        la_ssize_t got;

        if (total == limit) {
            /* Exactly at the cap: one more byte decides fit versus too large,
             * without writing past the caller's buffer. */
            unsigned char probe = 0;
            got = archive_read_data(a, &probe, 1);
            if (got < 0) {
                result = classify_entry(a, reason);
                goto done;
            }
            if (got > 0) {
                if (too_large != NULL)
                    *too_large = 1;
                result = fail(reason, ARCHIVE_TOO_LARGE,
                              ARCHIVE_REASON_TOO_LARGE);
                goto done;
            }
            break;
        }

        got = archive_read_data(a, buf + total, limit - total);
        if (got < 0) {
            result = classify_entry(a, reason);
            goto done;
        }
        if (got == 0)
            break;
        total += (size_t)got;
    }

    *len = total;
    result = ARCHIVE_OK;

done:
    if (result != ARCHIVE_OK)
        *len = 0;
    archive_read_free(a);
    return result;
}

void archive_close(ArchiveReader *reader)
{
    free(reader);
}
