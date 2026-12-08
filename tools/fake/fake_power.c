/* SPDX-License-Identifier: GPL-3.0-only */

#include "fake_power.h"

#include <stddef.h>

static int s_held;
static unsigned s_locks;
static unsigned s_unlocks;
static unsigned s_ticks;
static PowerPort s_port;

static void fake_set_hold(void *ctx, int held)
{
    (void)ctx;
    if (held && !__atomic_load_n(&s_held, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&s_held, 1, __ATOMIC_RELEASE);
        __atomic_fetch_add(&s_locks, 1, __ATOMIC_RELEASE);
    } else if (!held && __atomic_load_n(&s_held, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&s_held, 0, __ATOMIC_RELEASE);
        __atomic_fetch_add(&s_unlocks, 1, __ATOMIC_RELEASE);
    }
}

static void fake_tick(void *ctx)
{
    (void)ctx;
    if (__atomic_load_n(&s_held, __ATOMIC_ACQUIRE))
        __atomic_fetch_add(&s_ticks, 1, __ATOMIC_RELEASE);
}

void fake_power_reset(void)
{
    __atomic_store_n(&s_held, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_locks, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_unlocks, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_ticks, 0, __ATOMIC_RELEASE);
    s_port.ctx = NULL;
    s_port.set_hold = fake_set_hold;
    s_port.tick = fake_tick;
}

PowerPort *fake_power_port(void)
{
    return &s_port;
}

int fake_power_held(void)
{
    return __atomic_load_n(&s_held, __ATOMIC_ACQUIRE);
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
