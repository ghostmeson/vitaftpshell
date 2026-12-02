/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "core/previewfmt.h"
#include "decode/decode.h"

/*
 * UTF-8 text for the card. Wrapping is decided here, not in the renderer:
 * lines break at spaces, an overlong word hard-breaks between clusters, and a
 * cluster never separates a base codepoint from its combining marks. Invalid
 * UTF-8 abandons the text path so the caller can show hex.
 */

typedef struct {
    unsigned char *buf;
    size_t len;
    int lines;
    int truncated;
} TextSink;

typedef struct {
    unsigned char *bytes;
    size_t len;
    int width;
    long space;
} TextLine;

typedef enum {
    CLUSTER_WORD = 0,
    CLUSTER_SPACE,
    CLUSTER_NEWLINE
} ClusterKind;

typedef struct {
    const unsigned char *bytes;
    size_t len;
    int width;
    int spaces;
    uint32_t base;
    ClusterKind kind;
} Cluster;

static DecodeResult fail(const char **reason, DecodeResult result,
                         const char *text)
{
    if (reason != NULL)
        *reason = text;
    return result;
}

static int is_combining(uint32_t cp)
{
    return (cp >= 0x0300 && cp <= 0x036F) ||
           (cp >= 0x1AB0 && cp <= 0x1AFF) ||
           (cp >= 0x1DC0 && cp <= 0x1DFF) ||
           (cp >= 0x20D0 && cp <= 0x20FF) ||
           (cp >= 0xFE00 && cp <= 0xFE0F) ||
           (cp >= 0xFE20 && cp <= 0xFE2F) ||
           (cp >= 0xE0100 && cp <= 0xE01EF);
}

static int utf8_next(const unsigned char *bytes, size_t len, size_t *pos,
                     uint32_t *codepoint)
{
    unsigned char first;
    uint32_t value;
    uint32_t minimum;
    size_t need;
    size_t i;

    if (*pos >= len)
        return 0;
    first = bytes[*pos];
    if (first == 0)
        return 0;
    if (first < 0x80) {
        *codepoint = first;
        *pos += 1;
        return 1;
    }
    if ((first & 0xE0) == 0xC0) {
        value = first & 0x1F;
        minimum = 0x80;
        need = 1;
    } else if ((first & 0xF0) == 0xE0) {
        value = first & 0x0F;
        minimum = 0x800;
        need = 2;
    } else if ((first & 0xF8) == 0xF0) {
        value = first & 0x07;
        minimum = 0x10000;
        need = 3;
    } else {
        return 0;
    }
    if (*pos + need >= len)
        return 0;
    for (i = 1; i <= need; ++i) {
        unsigned char next = bytes[*pos + i];

        if ((next & 0xC0) != 0x80)
            return 0;
        value = (value << 6) | (next & 0x3F);
    }
    if (value < minimum || value > 0x10FFFF ||
        (value >= 0xD800 && value <= 0xDFFF))
        return 0;
    *codepoint = value;
    *pos += need + 1;
    return 1;
}

static int measure_codepoint(DecodeMeasureFn measure, void *ctx,
                             uint32_t codepoint)
{
    int width = measure(ctx, codepoint);

    return width > 0 ? width : 0;
}

static int measure_bytes(const unsigned char *bytes, size_t len,
                         DecodeMeasureFn measure, void *ctx)
{
    size_t pos = 0;
    int width = 0;

    while (pos < len) {
        uint32_t codepoint;

        if (!utf8_next(bytes, len, &pos, &codepoint))
            break;
        width += measure_codepoint(measure, ctx, codepoint);
    }
    return width;
}

/* One base codepoint plus every combining mark that follows it. */
static int next_cluster(const unsigned char *bytes, size_t len, size_t *pos,
                        DecodeMeasureFn measure, void *ctx, Cluster *out)
{
    size_t start = *pos;
    uint32_t codepoint;
    int space_width;

    if (!utf8_next(bytes, len, pos, &codepoint))
        return 0;
    out->bytes = bytes + start;
    out->base = codepoint;
    out->spaces = 1;
    if (codepoint == '\n' || codepoint == '\r')
        out->kind = CLUSTER_NEWLINE;
    else if (codepoint == ' ' || codepoint == '\t')
        out->kind = CLUSTER_SPACE;
    else
        out->kind = CLUSTER_WORD;

    if (out->kind == CLUSTER_SPACE && codepoint == '\t') {
        space_width = measure_codepoint(measure, ctx, ' ');
        if (space_width < 1)
            space_width = 1;
        out->spaces = 4;
        out->width = space_width * 4;
        out->len = *pos - start;
        return 1;
    }

    out->width = measure_codepoint(measure, ctx, codepoint);
    if (out->kind == CLUSTER_WORD) {
        while (*pos < len) {
            size_t next = *pos;
            uint32_t mark;

            if (!utf8_next(bytes, len, &next, &mark))
                return 0;
            if (!is_combining(mark))
                break;
            *pos = next;
            out->width += measure_codepoint(measure, ctx, mark);
        }
    }
    out->len = *pos - start;
    return 1;
}

static int append_line(TextSink *sink, const unsigned char *line, size_t len)
{
    size_t need = len + (sink->lines > 0 ? 1u : 0u);

    if (sink->len + need > PREVIEW_TEXT_MAX) {
        sink->truncated = 1;
        return 0;
    }
    if (sink->lines > 0)
        sink->buf[sink->len++] = '\n';
    if (len > 0) {
        memcpy(sink->buf + sink->len, line, len);
        sink->len += len;
    }
    sink->lines++;
    return 1;
}

static void reset_line(TextLine *line)
{
    line->len = 0;
    line->width = 0;
    line->space = -1;
}

