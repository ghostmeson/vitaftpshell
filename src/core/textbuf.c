/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/textbuf.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/*
 * Line-list document. Each line keeps its own text and terminator so a save is
 * byte-exact even for a mixed LF/CRLF/CR file, and the checkpoint keeps the
 * last saved bytes so REVERT never depends on the current line list.
 */

#define TEXTBUF_ARRAY_INIT 16u

typedef struct {
    char *text;
    uint32_t len;
    uint32_t cap;
    uint8_t term;
    uint8_t overlong;
} TextBufLine;

struct TextBuf {
    TextBufLimits limits;
    TextBufLine *lines;
    uint32_t count;
    uint32_t cap;

    unsigned char *checkpoint;
    size_t checkpoint_len;
    size_t checkpoint_cap;

    uint32_t cursor_line;
    uint32_t cursor_column;
    uint32_t generation;
    uint32_t saved_generation;

    uint8_t bom;
    uint8_t final_newline;
    uint8_t dominant;
    uint8_t opening;
};

void textbuf_limits_default(TextBufLimits *out, int remote)
{
    if (out == NULL)
        return;
    out->max_bytes = remote ? TEXTBUF_REMOTE_MAX_BYTES : TEXTBUF_LOCAL_MAX_BYTES;
    out->max_lines = TEXTBUF_MAX_LINES;
    out->max_line_units = TEXTBUF_MAX_LINE_UNITS;
}

static void line_free(TextBufLine *line)
{
    if (line == NULL)
        return;
    free(line->text);
    memset(line, 0, sizeof(*line));
}

static TextBufResult line_reserve(TextBufLine *line, uint32_t need)
{
    uint32_t next;
    char *grown;

    if (need <= line->cap)
        return TEXTBUF_OK;

    if (line->cap == 0) {
        next = need;
    } else {
        next = line->cap;
        while (next < need) {
            if (next > UINT32_MAX / 2u) {
                next = need;
                break;
            }
            next *= 2u;
        }
    }

    grown = realloc(line->text, (size_t)next);
    if (grown == NULL)
        return TEXTBUF_ERR_NO_MEMORY;
    line->text = grown;
    line->cap = next;
    return TEXTBUF_OK;
}

static TextBufResult line_set(TextBufLine *line, const char *text, size_t len,
                              uint32_t units, uint32_t max_units)
{
    TextBufResult r;

    if (len >= UINT32_MAX)
        return TEXTBUF_ERR_TOO_LARGE;

    r = line_reserve(line, (uint32_t)len + 1u);
    if (r != TEXTBUF_OK)
        return r;

    if (len > 0)
        memcpy(line->text, text, len);
    line->text[len] = '\0';
    line->len = (uint32_t)len;
    line->overlong = units > max_units ? 1u : 0u;
    return TEXTBUF_OK;
}

static TextBufResult lines_reserve(TextBuf *buf, uint32_t need)
{
    uint32_t next;
    TextBufLine *grown;

    if (need <= buf->cap)
        return TEXTBUF_OK;
    if (need > buf->limits.max_lines)
        return TEXTBUF_ERR_TOO_MANY_LINES;

    next = buf->cap == 0 ? TEXTBUF_ARRAY_INIT : buf->cap;
    while (next < need) {
        if (next > UINT32_MAX / 2u) {
            next = need;
            break;
        }
        next *= 2u;
    }
    if (next > buf->limits.max_lines)
        next = buf->limits.max_lines;

    grown = realloc(buf->lines, (size_t)next * sizeof(*grown));
    if (grown == NULL)
        return TEXTBUF_ERR_NO_MEMORY;
    memset(&grown[buf->cap], 0, (size_t)(next - buf->cap) * sizeof(*grown));
    buf->lines = grown;
    buf->cap = next;
    return TEXTBUF_OK;
}

/* Strict full-buffer UTF-8, including the no-NUL rule (R6). */
static int utf8_valid(const unsigned char *data, size_t len)
{
    size_t i = 0;

    while (i < len) {
        unsigned char c = data[i];

        if (c == 0x00)
            return 0;
        if (c < 0x80) {
            i++;
            continue;
        }
        if (c >= 0xC2 && c <= 0xDF) {
            if (i + 1u >= len || (data[i + 1] & 0xC0) != 0x80)
                return 0;
            i += 2;
            continue;
        }
        if (c >= 0xE0 && c <= 0xEF) {
            if (i + 2u >= len || (data[i + 1] & 0xC0) != 0x80 ||
                (data[i + 2] & 0xC0) != 0x80)
                return 0;
            if (c == 0xE0 && data[i + 1] < 0xA0)
                return 0;
            if (c == 0xED && data[i + 1] >= 0xA0)
                return 0;
            i += 3;
            continue;
        }
        if (c >= 0xF0 && c <= 0xF4) {
            if (i + 3u >= len || (data[i + 1] & 0xC0) != 0x80 ||
                (data[i + 2] & 0xC0) != 0x80 ||
                (data[i + 3] & 0xC0) != 0x80)
                return 0;
            if (c == 0xF0 && data[i + 1] < 0x90)
                return 0;
            if (c == 0xF4 && data[i + 1] >= 0x90)
                return 0;
            i += 4;
            continue;
        }
        return 0;
    }
    return 1;
}

