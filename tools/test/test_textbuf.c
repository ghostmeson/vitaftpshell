/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/textbuf.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static TextBufLimits limits(size_t bytes, uint32_t lines, uint32_t units)
{
    TextBufLimits l;
    l.max_bytes = (uint32_t)bytes;
    l.max_lines = lines;
    l.max_line_units = units;
    return l;
}

static TextBuf *open_bytes_with(const TextBufLimits *l, const void *data,
                                size_t len, TextBufResult *result);

static TextBuf *open_bytes(const void *data, size_t len, TextBufResult *result)
{
    TextBufLimits l = limits(TEXTBUF_LOCAL_MAX_BYTES, TEXTBUF_MAX_LINES,
                             TEXTBUF_MAX_LINE_UNITS);
    return open_bytes_with(&l, data, len, result);
}

static TextBuf *open_bytes_with(const TextBufLimits *l, const void *data,
                                size_t len, TextBufResult *result)
{
    TextBuf *buf = textbuf_open_begin(l);
    TextBufResult r;

    if (buf == NULL) {
        if (result != NULL)
            *result = TEXTBUF_ERR_NO_MEMORY;
        return NULL;
    }
    r = textbuf_open_feed(buf, data, len);
    if (r == TEXTBUF_OK)
        r = textbuf_open_finish(buf);
    if (result != NULL)
        *result = r;
    if (r != TEXTBUF_OK) {
        textbuf_free(buf);
        return NULL;
    }
    return buf;
}

static char *serialize_all(const TextBuf *buf, size_t *out_len)
{
    size_t total = textbuf_serialized_size(buf);
    char *out = malloc(total + 1);
    TextBufWriter writer;
    size_t used = 0;

    if (out == NULL)
        return NULL;

    textbuf_serialize_begin(&writer);
    for (;;) {
        char chunk[7];
        size_t got = 0;
        TextBufResult r =
            textbuf_serialize_next(buf, &writer, chunk, sizeof(chunk), &got);
        if (r != TEXTBUF_OK)
            break;
        if (got == 0)
            break;
        memcpy(out + used, chunk, got);
        used += got;
    }
    out[used] = '\0';
    *out_len = used;
    return out;
}

static void check_roundtrip(const char *label, const void *data, size_t len)
{
    TextBufResult r;
    TextBuf *buf = open_bytes(data, len, &r);
    size_t got_len = 0;
    char *got;

    if (r != TEXTBUF_OK)
        fprintf(stderr, "%s: open failed: %s\n", label,
                textbuf_result_reason(r));
    CHECK(r == TEXTBUF_OK);
    if (buf == NULL)
        return;

    got = serialize_all(buf, &got_len);
    CHECK(got != NULL);
    if (got != NULL) {
        if (got_len != len || memcmp(got, data, len) != 0)
            fprintf(stderr, "%s: roundtrip mismatch (%zu vs %zu)\n", label,
                    got_len, len);
        CHECK(got_len == len);
        CHECK(memcmp(got, data, len) == 0);
    }
    free(got);
    textbuf_free(buf);
}

static void test_open_roundtrips(void)
{
    TextBufResult r;
    TextBuf *buf;

    check_roundtrip("empty", "", 0);
    check_roundtrip("lf", "a\nb\n", 4);
    check_roundtrip("crlf", "a\r\nb\r\n", 6);
    check_roundtrip("cr", "a\rb\r", 4);
    check_roundtrip("mixed", "a\nb\r\nc\rd", 8);
    check_roundtrip("no-final", "a\nb", 3);
    check_roundtrip("blank-lines", "a\n\nb\n", 5);
    check_roundtrip("just-newline", "\n", 1);

    buf = open_bytes("a\nb\n", 4, &r);
    CHECK(r == TEXTBUF_OK);
    CHECK(buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_line_count(buf) == 2);
        CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "a") == 0);
        CHECK(strcmp(textbuf_line_text(buf, 1, NULL), "b") == 0);
        CHECK(textbuf_line_terminator(buf, 0) == TEXTBUF_TERM_LF);
        CHECK(textbuf_line_terminator(buf, 1) == TEXTBUF_TERM_LF);
        CHECK(textbuf_final_newline(buf) == 1);
        CHECK(textbuf_dominant_terminator(buf) == TEXTBUF_TERM_LF);
        CHECK(textbuf_dirty(buf) == 0);
        textbuf_free(buf);
    }

    buf = open_bytes("", 0, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_line_count(buf) == 1);
        CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "") == 0);
        CHECK(textbuf_line_terminator(buf, 0) == TEXTBUF_TERM_NONE);
        CHECK(textbuf_serialized_size(buf) == 0);
        textbuf_free(buf);
    }
}

