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
#define ARCHIVE_REASON_PASSWORD_REQUIRED "PASSWORD REQUIRED"
#define ARCHIVE_REASON_PASSWORD_WRONG "WRONG PASSWORD"
#define ARCHIVE_REASON_ENCRYPTION "ENCRYPTED - UNSUPPORTED"
#define ARCHIVE_REASON_CANCELLED "CANCELLED"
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
    /* NULL on the card path: its reads are never cancelled. The scan owns a
     * copy of the passphrase and zeroes it on replacement and close. */
    char *passphrase;
    int (*cancelled)(void *ctx);
    void *cancel_ctx;
};

struct ArchiveScan {
    ArchiveReader reader;
    struct archive *a;
    struct archive_entry *current;
    int started;
    int finished;
    int current_valid;
    int read_failed;
    ArchiveResult failure_result;
    const char *failure_reason;
    int entry_count;
    int root_seen;
    size_t root_len;
    char root[FS_NAME_MAX];
    uint64_t declared_size;
    int single_root;
    int encrypted;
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
 * libarchive reports a missing codec, a password, and an unsupported cryptor
 * only as message text, never as a distinct result code. This is the one place
 * that reads its wording (KTD6); the [C] on the Vita build's absent LZMA
 * backend stays a console probe, not a host assertion.
 */
static int mentions(const char *text, const char *word)
{
    if (text == NULL || word == NULL || word[0] == '\0')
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

static int mentions_unsupported(const char *text)
{
    /* libarchive uses both spellings: "Unsupported ZIP compression method"
     * and "LZMA compression not supported on this platform". */
    return mentions(text, "unsupported") || mentions(text, "not supported");
}

static int mentions_passphrase_required(const char *text)
{
    return mentions(text, "passphrase required") ||
           mentions(text, "password required") ||
           mentions(text, "needs passphrase") ||
           mentions(text, "needs a passphrase");
}

static int mentions_wrong_passphrase(const char *text)
{
    return mentions(text, "incorrect passphrase") ||
           mentions(text, "wrong passphrase");
}

static int mentions_unsupported_encryption(const char *text)
{
    return mentions(text, "encrypt") &&
           (mentions_unsupported(text) || mentions(text, "unavailable") ||
            mentions(text, "lack of crypto"));
}

/* The format advertises encryption detection; the archive reports an encrypted
 * entry somewhere. Some readers can detect encryption but not decrypt it. */
static int reports_encryption(struct archive *a)
{
    int caps = archive_read_format_capabilities(a);

    if ((caps & (ARCHIVE_READ_FORMAT_CAPS_ENCRYPT_DATA |
                 ARCHIVE_READ_FORMAT_CAPS_ENCRYPT_METADATA)) == 0)
        return 0;
    return archive_read_has_encrypted_entries(a) == 1;
}

/* The formats this build can detect but cannot decrypt (R27). */
static int format_is_undecryptable(struct archive *a)
{
    int base = archive_format(a) & ARCHIVE_FORMAT_BASE_MASK;

    return base == ARCHIVE_FORMAT_RAR || base == ARCHIVE_FORMAT_RAR_V5 ||
           base == ARCHIVE_FORMAT_7ZIP;
}

static int format_is_zip(struct archive *a)
{
    return (archive_format(a) & ARCHIVE_FORMAT_BASE_MASK) ==
           ARCHIVE_FORMAT_ZIP;
}

static ArchiveResult password_result(int has_passphrase, const char **reason)
{
    if (has_passphrase)
        return fail(reason, ARCHIVE_PASSWORD_WRONG,
                    ARCHIVE_REASON_PASSWORD_WRONG);
    return fail(reason, ARCHIVE_PASSWORD_REQUIRED,
                ARCHIVE_REASON_PASSWORD_REQUIRED);
}

/* An unreadable container or header. */
static ArchiveResult classify_header(struct archive *a, const char **reason)
{
    const char *text = archive_error_string(a);

    /* A format this build cannot decrypt refuses before any wording that
     * might otherwise sound like a promptable password (R27). */
    if (format_is_undecryptable(a) && reports_encryption(a))
        return fail(reason, ARCHIVE_ENCRYPTION_UNSUPPORTED,
                    ARCHIVE_REASON_ENCRYPTION);
    if (mentions_unsupported_encryption(text))
        return fail(reason, ARCHIVE_ENCRYPTION_UNSUPPORTED,
                    ARCHIVE_REASON_ENCRYPTION);
    if (mentions_passphrase_required(text))
        return password_result(0, reason);
    if (mentions_wrong_passphrase(text))
        return password_result(1, reason);
    if (mentions_unsupported(text) || archive_format(a) == 0)
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_UNSUPPORTED);
    return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CORRUPT);
}

