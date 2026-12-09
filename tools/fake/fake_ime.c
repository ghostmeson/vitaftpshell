/* SPDX-License-Identifier: GPL-3.0-only */

#include "fake_ime.h"

#include <string.h>

typedef struct {
    FakeImeOutcome outcome;
    char text[IME_TEXT_MAX];
    size_t len;
    int truncated;
} FakeImeEntry;

static FakeImeEntry s_queue[FAKE_IME_QUEUE];
static unsigned s_head;
static unsigned s_count;
static FakeImeEntry s_current;
static int s_running;
static int s_last_multiline;
static TextInputPort s_port;

static ImeBeginResult fake_begin(void *ctx, const ImeRequest *request)
{
    (void)ctx;

    s_last_multiline = request != NULL ? request->multiline : 0;

    if (s_count == 0)
        return IME_BEGIN_ERROR;

    s_current = s_queue[s_head];
    s_head = (s_head + 1) % FAKE_IME_QUEUE;
    s_count--;

    if (s_current.outcome == FAKE_IME_UNAVAILABLE)
        return IME_BEGIN_UNAVAILABLE;
    if (s_current.outcome == FAKE_IME_ERROR)
        return IME_BEGIN_ERROR;

    s_running = 1;
    return IME_BEGIN_RUNNING;
}

static ImePollResult fake_poll(void *ctx, ImeResponse *out)
{
    (void)ctx;
    if (!s_running)
        return IME_POLL_ERROR;

    s_running = 0;
    out->len = 0;
    out->truncated = 0;
    if (s_current.outcome == FAKE_IME_TEXT) {
        size_t len = s_current.len;
        if (len >= sizeof(out->text))
            len = sizeof(out->text) - 1;
        memcpy(out->text, s_current.text, len);
        out->text[len] = '\0';
        out->len = len;
        out->truncated = s_current.truncated;
        return IME_POLL_DONE;
    }
    if (s_current.outcome == FAKE_IME_CANCEL)
        return IME_POLL_CANCELLED;
    return IME_POLL_ERROR;
}

static void fake_end(void *ctx)
{
    (void)ctx;
    s_running = 0;
    memset(&s_current, 0, sizeof(s_current));
}

static int fake_last_error(void *ctx)
{
    (void)ctx;
    return 0;
}

void fake_ime_reset(void)
{
    memset(s_queue, 0, sizeof(s_queue));
    memset(&s_current, 0, sizeof(s_current));
    s_head = 0;
    s_count = 0;
    s_running = 0;
    s_last_multiline = 0;
    s_port.ctx = NULL;
    s_port.begin = fake_begin;
    s_port.poll = fake_poll;
    s_port.end = fake_end;
    s_port.last_error = fake_last_error;
}

TextInputPort *fake_ime_port(void)
{
    return &s_port;
}

static void queue(FakeImeOutcome outcome, const char *text)
{
    if (s_count == FAKE_IME_QUEUE)
        return;
    unsigned slot = (s_head + s_count) % FAKE_IME_QUEUE;
    memset(&s_queue[slot], 0, sizeof(s_queue[slot]));
    s_queue[slot].outcome = outcome;
    if (text != NULL) {
        size_t len = strlen(text);
        if (len >= sizeof(s_queue[slot].text))
            len = sizeof(s_queue[slot].text) - 1;
        memcpy(s_queue[slot].text, text, len);
        s_queue[slot].text[len] = '\0';
        s_queue[slot].len = len;
    }
    s_count++;
}

void fake_ime_queue_text(const char *text)
{
    queue(FAKE_IME_TEXT, text);
}

void fake_ime_queue_truncated(size_t len)
{
    if (len >= IME_TEXT_MAX)
        len = IME_TEXT_MAX - 1;
    if (s_count == FAKE_IME_QUEUE)
        return;
    unsigned slot = (s_head + s_count) % FAKE_IME_QUEUE;
    memset(&s_queue[slot], 0, sizeof(s_queue[slot]));
    s_queue[slot].outcome = FAKE_IME_TEXT;
    memset(s_queue[slot].text, 'a', len);
    s_queue[slot].text[len] = '\0';
    s_queue[slot].len = len;
    s_queue[slot].truncated = 1;
    s_count++;
}

int fake_ime_last_multiline(void)
{
    return s_last_multiline;
}

void fake_ime_queue_cancel(void)
{
    queue(FAKE_IME_CANCEL, NULL);
}

void fake_ime_queue_unavailable(void)
{
    queue(FAKE_IME_UNAVAILABLE, NULL);
}

void fake_ime_queue_error(void)
{
    queue(FAKE_IME_ERROR, NULL);
}