static void test_bom_and_tabs(void)
{
    static const char bom[] = "\xEF\xBB\xBF" "a\tb\r\n";
    TextBufResult r;
    TextBuf *buf = open_bytes(bom, sizeof(bom) - 1, &r);
    size_t got = 0;
    char *out;

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_bom(buf) == 1);
    CHECK(textbuf_line_count(buf) == 1);
    CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "a\tb") == 0);
    out = serialize_all(buf, &got);
    CHECK(out != NULL);
    if (out != NULL) {
        CHECK(got == sizeof(bom) - 1);
        CHECK(memcmp(out, bom, got) == 0);
    }
    free(out);
    textbuf_free(buf);
}

static void test_open_refusals(void)
{
    TextBufResult r;
    TextBuf *buf;
    static const char nul[] = "a\0b";
    static const char overlong[] = "\xC0\xAF";
    static const char surrogate[] = "\xED\xA0\x80";
    static const char too_high[] = "\xF4\x90\x80\x80";
    static const char truncated[] = "\xE2\x82";
    static const char bad_cont[] = "\xE2\x28\xA1";
    TextBufLimits tight = limits(4, 4, 2048);

    buf = open_bytes(nul, sizeof(nul) - 1, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_NOT_TEXT);
    buf = open_bytes(overlong, 2, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_NOT_TEXT);
    buf = open_bytes(surrogate, 3, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_NOT_TEXT);
    buf = open_bytes(too_high, 4, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_NOT_TEXT);
    buf = open_bytes(truncated, 2, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_NOT_TEXT);
    buf = open_bytes(bad_cont, 3, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_NOT_TEXT);

    buf = open_bytes_with(&tight, "abcde", 5, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_TOO_LARGE);

    {
        TextBufLimits lines = limits(64, 2, 2048);
        buf = open_bytes_with(&lines, "a\nb\nc", 5, &r);
        CHECK(buf == NULL && r == TEXTBUF_ERR_TOO_MANY_LINES);
    }
}

static void test_limits_and_overlong(void)
{
    TextBufResult r;
    TextBuf *buf;
    TextBufLimits units = limits(8192, 8, 4);
    static const char cjk[] = "caf\xC3\xA9"; /* four UTF-16 units */

    buf = open_bytes_with(&units, cjk, sizeof(cjk) - 1, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_line_overlong(buf, 0) == 0);
        textbuf_free(buf);
    }

    {
        /* Five ASCII characters are over the four-unit line cap. */
        TextBufLimits line5 = limits(64, 8, 4);
        buf = open_bytes_with(&line5, "abcde", 5, &r);
        CHECK(r == TEXTBUF_OK && buf != NULL);
        if (buf != NULL) {
            CHECK(textbuf_line_overlong(buf, 0) == 1);
            textbuf_free(buf);
        }
    }

    {
        /* Supplementary characters count as two UTF-16 units each. */
        static const char emoji[] = "\xF0\x9F\x98\x80\xF0\x9F\x98\x80"
                                    "\xF0\x9F\x98\x80";
        TextBufLimits five = limits(64, 8, 6);
        buf = open_bytes_with(&five, emoji, sizeof(emoji) - 1, &r);
        CHECK(r == TEXTBUF_OK && buf != NULL);
        if (buf != NULL) {
            CHECK(textbuf_line_overlong(buf, 0) == 0);
            textbuf_free(buf);
        }
    }
}

