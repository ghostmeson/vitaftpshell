/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_APP_APP_H
#define VFTP_APP_APP_H

#include "app/worker.h"
#include "core/handoff.h"
#include "core/uistate.h"
#include "platform/clock.h"
#include "platform/fs.h"
#include "platform/ime.h"
#include "platform/input.h"
#include "platform/log.h"
#include "platform/net.h"
#include "platform/power.h"
#include "platform/promoter.h"

/*
 * The frame loop and the one writer of UiState (outside the reducer). The app
 * polls input, decodes repeat, calls the reducer, pushes commands across the
 * handoff, drains events, and draws. It never opens a socket, touches a file,
 * or waits on the worker.
 *
 * `worker_thread` is 1 in the product. The host integration test passes 0 and
 * calls app_tick, which then drives worker_step inline; the same code paths
 * run either way.
 */

/* One frame: input, reducer, worker drain, draw. */
#define APP_FRAME_MS 16
/* U11/KTD7: the auto-suspend tick is one-shot; the main loop renews it while
 * the worker holds the console. */
#define APP_POWER_TICK_MS 10000

typedef struct {
    NetPort *net;
    FsPort *fs;
    InputPort *input;
    TextInputPort *ime;
    ClockPort *clock;
    LogPort *log;
    /* U3/KTD7: the shared power hold and the package utility. */
    PowerPort *power;
    PromoterPort *promoter;
    /* The adapter-owned install-tree path for the local `app0:` token; NULL
     * clears the alias for this app instance. */
    const char *install_alias;
    /* D113: the renderer's startup state. 1 when the system face loaded; 0
     * makes every write refuse while browsing still works. */
    int font_ready;
} AppPorts;

typedef struct App App;

App *app_create(const AppPorts *ports, int worker_thread);
int app_start(App *app);
/* One frame. Returns 0 when the app should exit. */
int app_tick(App *app);
void app_destroy(App *app);

/* Test and composition-root inspection. */
UiState *app_state(App *app);
Handoff *app_handoff(App *app);
Worker *app_worker(App *app);

#endif