static uint32_t utf8_units(const char *text, size_t len)
{
    size_t i = 0;
    uint32_t units = 0;

    while (i < len) {
        unsigned char c = (unsigned char)text[i];
        if (c < 0x80) {
            units += 1;
            i++;
        } else if ((c & 0xE0) == 0xC0) {
            units += 1;
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            units += 1;
            i += 3;
        } else {
            units += 2;
            i += 4;
        }
    }
    return units;
}

static size_t term_len(uint8_t term)
{
    switch (term) {
    case TEXTBUF_TERM_LF:
    case TEXTBUF_TERM_CR:
        return 1;
    case TEXTBUF_TERM_CRLF:
        return 2;
    default:
        return 0;
    }
}

static TextBufTerminator dominant_for(const unsigned char *data, size_t len)
{
    uint32_t lf = 0;
    uint32_t crlf = 0;
    uint32_t cr = 0;
    size_t i;

    for (i = 0; i < len; i++) {
        if (data[i] == '\n') {
            lf++;
        } else if (data[i] == '\r') {
            if (i + 1u < len && data[i + 1] == '\n') {
                crlf++;
                i++;
            } else {
                cr++;
            }
        }
    }

    /* Ties keep LF, the most portable terminator. */
    if (crlf > lf && crlf > cr)
        return TEXTBUF_TERM_CRLF;
    if (cr > lf && cr > crlf)
        return TEXTBUF_TERM_CR;
    return TEXTBUF_TERM_LF;
}

/*
 * Parse a complete byte stream into a fresh line list. The caller owns the
 * result on success; on failure nothing is returned.
 */
static TextBufResult parse_document(const TextBufLimits *limits,
                                    const unsigned char *data, size_t len,
                                    TextBufLine **out_lines,
                                    uint32_t *out_count, int *out_bom,
                                    int *out_final,
                                    TextBufTerminator *out_dominant)
{
    TextBufLine *lines = NULL;
    uint32_t count = 0;
    uint32_t cap = 0;
    int bom = 0;
    int final_newline = 0;
    TextBufTerminator dominant;
    size_t pos = 0;
    TextBufResult r = TEXTBUF_OK;

    if (len >= 3u && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        bom = 1;
        data += 3;
        len -= 3;
    }

    if (!utf8_valid(data, len))
        return TEXTBUF_ERR_NOT_TEXT;

    dominant = dominant_for(data, len);

    if (len == 0) {
        TextBufLine *line;
        if (cap == 0) {
            cap = TEXTBUF_ARRAY_INIT;
            lines = calloc(cap, sizeof(*lines));
            if (lines == NULL)
                return TEXTBUF_ERR_NO_MEMORY;
        }
        line = &lines[0];
        r = line_set(line, "", 0, 0, limits->max_line_units);
        if (r != TEXTBUF_OK) {
            free(lines);
            return r;
        }
        count = 1;
    } else {
        while (pos < len) {
            size_t start = pos;
            uint8_t term = TEXTBUF_TERM_NONE;

            while (pos < len && data[pos] != '\n' && data[pos] != '\r')
                pos++;

            if (pos < len) {
                if (data[pos] == '\n') {
                    term = TEXTBUF_TERM_LF;
                    pos++;
                } else if (pos + 1u < len && data[pos + 1] == '\n') {
                    term = TEXTBUF_TERM_CRLF;
                    pos += 2;
                } else {
                    term = TEXTBUF_TERM_CR;
                    pos++;
                }
            }

            if (count >= limits->max_lines) {
                r = TEXTBUF_ERR_TOO_MANY_LINES;
                goto fail;
            }
            if (count == cap) {
                uint32_t next = cap == 0 ? TEXTBUF_ARRAY_INIT : cap * 2u;
                TextBufLine *grown;
                if (next > limits->max_lines)
                    next = limits->max_lines;
                grown = realloc(lines, (size_t)next * sizeof(*grown));
                if (grown == NULL) {
                    r = TEXTBUF_ERR_NO_MEMORY;
                    goto fail;
                }
                memset(&grown[cap], 0, (size_t)(next - cap) * sizeof(*grown));
                lines = grown;
                cap = next;
            }

            {
                size_t text_len = pos - start -
                                  (term == TEXTBUF_TERM_CRLF ? 2u
                                   : term == TEXTBUF_TERM_NONE ? 0u
                                                               : 1u);
                uint32_t units =
                    utf8_units((const char *)data + start, text_len);
                TextBufLine *line = &lines[count];
                r = line_set(line, (const char *)data + start, text_len, units,
                             limits->max_line_units);
                if (r != TEXTBUF_OK)
                    goto fail;
                line->term = term;
            }
            count++;
        }

        final_newline = count > 0 && lines[count - 1].term != TEXTBUF_TERM_NONE;
    }

    *out_lines = lines;
    *out_count = count;
    *out_bom = bom;
    *out_final = final_newline;
    *out_dominant = dominant;
    return TEXTBUF_OK;

fail:
    for (uint32_t i = 0; i < count; i++)
        line_free(&lines[i]);
    free(lines);
    return r;
}

void textbuf_free(TextBuf *buf)
{
    if (buf == NULL)
        return;
    for (uint32_t i = 0; i < buf->count; i++)
        line_free(&buf->lines[i]);
    free(buf->lines);
    free(buf->checkpoint);
    free(buf);
}

