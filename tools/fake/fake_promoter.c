/* SPDX-License-Identifier: GPL-3.0-only */

#include "fake_promoter.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

static PromoterState s_state;
static int s_result;
static int s_next_start_result;
static int s_has_next_start;
static unsigned s_starts;
static char s_dir[1024];
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static PromoterPort s_port;

static int fake_start(void *ctx, const char *staging_dir)
{
    (void)ctx;
    pthread_mutex_lock(&s_lock);
    if (s_has_next_start) {
        s_state = PROMOTER_FAILED;
        s_result = s_next_start_result;
        s_has_next_start = 0;
        pthread_mutex_unlock(&s_lock);
        return 0;
    }
    s_starts++;
    snprintf(s_dir, sizeof(s_dir), "%s",
             staging_dir != NULL ? staging_dir : "");
    s_state = PROMOTER_RUNNING;
    s_result = 0;
    pthread_mutex_unlock(&s_lock);
    return 1;
}

static PromoterState fake_state(void *ctx)
{
    (void)ctx;
    pthread_mutex_lock(&s_lock);
    PromoterState state = s_state;
    pthread_mutex_unlock(&s_lock);
    return state;
}

static int fake_result(void *ctx)
{
    (void)ctx;
    pthread_mutex_lock(&s_lock);
    int result = s_result;
    pthread_mutex_unlock(&s_lock);
    return result;
}

void fake_promoter_reset(void)
{
    pthread_mutex_lock(&s_lock);
    s_state = PROMOTER_IDLE;
    s_result = 0;
    s_next_start_result = 0;
    s_has_next_start = 0;
    s_starts = 0;
    s_dir[0] = '\0';
    pthread_mutex_unlock(&s_lock);
    s_port.ctx = NULL;
    s_port.start = fake_start;
    s_port.state = fake_state;
    s_port.result = fake_result;
}

PromoterPort *fake_promoter_port(void)
{
    return &s_port;
}

void fake_promoter_finish(int result)
{
    pthread_mutex_lock(&s_lock);
    if (s_state == PROMOTER_RUNNING) {
        s_result = result;
        s_state = result == 0 ? PROMOTER_DONE : PROMOTER_FAILED;
    }
    pthread_mutex_unlock(&s_lock);
}

void fake_promoter_fail_start(int result)
{
    pthread_mutex_lock(&s_lock);
    s_next_start_result = result;
    s_has_next_start = 1;
    pthread_mutex_unlock(&s_lock);
}

int fake_promoter_starts(void)
{
    pthread_mutex_lock(&s_lock);
    int starts = (int)s_starts;
    pthread_mutex_unlock(&s_lock);
    return starts;
}

void fake_promoter_last_dir(char *out, size_t cap)
{
    if (out == NULL || cap == 0)
        return;
    pthread_mutex_lock(&s_lock);
    snprintf(out, cap, "%s", s_dir);
    pthread_mutex_unlock(&s_lock);
}
