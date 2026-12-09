/* SPDX-License-Identifier: GPL-3.0-only */

#include "platform/psp2_promoter.h"

#include <string.h>

#include <psp2/promoterutil.h>
#include <psp2/sysmodule.h>

/*
 * The package utility is asynchronous: `scePromoterUtilityPromotePkgWithRif`
 * with sync 0 returns before the install finishes, and the caller polls
 * `scePromoterUtilityGetState` and `GetResult`. VitaShell's
 * `package_installer.c` is the working evidence for the init/load sequence.
 *
 * [C] The asynchronous mode and the Paf arguments have not run from this app
 * on hardware; the console install row settles both. Until then the adapter
 * reports the utility's own result and never turns a failed call into a
 * success.
 */

static void load_paf_args(uint32_t *argp)
{
    /* VitaShell's Paf load argument block. */
    argp[0] = 0x180000;
    argp[1] = (uint32_t)-1;
    argp[2] = (uint32_t)-1;
    argp[3] = 1;
    argp[4] = (uint32_t)-1;
    argp[5] = (uint32_t)-1;
}

static int load_paf(void)
{
    uint32_t argp[6];
    load_paf_args(argp);

    SceSysmoduleOpt opt;
    memset(&opt, 0, sizeof(opt));
    int result = 0;
    opt.flags = sizeof(opt);
    opt.result = &result;
    opt.unused[0] = (uint32_t)-1;
    opt.unused[1] = (uint32_t)-1;

    return sceSysmoduleLoadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF,
                                                 sizeof(argp), argp, &opt);
}

static int unload_paf(void)
{
    SceSysmoduleOpt opt;
    memset(&opt, 0, sizeof(opt));
    return sceSysmoduleUnloadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF,
                                                   0, NULL, &opt);
}

typedef struct {
    PromoterState state;
    int result;
    int paf_loaded;
    int promoter_loaded;
    int inited;
} Psp2Promoter;

static Psp2Promoter s_promoter;

static void promoter_release(void)
{
    if (s_promoter.inited) {
        (void)scePromoterUtilityExit();
        s_promoter.inited = 0;
    }
    if (s_promoter.promoter_loaded) {
        (void)sceSysmoduleUnloadModuleInternal(
            SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
        s_promoter.promoter_loaded = 0;
    }
    if (s_promoter.paf_loaded) {
        (void)unload_paf();
        s_promoter.paf_loaded = 0;
    }
}

static int promoter_start(void *ctx, const char *staging_dir)
{
    (void)ctx;
    memset(&s_promoter, 0, sizeof(s_promoter));
    s_promoter.state = PROMOTER_FAILED;

    if (staging_dir == NULL || staging_dir[0] == '\0') {
        s_promoter.result = -1;
        return 0;
    }

    int rc = load_paf();
    if (rc < 0) {
        s_promoter.result = rc;
        return 0;
    }
    s_promoter.paf_loaded = 1;

    rc = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
    if (rc < 0) {
        s_promoter.result = rc;
        promoter_release();
        return 0;
    }
    s_promoter.promoter_loaded = 1;

    rc = scePromoterUtilityInit();
    if (rc < 0) {
        s_promoter.result = rc;
        promoter_release();
        return 0;
    }
    s_promoter.inited = 1;

    rc = scePromoterUtilityPromotePkgWithRif(staging_dir, 0);
    if (rc < 0) {
        s_promoter.result = rc;
        promoter_release();
        return 0;
    }

    s_promoter.state = PROMOTER_RUNNING;
    s_promoter.result = 0;
    return 1;
}

static PromoterState promoter_state(void *ctx)
{
    (void)ctx;
    if (s_promoter.state != PROMOTER_RUNNING)
        return s_promoter.state;

    int state = 0;
    int rc = scePromoterUtilityGetState(&state);
    if (rc < 0) {
        s_promoter.state = PROMOTER_FAILED;
        s_promoter.result = rc;
        promoter_release();
        return s_promoter.state;
    }
    if (state != 0)
        return PROMOTER_RUNNING;

    int result = 0;
    rc = scePromoterUtilityGetResult(&result);
    if (rc < 0 || result < 0) {
        s_promoter.state = PROMOTER_FAILED;
        s_promoter.result = rc < 0 ? rc : result;
    } else {
        s_promoter.state = PROMOTER_DONE;
        s_promoter.result = result;
    }
    promoter_release();
    return s_promoter.state;
}

static int promoter_result(void *ctx)
{
    (void)ctx;
    return s_promoter.result;
}

PromoterPort *psp2_promoter_port(void)
{
    static PromoterPort port;
    port.ctx = NULL;
    port.start = promoter_start;
    port.state = promoter_state;
    port.result = promoter_result;
    return &port;
}