static void test_edit_split(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("one\r\ntwo\r\nthree\r\n", 17, &r);

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(!textbuf_dirty(buf));
    CHECK(textbuf_edit_line(buf, 0, "a\nb", 3) == TEXTBUF_OK);
    CHECK(textbuf_line_count(buf) == 4);
    CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "a") == 0);
    CHECK(strcmp(textbuf_line_text(buf, 1, NULL), "b") == 0);
    CHECK(strcmp(textbuf_line_text(buf, 2, NULL), "two") == 0);
    CHECK(textbuf_line_terminator(buf, 0) == TEXTBUF_TERM_CRLF);
    CHECK(textbuf_line_terminator(buf, 1) == TEXTBUF_TERM_CRLF);
    CHECK(textbuf_line_terminator(buf, 2) == TEXTBUF_TERM_CRLF);
    CHECK(textbuf_cursor_line(buf) == 0);
    CHECK(textbuf_cursor_column(buf) == 0);
    CHECK(textbuf_dirty(buf) == 1);

    /* An edit to the same bytes leaves the buffer clean. */
    textbuf_mark_saved(buf);
    CHECK(!textbuf_dirty(buf));
    CHECK(textbuf_edit_line(buf, 2, "two", 3) == TEXTBUF_OK);
    CHECK(!textbuf_dirty(buf));

    /* A save captures the generation when it starts; an edit after that
     * stays dirty even though the save completes (R30). */
    {
        uint32_t captured = textbuf_generation(buf);
        CHECK(textbuf_edit_line(buf, 2, "changed", 7) == TEXTBUF_OK);
        textbuf_mark_saved_at(buf, captured);
        CHECK(textbuf_dirty(buf) == 1);
        /* Marking the current generation is what a clean save does. */
        textbuf_mark_saved_at(buf, textbuf_generation(buf));
        CHECK(!textbuf_dirty(buf));
    }

    /* A CR-only input splits on CR and keeps CR terminators. */
    textbuf_free(buf);
    buf = open_bytes("a\rb\rc", 5, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_line_count(buf) == 3);
        CHECK(textbuf_edit_line(buf, 1, "x\ry", 3) == TEXTBUF_OK);
        CHECK(textbuf_line_count(buf) == 4);
        CHECK(textbuf_line_terminator(buf, 1) == TEXTBUF_TERM_CR);
        CHECK(textbuf_line_terminator(buf, 2) == TEXTBUF_TERM_CR);
        textbuf_free(buf);
    }
}

/* R4/KTD7: the horizontal pan is measured on the longest line and clamped to
 * its byte length, so it cannot scroll past the text and can always come
 * back. */
static void test_pan(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("ABCDEFGH\nshort\n", 15, &r);

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_pan(buf, 0, 4, 1) == 4);
    CHECK(textbuf_pan(buf, 4, 4, 1) == 8);
    /* The longest line is 8 bytes; a huge step stops at its end. */
    CHECK(textbuf_pan(buf, 8, 100000, 1) == 8);
    CHECK(textbuf_pan(buf, 8, 4, -1) == 4);
    CHECK(textbuf_pan(buf, 4, 100000, -1) == 0);
    CHECK(textbuf_pan(buf, 0, 4, -1) == 0);
    /* A stale offset past the longest line is pulled back in. */
    CHECK(textbuf_pan(buf, 9999, 1, -1) == 7);
    textbuf_free(buf);

    /* A tab is four columns; a UTF-8 code point is one. */
    buf = open_bytes("\tabc\n", 5, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_pan(buf, 0, 1, 1) == 1);
        CHECK(textbuf_pan(buf, 1, 1, -1) == 0);
        CHECK(textbuf_pan(buf, 0, 4, 1) == 1);
        textbuf_free(buf);
    }
    buf = open_bytes("\xc3\xa9x\n", 4, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_pan(buf, 0, 1, 1) == 2);
        CHECK(textbuf_pan(buf, 2, 1, 1) == 3);
        CHECK(textbuf_pan(buf, 3, 1, -1) == 2);
        CHECK(textbuf_pan(buf, 2, 1, -1) == 0);
        textbuf_free(buf);
    }
}

