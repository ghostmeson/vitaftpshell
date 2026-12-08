/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_PLATFORM_POWER_H
#define VFTP_PLATFORM_POWER_H

/*
 * The one power-hold port (U3, KTD7). Policy decides when the console must
 * stay awake; the adapter takes the platform lock and renews the tick. The
 * OLED-off and dimming timers are deliberately outside this contract, so the
 * screen may blank while an operation continues.
 */
typedef struct PowerPort PowerPort;

struct PowerPort {
    void *ctx;
    /* 1 takes the process-wide hold, 0 releases it. A release with no hold is
     * a no-op; a second take while held does not nest a second lock. */
    void (*set_hold)(void *ctx, int held);
    /* Renew the auto-suspend tick. A no-op while the hold is released. */
    void (*tick)(void *ctx);
};

#endif
