/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_DECODE_DECODE_H
#define VFTP_DECODE_DECODE_H

#include <stddef.h>
#include <stdint.h>

/*
 * The preview card's decode layer (KTD4, U5). This is the only directory that
 * includes a codec header. The contract is plain C: no platform, renderer, or
 * UI type crosses it, so the worker can call it off the main thread and the
 * host suites can link it without a Vita header.
 */

typedef enum {
    DECODE_OK = 0,
    DECODE_UNSUPPORTED,
    DECODE_TOO_LARGE,
    DECODE_FAILED
} DecodeResult;

typedef struct {
    unsigned char *rgba;
    int width;
    int height;
} DecodeImage;

/*
 * RGBA8, tightly packed, heap-owned by the caller; free with
 * decode_image_free. `reason` receives a short static string for the worker's
 * one log line, never a raw library message. It is NULL on success.
 */
DecodeResult decode_image(const unsigned char *bytes, size_t len,
                          int max_width, int max_height, DecodeImage *out,
                          const char **reason);
void decode_image_free(DecodeImage *image);

/*
 * The texture ceiling the renderer's upload enforces, repeated here because
 * the decode layer may not include a renderer header. A header above this or
 * above PREVIEW_PIXEL_MAX is refused before any frame is allocated.
 */
#define DECODE_MAX_DIM 4096

typedef int (*DecodeMeasureFn)(void *ctx, uint32_t codepoint);

typedef struct {
    char *text;
    size_t len;
    int lines;
    int truncated;
} DecodeText;

/*
 * UTF-8, line-wrapped with '\n'. `measure` returns the codepoint's width at
 * the card's face and is supplied by the UI; `max_width` is the body width.
 * Invalid UTF-8 or a NUL byte is DECODE_UNSUPPORTED so the caller can fall to
 * hex. A file past PREVIEW_TEXT_MAX truncates on a line boundary.
 */
DecodeResult decode_text(const unsigned char *bytes, size_t len,
                         DecodeMeasureFn measure, void *ctx, int max_width,
                         DecodeText *out, const char **reason);
void decode_text_free(DecodeText *text);

#endif