/* R30 defence: a writer that outlived a shrinking edit stops at the end of
 * the line list instead of indexing past it. */
static void test_serialize_shrunk(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("one\ntwo\nthree\nfour\n", 19, &r);
    TextBufWriter writer;
    char chunk[8];
    size_t got = 0;

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    textbuf_serialize_begin(&writer);
    CHECK(textbuf_serialize_next(buf, &writer, chunk, sizeof(chunk), &got) ==
          TEXTBUF_OK);
    CHECK(got > 0);
    /* Advance the writer to the last line, then shrink the buffer under it. */
    while (textbuf_serialize_next(buf, &writer, chunk, sizeof(chunk), &got) ==
               TEXTBUF_OK &&
           got > 0) {
        if (writer.line >= 3)
            break;
    }
    CHECK(writer.line >= 3);
    while (textbuf_line_count(buf) > 1)
        CHECK(textbuf_delete_line(buf, textbuf_line_count(buf) - 1) ==
              TEXTBUF_OK);
    CHECK(textbuf_serialize_next(buf, &writer, chunk, sizeof(chunk), &got) ==
          TEXTBUF_OK);
    CHECK(got == 0);

    textbuf_free(buf);
}

static void test_insert_delete(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("a\nb", 3, &r);

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_insert_line(buf, 1) == TEXTBUF_OK);
    CHECK(textbuf_line_count(buf) == 3);
    CHECK(strcmp(textbuf_line_text(buf, 1, NULL), "") == 0);
    CHECK(textbuf_cursor_line(buf) == 1);
    CHECK(textbuf_line_terminator(buf, 0) == TEXTBUF_TERM_LF);
    CHECK(textbuf_line_terminator(buf, 1) == TEXTBUF_TERM_LF);
    CHECK(textbuf_line_terminator(buf, 2) == TEXTBUF_TERM_NONE);

    CHECK(textbuf_delete_line(buf, 1) == TEXTBUF_OK);
    CHECK(textbuf_line_count(buf) == 2);
    textbuf_free(buf);

    buf = open_bytes("only", 4, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_delete_line(buf, 0) == TEXTBUF_OK);
        CHECK(textbuf_line_count(buf) == 1);
        CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "") == 0);
        CHECK(textbuf_cursor_line(buf) == 0);
        textbuf_free(buf);
    }

    /* Insert after the last line of a file with no final newline: the old
     * last line gains the dominant terminator so the new line can exist. */
    buf = open_bytes("a\nb", 3, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_insert_line(buf, 2) == TEXTBUF_OK);
        CHECK(textbuf_line_terminator(buf, 1) == TEXTBUF_TERM_LF);
        CHECK(textbuf_line_terminator(buf, 2) == TEXTBUF_TERM_NONE);
        textbuf_free(buf);
    }
}

