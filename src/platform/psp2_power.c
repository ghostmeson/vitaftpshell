/* SPDX-License-Identifier: GPL-3.0-only */

#include "platform/psp2_power.h"

#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/shellutil.h>

/*
 * The power hold follows VitaShell: `sceShellUtilLock(PS_BTN)` covers the
 * system's home-button path, and a one-shot
 * `sceKernelPowerTick(DISABLE_AUTO_SUSPEND)` renewed every ten seconds stops
 * idle auto-suspend. OLED-off and dimming are untouched, so the panel may
 * blank. The hardware power button is left to the console: a manual press is
 * its normal standby (D129).
 *
 * The tick must not share the main loop. VitaShell runs it on a dedicated
 * `power_tick_thread` (`utils.c`), because the main loop can stall in the
 * display-off path: libvita2d's `vita2d_end_drawing` waits for vblank by
 * default, and the main-loop tick stops with it. The worker and server keep
 * running, but the console then follows the sleep timer. This adapter owns
 * the same independent thread (D128).
 *
 * The shell-event system must be initialized before the first lock:
 * `sceShellUtilInitEvents(0)` creates the events the lock acts on. b123
 * skipped it, the lock silently failed, and the system home-button path was
 * unprotected. VitaShell (`init.c`), pkgi, and h-encore all initialize the
 * events before their first shell lock (D127).
 *
 * [C] VitaShell's `utils.c` is the evidence for this pair, not a console run
 * by this project. The M68/M70 auto-suspend rows settle it. The b125 console
 * run confirmed the manual power press still sleeps; D129 accepts it.
 */

#define PSP2_POWER_EVENTS_UNKNOWN 0
#define PSP2_POWER_EVENTS_READY 1
#define PSP2_POWER_EVENTS_FAILED (-1)

#define PSP2_POWER_TICK_US (10u * 1000u * 1000u)
#define PSP2_POWER_THREAD_NAME "vftp_power_tick"
#define PSP2_POWER_THREAD_PRIORITY 0x10000100
#define PSP2_POWER_THREAD_STACK 0x40000

static int s_events = PSP2_POWER_EVENTS_UNKNOWN;
/* The requested hold and the applied PS-button lock are separate: the tick
 * still runs when the lock is unavailable. The worker writes `s_hold`; the
 * tick thread and the main-loop fallback read it. */
static int s_hold;
static int s_locked;
static SceUID s_tick_thread = -1;

static int power_init(void *ctx);

static int power_tick_thread(SceSize args, void *argp)
{
    (void)args;
    (void)argp;
    for (;;) {
        if (__atomic_load_n(&s_hold, __ATOMIC_ACQUIRE))
            (void)sceKernelPowerTick(
                SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        (void)sceKernelDelayThread(PSP2_POWER_TICK_US);
    }
    return 0;
}

static void power_start_tick_thread(void)
{
    if (s_tick_thread >= 0)
        return;

    SceUID thid = sceKernelCreateThread(
        PSP2_POWER_THREAD_NAME, power_tick_thread, PSP2_POWER_THREAD_PRIORITY,
        PSP2_POWER_THREAD_STACK, 0, 0, NULL);
    if (thid < 0)
        return;
    if (sceKernelStartThread(thid, 0, NULL) < 0) {
        (void)sceKernelDeleteThread(thid);
        return;
    }
    s_tick_thread = thid;
}

static int power_init(void *ctx)
{
    (void)ctx;
    if (s_events == PSP2_POWER_EVENTS_UNKNOWN) {
        int rc = sceShellUtilInitEvents(0);
        s_events = rc >= 0 ? PSP2_POWER_EVENTS_READY
                           : PSP2_POWER_EVENTS_FAILED;
    }
    if (s_events == PSP2_POWER_EVENTS_READY)
        power_start_tick_thread();
    return s_events == PSP2_POWER_EVENTS_READY;
}

static void power_set_hold(void *ctx, int held)
{
    (void)ctx;
    int hold = held ? 1 : 0;
    __atomic_store_n(&s_hold, hold, __ATOMIC_RELEASE);

    /* A failed setup disables the button lock, never the auto-suspend tick:
     * the two mechanisms fail independently. */
    if (hold && !power_init(ctx))
        return;

    if (hold && !s_locked) {
        int rc = sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
        if (rc >= 0)
            s_locked = 1;
    } else if (!hold && s_locked) {
        int rc = sceShellUtilUnlock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
        if (rc >= 0)
            s_locked = 0;
    }
}

static void power_tick(void *ctx)
{
    (void)ctx;
    /* The adapter thread is the guarantee; this main-loop call is a fallback
     * for a failed thread start and keeps the host contract simple. */
    if (!__atomic_load_n(&s_hold, __ATOMIC_ACQUIRE))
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