/* An entry body that would not come out. */
static ArchiveResult classify_data(struct archive *a,
                                   struct archive_entry *entry,
                                   int has_passphrase, const char **reason)
{
    const char *text = archive_error_string(a);
    int encrypted = entry != NULL && archive_entry_is_encrypted(entry) != 0;

    if (encrypted && format_is_undecryptable(a))
        return fail(reason, ARCHIVE_ENCRYPTION_UNSUPPORTED,
                    ARCHIVE_REASON_ENCRYPTION);
    if (mentions_unsupported_encryption(text))
        return fail(reason, ARCHIVE_ENCRYPTION_UNSUPPORTED,
                    ARCHIVE_REASON_ENCRYPTION);
    if (mentions_passphrase_required(text))
        return password_result(0, reason);
    if (mentions_wrong_passphrase(text))
        return password_result(1, reason);
    if (mentions_unsupported(text))
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_COMPRESSION);
    if (encrypted && mentions(text, "encrypt"))
        return password_result(has_passphrase, reason);
    return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNREADABLE);
}

static int reader_has_passphrase(const ArchiveReader *reader)
{
    return reader != NULL && reader->passphrase != NULL &&
           reader->passphrase[0] != '\0';
}

static la_ssize_t io_read(struct archive *a, void *data, const void **buffer)
{
    ArchiveReader *reader = data;
    size_t got = 0;

    (void)a;
    if (reader == NULL)
        return -1;
    /* A cancelled scan stops the stream at the next block, so a long
     * decompression does not wait for the entry to finish (KTD11). The card
     * path has no callback and is never cancelled. */
    if (reader->cancelled != NULL && reader->cancelled(reader->cancel_ctx))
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
 * lists twice (or reads after a failure) always starts at offset zero. `raw`
 * is the scan-only fallback: it makes a lone gzip/bzip2/zstd stream one entry
 * (R4), while the card keeps its stricter format list. */
static ArchiveResult reader_begin(ArchiveReader *reader, int raw,
                                  struct archive **out, const char **reason)
{
    struct archive *a;

    *out = NULL;
    reader->position = 0;

    a = archive_read_new();
    if (a == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);

    if (archive_read_support_filter_all(a) < ARCHIVE_WARN ||
        archive_read_support_format_all(a) < ARCHIVE_WARN ||
        (raw && archive_read_support_format_raw(a) < ARCHIVE_WARN)) {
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

    /* Set the passphrase before the stream opens (KTD6). An empty string is
     * never handed to libarchive; the caller clears it instead. */
    if (reader_has_passphrase(reader) &&
        archive_read_add_passphrase(a, reader->passphrase) < ARCHIVE_WARN) {
        archive_read_free(a);
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    }

    if (archive_read_open1(a) != ARCHIVE_OK) {
        ArchiveResult result = classify_header(a, reason);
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

/*
 * One header read proves the container is more than bytes libarchive merely
 * tolerates: an empty ZIP ends here with its format recorded, while a damaged
 * header fails with the format already chosen.
 */
static ArchiveResult reader_check(ArchiveReader *reader, int raw,
                                  const char **reason)
{
    struct archive *a = NULL;
    struct archive_entry *entry = NULL;
    ArchiveResult result;
    int rc;

    result = reader_begin(reader, raw, &a, reason);
    if (result != ARCHIVE_OK) {
        if (reader->cancelled != NULL &&
            reader->cancelled(reader->cancel_ctx))
            return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
        return result;
    }

    rc = archive_read_next_header(a, &entry);
    if (reader->cancelled != NULL && reader->cancelled(reader->cancel_ctx)) {
        result = fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
    } else if (rc == ARCHIVE_EOF) {
        if (archive_format(a) == 0)
            result = fail(reason, ARCHIVE_UNSUPPORTED,
                          ARCHIVE_REASON_UNSUPPORTED);
    } else if (rc < ARCHIVE_WARN) {
        result = classify_header(a, reason);
    }

    archive_read_free(a);
    return result;
}

ArchiveResult archive_open(const ArchiveIo *io, ArchiveReader **out,
                           const char **reason)
{
    ArchiveReader *reader;
    ArchiveResult result;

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

    result = reader_check(reader, 0, reason);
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

    result = reader_begin(reader, 0, &a, reason);
    if (result != ARCHIVE_OK)
        return result;

    for (;;) {
        struct archive_entry *entry = NULL;
        int rc = archive_read_next_header(a, &entry);

        if (rc == ARCHIVE_EOF)
            break;
        if (rc < ARCHIVE_WARN) {
            result = classify_header(a, reason);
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
                result = classify_data(a, entry,
                                       reader_has_passphrase(reader), reason);
                break;
            }
        } else {
            char discard[4096];
            for (;;) {
                la_ssize_t got = archive_read_data(a, discard, sizeof(discard));
                if (got == 0)
                    break;
                if (got < 0) {
                    result = classify_data(a, entry,
                                           reader_has_passphrase(reader),
                                           reason);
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

    result = reader_begin(reader, 0, &a, reason);
    if (result != ARCHIVE_OK)
        return result;

    for (int i = 0; i <= index; ++i) {
        int rc = archive_read_next_header(a, &entry);

        if (rc == ARCHIVE_EOF) {
            result = fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_NO_ENTRY);
            goto done;
        }
        if (rc < ARCHIVE_WARN) {
            result = classify_header(a, reason);
            goto done;
        }
        if (i < index) {
            rc = archive_read_data_skip(a);
            if (rc < ARCHIVE_WARN) {
                result = classify_data(a, entry, reader_has_passphrase(reader),
                                       reason);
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
                result = classify_data(a, entry, reader_has_passphrase(reader),
                                       reason);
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
            result = classify_data(a, entry, reader_has_passphrase(reader),
                                   reason);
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

/* --- streaming scan ----------------------------------------------------- */

static void secure_zero(void *ptr, size_t len)
{
    volatile unsigned char *at = ptr;

    if (at == NULL)
        return;
    while (len > 0) {
        *at++ = 0;
        len--;
    }
}

static void scan_close_stream(ArchiveScan *scan)
{
    if (scan->a != NULL) {
        archive_read_free(scan->a);
        scan->a = NULL;
    }
    scan->current = NULL;
    scan->current_valid = 0;
}

static void scan_reset(ArchiveScan *scan)
{
    scan_close_stream(scan);
    scan->started = 0;
    scan->finished = 0;
    scan->read_failed = 0;
    scan->failure_result = ARCHIVE_OK;
    scan->failure_reason = NULL;
    scan->entry_count = 0;
    scan->root_seen = 0;
    scan->root_len = 0;
    scan->root[0] = '\0';
    scan->declared_size = 0;
    scan->single_root = 0;
    scan->encrypted = 0;
}

static void fill_scan_entry(ArchiveStreamEntry *out,
                            struct archive_entry *entry)
{
    const char *name = archive_entry_pathname(entry);
    size_t len = name != NULL ? strlen(name) : 0;
    int type = (int)archive_entry_filetype(entry);
    la_int64_t size = archive_entry_size(entry);

    memset(out, 0, sizeof(*out));
    out->path_len = len;
    copy_name(out->path, sizeof(out->path), name);
    if (archive_entry_hardlink(entry) != NULL || type == AE_IFLNK) {
        out->kind = ARCHIVE_STREAM_LINK;
    } else if (type == AE_IFDIR ||
               (len > 0 && name[len - 1] == '/')) {
        /* Match the card's row rule: a trailing slash is a directory marker
         * even when a malformed header also names a regular file. */
        out->kind = ARCHIVE_STREAM_DIR;
    } else if (type == AE_IFREG) {
        out->kind = ARCHIVE_STREAM_FILE;
    } else {
        out->kind = ARCHIVE_STREAM_OTHER;
    }
    if (out->kind == ARCHIVE_STREAM_FILE && archive_entry_size_is_set(entry) &&
        size >= 0) {
        out->size = (uint64_t)size;
        out->size_known = 1;
    }
    out->encrypted = archive_entry_is_encrypted(entry) != 0;
}

/*
 * R4's collapse condition. A bare regular file is never a directory to
 * collapse; a directory entry, or any path with a separator after the first
 * component, makes the first component a candidate root. The comparison is on
 * the stored bytes; the core applies its case-folded collision rule when it
 * builds the wrapper.
 */
static void scan_update_single_root(ArchiveScan *scan,
                                    const ArchiveStreamEntry *entry)
{
    const char *path = entry->path;
    const char *slash;
    size_t root_len;
    int has_child;

    if (entry->path_len == 0 || entry->path_len >= PATH_MAX_LEN) {
        scan->single_root = 0;
        scan->root_seen = 1;
        return;
    }

    slash = strchr(path, '/');
    has_child = slash != NULL;
    root_len = has_child ? (size_t)(slash - path) : entry->path_len;
    if (root_len == 0 || root_len >= FS_NAME_MAX) {
        scan->single_root = 0;
        scan->root_seen = 1;
        return;
    }

    if (!scan->root_seen) {
        memcpy(scan->root, path, root_len);
        scan->root[root_len] = '\0';
        scan->root_len = root_len;
        scan->root_seen = 1;
        scan->single_root = has_child || entry->kind == ARCHIVE_STREAM_DIR;
        if (!has_child && entry->kind != ARCHIVE_STREAM_DIR)
            scan->single_root = 0;
        return;
    }

    if (root_len != scan->root_len ||
        memcmp(path, scan->root, root_len) != 0) {
        scan->single_root = 0;
        return;
    }
    if (!has_child && entry->kind != ARCHIVE_STREAM_DIR)
        scan->single_root = 0;
}

static void scan_update_totals(ArchiveScan *scan,
                               const ArchiveStreamEntry *entry)
{
    if (scan->entry_count < INT_MAX)
        scan->entry_count++;
    if (entry->encrypted)
        scan->encrypted = 1;
    if (entry->kind == ARCHIVE_STREAM_FILE && entry->size_known) {
        if (entry->size > UINT64_MAX - scan->declared_size)
            scan->declared_size = UINT64_MAX;
        else
            scan->declared_size += entry->size;
    }
    scan_update_single_root(scan, entry);
}

/*
 * A ZIP can resynchronise: reopen the stream and replay the headers already
 * returned. The failed entry's compressed bytes are skipped by the ZIP
 * reader's seek, not inflated, so a corrupt deflate stream does not poison
 * the central directory. A stream-compressed TAR cannot do this; its failure
 * stays terminal.
 */
static ArchiveResult scan_resync(ArchiveScan *scan, const char **reason)
{
    struct archive *a = NULL;
    struct archive_entry *entry = NULL;
    ArchiveResult result;
    int rc;

    if (scan->reader.cancelled != NULL &&
        scan->reader.cancelled(scan->reader.cancel_ctx)) {
        scan->finished = 1;
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
    }
    if (!format_is_zip(scan->a)) {
        scan->finished = 1;
        if (reason != NULL)
            *reason = scan->failure_reason;
        return scan->failure_result;
    }

    scan_close_stream(scan);
    result = reader_begin(&scan->reader, 1, &a, reason);
    if (result != ARCHIVE_OK) {
        scan->finished = 1;
        if (scan->reader.cancelled != NULL &&
            scan->reader.cancelled(scan->reader.cancel_ctx))
            return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
        return result;
    }

    for (int i = 0; i < scan->entry_count; ++i) {
        rc = archive_read_next_header(a, &entry);
        if (scan->reader.cancelled != NULL &&
            scan->reader.cancelled(scan->reader.cancel_ctx)) {
            archive_read_free(a);
            scan->finished = 1;
            return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
        }
        if (rc == ARCHIVE_EOF) {
            archive_read_free(a);
            scan->finished = 1;
            return ARCHIVE_END;
        }
        if (rc < ARCHIVE_WARN) {
            result = classify_header(a, reason);
            archive_read_free(a);
            scan->finished = 1;
            return result;
        }
    }

    scan->a = a;
    scan->read_failed = 0;
    scan->failure_result = ARCHIVE_OK;
    scan->failure_reason = NULL;
    return ARCHIVE_OK;
}

ArchiveResult archive_scan_open(const ArchiveIo *io,
                                int (*cancelled)(void *ctx), void *cancel_ctx,
                                ArchiveScan **out, const char **reason)
{
    ArchiveScan *scan;
    ArchiveResult result;

    if (reason != NULL)
        *reason = NULL;
    if (out == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    *out = NULL;

    if (io == NULL || io->read_at == NULL || io->size == 0)
        return fail(reason, ARCHIVE_UNSUPPORTED, ARCHIVE_REASON_UNSUPPORTED);
    if (cancelled != NULL && cancelled(cancel_ctx))
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);

    scan = calloc(1, sizeof(*scan));
    if (scan == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    scan->reader.io = *io;
    scan->reader.cancelled = cancelled;
    scan->reader.cancel_ctx = cancel_ctx;

    result = reader_check(&scan->reader, 1, reason);
    if (result != ARCHIVE_OK) {
        archive_scan_close(scan);
        return result;
    }

    *out = scan;
    return ARCHIVE_OK;
}

ArchiveResult archive_scan_set_passphrase(ArchiveScan *scan,
                                          const char *passphrase,
                                          const char **reason)
{
    char *copy = NULL;
    size_t len;

    if (reason != NULL)
        *reason = NULL;
    if (scan == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);

    if (passphrase != NULL && passphrase[0] != '\0') {
        len = strlen(passphrase);
        copy = malloc(len + 1);
        if (copy == NULL)
            return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
        memcpy(copy, passphrase, len + 1);
    }

    if (scan->reader.passphrase != NULL) {
        secure_zero(scan->reader.passphrase,
                    strlen(scan->reader.passphrase));
        free(scan->reader.passphrase);
    }
    scan->reader.passphrase = copy;
    scan_reset(scan);
    return ARCHIVE_OK;
}

ArchiveResult archive_scan_next(ArchiveScan *scan, ArchiveStreamEntry *entry,
                                const char **reason)
{
    struct archive_entry *aentry = NULL;
    ArchiveResult result;
    int rc;

    if (reason != NULL)
        *reason = NULL;
    if (scan == NULL || entry == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    memset(entry, 0, sizeof(*entry));

    if (scan->finished)
        return ARCHIVE_END;
    if (scan->reader.cancelled != NULL &&
        scan->reader.cancelled(scan->reader.cancel_ctx)) {
        scan->finished = 1;
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
    }

    if (!scan->started) {
        result = reader_begin(&scan->reader, 1, &scan->a, reason);
        if (result != ARCHIVE_OK) {
            scan->finished = 1;
            if (scan->reader.cancelled != NULL &&
                scan->reader.cancelled(scan->reader.cancel_ctx))
                return fail(reason, ARCHIVE_FAILED,
                            ARCHIVE_REASON_CANCELLED);
            return result;
        }
        scan->started = 1;
    } else if (scan->read_failed) {
        result = scan_resync(scan, reason);
        if (result != ARCHIVE_OK)
            return result;
    }

    rc = archive_read_next_header(scan->a, &aentry);
    if (scan->reader.cancelled != NULL &&
        scan->reader.cancelled(scan->reader.cancel_ctx)) {
        scan->finished = 1;
        scan->current = NULL;
        scan->current_valid = 0;
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
    }
    if (rc == ARCHIVE_EOF) {
        scan->finished = 1;
        scan->current = NULL;
        scan->current_valid = 0;
        return ARCHIVE_END;
    }
    if (rc < ARCHIVE_WARN) {
        result = classify_header(scan->a, reason);
        scan->finished = 1;
        scan->current = NULL;
        scan->current_valid = 0;
        return result;
    }

    fill_scan_entry(entry, aentry);
    scan->current = aentry;
    scan->current_valid = 1;
    scan_update_totals(scan, entry);
    return ARCHIVE_OK;
}

ArchiveResult archive_scan_read(ArchiveScan *scan, void *buf, size_t cap,
                                size_t *got, const char **reason)
{
    ArchiveResult result;
    la_ssize_t n;

    if (reason != NULL)
        *reason = NULL;
    if (got != NULL)
        *got = 0;
    if (scan == NULL || got == NULL || (buf == NULL && cap != 0))
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_UNAVAILABLE);
    if (!scan->current_valid || scan->a == NULL)
        return fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_NO_ENTRY);
    if (cap == 0)
        return ARCHIVE_OK;

    n = archive_read_data(scan->a, buf, cap);
    if (n < 0) {
        if (scan->reader.cancelled != NULL &&
            scan->reader.cancelled(scan->reader.cancel_ctx)) {
            result = fail(reason, ARCHIVE_FAILED, ARCHIVE_REASON_CANCELLED);
        } else {
            result = classify_data(scan->a, scan->current,
                                   reader_has_passphrase(&scan->reader),
                                   reason);
        }
        scan->read_failed = 1;
        scan->current_valid = 0;
        scan->failure_result = result;
        scan->failure_reason = reason != NULL ? *reason : NULL;
        return result;
    }

    *got = (size_t)n;
    return ARCHIVE_OK;
}

void archive_scan_totals(const ArchiveScan *scan, ArchiveScanTotals *out)
{
    if (out == NULL)
        return;
    memset(out, 0, sizeof(*out));
    if (scan == NULL)
        return;
    out->declared_size = scan->declared_size;
    out->entries = scan->entry_count;
    out->single_root = scan->single_root;
    out->encrypted = scan->encrypted;
}

void archive_scan_close(ArchiveScan *scan)
{
    if (scan == NULL)
        return;
    scan_close_stream(scan);
    if (scan->reader.passphrase != NULL) {
        secure_zero(scan->reader.passphrase,
                    strlen(scan->reader.passphrase));
        free(scan->reader.passphrase);
        scan->reader.passphrase = NULL;
    }
    free(scan);
}