static void test_find(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("Kernel\nkernel\nKERNEL\n", 21, &r);
    TextBufPos pos;

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_find(buf, "kernel", 0, &pos) == TEXTBUF_OK);
    CHECK(pos.line == 0 && pos.column == 0);
    textbuf_cursor_set(buf, 0, 1);
    CHECK(textbuf_find(buf, "kernel", 0, &pos) == TEXTBUF_OK);
    CHECK(pos.line == 1 && pos.column == 0);
    textbuf_cursor_set(buf, 1, 1);
    CHECK(textbuf_find(buf, "kernel", 0, &pos) == TEXTBUF_OK);
    CHECK(pos.line == 2 && pos.column == 0);
    textbuf_cursor_set(buf, 0, 0);
    CHECK(textbuf_find(buf, "kernel", 1, &pos) == TEXTBUF_OK);
    CHECK(pos.line == 1 && pos.column == 0);
    CHECK(textbuf_find(buf, "nope", 0, &pos) == TEXTBUF_ERR_NOT_FOUND);
    CHECK(textbuf_find(buf, "", 0, &pos) == TEXTBUF_ERR_NOT_FOUND);

    /* A moved cursor resets the stored column. */
    textbuf_cursor_set(buf, 2, 0);
    CHECK(textbuf_cursor_line(buf) == 2);
    CHECK(textbuf_cursor_column(buf) == 0);
    CHECK(textbuf_find(buf, "Kernel", 0, &pos) == TEXTBUF_OK);
    CHECK(pos.line == 2 && pos.column == 0);

    /* No wrap: after the last match the search reports NOT FOUND. */
    textbuf_cursor_set(buf, 2, 0);
    CHECK(textbuf_find(buf, "Kernel", 0, &pos) == TEXTBUF_OK);
    CHECK(pos.line == 2 && pos.column == 0);
    textbuf_cursor_set(buf, 2, 1);
    CHECK(textbuf_find(buf, "Kernel", 0, &pos) == TEXTBUF_ERR_NOT_FOUND);
    textbuf_free(buf);
}

static void test_line_matches(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("aXaXa\n", 6, &r);
    TextBufMatch matches[8];

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_line_matches(buf, 0, "a", 0, matches, 8) == 3);
    CHECK(matches[0].start == 0 && matches[0].end == 1);
    CHECK(matches[1].start == 2 && matches[1].end == 3);
    CHECK(matches[2].start == 4 && matches[2].end == 5);
    CHECK(textbuf_line_matches(buf, 0, "", 0, matches, 8) == 0);
    textbuf_free(buf);
}

static void test_replace(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("foo foo\nbar foo\n", 16, &r);
    uint32_t count = 0;

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_replace_current(buf, "foo", 0, "baz", &count) == TEXTBUF_OK);
    CHECK(count == 1);
    CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "baz foo") == 0);
    CHECK(textbuf_cursor_line(buf) == 0);
    CHECK(textbuf_cursor_column(buf) == 4);
    CHECK(textbuf_dirty(buf) == 1);

    CHECK(textbuf_replace_current(buf, "foo", 0, "baz", &count) == TEXTBUF_OK);
    CHECK(count == 1);
    CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "baz baz") == 0);
    CHECK(textbuf_replace_current(buf, "foo", 0, "baz", &count) == TEXTBUF_OK);
    CHECK(count == 1);
    CHECK(strcmp(textbuf_line_text(buf, 1, NULL), "bar baz") == 0);

    textbuf_free(buf);
    buf = open_bytes("a-a-a\n", 6, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_replace_all(buf, "a", 0, "b", &count) == TEXTBUF_OK);
        CHECK(count == 3);
        CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "b-b-b") == 0);
        CHECK(textbuf_replace_all(buf, "", 0, "x", &count) ==
              TEXTBUF_ERR_NOT_FOUND);
        textbuf_free(buf);
    }

    /* A replacement identical to the term changes no bytes, so it stays
     * clean but still reports the match it replaced. */
    buf = open_bytes("same\n", 5, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_replace_all(buf, "same", 0, "same", &count) ==
              TEXTBUF_OK);
        CHECK(count == 1);
        CHECK(textbuf_dirty(buf) == 0);
        textbuf_free(buf);
    }
}

