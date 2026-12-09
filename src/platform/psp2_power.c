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
 * [C] VitaShell's `utils.c` is the evidence for this pair, not a console run
 * by this project. The M-row for screen-off operation settles it.
 */

static int s_held;

static void power_set_hold(void *ctx, int held)
{
    (void)ctx;
    if (held && !s_held) {
        s_held = 1;
        (void)sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
    } else if (!held && s_held) {
        s_held = 0;
        (void)sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
    }
}

static void power_tick(void *ctx)
{
    (void)ctx;
    if (!s_held)
        return;
    (void)sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

PowerPort *psp2_power_port(void)
{
    static PowerPort port;
    port.ctx = NULL;
    port.set_hold = power_set_hold;
    port.tick = power_tick;
    return &port;
}