TextBuf *textbuf_open_begin(const TextBufLimits *limits)
{
    TextBuf *buf = calloc(1, sizeof(*buf));

    if (buf == NULL)
        return NULL;
    if (limits != NULL)
        buf->limits = *limits;
    else
        textbuf_limits_default(&buf->limits, 0);
    buf->dominant = TEXTBUF_TERM_LF;
    buf->opening = 1;
    return buf;
}

TextBufResult textbuf_open_feed(TextBuf *buf, const void *data, size_t len)
{
    size_t need;
    size_t next;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (!buf->opening)
        return TEXTBUF_ERR_NULL;
    if (len == 0)
        return TEXTBUF_OK;
    if (data == NULL)
        return TEXTBUF_ERR_NULL;

    if (len > (size_t)buf->limits.max_bytes - buf->checkpoint_len)
        return TEXTBUF_ERR_TOO_LARGE;
    need = buf->checkpoint_len + len;
    if (need > buf->checkpoint_cap) {
        next = buf->checkpoint_cap == 0 ? 65536u : buf->checkpoint_cap;
        while (next < need) {
            if (next > SIZE_MAX / 2u) {
                next = need;
                break;
            }
            next *= 2u;
        }
        if (next > buf->limits.max_bytes)
            next = buf->limits.max_bytes;
        {
            unsigned char *grown = realloc(buf->checkpoint, next);
            if (grown == NULL)
                return TEXTBUF_ERR_NO_MEMORY;
            buf->checkpoint = grown;
            buf->checkpoint_cap = next;
        }
    }

    memcpy(buf->checkpoint + buf->checkpoint_len, data, len);
    buf->checkpoint_len = need;
    return TEXTBUF_OK;
}

TextBufResult textbuf_open_finish(TextBuf *buf)
{
    TextBufLine *lines = NULL;
    uint32_t count = 0;
    int bom = 0;
    int final_newline = 0;
    TextBufTerminator dominant = TEXTBUF_TERM_LF;
    TextBufResult r;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (!buf->opening)
        return TEXTBUF_ERR_NULL;

    r = parse_document(&buf->limits, buf->checkpoint, buf->checkpoint_len,
                       &lines, &count, &bom, &final_newline, &dominant);
    if (r != TEXTBUF_OK)
        return r;

    buf->lines = lines;
    buf->count = count;
    buf->cap = count < TEXTBUF_ARRAY_INIT ? TEXTBUF_ARRAY_INIT : count;
    buf->bom = (uint8_t)bom;
    buf->final_newline = (uint8_t)final_newline;
    buf->dominant = (uint8_t)dominant;
    buf->cursor_line = 0;
    buf->cursor_column = 0;
    buf->generation = 0;
    buf->saved_generation = 0;
    buf->opening = 0;
    return TEXTBUF_OK;
}

uint32_t textbuf_line_count(const TextBuf *buf)
{
    return buf != NULL ? buf->count : 0;
}

const char *textbuf_line_text(const TextBuf *buf, uint32_t line, size_t *len)
{
    if (buf == NULL || line >= buf->count)
        return NULL;
    if (len != NULL)
        *len = buf->lines[line].len;
    return buf->lines[line].text != NULL ? buf->lines[line].text : "";
}

TextBufTerminator textbuf_line_terminator(const TextBuf *buf, uint32_t line)
{
    if (buf == NULL || line >= buf->count)
        return TEXTBUF_TERM_NONE;
    return (TextBufTerminator)buf->lines[line].term;
}

int textbuf_line_overlong(const TextBuf *buf, uint32_t line)
{
    if (buf == NULL || line >= buf->count)
        return 0;
    return buf->lines[line].overlong;
}

int textbuf_bom(const TextBuf *buf)
{
    return buf != NULL ? buf->bom : 0;
}

int textbuf_final_newline(const TextBuf *buf)
{
    return buf != NULL ? buf->final_newline : 0;
}

TextBufTerminator textbuf_dominant_terminator(const TextBuf *buf)
{
    if (buf == NULL)
        return TEXTBUF_TERM_LF;
    return (TextBufTerminator)buf->dominant;
}

uint32_t textbuf_cursor_line(const TextBuf *buf)
{
    return buf != NULL ? buf->cursor_line : 0;
}

uint32_t textbuf_cursor_column(const TextBuf *buf)
{
    return buf != NULL ? buf->cursor_column : 0;
}


TextBufResult textbuf_cursor_set(TextBuf *buf, uint32_t line, uint32_t column)
{
    if (buf == NULL || buf->count == 0)
        return TEXTBUF_ERR_NULL;
    if (line >= buf->count)
        line = buf->count - 1;
    if (column > buf->lines[line].len)
        column = buf->lines[line].len;
    buf->cursor_line = line;
    buf->cursor_column = column;
    return TEXTBUF_OK;
}


int textbuf_dirty(const TextBuf *buf)
{
    if (buf == NULL)
        return 0;
    return buf->generation != buf->saved_generation;
}

uint32_t textbuf_generation(const TextBuf *buf)
{
    return buf == NULL ? 0u : buf->generation;
}

