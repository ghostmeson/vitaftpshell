/* SPDX-License-Identifier: GPL-3.0-only */

#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "gfx/draw.h"
#include "gfx/theme.h"
#include "vita2d.h"

/*
 * U10's evidence: the two mask-backed primitives draw the falloff the console
 * draws, through the software shim's bilinear, tinted sampling (R36-R39,
 * KTD9-KTD11, AE11). The suite runs its own process, so the mask lifecycle can
 * be observed from init to shutdown.
 */

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

/* Pure white keeps an additive pixel's red channel equal to its coverage. */
#define TEST_WHITE 0xFFFFFFFFu

/* A colour with three distinct channels proves the shim honours the tint. */
#define TEST_TINT 0xFF204080u /* ABGR: r 0x80, g 0x40, b 0x20 */

static int nearf(float a, float b)
{
    return fabsf(a - b) <= 0.51f;
}

static uint32_t pixel_at(int x, int y)
{
    return preview_pixels()[y * preview_width() + x];
}

static int red(uint32_t c)
{
    return (int)(c & 0xFFu);
}

static void test_glow(void)
{
    PreviewTrace t;

    preview_clear();
    preview_trace_reset();
    draw_glow(100.0f, 100.0f, 200.0f, 200.0f, TEST_TINT, 1.0f);

    /* One draw, one trace record, carrying the tint. */
    CHECK(preview_trace_count() == 1);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.kind == PREVIEW_TRACE_RECT);
    CHECK(nearf(t.x, 100.0f) && nearf(t.y, 100.0f));
    CHECK(nearf(t.w, 200.0f) && nearf(t.h, 200.0f));
    CHECK(t.color == TEST_TINT);

    /*
     * The centre is the tint times the mask's centre alpha (about 0.96, so the
     * channels sit a few units low), and every corner is the field, which
     * proves the falloff reaches zero before the quad's edge (R37). The three
     * channels stay distinct, so the shim honoured the tint (R39).
     */
    CHECK(red(pixel_at(200, 200)) >= 118 && red(pixel_at(200, 200)) <= 126);
    CHECK(((pixel_at(200, 200) >> 8) & 0xFFu) >= 57 &&
          ((pixel_at(200, 200) >> 8) & 0xFFu) <= 65);
    CHECK(((pixel_at(200, 200) >> 16) & 0xFFu) >= 26 &&
          ((pixel_at(200, 200) >> 16) & 0xFFu) <= 34);
    CHECK(pixel_at(100, 100) == C_FIELD);
    CHECK(pixel_at(299, 100) == C_FIELD);
    CHECK(pixel_at(100, 299) == C_FIELD);
    CHECK(pixel_at(299, 299) == C_FIELD);

    /* The centre is brighter than a point halfway to the edge, and the edge
     * midpoint is all but gone: the alpha decreases outward. */
    CHECK(red(pixel_at(200, 200)) > red(pixel_at(200, 250)));
    CHECK(red(pixel_at(200, 250)) > red(pixel_at(200, 295)));

    /* No draw allocates: the two masks stay the only textures (R38). */
    for (int i = 0; i < 16; ++i)
        draw_glow(0.0f, 0.0f, 64.0f, 64.0f, TEST_WHITE, 0.12f);
    CHECK(preview_live_textures() == 2);
}

static void test_fade(void)
{
    PreviewTrace t;
    int prev = 256;
    int max_step = 0;
    int distinct = 0;
    int last = -1;

    preview_clear();
    preview_trace_reset();
    draw_fade(100.0f, 50.0f, 400.0f, 400.0f, TEST_WHITE, 1.0f, 0.0f);

    CHECK(preview_trace_count() == 1);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.kind == PREVIEW_TRACE_RECT);
    CHECK(nearf(t.x, 100.0f) && nearf(t.y, 50.0f));
    CHECK(nearf(t.w, 400.0f) && nearf(t.h, 400.0f));
    CHECK(t.color == TEST_WHITE);

    for (int y = 0; y < 400; ++y) {
        int v = red(pixel_at(300, 50 + y));

        /* Monotone from the top alpha to the bottom alpha. */
        CHECK(v <= prev);
        if (prev <= 255 && prev - v > max_step)
            max_step = prev - v;
        if (v != last) {
            ++distinct;
            last = v;
        }
        prev = v;
    }

    /* The ends are the requested alphas. A 64-row mask over 400 rows would
     * show 64 plateaus under nearest sampling; bilinear sampling fills them,
     * so adjacent rows move by at most two levels (R39). */
    CHECK(prev <= 4);
    CHECK(red(pixel_at(300, 50)) >= 250);
    CHECK(max_step <= 2);
    CHECK(distinct >= 200);

    /* A short-span fade honours both ends of the pair, not just the top. */
    preview_clear();
    preview_trace_reset();
    draw_fade(10.0f, 10.0f, 80.0f, 100.0f, TEST_WHITE, 0.06f, 0.02f);
    CHECK(preview_trace_count() == 1);
    CHECK(red(pixel_at(50, 10)) >= 14 && red(pixel_at(50, 10)) <= 17);
    CHECK(red(pixel_at(50, 109)) >= 3 && red(pixel_at(50, 109)) <= 7);
    CHECK(red(pixel_at(50, 10)) > red(pixel_at(50, 109)));
}

static void test_degraded(void)
{
    PreviewTrace t;

    /* Release both masks. */
    draw_shutdown();
    CHECK(preview_live_textures() == 0);

    /* A glow with no mask draws nothing and does not crash (R38). */
    preview_clear();
    preview_trace_reset();
    draw_glow(10.0f, 10.0f, 100.0f, 100.0f, TEST_WHITE, 0.5f);
    CHECK(preview_trace_count() == 0);

    /* A fade with no mask falls back to the mean flat wash (R38). */
    preview_clear();
    preview_trace_reset();
    draw_fade(10.0f, 20.0f, 100.0f, 30.0f, TEST_WHITE, 0.06f, 0.02f);
    CHECK(preview_trace_count() == 1);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.kind == PREVIEW_TRACE_RECT);
    CHECK(((t.color >> 24) & 0xFFu) == 10u); /* mean 0.04 */
    CHECK(red(pixel_at(10, 20)) == 10);

    /* A second shutdown is idempotent. */
    draw_shutdown();
    draw_shutdown();
    CHECK(preview_live_textures() == 0);
}

int main(void)
{
    preview_set_scale(1);

    CHECK(draw_init() == 1);
    CHECK(preview_live_textures() == 2); /* the radial and the ramp */

    test_glow();
    test_fade();
    test_degraded();

    if (s_failures != 0) {
        fprintf(stderr, "test_draw_masks: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_draw_masks: OK\n");
    return 0;
}
