/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_PLATFORM_PROMOTER_H
#define VFTP_PLATFORM_PROMOTER_H

/*
 * The Vita package utility (U3, KTD3). The adapter starts an asynchronous
 * promotion of an extracted package directory and reports its state and
 * result; the worker polls it from the install pump so the server, the
 * transfer lane, and the auto-suspend tick keep stepping.
 *
 * A start failure is immediate and already terminal. Once started, a caller
 * reads `state` until it leaves PROMOTER_RUNNING, then reads `result`.
 */
typedef enum {
    PROMOTER_IDLE = 0,
    PROMOTER_RUNNING,
    PROMOTER_DONE,
    PROMOTER_FAILED
} PromoterState;

typedef struct PromoterPort PromoterPort;

struct PromoterPort {
    void *ctx;
    /* Start `staging_dir` asynchronously. Returns 1 when the promotion is
     * running, 0 when the start itself failed (state is then FAILED). */
    int (*start)(void *ctx, const char *staging_dir);
    PromoterState (*state)(void *ctx);
    /* The utility's result, meaningful once state is DONE or FAILED. */
    int (*result)(void *ctx);
};

#endif
