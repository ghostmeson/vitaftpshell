/* SPDX-License-Identifier: GPL-3.0-only */

#include "fake_power.h"

#include <stddef.h>

static int s_ready;   /* init ran */
static int s_init_ok; /* init reported success */
static int s_hold;    /* the latest requested hold */
static int s_locked;  /* the platform lock would be applied */
static unsigned s_inits;
static unsigned s_locks;
static unsigned s_unlocks;
static unsigned s_ticks;
static PowerPort s_port;

static int fake_init(void *ctx)
{
    (void)ctx;
    if (!__atomic_load_n(&s_ready, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&s_ready, 1, __ATOMIC_RELEASE);
        __atomic_fetch_add(&s_inits, 1, __ATOMIC_RELEASE);
    }
    return __atomic_load_n(&s_init_ok, __ATOMIC_ACQUIRE);
}

static void fake_set_hold(void *ctx, int held)
{
    (void)ctx;
    __atomic_store_n(&s_hold, held ? 1 : 0, __ATOMIC_RELEASE);
    if (!__atomic_load_n(&s_ready, __ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&s_init_ok, __ATOMIC_ACQUIRE))
        return;
    if (held && !__atomic_load_n(&s_locked, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&s_locked, 1, __ATOMIC_RELEASE);
        __atomic_fetch_add(&s_locks, 1, __ATOMIC_RELEASE);
    } else if (!held && __atomic_load_n(&s_locked, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&s_locked, 0, __ATOMIC_RELEASE);
        __atomic_fetch_add(&s_unlocks, 1, __ATOMIC_RELEASE);
    }
}

static void fake_tick(void *ctx)
{
    (void)ctx;
    if (__atomic_load_n(&s_hold, __ATOMIC_ACQUIRE))
        __atomic_fetch_add(&s_ticks, 1, __ATOMIC_RELEASE);
}

void fake_power_reset(void)
{
    __atomic_store_n(&s_ready, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_init_ok, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&s_hold, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_locked, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_inits, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_locks, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_unlocks, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_ticks, 0, __ATOMIC_RELEASE);
    s_port.ctx = NULL;
    s_port.init = fake_init;
    s_port.set_hold = fake_set_hold;
    s_port.tick = fake_tick;
}

PowerPort *fake_power_port(void)
{
    return &s_port;
}

void fake_power_set_init_ok(int ok)
{
    __atomic_store_n(&s_init_ok, ok ? 1 : 0, __ATOMIC_RELEASE);
}

int fake_power_held(void)
{
    return __atomic_load_n(&s_locked, __ATOMIC_ACQUIRE);
}

unsigned fake_power_inits(void)
{
    return __atomic_load_n(&s_inits, __ATOMIC_ACQUIRE);
}

unsigned fake_power_locks(void)
{
    return __atomic_load_n(&s_locks, __ATOMIC_ACQUIRE);
}

unsigned fake_power_unlocks(void)
{
    return __atomic_load_n(&s_unlocks, __ATOMIC_ACQUIRE);
}

unsigned fake_power_ticks(void)
{
    return __atomic_load_n(&s_ticks, __ATOMIC_ACQUIRE);
}