uint32_t textbuf_pan(const TextBuf *buf, uint32_t offset, uint32_t columns,
                     int direction)
{
    uint32_t longest = 0;
    uint32_t line = 0;
    uint32_t i;
    uint32_t used;
    const char *text;
    uint32_t len;

    if (buf == NULL || buf->count == 0 || columns == 0)
        return offset;
    /* The bound is the longest line in the document, not the visible window:
     * the worker publishes already-sliced lines, so a window cannot measure
     * the end it has scrolled past. */
    for (uint32_t n = 0; n < buf->count; ++n) {
        if (buf->lines[n].len > longest) {
            longest = buf->lines[n].len;
            line = n;
        }
    }
    text = buf->lines[line].text;
    len = buf->lines[line].len;
    if (offset > len)
        offset = len;

    if (direction > 0) {
        i = offset;
        used = 0;
        while (i < len && used < columns) {
            unsigned char c = (unsigned char)text[i];
            if ((c & 0xC0u) == 0x80u) {
                i++;
                continue;
            }
            used += c == '\t' ? 4u : 1u;
            i++;
            while (i < len && ((unsigned char)text[i] & 0xC0u) == 0x80u)
                i++;
        }
        return i;
    }

    i = offset;
    used = 0;
    while (i > 0 && used < columns) {
        i--;
        while (i > 0 && ((unsigned char)text[i] & 0xC0u) == 0x80u)
            i--;
        used += text[i] == '\t' ? 4u : 1u;
    }
    return i;
}

static void update_final_newline(TextBuf *buf)
{
    buf->final_newline =
        (uint8_t)(buf->count > 0 &&
                  buf->lines[buf->count - 1].term != TEXTBUF_TERM_NONE);
}

/* Count the lines an edited text splits into; never zero. */
static uint32_t edit_part_count(const char *text, size_t len)
{
    uint32_t count = 1;
    size_t i = 0;

    while (i < len) {
        if (text[i] == '\r') {
            if (i + 1u < len && text[i + 1] == '\n')
                i++;
            count++;
        } else if (text[i] == '\n') {
            count++;
        }
        i++;
    }
    return count;
}

TextBufResult textbuf_edit_line(TextBuf *buf, uint32_t line, const char *text,
                                size_t len)
{
    TextBufLine *parts = NULL;
    uint32_t part_count;
    uint32_t new_total;
    size_t pos = 0;
    uint32_t index = 0;
    TextBufResult r = TEXTBUF_OK;
    int identical;

    if (buf == NULL || line >= buf->count)
        return TEXTBUF_ERR_NULL;
    if (len > 0 && text == NULL)
        return TEXTBUF_ERR_NULL;
    if (len > buf->limits.max_bytes)
        return TEXTBUF_ERR_TOO_LARGE;
    if (len > 0 && !utf8_valid((const unsigned char *)text, len))
        return TEXTBUF_ERR_NOT_TEXT;

    part_count = edit_part_count(text != NULL ? text : "", len);
    if (part_count > buf->limits.max_lines)
        return TEXTBUF_ERR_TOO_MANY_LINES;
    new_total = buf->count - 1u + part_count;
    if (new_total > buf->limits.max_lines)
        return TEXTBUF_ERR_TOO_MANY_LINES;

    parts = calloc(part_count, sizeof(*parts));
    if (parts == NULL)
        return TEXTBUF_ERR_NO_MEMORY;

    while (index < part_count) {
        size_t start = pos;
        size_t part_len;
        size_t parsed_term_len = 0;
        uint8_t term;

        while (pos < len && text[pos] != '\n' && text[pos] != '\r')
            pos++;
        if (pos < len) {
            if (text[pos] == '\n') {
                parsed_term_len = 1;
                pos++;
            } else if (pos + 1u < len && text[pos + 1] == '\n') {
                parsed_term_len = 2;
                pos += 2;
            } else {
                parsed_term_len = 1;
                pos++;
            }
        }
        /* Every part except the last uses the file's dominant terminator;
         * the last keeps the original line's terminator (KTD3). */
        term = index + 1u < part_count ? buf->dominant
                                       : buf->lines[line].term;

        part_len = pos - start - parsed_term_len;

        parts[index].term = term;
        r = line_set(&parts[index], text != NULL ? text + start : "", part_len,
                     utf8_units(text != NULL ? text + start : "", part_len),
                     buf->limits.max_line_units);
        if (r != TEXTBUF_OK)
            goto fail;
        index++;
    }

    identical = part_count == 1 && parts[0].len == buf->lines[line].len &&
                memcmp(parts[0].text, buf->lines[line].text,
                       buf->lines[line].len) == 0;
    if (identical) {
        line_free(&parts[0]);
        free(parts);
        buf->cursor_line = line;
        buf->cursor_column = 0;
        return TEXTBUF_OK;
    }

    r = lines_reserve(buf, new_total);
    if (r != TEXTBUF_OK)
        goto fail;

    if (part_count > 1) {
        memmove(&buf->lines[line + part_count], &buf->lines[line + 1],
                (size_t)(buf->count - line - 1u) * sizeof(*buf->lines));
    }
    line_free(&buf->lines[line]);
    for (index = 0; index < part_count; index++) {
        buf->lines[line + index] = parts[index];
        memset(&parts[index], 0, sizeof(parts[index]));
    }
    free(parts);
    buf->count = new_total;
    buf->generation++;
    buf->cursor_line = line;
    buf->cursor_column = 0;
    update_final_newline(buf);
    return TEXTBUF_OK;

fail:
    for (index = 0; index < part_count; index++)
        line_free(&parts[index]);
    free(parts);
    return r;
}

