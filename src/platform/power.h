/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_PLATFORM_POWER_H
#define VFTP_PLATFORM_POWER_H

/*
 * The one power-hold port (U3, KTD7; D127). Policy decides when the console
 * must stay awake against idle auto-suspend; the adapter takes the platform
 * lock and renews the tick. The OLED-off and dimming timers are deliberately
 * outside this contract, so the screen may blank while an operation continues.
 * The hardware power button is not intercepted (D129).
 */
typedef struct PowerPort PowerPort;

struct PowerPort {
    void *ctx;
    /* One-time adapter setup. Returns 1 when the hold can be applied and 0
     * when the platform refused it. The app calls it once before the worker
     * starts; the adapter also calls it lazily, and never takes the platform
     * lock before it succeeds. Idempotent. */
    int (*init)(void *ctx);
    /* 1 takes the process-wide hold, 0 releases it. A release with no hold is
     * a no-op; a second take while held does not nest a second lock. */
    void (*set_hold)(void *ctx, int held);
    /* Renew the auto-suspend tick. A no-op while the hold is released. */
    void (*tick)(void *ctx);
};

#endif
