/* SPDX-License-Identifier: GPL-3.0-only */

#include "platform/psp2_power.h"

#include <psp2/kernel/processmgr.h>
#include <psp2/shellutil.h>

/*
 * The power hold follows VitaShell: `sceShellUtilLock(PS_BTN)` stops the
 * short power press from suspending, and a one-shot
 * `sceKernelPowerTick(DISABLE_AUTO_SUSPEND)` renewed every ten seconds stops
 * auto-suspend. OLED-off and dimming are untouched, so the panel may blank.
 *
 * The shell-event system must be initialized before the first lock:
 * `sceShellUtilInitEvents(0)` creates the events the lock acts on. b123
 * skipped it, the lock silently failed, and the power button suspended the
 * process with every job in it. VitaShell (`init.c`), pkgi, and h-encore all
 * initialize the events before their first shell lock (D127).
 *
 * [C] VitaShell's `utils.c` is the evidence for this pair, not a console run
 * by this project. The M68/M70 screen-off rows settle it.
 */

#define PSP2_POWER_EVENTS_UNKNOWN 0
#define PSP2_POWER_EVENTS_READY 1
#define PSP2_POWER_EVENTS_FAILED (-1)

static int s_events = PSP2_POWER_EVENTS_UNKNOWN;
/* The requested hold and the applied PS-button lock are separate: the tick
 * still runs when the lock is unavailable. */
static int s_hold;
static int s_locked;

static int power_init(void *ctx)
{
    (void)ctx;
    if (s_events == PSP2_POWER_EVENTS_UNKNOWN) {
        int rc = sceShellUtilInitEvents(0);
        s_events = rc >= 0 ? PSP2_POWER_EVENTS_READY
                           : PSP2_POWER_EVENTS_FAILED;
    }
    return s_events == PSP2_POWER_EVENTS_READY;
}

static void power_set_hold(void *ctx, int held)
{
    (void)ctx;
    s_hold = held ? 1 : 0;

    /* A failed setup disables the button lock, never the auto-suspend tick:
     * the two mechanisms fail independently. */
    if (s_hold && !power_init(ctx))
        return;

    if (s_hold && !s_locked) {
        int rc = sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
        if (rc >= 0)
            s_locked = 1;
    } else if (!s_hold && s_locked) {
        int rc = sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
        if (rc >= 0)
            s_locked = 0;
    }
}

static void power_tick(void *ctx)
{
    (void)ctx;
    if (!s_hold)
        return;
    (void)sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

PowerPort *psp2_power_port(void)
{
    static PowerPort port;
    port.ctx = NULL;
    port.init = power_init;
    port.set_hold = power_set_hold;
    port.tick = power_tick;
    return &port;
}