TextBufResult textbuf_insert_line(TextBuf *buf, uint32_t at)
{
    TextBufResult r;
    TextBufLine line;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (buf->count >= buf->limits.max_lines)
        return TEXTBUF_ERR_TOO_MANY_LINES;
    if (at > buf->count)
        at = buf->count;

    r = lines_reserve(buf, buf->count + 1u);
    if (r != TEXTBUF_OK)
        return r;

    memset(&line, 0, sizeof(line));
    if (buf->count == 0) {
        line.term = TEXTBUF_TERM_NONE;
    } else if (at == buf->count) {
        /* Appending after a line with no terminator needs one to separate
         * the new line; the new last line keeps the open-ended file. */
        if (buf->lines[buf->count - 1].term == TEXTBUF_TERM_NONE)
            buf->lines[buf->count - 1].term = buf->dominant;
        line.term = TEXTBUF_TERM_NONE;
    } else {
        line.term = buf->dominant;
    }
    r = line_set(&line, "", 0, 0, buf->limits.max_line_units);
    if (r != TEXTBUF_OK)
        return r;

    if (at < buf->count) {
        memmove(&buf->lines[at + 1], &buf->lines[at],
                (size_t)(buf->count - at) * sizeof(*buf->lines));
    }
    buf->lines[at] = line;
    buf->count++;
    buf->generation++;
    buf->cursor_line = at;
    buf->cursor_column = 0;
    update_final_newline(buf);
    return TEXTBUF_OK;
}

TextBufResult textbuf_delete_line(TextBuf *buf, uint32_t line)
{
    if (buf == NULL || line >= buf->count)
        return TEXTBUF_ERR_NULL;

    if (buf->count == 1) {
        if (buf->lines[0].len == 0 && buf->lines[0].overlong == 0)
            return TEXTBUF_OK;
        line_free(&buf->lines[0]);
        if (line_set(&buf->lines[0], "", 0, 0, buf->limits.max_line_units) !=
            TEXTBUF_OK)
            return TEXTBUF_ERR_NO_MEMORY;
        buf->generation++;
        buf->cursor_line = 0;
        buf->cursor_column = 0;
        return TEXTBUF_OK;
    }

    line_free(&buf->lines[line]);
    memmove(&buf->lines[line], &buf->lines[line + 1],
            (size_t)(buf->count - line - 1u) * sizeof(*buf->lines));
    buf->count--;
    if (buf->cursor_line > line)
        buf->cursor_line--;
    else if (buf->cursor_line == line && buf->cursor_line >= buf->count)
        buf->cursor_line = buf->count - 1u;
    buf->cursor_column = 0;
    buf->generation++;
    update_final_newline(buf);
    return TEXTBUF_OK;
}

static int ascii_lower(int c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 'a';
    return c;
}

static int byte_equal(unsigned char a, unsigned char b, int match_case)
{
    if (match_case)
        return a == b;
    return ascii_lower(a) == ascii_lower(b);
}

static int find_in_line(const char *text, uint32_t len, const char *term,
                        uint32_t term_len, uint32_t from, int match_case,
                        uint32_t *at)
{
    uint32_t i;

    if (term_len == 0 || from > len || term_len > len)
        return 0;
    for (i = from; i + term_len <= len; i++) {
        uint32_t j;
        for (j = 0; j < term_len; j++) {
            if (!byte_equal((unsigned char)text[i + j],
                            (unsigned char)term[j], match_case))
                break;
        }
        if (j == term_len) {
            *at = i;
            return 1;
        }
    }
    return 0;
}

TextBufResult textbuf_find(TextBuf *buf, const char *term, int match_case,
                           TextBufPos *out)
{
    size_t term_len;
    uint32_t line;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (term == NULL || term[0] == '\0')
        return TEXTBUF_ERR_NOT_FOUND;
    term_len = strlen(term);
    if (term_len > UINT32_MAX)
        return TEXTBUF_ERR_NOT_FOUND;

    for (line = buf->cursor_line; line < buf->count; line++) {
        uint32_t from = line == buf->cursor_line ? buf->cursor_column : 0;
        uint32_t at = 0;
        if (find_in_line(buf->lines[line].text, buf->lines[line].len, term,
                         (uint32_t)term_len, from, match_case, &at)) {
            buf->cursor_line = line;
            buf->cursor_column = at;
            if (out != NULL) {
                out->line = line;
                out->column = at;
            }
            return TEXTBUF_OK;
        }
    }
    return TEXTBUF_ERR_NOT_FOUND;
}

static int line_replace(TextBufLine *line, uint32_t at, uint32_t remove_len,
                        const char *replacement, size_t replacement_len,
                        uint32_t max_units)
{
    size_t new_len = (size_t)line->len - remove_len + replacement_len;
    TextBufResult r;

    if (new_len >= UINT32_MAX)
        return TEXTBUF_ERR_TOO_LARGE;
    if (replacement_len == remove_len &&
        memcmp(line->text + at, replacement, replacement_len) == 0)
        return TEXTBUF_OK;

    r = line_reserve(line, (uint32_t)new_len + 1u);
    if (r != TEXTBUF_OK)
        return r;
    memmove(line->text + at + replacement_len, line->text + at + remove_len,
            (size_t)line->len - at - remove_len);
    if (replacement_len > 0)
        memcpy(line->text + at, replacement, replacement_len);
    line->len = (uint32_t)new_len;
    line->text[line->len] = '\0';
    line->overlong = utf8_units(line->text, line->len) > max_units ? 1u : 0u;
    return TEXTBUF_OK;
}

