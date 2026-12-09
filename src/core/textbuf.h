/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_TEXTBUF_H
#define VFTP_CORE_TEXTBUF_H

#include <stddef.h>
#include <stdint.h>

#include "platform/ime.h"

/*
 * The editor's line-list document (R6-R11, R13-R16, R34-R36; KTD1, KTD3).
 *
 * The buffer owns one line list and one byte-exact checkpoint of the last
 * saved bytes. It never touches the filesystem or the UI: the caller streams
 * bytes in at open, streams the buffer out at save, and commits the checkpoint
 * only after the target write is confirmed. That keeps the whole document
 * host-testable and keeps a failed save byte-identical to the last one.
 */

#define TEXTBUF_LOCAL_MAX_BYTES (16u * 1024u * 1024u)
#define TEXTBUF_REMOTE_MAX_BYTES (5u * 1024u * 1024u)
#define TEXTBUF_MAX_LINES 65536u
/* The system text-entry dialog's 2,048 UTF-16 units (R7, KTD5). The carrier
 * comes from the IME port so the two bounds cannot drift. */
#define TEXTBUF_MAX_LINE_UNITS ((IME_TEXT_MAX - 1u) / 3u)
#define TEXTBUF_IME_MAX IME_TEXT_MAX
/* The visible line's match spans; a bounded window record. */
#define TEXTBUF_MATCH_MAX 64

typedef enum {
    TEXTBUF_OK = 0,
    TEXTBUF_ERR_NULL,
    TEXTBUF_ERR_NO_MEMORY,
    TEXTBUF_ERR_TOO_LARGE,
    TEXTBUF_ERR_TOO_MANY_LINES,
    TEXTBUF_ERR_NOT_TEXT,
    TEXTBUF_ERR_NOT_FOUND,
    TEXTBUF_ERR_LINE_TOO_LONG
} TextBufResult;

typedef enum {
    TEXTBUF_TERM_NONE = 0,
    TEXTBUF_TERM_LF,
    TEXTBUF_TERM_CRLF,
    TEXTBUF_TERM_CR
} TextBufTerminator;

typedef struct {
    uint32_t max_bytes;
    uint32_t max_lines;
    uint32_t max_line_units;
} TextBufLimits;

typedef struct TextBuf TextBuf;

typedef struct {
    uint32_t start;
    uint32_t end;
} TextBufMatch;

typedef struct {
    uint32_t line;
    uint32_t column;
} TextBufPos;

/* One streaming serialization cursor. The line index and byte offset are
 * policy state, not a file handle. */
typedef struct {
    uint32_t line;
    uint32_t offset;
    uint8_t phase; /* BOM, text, terminator, done */
} TextBufWriter;

/* Local or remote defaults. Null keeps the local limits. */
void textbuf_limits_default(TextBufLimits *out, int remote);

/* Streaming open: begin allocates, feed appends bytes, finish parses. On a
 * finish failure the caller frees the buffer; no partial document escapes. */
TextBuf *textbuf_open_begin(const TextBufLimits *limits);
TextBufResult textbuf_open_feed(TextBuf *buf, const void *data, size_t len);
TextBufResult textbuf_open_finish(TextBuf *buf);
void textbuf_free(TextBuf *buf);

uint32_t textbuf_line_count(const TextBuf *buf);
const char *textbuf_line_text(const TextBuf *buf, uint32_t line, size_t *len);
TextBufTerminator textbuf_line_terminator(const TextBuf *buf, uint32_t line);
int textbuf_line_overlong(const TextBuf *buf, uint32_t line);
int textbuf_bom(const TextBuf *buf);
int textbuf_final_newline(const TextBuf *buf);
TextBufTerminator textbuf_dominant_terminator(const TextBuf *buf);

uint32_t textbuf_cursor_line(const TextBuf *buf);
uint32_t textbuf_cursor_column(const TextBuf *buf);
/* A line move resets the stored column to zero (R13, KTD9). */
TextBufResult textbuf_cursor_set(TextBuf *buf, uint32_t line,
                                 uint32_t column);

/* The edit counter and the save baseline. A save captures the counter when it
 * starts and marks that value saved at the terminal, so an edit that lands
 * while the save is in flight stays dirty (R30). */
uint32_t textbuf_generation(const TextBuf *buf);

/* R4/KTD7: one horizontal pan of `columns` display columns over the longest
 * line, clamped to its byte length. A tab is four columns and a UTF-8
 * continuation byte adds none. `direction` < 0 moves left. */
uint32_t textbuf_pan(const TextBuf *buf, uint32_t offset, uint32_t columns,
                     int direction);
int textbuf_dirty(const TextBuf *buf);
void textbuf_mark_saved_at(TextBuf *buf, uint32_t generation);

/* Replace one line; embedded newlines split it. A byte-identical edit does
 * not advance the generation. */
TextBufResult textbuf_edit_line(TextBuf *buf, uint32_t line, const char *text,
                                size_t len);
/* Insert one empty line at index 0..count; the cursor moves to it. */
TextBufResult textbuf_insert_line(TextBuf *buf, uint32_t at);
/* Remove one line; the only line is cleared instead. */
TextBufResult textbuf_delete_line(TextBuf *buf, uint32_t line);

/* Literal find from the cursor, no wrap; success moves the cursor to the
 * match. An empty term is NOT_FOUND. */
TextBufResult textbuf_find(TextBuf *buf, const char *term, int match_case,
                           TextBufPos *out);
/* Replace the current match, then advance to the next one. */
TextBufResult textbuf_replace_current(TextBuf *buf, const char *term,
                                      int match_case, const char *replacement,
                                      uint32_t *count);
/* Replace every non-overlapping match in every line. */
TextBufResult textbuf_replace_all(TextBuf *buf, const char *term,
                                  int match_case, const char *replacement,
                                  uint32_t *count);

/* Non-overlapping match spans for one visible line, in byte offsets. */
int textbuf_line_matches(const TextBuf *buf, uint32_t line, const char *term,
                         int match_case, TextBufMatch *out, int max);

/* A bounded horizontal slice, NUL-terminated. */
TextBufResult textbuf_line_slice(const TextBuf *buf, uint32_t line,
                                 uint32_t start, char *out, size_t cap,
                                 size_t *out_len);
/* The full current line only when it fits the IME carrier. */
TextBufResult textbuf_current_line(const TextBuf *buf, char *out, size_t cap,
                                   size_t *out_len);

/* The last saved bytes, for the backup copy (KTD4). */
const unsigned char *textbuf_checkpoint(const TextBuf *buf, size_t *len);

/* Save preflight: limits and checkpoint capacity, before the target write. */
TextBufResult textbuf_prepare_save(TextBuf *buf);
size_t textbuf_serialized_size(const TextBuf *buf);
void textbuf_serialize_begin(TextBufWriter *writer);
/* Yields up to cap bytes; zero bytes written means the document is done. */
TextBufResult textbuf_serialize_next(const TextBuf *buf, TextBufWriter *writer,
                                     char *out, size_t cap, size_t *out_len);
/* Replace the checkpoint with the current buffer after a confirmed write. */
TextBufResult textbuf_checkpoint_commit(TextBuf *buf);
void textbuf_mark_saved(TextBuf *buf);

/* Rebuild the line list from the checkpoint; a failure leaves it unchanged. */
TextBufResult textbuf_revert(TextBuf *buf);

/* The mapped reason the UI draws, e.g. "FILE TOO LARGE". */
const char *textbuf_result_reason(TextBufResult result);

#endif