static void test_checkpoint_and_revert(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("one\ntwo\n", 8, &r);
    size_t checkpoint_len = 0;
    const unsigned char *checkpoint;

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    checkpoint = textbuf_checkpoint(buf, &checkpoint_len);
    CHECK(checkpoint != NULL && checkpoint_len == 8);
    CHECK(memcmp(checkpoint, "one\ntwo\n", 8) == 0);

    CHECK(textbuf_edit_line(buf, 0, "changed", 7) == TEXTBUF_OK);
    CHECK(textbuf_dirty(buf) == 1);
    CHECK(textbuf_prepare_save(buf) == TEXTBUF_OK);
    CHECK(textbuf_checkpoint_commit(buf) == TEXTBUF_OK);
    textbuf_mark_saved(buf);
    CHECK(textbuf_dirty(buf) == 0);

    checkpoint = textbuf_checkpoint(buf, &checkpoint_len);
    CHECK(checkpoint_len == 12);
    CHECK(memcmp(checkpoint, "changed\ntwo\n", 12) == 0);

    CHECK(textbuf_edit_line(buf, 1, "later", 5) == TEXTBUF_OK);
    CHECK(textbuf_revert(buf) == TEXTBUF_OK);
    CHECK(textbuf_dirty(buf) == 0);
    CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "changed") == 0);
    CHECK(strcmp(textbuf_line_text(buf, 1, NULL), "two") == 0);

    /* Revert before the first save returns to the opened bytes. */
    textbuf_free(buf);
    buf = open_bytes("open\n", 5, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_edit_line(buf, 0, "edited", 6) == TEXTBUF_OK);
        CHECK(textbuf_revert(buf) == TEXTBUF_OK);
        CHECK(strcmp(textbuf_line_text(buf, 0, NULL), "open") == 0);
        CHECK(textbuf_dirty(buf) == 0);
        textbuf_free(buf);
    }
}

static void test_current_line_and_slice(void)
{
    TextBufResult r;
    TextBuf *buf = open_bytes("abcdef\n", 7, &r);
    char text[8];
    size_t len = 0;

    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf == NULL)
        return;

    CHECK(textbuf_current_line(buf, text, sizeof(text), &len) == TEXTBUF_OK);
    CHECK(len == 6);
    CHECK(strcmp(text, "abcdef") == 0);
    CHECK(textbuf_current_line(buf, text, 4, &len) ==
          TEXTBUF_ERR_LINE_TOO_LONG);
    CHECK(textbuf_line_slice(buf, 0, 2, text, sizeof(text), &len) ==
          TEXTBUF_OK);
    CHECK(len == 4);
    CHECK(strcmp(text, "cdef") == 0);
    textbuf_free(buf);
}

static void test_caps_at_the_defaults(void)
{
    TextBufResult r;
    TextBuf *buf;
    size_t big = TEXTBUF_LOCAL_MAX_BYTES;
    char *data = malloc(big + 1);

    CHECK(data != NULL);
    if (data == NULL)
        return;
    memset(data, 'a', big);

    buf = open_bytes(data, big, &r);
    CHECK(r == TEXTBUF_OK && buf != NULL);
    if (buf != NULL) {
        CHECK(textbuf_line_overlong(buf, 0) == 1);
        CHECK(textbuf_serialized_size(buf) == big);
        textbuf_free(buf);
    }

    buf = open_bytes(data, big + 1, &r);
    CHECK(buf == NULL && r == TEXTBUF_ERR_TOO_LARGE);
    free(data);
}

int main(void)
{
    test_open_roundtrips();
    test_bom_and_tabs();
    test_open_refusals();
    test_limits_and_overlong();
    test_edit_split();
    test_pan();
    test_serialize_shrunk();
    test_insert_delete();
    test_find();
    test_line_matches();
    test_replace();
    test_checkpoint_and_revert();
    test_current_line_and_slice();
    test_caps_at_the_defaults();

    if (s_failures != 0) {
        fprintf(stderr, "%d textbuf check(s) failed\n", s_failures);
        return 1;
    }
    printf("test_textbuf: OK\n");
    return 0;
}