TextBufResult textbuf_replace_current(TextBuf *buf, const char *term,
                                      int match_case, const char *replacement,
                                      uint32_t *count)
{
    size_t term_len;
    size_t replacement_len;
    uint32_t line;
    uint32_t at = 0;
    int found = 0;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (count != NULL)
        *count = 0;
    if (term == NULL || term[0] == '\0' || replacement == NULL)
        return TEXTBUF_ERR_NOT_FOUND;
    term_len = strlen(term);
    replacement_len = strlen(replacement);
    if (term_len > UINT32_MAX)
        return TEXTBUF_ERR_NOT_FOUND;

    for (line = buf->cursor_line; line < buf->count && !found; line++) {
        uint32_t from = line == buf->cursor_line ? buf->cursor_column : 0;
        if (find_in_line(buf->lines[line].text, buf->lines[line].len, term,
                         (uint32_t)term_len, from, match_case, &at)) {
            found = 1;
            buf->cursor_line = line;
            break;
        }
    }
    if (!found)
        return TEXTBUF_ERR_NOT_FOUND;

    if (line_replace(&buf->lines[line], at, (uint32_t)term_len, replacement,
                     replacement_len, buf->limits.max_line_units) !=
        TEXTBUF_OK)
        return TEXTBUF_ERR_NO_MEMORY;

    buf->generation++;
    if (count != NULL)
        *count = 1;

    {
        uint32_t next_at = 0;
        uint32_t start = at + (uint32_t)replacement_len;
        if (find_in_line(buf->lines[line].text, buf->lines[line].len, term,
                         (uint32_t)term_len, start, match_case, &next_at)) {
            buf->cursor_line = line;
            buf->cursor_column = next_at;
        } else {
            buf->cursor_column = start;
            if (buf->cursor_column > buf->lines[line].len)
                buf->cursor_column = buf->lines[line].len;
        }
    }
    return TEXTBUF_OK;
}

static TextBufResult replace_line_all(TextBufLine *line, const char *term,
                                      uint32_t term_len,
                                      int match_case,
                                      const char *replacement,
                                      uint32_t replacement_len,
                                      uint32_t max_units, uint32_t *count,
                                      int *changed)
{
    uint32_t matches = 0;
    uint32_t i;
    size_t new_len;
    char *out;
    size_t out_pos = 0;
    uint32_t copy_from = 0;

    if (term_len == 0 || term_len > line->len)
        return TEXTBUF_OK;

    for (i = 0; i + term_len <= line->len;) {
        uint32_t at = 0;
        if (find_in_line(line->text, line->len, term, term_len, i, match_case,
                         &at)) {
            matches++;
            i = at + term_len;
        } else {
            break;
        }
    }
    if (matches == 0)
        return TEXTBUF_OK;

    if (term_len == replacement_len &&
        memcmp(term, replacement, term_len) == 0) {
        *count += matches;
        return TEXTBUF_OK;
    }

    new_len = (size_t)line->len + (size_t)matches * replacement_len -
              (size_t)matches * term_len;
    if (new_len >= UINT32_MAX)
        return TEXTBUF_ERR_TOO_LARGE;
    out = malloc(new_len + 1u);
    if (out == NULL)
        return TEXTBUF_ERR_NO_MEMORY;

    for (i = 0; i + term_len <= line->len;) {
        uint32_t at = 0;
        if (!find_in_line(line->text, line->len, term, term_len, i, match_case,
                          &at))
            break;
        memcpy(out + out_pos, line->text + copy_from, at - copy_from);
        out_pos += at - copy_from;
        if (replacement_len > 0)
            memcpy(out + out_pos, replacement, replacement_len);
        out_pos += replacement_len;
        i = at + term_len;
        copy_from = i;
    }
    memcpy(out + out_pos, line->text + copy_from, line->len - copy_from);
    out_pos += line->len - copy_from;
    out[out_pos] = '\0';

    free(line->text);
    line->text = out;
    line->len = (uint32_t)out_pos;
    line->cap = (uint32_t)new_len + 1u;
    line->overlong = utf8_units(line->text, line->len) > max_units ? 1u : 0u;
    *count += matches;
    *changed = 1;
    return TEXTBUF_OK;
}

