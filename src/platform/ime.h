/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_PLATFORM_IME_H
#define VFTP_PLATFORM_IME_H

#include <stddef.h>

/*
 * System text-entry contract. The app opens the dialog with a title, initial
 * value, password flag, and maximum length; it polls once per frame so the
 * frame loop keeps running; the result is UTF-8 or cancellation.
 */

/* The UTF-8 form of 2,048 UTF-16 units plus a terminator (KTD5). The site
 * editor and password card keep their own 256-byte carriers. */
#define IME_TEXT_MAX (2048u * 3u + 1u)

typedef struct {
    const char *title;
    const char *initial;
    int password;
    size_t max_length;
    /* The editor requests the system dialog's multiline mode (R7). */
    int multiline;
} ImeRequest;

typedef struct {
    char text[IME_TEXT_MAX];
    /* The exact UTF-8 byte count, excluding the terminator. */
    size_t len;
    /* Set when the platform result did not fit the carrier; the line is not
     * written from a truncated result. */
    int truncated;
} ImeResponse;

typedef enum {
    IME_BEGIN_RUNNING = 0,
    IME_BEGIN_UNAVAILABLE,
    IME_BEGIN_ERROR
} ImeBeginResult;

typedef enum {
    IME_POLL_RUNNING = 0,
    IME_POLL_DONE,
    IME_POLL_CANCELLED,
    IME_POLL_ERROR
} ImePollResult;

typedef struct TextInputPort TextInputPort;

struct TextInputPort {
    void *ctx;
    ImeBeginResult (*begin)(void *ctx, const ImeRequest *request);
    ImePollResult (*poll)(void *ctx, ImeResponse *out);
    void (*end)(void *ctx);
    /* Raw platform code from the last failed begin or poll, 0 when none.
     * Policy never interprets it; the app writes it to the session log. */
    int (*last_error)(void *ctx);
};

#endif