static int append_cluster(TextLine *line, const Cluster *cluster,
                          size_t capacity)
{
    size_t count = cluster->kind == CLUSTER_SPACE ? (size_t)cluster->spaces
                                                  : cluster->len;

    if (line->len + count > capacity)
        return 0;
    if (cluster->kind == CLUSTER_SPACE)
        memset(line->bytes + line->len, ' ', count);
    else
        memcpy(line->bytes + line->len, cluster->bytes, count);
    line->len += count;
    line->width += cluster->width;
    if (cluster->kind == CLUSTER_SPACE)
        line->space = (long)(line->len - 1);
    return 1;
}

static DecodeResult decode_valid_text(const unsigned char *bytes, size_t len,
                                      DecodeMeasureFn measure, void *ctx,
                                      int max_width, DecodeText *out,
                                      const char **reason)
{
    TextSink sink;
    TextLine line;
    size_t pos = 0;
    DecodeResult result = DECODE_OK;

    memset(&sink, 0, sizeof(sink));
    memset(&line, 0, sizeof(line));
    sink.buf = malloc(PREVIEW_TEXT_MAX);
    line.bytes = malloc(PREVIEW_TEXT_MAX);
    if (sink.buf == NULL || line.bytes == NULL) {
        result = fail(reason, DECODE_FAILED, "TEXT DECODE FAILED");
        goto done;
    }
    line.space = -1;

    while (pos < len) {
        Cluster cluster;

        if (!next_cluster(bytes, len, &pos, measure, ctx, &cluster)) {
            result = fail(reason, DECODE_UNSUPPORTED, "NOT UTF-8");
            goto done;
        }

        if (cluster.kind == CLUSTER_NEWLINE) {
            /* CRLF is one break, not two. */
            if (cluster.base == '\r' && pos < len && bytes[pos] == '\n')
                pos++;
            if (!append_line(&sink, line.bytes, line.len))
                break;
            reset_line(&line);
            continue;
        }

        if (cluster.kind == CLUSTER_SPACE) {
            if (line.len == 0 || line.space >= 0)
                continue;
            if (line.width + cluster.width > max_width) {
                if (!append_line(&sink, line.bytes, line.len))
                    break;
                reset_line(&line);
                continue;
            }
            if (!append_cluster(&line, &cluster, PREVIEW_TEXT_MAX)) {
                sink.truncated = 1;
                break;
            }
            continue;
        }

        if (line.len == 0 || line.width + cluster.width <= max_width) {
            if (!append_cluster(&line, &cluster, PREVIEW_TEXT_MAX)) {
                sink.truncated = 1;
                break;
            }
            continue;
        }

        if (line.space >= 0) {
            size_t carry_start = (size_t)line.space + 1;
            size_t carry_len = line.len - carry_start;

            /* The word after the last space moves to the next line. */
            line.len = (size_t)line.space;
            while (line.len > 0 && line.bytes[line.len - 1] == ' ')
                line.len--;
            if (!append_line(&sink, line.bytes, line.len))
                break;
            memmove(line.bytes, line.bytes + carry_start, carry_len);
            line.len = carry_len;
            line.width = measure_bytes(line.bytes, line.len, measure, ctx);
            line.space = -1;
        } else {
            if (!append_line(&sink, line.bytes, line.len))
                break;
            reset_line(&line);
        }

        if (line.len == 0 || line.width + cluster.width <= max_width) {
            if (!append_cluster(&line, &cluster, PREVIEW_TEXT_MAX)) {
                sink.truncated = 1;
                break;
            }
        } else {
            if (!append_line(&sink, line.bytes, line.len))
                break;
            reset_line(&line);
            if (!append_cluster(&line, &cluster, PREVIEW_TEXT_MAX)) {
                sink.truncated = 1;
                break;
            }
        }
    }

    if (result == DECODE_OK && !sink.truncated && line.len > 0) {
        while (line.len > 0 && line.bytes[line.len - 1] == ' ')
            line.len--;
        if (line.len > 0)
            (void)append_line(&sink, line.bytes, line.len);
    }

    if (result == DECODE_OK) {
        char *text = malloc(sink.len + 1);

        if (text == NULL) {
            result = fail(reason, DECODE_FAILED, "TEXT DECODE FAILED");
        } else {
            if (sink.len > 0)
                memcpy(text, sink.buf, sink.len);
            text[sink.len] = '\0';
            out->text = text;
            out->len = sink.len;
            out->lines = sink.lines;
            out->truncated = sink.truncated;
        }
    }

done:
    free(sink.buf);
    free(line.bytes);
    return result;
}

DecodeResult decode_text(const unsigned char *bytes, size_t len,
                         DecodeMeasureFn measure, void *ctx, int max_width,
                         DecodeText *out, const char **reason)
{
    if (reason != NULL)
        *reason = NULL;
    if (out == NULL)
        return fail(reason, DECODE_FAILED, "NO OUTPUT");
    out->text = NULL;
    out->len = 0;
    out->lines = 0;
    out->truncated = 0;
    if (measure == NULL)
        return fail(reason, DECODE_FAILED, "NO MEASURE");
    if (bytes == NULL && len > 0)
        return fail(reason, DECODE_UNSUPPORTED, "NOT UTF-8");
    if (len == 0) {
        out->text = malloc(1);
        if (out->text == NULL)
            return fail(reason, DECODE_FAILED, "TEXT DECODE FAILED");
        out->text[0] = '\0';
        return DECODE_OK;
    }
    if (max_width < 1)
        max_width = 1;

    return decode_valid_text(bytes, len, measure, ctx, max_width, out, reason);
}

void decode_text_free(DecodeText *text)
{
    if (text == NULL)
        return;
    free(text->text);
    text->text = NULL;
    text->len = 0;
    text->lines = 0;
    text->truncated = 0;
}