TextBufResult textbuf_replace_all(TextBuf *buf, const char *term,
                                  int match_case, const char *replacement,
                                  uint32_t *count)
{
    uint32_t total = 0;
    int changed = 0;
    size_t term_len;
    size_t replacement_len;
    uint32_t line;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (count != NULL)
        *count = 0;
    if (term == NULL || term[0] == '\0' || replacement == NULL)
        return TEXTBUF_ERR_NOT_FOUND;
    term_len = strlen(term);
    replacement_len = strlen(replacement);
    if (term_len > UINT32_MAX)
        return TEXTBUF_ERR_NOT_FOUND;

    for (line = 0; line < buf->count; line++) {
        TextBufResult r =
            replace_line_all(&buf->lines[line], term, (uint32_t)term_len,
                             match_case, replacement, replacement_len,
                             buf->limits.max_line_units, &total, &changed);
        if (r != TEXTBUF_OK)
            return r;
    }
    if (total == 0)
        return TEXTBUF_ERR_NOT_FOUND;
    if (changed)
        buf->generation++;
    if (buf->cursor_column > buf->lines[buf->cursor_line].len)
        buf->cursor_column = buf->lines[buf->cursor_line].len;
    if (count != NULL)
        *count = total;
    return TEXTBUF_OK;
}

int textbuf_line_matches(const TextBuf *buf, uint32_t line, const char *term,
                         int match_case, TextBufMatch *out, int max)
{
    size_t term_len;
    uint32_t i = 0;
    int count = 0;

    if (buf == NULL || line >= buf->count || term == NULL || term[0] == '\0')
        return 0;
    term_len = strlen(term);
    if (term_len > UINT32_MAX)
        return 0;

    while (i + term_len <= buf->lines[line].len) {
        uint32_t at = 0;
        if (!find_in_line(buf->lines[line].text, buf->lines[line].len, term,
                          (uint32_t)term_len, i, match_case, &at))
            break;
        if (out != NULL && count < max) {
            out[count].start = at;
            out[count].end = at + (uint32_t)term_len;
        }
        count++;
        i = at + (uint32_t)term_len;
    }
    return count;
}

TextBufResult textbuf_line_slice(const TextBuf *buf, uint32_t line,
                                 uint32_t start, char *out, size_t cap,
                                 size_t *out_len)
{
    size_t take;

    if (out_len != NULL)
        *out_len = 0;
    if (buf == NULL || line >= buf->count || out == NULL || cap == 0)
        return TEXTBUF_ERR_NULL;
    if (start > buf->lines[line].len)
        start = buf->lines[line].len;

    take = buf->lines[line].len - start;
    if (take > cap - 1u)
        take = cap - 1u;
    memcpy(out, buf->lines[line].text + start, take);
    out[take] = '\0';
    if (out_len != NULL)
        *out_len = take;
    return TEXTBUF_OK;
}

TextBufResult textbuf_current_line(const TextBuf *buf, char *out, size_t cap,
                                   size_t *out_len)
{
    if (out_len != NULL)
        *out_len = 0;
    if (buf == NULL || out == NULL || cap == 0)
        return TEXTBUF_ERR_NULL;
    if (buf->count == 0 || buf->cursor_line >= buf->count)
        return TEXTBUF_ERR_NULL;
    if ((size_t)buf->lines[buf->cursor_line].len + 1u > cap)
        return TEXTBUF_ERR_LINE_TOO_LONG;
    memcpy(out, buf->lines[buf->cursor_line].text,
           buf->lines[buf->cursor_line].len);
    out[buf->lines[buf->cursor_line].len] = '\0';
    if (out_len != NULL)
        *out_len = buf->lines[buf->cursor_line].len;
    return TEXTBUF_OK;
}

const unsigned char *textbuf_checkpoint(const TextBuf *buf, size_t *len)
{
    if (len != NULL)
        *len = buf != NULL ? buf->checkpoint_len : 0;
    if (buf == NULL)
        return NULL;
    return buf->checkpoint;
}

size_t textbuf_serialized_size(const TextBuf *buf)
{
    size_t size = 0;

    if (buf == NULL)
        return 0;
    if (buf->bom)
        size += 3u;
    for (uint32_t i = 0; i < buf->count; i++)
        size += (size_t)buf->lines[i].len + term_len(buf->lines[i].term);
    return size;
}

TextBufResult textbuf_prepare_save(TextBuf *buf)
{
    size_t size;
    unsigned char *grown;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;
    if (buf->count > buf->limits.max_lines)
        return TEXTBUF_ERR_TOO_MANY_LINES;
    size = textbuf_serialized_size(buf);
    if (size > buf->limits.max_bytes)
        return TEXTBUF_ERR_TOO_LARGE;
    if (size > buf->checkpoint_cap) {
        grown = realloc(buf->checkpoint, size);
        if (grown == NULL)
            return TEXTBUF_ERR_NO_MEMORY;
        buf->checkpoint = grown;
        buf->checkpoint_cap = size;
    }
    return TEXTBUF_OK;
}

void textbuf_serialize_begin(TextBufWriter *writer)
{
    if (writer == NULL)
        return;
    memset(writer, 0, sizeof(*writer));
    writer->phase = 0; /* BOM first; skipped when absent */
}

