/* SPDX-License-Identifier: GPL-3.0-only */

#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "gfx/draw.h"
#include "gfx/theme.h"
#include "vita2d.h"

/*
 * U1's evidence: the two mask-backed primitives draw the falloff the console
 * draws, through the software shim's bilinear, tinted sampling (R1-R4, D155).
 * The shim models GXM's ONE/ONE additive path separately from the alpha path,
 * so the trace can prove the mask quads are not additive. The suite runs its
 * own process, so the mask lifecycle can be observed from init to shutdown.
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

/* Pure white keeps an alpha-blended pixel's red channel equal to its coverage. */
#define TEST_WHITE 0xFFFFFFFFu

/* A colour with three distinct channels proves the shim honours the tint. */
#define TEST_TINT 0xFF204080u /* ABGR: r 0x80, g 0x40, b 0x20 */

/* A mid-gray field distinguishes the alpha blend from the additive path. */
#define TEST_GRAY 0xFF646464u /* ABGR gray 100 */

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

static int green(uint32_t c)
{
    return (int)((c >> 8) & 0xFFu);
}

static int blue(uint32_t c)
{
    return (int)((c >> 16) & 0xFFu);
}

static void fill_gray(float x, float y, float w, float h)
{
    draw_rect(x, y, w, h, TEST_GRAY);
}

static void test_glow(void)
{
    PreviewTrace t;

    preview_clear();
    preview_trace_reset();
    draw_glow(100.0f, 100.0f, 200.0f, 200.0f, TEST_TINT, 1.0f);

    /* One draw, one trace record, carrying the tint and the alpha blend. */
    CHECK(preview_trace_count() == 1);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.kind == PREVIEW_TRACE_RECT);
    CHECK(nearf(t.x, 100.0f) && nearf(t.y, 100.0f));
    CHECK(nearf(t.w, 200.0f) && nearf(t.h, 200.0f));
    CHECK(t.color == TEST_TINT);
    CHECK(t.additive == 0);

    /*
     * The centre is the tint times the mask's centre alpha (about 0.96, so the
     * channels sit a few units low), and every corner is the field, which
     * proves the falloff reaches zero before the quad's edge (R1/R2). The three
     * channels stay distinct, so the shim honoured the tint.
     */
    CHECK(red(pixel_at(200, 200)) >= 118 && red(pixel_at(200, 200)) <= 126);
    CHECK(green(pixel_at(200, 200)) >= 57 && green(pixel_at(200, 200)) <= 65);
    CHECK(blue(pixel_at(200, 200)) >= 26 && blue(pixel_at(200, 200)) <= 34);
    CHECK(pixel_at(100, 100) == C_FIELD);
    CHECK(pixel_at(299, 100) == C_FIELD);
    CHECK(pixel_at(100, 299) == C_FIELD);
    CHECK(pixel_at(299, 299) == C_FIELD);

    /* The centre is brighter than a point halfway to the edge, and the edge
     * midpoint is all but gone: the alpha decreases outward. */
    CHECK(red(pixel_at(200, 200)) > red(pixel_at(200, 250)));
    CHECK(red(pixel_at(200, 250)) > red(pixel_at(200, 295)));

    /* No draw allocates: the two masks stay the only textures (R3). */
    for (int i = 0; i < 16; ++i)
        draw_glow(0.0f, 0.0f, 64.0f, 64.0f, TEST_WHITE, 0.12f);
    CHECK(preview_live_textures() == 2);
}

/*
 * A 0.12 glow over a mid-gray field: the centre is the tint blend at the mask
 * alpha, not the full tint, and the corners stay the field. The old additive
 * path (full RGB added) would read 228 at the centre; the alpha-scaled old
 * shim would read 115. Both fail the bounds.
 */