TextBufResult textbuf_serialize_next(const TextBuf *buf, TextBufWriter *writer,
                                     char *out, size_t cap, size_t *out_len)
{
    static const char bom[] = "\xEF\xBB\xBF";

    if (out_len != NULL)
        *out_len = 0;
    if (buf == NULL || writer == NULL || out == NULL || out_len == NULL ||
        cap == 0)
        return TEXTBUF_ERR_NULL;

    for (;;) {
        if (writer->phase == 0) {
            if (!buf->bom) {
                writer->phase = 1;
                continue;
            }
            memcpy(out, bom, 3);
            writer->phase = 1;
            *out_len = 3;
            return TEXTBUF_OK;
        }
        /* A writer that outlived a shrinking edit must stop, not index past
         * the line array (defence in depth for the R30 mutation guard). */
        if (writer->line >= buf->count) {
            writer->phase = 4;
            *out_len = 0;
            return TEXTBUF_OK;
        }
        if (writer->phase == 1) {
            TextBufLine *line = &buf->lines[writer->line];
            if (writer->offset < line->len) {
                size_t take = line->len - writer->offset;
                if (take > cap)
                    take = cap;
                memcpy(out, line->text + writer->offset, take);
                writer->offset += (uint32_t)take;
                *out_len = take;
                return TEXTBUF_OK;
            }
            writer->phase = 2;
            continue;
        }
        if (writer->phase == 2) {
            TextBufLine *line = &buf->lines[writer->line];
            size_t take = term_len(line->term);
            if (take > 0) {
                if (line->term == TEXTBUF_TERM_LF) {
                    out[0] = '\n';
                } else if (line->term == TEXTBUF_TERM_CR) {
                    out[0] = '\r';
                } else {
                    out[0] = '\r';
                    if (take > 1u)
                        out[1] = '\n';
                }
                writer->phase = 3;
                *out_len = take;
                return TEXTBUF_OK;
            }
            writer->phase = 3;
            continue;
        }
        /* phase 3: advance to the next line, or finish. */
        writer->line++;
        writer->offset = 0;
        if (writer->line >= buf->count) {
            writer->phase = 4;
            *out_len = 0;
            return TEXTBUF_OK;
        }
        writer->phase = 1;
    }
}

TextBufResult textbuf_checkpoint_commit(TextBuf *buf)
{
    TextBufResult r;
    size_t size;
    size_t pos = 0;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;

    r = textbuf_prepare_save(buf);
    if (r != TEXTBUF_OK)
        return r;

    size = textbuf_serialized_size(buf);
    if (buf->bom) {
        buf->checkpoint[pos++] = 0xEF;
        buf->checkpoint[pos++] = 0xBB;
        buf->checkpoint[pos++] = 0xBF;
    }
    for (uint32_t i = 0; i < buf->count; i++) {
        TextBufLine *line = &buf->lines[i];
        if (line->len > 0) {
            memcpy(buf->checkpoint + pos, line->text, line->len);
            pos += line->len;
        }
        if (line->term == TEXTBUF_TERM_LF) {
            buf->checkpoint[pos++] = '\n';
        } else if (line->term == TEXTBUF_TERM_CR) {
            buf->checkpoint[pos++] = '\r';
        } else if (line->term == TEXTBUF_TERM_CRLF) {
            buf->checkpoint[pos++] = '\r';
            buf->checkpoint[pos++] = '\n';
        }
    }
    buf->checkpoint_len = size;
    return TEXTBUF_OK;
}

void textbuf_mark_saved(TextBuf *buf)
{
    if (buf != NULL)
        buf->saved_generation = buf->generation;
}

/* Mark the baseline a save captured, not the buffer's current state: an edit
 * applied while the save streamed is not part of that write and stays dirty. */
void textbuf_mark_saved_at(TextBuf *buf, uint32_t generation)
{
    if (buf != NULL)
        buf->saved_generation = generation;
}

TextBufResult textbuf_revert(TextBuf *buf)
{
    TextBufLine *lines = NULL;
    uint32_t count = 0;
    int bom = 0;
    int final_newline = 0;
    TextBufTerminator dominant = TEXTBUF_TERM_LF;
    TextBufResult r;

    if (buf == NULL)
        return TEXTBUF_ERR_NULL;

    r = parse_document(&buf->limits, buf->checkpoint, buf->checkpoint_len,
                       &lines, &count, &bom, &final_newline, &dominant);
    if (r != TEXTBUF_OK)
        return r;

    for (uint32_t i = 0; i < buf->count; i++)
        line_free(&buf->lines[i]);
    free(buf->lines);
    buf->lines = lines;
    buf->count = count;
    buf->cap = count < TEXTBUF_ARRAY_INIT ? TEXTBUF_ARRAY_INIT : count;
    buf->bom = (uint8_t)bom;
    buf->final_newline = (uint8_t)final_newline;
    buf->dominant = (uint8_t)dominant;
    buf->generation = buf->saved_generation;
    if (buf->cursor_line >= buf->count)
        buf->cursor_line = buf->count - 1u;
    buf->cursor_column = 0;
    return TEXTBUF_OK;
}

const char *textbuf_result_reason(TextBufResult result)
{
    switch (result) {
    case TEXTBUF_OK:
        return "";
    case TEXTBUF_ERR_NO_MEMORY:
        return "NO MEMORY";
    case TEXTBUF_ERR_TOO_LARGE:
        return "FILE TOO LARGE";
    case TEXTBUF_ERR_TOO_MANY_LINES:
        return "TOO MANY LINES";
    case TEXTBUF_ERR_NOT_TEXT:
        return "NOT A TEXT FILE";
    case TEXTBUF_ERR_NOT_FOUND:
        return "NOT FOUND";
    case TEXTBUF_ERR_LINE_TOO_LONG:
        return "LINE TOO LONG";
    case TEXTBUF_ERR_NULL:
    default:
        return "INVALID";
    }
}