static void test_glow_over_gray(void)
{
    PreviewTrace t;
    uint32_t center;

    preview_clear();
    preview_trace_reset();
    fill_gray(100.0f, 100.0f, 200.0f, 200.0f);
    draw_glow(100.0f, 100.0f, 200.0f, 200.0f, TEST_TINT, 0.12f);

    CHECK(preview_trace_count() == 2);
    CHECK(preview_trace_get(1, &t) == 1);
    CHECK(t.additive == 0);
    CHECK((t.color >> 24) == 31u); /* 0.12 */
    CHECK((t.color & 0x00FFFFFFu) == (TEST_TINT & 0x00FFFFFFu));

    center = pixel_at(200, 200);
    CHECK(red(center) >= 101 && red(center) <= 105);
    CHECK(green(center) >= 94 && green(center) <= 98);
    CHECK(blue(center) >= 90 && blue(center) <= 94);
    CHECK(red(center) < 128); /* not the full tint */

    CHECK(pixel_at(100, 100) == TEST_GRAY);
    CHECK(pixel_at(299, 100) == TEST_GRAY);
    CHECK(pixel_at(100, 299) == TEST_GRAY);
    CHECK(pixel_at(299, 299) == TEST_GRAY);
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
    CHECK(t.additive == 0);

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
     * so adjacent rows move by at most two levels (R2). */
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

/*
 * The same two fades over a mid-gray field: the alpha blend lightens the field
 * toward the requested coverage, while the console's ONE/ONE additive path
 * would clamp the whole quad to white. This is the U1 grey-field guard.
 */
static void test_fade_over_gray(void)
{
    int prev = 256;
    int max_step = 0;

    preview_clear();
    fill_gray(100.0f, 50.0f, 400.0f, 400.0f);
    draw_fade(100.0f, 50.0f, 400.0f, 400.0f, TEST_WHITE, 1.0f, 0.0f);

    CHECK(red(pixel_at(300, 50)) >= 250); /* the top is the full wash */
    CHECK(red(pixel_at(300, 449)) >= 99 &&
          red(pixel_at(300, 449)) <= 103); /* the bottom is the field */

    for (int y = 0; y < 400; ++y) {
        int v = red(pixel_at(300, 50 + y));

        CHECK(v <= prev);
        if (prev <= 255 && prev - v > max_step)
            max_step = prev - v;
        prev = v;
    }
    CHECK(max_step <= 2);

    preview_clear();
    fill_gray(10.0f, 10.0f, 80.0f, 100.0f);
    draw_fade(10.0f, 10.0f, 80.0f, 100.0f, TEST_WHITE, 0.06f, 0.02f);
    CHECK(red(pixel_at(50, 10)) >= 106 && red(pixel_at(50, 10)) <= 111);
    CHECK(red(pixel_at(50, 109)) >= 100 && red(pixel_at(50, 109)) <= 104);
    CHECK(red(pixel_at(50, 10)) > red(pixel_at(50, 109)));
}

/*
 * The shim models GXM's ONE/ONE additive path for both textures and
 * rectangles: the source RGB is added at full strength and the alpha is
 * discarded. The alpha path keeps the 50% coverage. No production caller draws
 * additively after the fix; this calls the shim's blend entry directly.
 */
static void test_additive_model(void)
{
    PreviewTrace t;
    vita2d_texture *texture;

    preview_clear();
    draw_rect(10.0f, 10.0f, 100.0f, 100.0f, TEST_GRAY);
    preview_trace_reset();

    /* A 50% alpha rectangle under ONE/ONE adds white at full strength. */
    vita2d_set_blend_mode_add(1);
    vita2d_draw_rectangle(20.0f, 20.0f, 10.0f, 10.0f, 0x80FFFFFFu);
    vita2d_set_blend_mode_add(0);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.additive == 1);
    CHECK(red(pixel_at(25, 25)) == 255);

    /* The same rectangle under normal blending keeps its 50% coverage. */
    preview_trace_reset();
    vita2d_draw_rectangle(40.0f, 20.0f, 10.0f, 10.0f, 0x80FFFFFFu);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.additive == 0);
    CHECK(red(pixel_at(45, 25)) >= 176 && red(pixel_at(45, 25)) <= 179);

    /* A 50% alpha texture under ONE/ONE also adds the full RGB. */
    texture = vita2d_create_empty_texture(1, 1);
    CHECK(texture != NULL);
    if (texture == NULL)
        return;
    {
        unsigned char *data = vita2d_texture_get_datap(texture);

        CHECK(data != NULL);
        if (data != NULL) {
            data[0] = 0xFF;
            data[1] = 0xFF;
            data[2] = 0xFF;
            data[3] = 0x80;
        }
    }

    preview_trace_reset();
    vita2d_set_blend_mode_add(1);
    vita2d_draw_texture_tint_scale(texture, 60.0f, 20.0f, 10.0f, 10.0f,
                                   0xFFFFFFFFu);
    vita2d_set_blend_mode_add(0);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.additive == 1);
    CHECK(red(pixel_at(65, 25)) == 255);

    /* Under normal blending the same texture is half white. */
    preview_trace_reset();
    vita2d_draw_texture_tint_scale(texture, 80.0f, 20.0f, 10.0f, 10.0f,
                                   0xFFFFFFFFu);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.additive == 0);
    CHECK(red(pixel_at(85, 25)) >= 176 && red(pixel_at(85, 25)) <= 179);

    vita2d_free_texture(texture);
    CHECK(preview_live_textures() == 2);
}

static void test_degraded(void)
{
    PreviewTrace t;

    /* Release both masks. */
    draw_shutdown();
    CHECK(preview_live_textures() == 0);

    /* A glow with no mask draws nothing and does not crash (R3). */
    preview_clear();
    preview_trace_reset();
    draw_glow(10.0f, 10.0f, 100.0f, 100.0f, TEST_WHITE, 0.5f);
    CHECK(preview_trace_count() == 0);

    /* A fade with no mask falls back to the mean flat wash under the alpha
     * path (R3). */
    preview_clear();
    preview_trace_reset();
    draw_fade(10.0f, 20.0f, 100.0f, 30.0f, TEST_WHITE, 0.06f, 0.02f);
    CHECK(preview_trace_count() == 1);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.kind == PREVIEW_TRACE_RECT);
    CHECK(t.additive == 0);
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
    test_glow_over_gray();
    test_fade();
    test_fade_over_gray();
    test_additive_model();
    test_degraded();

    if (s_failures != 0) {
        fprintf(stderr, "test_draw_masks: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_draw_masks: OK\n");
    return 0;
}
