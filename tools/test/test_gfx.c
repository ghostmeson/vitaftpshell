/* SPDX-License-Identifier: GPL-3.0-only */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gfx/draw.h"
#include "gfx/file_icons.h"
#include "gfx/font.h"
#include "gfx/font_spleen.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "vita2d.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static void test_font(void)
{
    CHECK(font_width("ABCDEFGHIJ", 2.0f) == 118.0f);
    CHECK(font_width("", 2.0f) == 0.0f);

    char out[64];
    font_fit("SHORT", 2.0f, 200.0f, out, sizeof(out));
    CHECK(strcmp(out, "SHORT") == 0);

    font_fit("A VERY LONG FILE NAME THAT DOES NOT FIT", 2.0f, 80.0f, out,
             sizeof(out));
    CHECK(strlen(out) >= 2);
    CHECK(strcmp(out + strlen(out) - 2, "..") == 0);
    CHECK(font_width(out, 2.0f) <= 80.0f);

    font_fit("ABCDEFGHIJ", 2.0f, 5.0f, out, sizeof(out));
    CHECK(out[0] == '\0');
}

static void test_text_port(void)
{
    CHECK(draw_text_init() == 1);
    CHECK(draw_text_ready() == 1);
    CHECK(draw_text_native_height() == 18.0f);
    CHECK(draw_text_native_ascent() > 0.0f);

    float one = draw_text_width(18.0f, "M");
    float two = draw_text_width(36.0f, "M");
    CHECK(one > 0.0f);
    CHECK(two > one);

    /* Host Spleen stand-in: it has no CJK glyphs, so the port refuses and
     * the role draws one box per codepoint. The device PVF face draws or
     * boxes; M36 records the coverage. */
    CHECK(draw_text_codepoint_width(18.0f, 'A') > 0.0f);
    CHECK(draw_text_codepoint_width(18.0f, 0x4E00u) == 0.0f);
    CHECK(draw_text_codepoint_width(18.0f, 0x1D11Eu) == 0.0f);

    /* A refused codepoint measures as the box the role draw emits. */
    float box = draw_text_codepoint_width(18.0f, 'M');
    CHECK(font_width_role(TEXT_READING, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E",
                          TEXT_TRACK_NONE) == 3.0f * box);

    char cjk[64];
    font_fit_role(TEXT_READING,
                  "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E",
                  40.0f, cjk, sizeof(cjk), TEXT_TRACK_NONE);
    CHECK(strcmp(cjk + strlen(cjk) - 2, "..") == 0);
    CHECK(font_width_role(TEXT_READING, cjk, TEXT_TRACK_NONE) <= 40.0f);

    draw_text_set_ready_for_test(0);
    CHECK(draw_text_ready() == 0);
    draw_text(0.0f, 18.0f, 18.0f, C_WHITE, "M");
    draw_text_tracked(0.0f, 18.0f, 18.0f, 2.0f, C_WHITE, "AB");
    draw_text_set_ready_for_test(-1);
    CHECK(draw_text_ready() == 1);

    CHECK(type_spec(TEXT_READING) != NULL);
    CHECK(TEXT_PX == 18.0f);
    CHECK(type_spec(TEXT_HERO)->face == FONT_STENCIL);
    CHECK(type_spec(TEXT_HERO)->px == 5.0f);
    CHECK(type_spec(TEXT_HERO)->fallback_px == 5.0f);
    CHECK(type_spec(TEXT_EMPHASIS)->face == FONT_STENCIL);
    CHECK(type_spec(TEXT_EMPHASIS)->px == 3.0f);
    CHECK(type_spec(TEXT_TITLE)->face == FONT_STENCIL);
    CHECK(type_spec(TEXT_TITLE)->px == 2.0f);
    CHECK(type_spec(TEXT_READING)->face == FONT_SYSTEM);
    CHECK(type_spec(TEXT_READING)->px == 18.0f);
    CHECK(type_spec(TEXT_READING)->fallback_px == 1.5f);
    CHECK(type_spec(TEXT_LABEL)->face == FONT_STENCIL);
    CHECK(type_spec(TEXT_LABEL)->px == 1.5f);
    CHECK(type_spec(TEXT_SMALL)->face == FONT_STENCIL);
    CHECK(type_spec(TEXT_SMALL)->px == 1.5f);
    CHECK(type_spec(TEXT_ROLE_COUNT) == NULL);

    CHECK(font_height_role(TEXT_TITLE) == 14.0f);
    CHECK(font_height_role(TEXT_READING) == 18.0f);
    CHECK(font_ascent_role(TEXT_TITLE) == 14.0f);
    CHECK(font_ascent_role(TEXT_LABEL) == 10.5f);
    CHECK(font_ascent_role(TEXT_READING) == draw_text_native_ascent());
    CHECK(font_stencil_supports_exact("NO SUCH FILE") == 1);
    CHECK(font_stencil_supports_exact("no such file") == 0);
    CHECK(font_stencil_supports_exact("\xE6\x97\xA5") == 0);
    CHECK(font_stencil_supports_exact("A;B") == 0);

    float untracked = font_width_role(TEXT_TITLE, "AB", TEXT_TRACK_NONE);
    float tracked = font_width_role(TEXT_TITLE, "AB", TEXT_TRACK_TITLE);
    CHECK(tracked > untracked);

    char out[64];
    font_fit_role(TEXT_READING, "A very long mixed-case name that does not fit",
                  80.0f, out, sizeof(out), TEXT_TRACK_NONE);
    CHECK(strlen(out) >= 2);
    CHECK(strcmp(out + strlen(out) - 2, "..") == 0);
}

static void test_preview_image(void)
{
    unsigned char rgba[4 * 4 * 4];
    PreviewTrace t;
    unsigned n = 0;
    const LayoutRect *p;

    memset(rgba, 0, sizeof(rgba));
    for (int i = 0; i < 16; ++i) {
        rgba[i * 4 + 0] = 0x11;
        rgba[i * 4 + 1] = 0x22;
        rgba[i * 4 + 2] = 0x33;
        rgba[i * 4 + 3] = 0xFF;
    }

    preview_clear();
    preview_trace_reset();
    CHECK(draw_image_upload(rgba, 4, 4) == 1);
    draw_image(100.0f, 100.0f, 40.0f, 40.0f);
    CHECK(preview_trace_count() == 1);
    CHECK(preview_trace_get(0, &t) == 1);
    CHECK(t.kind == PREVIEW_TRACE_RECT);
    CHECK(fabsf(t.x - 100.0f) < 0.51f && fabsf(t.y - 100.0f) < 0.51f);
    CHECK(fabsf(t.w - 40.0f) < 0.51f && fabsf(t.h - 40.0f) < 0.51f);

    /* The uploaded bytes, not only the recorded rect: a real upload copies
     * RGBA rows and the shim composites them at the drawn rect. */
    const unsigned int *pixels = preview_pixels();
    int stride = preview_width();
    CHECK(pixels[(100 * stride) + 100] == 0xFF332211u);
    CHECK(pixels[(139 * stride) + 139] == 0xFF332211u);

    /* Release is idempotent and a released slot draws nothing. */
    draw_image_release();
    draw_image_release();
    preview_trace_reset();
    draw_image(0.0f, 0.0f, 10.0f, 10.0f);
    CHECK(preview_trace_count() == 0);

    /* Invalid and above-ceiling uploads refuse and draw nothing. */
    preview_trace_reset();
    CHECK(draw_image_upload(NULL, 4, 4) == 0);
    CHECK(draw_image_upload(rgba, 0, 4) == 0);
    CHECK(draw_image_upload(rgba, 4, 0) == 0);
    CHECK(draw_image_upload(rgba, DRAW_IMAGE_MAX_DIM + 1, 1) == 0);
    CHECK(draw_image_upload(rgba, 1, DRAW_IMAGE_MAX_DIM + 1) == 0);
    draw_image(0.0f, 0.0f, 10.0f, 10.0f);
    CHECK(preview_trace_count() == 0);

    /* The card covers the pane region and stops above the dock. */
    p = layout_regions(LAYOUT_PREVIEW, &n);
    CHECK(n == 1);
    CHECK(p[0].x >= LAYOUT_MARGIN);
    CHECK(p[0].y + p[0].h <= LAYOUT_DOCK_Y);
    CHECK(p[0].x + p[0].w <= LAYOUT_SCREEN_W - LAYOUT_MARGIN);
    CHECK(strcmp(layout_surface_name(LAYOUT_PREVIEW), "PREVIEW") == 0);
}

static void test_palette(void)
{
    CHECK(C_FIELD == 0xFF000000u);
    CHECK(C_PANEL == 0xFF120E0Du);
    CHECK(C_HAIR == 0xFF241D1Cu);
    CHECK(C_DIM == 0xFF7E706Eu);
    CHECK(C_WHITE == 0xFFF0EDEDu);
    CHECK(C_YELLOW == 0xFF0AEEFCu);
    CHECK(C_CYAN == 0xFFE8D82Au);
    CHECK(C_GREEN == 0xFF7AE03Bu);
    CHECK(C_GREEN_DIM == 0xFF5CA82Fu);
    CHECK(C_RED == 0xFF4D2EFFu);
    CHECK(C_CYAN_DIM == 0xFF8B8119u);
}

static void test_layout(void)
{
    for (int s = 0; s < LAYOUT_SURFACE_COUNT; ++s) {
        unsigned n = 0;
        const LayoutRect *r = layout_regions((LayoutSurface)s, &n);
        for (unsigned i = 0; i < n; ++i) {
            CHECK(r[i].x >= 0);
            CHECK(r[i].y >= 0);
            CHECK(r[i].w >= 0);
            CHECK(r[i].h >= 0);
            CHECK(r[i].x + r[i].w <= LAYOUT_SCREEN_W);
            CHECK(r[i].y + r[i].h <= LAYOUT_SCREEN_H);
        }
    }

    unsigned n = 0;
    const LayoutRect *w = layout_regions(LAYOUT_WORKSPACE, &n);
    CHECK(n == 5);
    CHECK(w[0].x == 0 && w[0].y == 0 && w[0].w == 960 && w[0].h == 64);
    CHECK(w[1].x == 18 && w[1].y == 76 && w[1].w == 456 && w[1].h == 352);
    CHECK(w[2].x == 486 && w[2].y == 76);
    CHECK(w[2].x == w[1].x + w[1].w + LAYOUT_GUTTER);
    CHECK(w[3].y == w[1].y + w[1].h + LAYOUT_DOCK_GAP);
    CHECK(strcmp(layout_surface_name(LAYOUT_WORKSPACE), "WORKSPACE") == 0);

    const LayoutRect *c = layout_regions(LAYOUT_CONFIRM, &n);
    CHECK(n == 1);
    CHECK(c[0].x == 180 && c[0].y == 112 && c[0].w == 600 && c[0].h == 320);
}

static void test_font_spleen(void)
{
    CHECK(FONT_SPLEEN_ROWS == 12);
    CHECK(FONT_SPLEEN_ASCENT == 9);
    CHECK(FONT_SPLEEN_DESCENT == 3);
    CHECK(FONT_SPLEEN_ADVANCE == 6);
    CHECK(FONT_SPLEEN_CAP == 8);
    CHECK(FONT_SPLEEN_XHEIGHT == 6);
    CHECK(FONT_SPLEEN_COUNT == 548);

    unsigned inked = 0;
    unsigned max_runs = 0;

    for (size_t i = 0; i < FONT_SPLEEN_COUNT; ++i) {
        const FontSpleenGlyph *g = &FONT_SPLEEN_GLYPHS[i];
        unsigned runs = 0;
        int any = 0;

        if (i > 0)
            CHECK(FONT_SPLEEN_GLYPHS[i - 1].cp < g->cp);

        for (int row = 0; row < FONT_SPLEEN_ROWS; ++row) {
            int prev = 0;

            CHECK((g->rows[row] & 0xC0u) == 0);
            if (g->rows[row] != 0)
                any = 1;

            for (int col = 0; col < FONT_SPLEEN_ADVANCE; ++col) {
                int bit = (g->rows[row] >> (FONT_SPLEEN_ADVANCE - 1 - col)) & 1;
                if (bit && !prev)
                    ++runs;
                prev = bit;
            }
        }

        inked += (unsigned)any;
        if (runs > max_runs)
            max_runs = runs;
    }

    CHECK(inked == 544);
    CHECK(max_runs > 0);
    CHECK(max_runs <= FONT_SPLEEN_MAX_RUNS);

    for (uint32_t cp = 0x20; cp <= 0x7E; ++cp)
        CHECK(font_spleen_lookup(cp) != NULL);
    for (uint32_t cp = 0xA0; cp <= 0xFF; ++cp)
        CHECK(font_spleen_lookup(cp) != NULL);

    static const uint8_t kA[FONT_SPLEEN_ROWS] = {0x00, 0x1C, 0x22, 0x22, 0x22,
                                                 0x3E, 0x22, 0x22, 0x22, 0x00,
                                                 0x00, 0x00};
    const uint8_t *a = font_spleen_lookup('A');
    CHECK(a != NULL);
    if (a != NULL)
        CHECK(memcmp(a, kA, sizeof(kA)) == 0);

    static const uint8_t kBlank[FONT_SPLEEN_ROWS] = {0};
    const uint8_t *space = font_spleen_lookup(' ');
    CHECK(space != NULL);
    if (space != NULL)
        CHECK(memcmp(space, kBlank, sizeof(kBlank)) == 0);

    CHECK(font_spleen_lookup(0x4E00u) == NULL);
}

static int nearf(float a, float b)
{
    return fabsf(a - b) <= 0.51f;
}

static int has_rect(float x, float y, float w, float h, uint32_t c)
{
    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;
        if (!preview_trace_get(i, &t))
            continue;
        if (t.kind == PREVIEW_TRACE_RECT && nearf(t.x, x) && nearf(t.y, y) &&
            nearf(t.w, w) && nearf(t.h, h) && t.color == c)
            return 1;
    }
    return 0;
}





static void test_font_stencil_ink(void)
{
    /* Pin the stencil's ink, not just its call path: 'A' at px 1. */
    preview_trace_reset();
    font_text("A", 10.0f, 20.0f, 1.0f, C_WHITE);

    CHECK(preview_trace_count() == 12);
    CHECK(has_rect(11.0f, 20.0f, 3.0f, 1.0f, C_WHITE)); /* 0x0E */
    CHECK(has_rect(10.0f, 21.0f, 1.0f, 1.0f, C_WHITE)); /* 0x11 */
    CHECK(has_rect(14.0f, 21.0f, 1.0f, 1.0f, C_WHITE));
    CHECK(has_rect(10.0f, 23.0f, 5.0f, 1.0f, C_WHITE)); /* 0x1F */
    CHECK(has_rect(10.0f, 26.0f, 1.0f, 1.0f, C_WHITE));
    CHECK(has_rect(14.0f, 26.0f, 1.0f, 1.0f, C_WHITE));
}

static FontFace s_last_face;
static float s_last_x;
static float s_last_y;
static float s_last_px;
static int s_last_role;
static float s_last_track;
static int s_trace_calls;

static void face_trace_hook(const char *text, float x, float y, float px,
                            uint32_t color, FontFace face, int role,
                            float track)
{
    (void)text;
    (void)color;
    s_last_face = face;
    s_last_x = x;
    s_last_y = y;
    s_last_px = px;
    s_last_role = role;
    s_last_track = track;
    s_trace_calls++;
}

static void test_font_trace_face(void)
{
    font_set_trace(face_trace_hook);
    s_trace_calls = 0;

    font_text("LABEL", 0.0f, 0.0f, 2.0f, C_WHITE);
    CHECK(s_trace_calls == 1);
    CHECK(s_last_face == FONT_STENCIL);

    font_text_role(TEXT_HERO, "ON", 0.0f, 0.0f, C_WHITE, TEXT_TRACK_NONE);
    CHECK(s_last_face == FONT_STENCIL);
    CHECK(nearf(s_last_px, 5.0f));

    font_text_face_baseline(FONT_STENCIL, "UP", 10.0f, 22.0f, 1.0f, C_WHITE);
    CHECK(s_last_face == FONT_STENCIL);
    CHECK(nearf(s_last_y, 15.0f));

    s_last_role = -99;
    s_last_track = 0.0f;
    font_text_role(TEXT_READING, "Readme.md", 0.0f, 8.5f, C_WHITE,
                   TEXT_TRACK_NONE);
    CHECK(s_last_face == FONT_SYSTEM);
    CHECK(s_last_role == TEXT_READING);
    CHECK(nearf(s_last_px, 18.0f));
    CHECK(nearf(s_last_y, 8.5f));

    font_text_role(TEXT_TITLE, "LOCAL", 0.0f, 8.0f, C_WHITE,
                   TEXT_TRACK_TITLE);
    CHECK(s_last_role == TEXT_TITLE);
    CHECK(nearf(s_last_track, 2.0f));

    font_wordmark("VITAFTPSHELL", 0.0f, 0.0f, C_YELLOW);
    CHECK(s_last_face == FONT_STENCIL);
    CHECK(s_last_role == -1);
    CHECK(nearf(s_last_px, 4.0f));

    font_text_runtime(TEXT_LABEL, "NO SUCH FILE", 0.0f, 100.0f, C_WHITE,
                      TEXT_TRACK_NONE);
    CHECK(s_last_face == FONT_STENCIL);
    CHECK(s_last_role == TEXT_LABEL);
    CHECK(nearf(s_last_px, 1.5f));
    CHECK(nearf(s_last_y, 89.5f));

    font_text_runtime(TEXT_LABEL, "no such file", 0.0f, 100.0f, C_WHITE,
                      TEXT_TRACK_NONE);
    CHECK(s_last_face == FONT_SYSTEM);
    CHECK(s_last_role == TEXT_READING);
    CHECK(nearf(s_last_px, 18.0f));
    CHECK(nearf(s_last_y, 86.5f));
    CHECK(font_width_runtime(TEXT_LABEL, "no such file", TEXT_TRACK_NONE) >
          font_width_runtime(TEXT_LABEL, "NO SUCH FILE", TEXT_TRACK_NONE));

    s_trace_calls = 0;
    font_text_runtime(TEXT_READING, "readme", 0.0f, 100.0f, C_WHITE,
                      TEXT_TRACK_NONE);
    CHECK(s_trace_calls == 1);
    CHECK(s_last_face == FONT_SYSTEM);

    {
        char fitted[64];
        float right_w;

        font_fit_runtime(TEXT_LABEL,
                         "A VERY LONG ALL CAPS NAME THAT WILL NOT FIT",
                         60.0f, fitted, sizeof(fitted), TEXT_TRACK_NONE);
        CHECK(strlen(fitted) >= 2);
        CHECK(strcmp(fitted + strlen(fitted) - 2, "..") == 0);
        CHECK(font_width_runtime(TEXT_LABEL, fitted, TEXT_TRACK_NONE) <=
              60.0f);

        right_w = font_width_runtime(TEXT_LABEL, "NO SUCH FILE",
                                     TEXT_TRACK_NONE);
        s_trace_calls = 0;
        font_text_runtime_right(TEXT_LABEL, "NO SUCH FILE", 200.0f, 100.0f,
                                C_WHITE, TEXT_TRACK_NONE);
        CHECK(s_trace_calls == 1);
        CHECK(s_last_face == FONT_STENCIL);
        CHECK(nearf(s_last_x, 200.0f - right_w));

        s_trace_calls = 0;
        font_text_runtime_fit(TEXT_LABEL, "no such file", 80.0f, fitted,
                              sizeof(fitted), 10.0f, 100.0f, C_WHITE,
                              TEXT_TRACK_NONE);
        CHECK(s_trace_calls == 1);
        CHECK(s_last_face == FONT_SYSTEM);
        CHECK(strlen(fitted) >= 2);
        CHECK(strcmp(fitted + strlen(fitted) - 2, "..") == 0);
    }

    draw_text_set_ready_for_test(0);
    font_text_role(TEXT_READING, "Readme.md", 0.0f, 8.5f, C_WHITE,
                   TEXT_TRACK_NONE);
    CHECK(s_last_face == FONT_STENCIL);
    CHECK(s_last_role == TEXT_READING);
    CHECK(nearf(s_last_px, 1.5f));
    CHECK(font_height_role(TEXT_READING) == 10.5f);
    draw_text_set_ready_for_test(-1);

    font_set_trace(NULL);
}

static void test_font_role_tofu(void)
{
    (void)draw_text_init();
    draw_text_set_ready_for_test(1);
    preview_trace_reset();
    font_text_role(TEXT_READING, "\xE4\xB8\x80", 10.0f, 20.0f, C_WHITE,
                   TEXT_TRACK_NONE);
    CHECK(preview_trace_count() == 4);
    CHECK(has_rect(11.0f, 22.5f, 7.0f, 1.0f, C_WHITE));
    CHECK(has_rect(11.0f, 31.5f, 7.0f, 1.0f, C_WHITE));
    CHECK(has_rect(11.0f, 22.5f, 1.0f, 10.0f, C_WHITE));
    CHECK(has_rect(17.0f, 22.5f, 1.0f, 10.0f, C_WHITE));
}

static void test_file_icons(void)
{
    CHECK(FILE_ICON_COUNT == 19);
    CHECK(file_icon_mask(FILE_ICON_COUNT) == NULL);
    CHECK(file_icon_mask((FileIcon)-1) == NULL);

    uint32_t hash = 2166136261u;

    for (int i = 0; i < FILE_ICON_COUNT; ++i) {
        const uint16_t *rows = file_icon_mask((FileIcon)i);
        int any = 0;

        CHECK(rows != NULL);
        if (rows == NULL)
            continue;

        for (int r = 0; r < 16; ++r) {
            if (rows[r] != 0)
                any = 1;
            hash = (hash ^ (rows[r] & 0xFFu)) * 16777619u;
            hash = (hash ^ (rows[r] >> 8)) * 16777619u;
        }
        CHECK(any);
    }

    /* Pinned so a hand-edited or re-rendered mask fails the gate. */
    CHECK(hash == 0x2FD670E3u);

    static const uint16_t kUp[16] = {
        0x0000, 0x0000, 0x0180, 0x03C0, 0x07E0, 0x0DB0, 0x1998, 0x1188,
        0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0180, 0x0000, 0x0000,
    };
    const uint16_t *up = file_icon_mask(FILE_ICON_UP);
    CHECK(up != NULL);
    if (up != NULL)
        CHECK(memcmp(up, kUp, sizeof(kUp)) == 0);

    preview_trace_reset();
    file_icon_draw(FILE_ICON_UP, 100.0f, 50.0f, C_WHITE);
    CHECK(has_rect(107.0f, 52.0f, 2.0f, 1.0f, C_WHITE));
    CHECK(has_rect(106.0f, 53.0f, 4.0f, 1.0f, C_WHITE));
    CHECK(has_rect(107.0f, 58.0f, 2.0f, 1.0f, C_WHITE));

    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;
        if (!preview_trace_get(i, &t))
            continue;
        CHECK(t.x >= 100.0f && t.y >= 50.0f);
        CHECK(t.x + t.w <= 116.0f && t.y + t.h <= 66.0f);
    }

    preview_trace_reset();
    file_icon_draw(FILE_ICON_COUNT, 0.0f, 0.0f, C_WHITE);
    CHECK(preview_trace_count() == 0);
}

static void test_card_geometry(void)
{
    unsigned n = 0;
    const LayoutRect *r = layout_regions(LAYOUT_PREVIEW, &n);
    CHECK(r != NULL && n == 1);
    LayoutRect preview = r[0];
    r = layout_regions(LAYOUT_CONFIRM, &n);
    CHECK(r != NULL && n == 1);
    LayoutRect confirm = r[0];
    LayoutRect surfaces[2] = {preview, confirm};
    LayoutRect frame;
    LayoutRect bar;
    LayoutRect body;
    LayoutRect shadow;

    for (int i = 0; i < 2; ++i) {
        LayoutRect safe = surfaces[i];

        frame = layout_card_frame(safe);
        CHECK(frame.x == safe.x + LAYOUT_CARD_FLOAT);
        CHECK(frame.y == safe.y + LAYOUT_CARD_FLOAT);
        CHECK(frame.w == safe.w - 2 * LAYOUT_CARD_FLOAT);
        CHECK(frame.h == safe.h - 2 * LAYOUT_CARD_FLOAT);
        CHECK(frame.w > 0 && frame.h > 0);
        CHECK(frame.x > safe.x && frame.y > safe.y);
        CHECK(frame.x + frame.w < safe.x + safe.w);
        CHECK(frame.y + frame.h < safe.y + safe.h);

        bar = layout_card_title_bar(safe);
        CHECK(bar.x == frame.x && bar.y == frame.y);
        CHECK(bar.w == frame.w && bar.h == LAYOUT_CARD_TITLE_H);
        /* R10: the card bar grows to 34 px. */
        CHECK(LAYOUT_CARD_TITLE_H == 34);
        CHECK(LAYOUT_CARD_TITLE_BASELINE > 0);
        CHECK(LAYOUT_CARD_TITLE_BASELINE < LAYOUT_CARD_TITLE_H);
        /* The 3.0 confirm title must sit inside the one shared bar. */
        CHECK(LAYOUT_CARD_TITLE_BASELINE >= (int)(FONT_GLYPH_H * 3.0f));

        body = layout_card_body(safe);
        CHECK(body.x == frame.x + LAYOUT_CARD_BODY_INSET);
        CHECK(body.y == frame.y + LAYOUT_CARD_BODY_TOP);
        CHECK(body.w == frame.w - 2 * LAYOUT_CARD_BODY_INSET);
        CHECK(body.h ==
              frame.h - LAYOUT_CARD_BODY_TOP - LAYOUT_CARD_BODY_INSET);
        CHECK(body.w > 0 && body.h > 0);
        CHECK(body.x > frame.x && body.y > frame.y);
        CHECK(body.x + body.w < frame.x + frame.w);
        CHECK(body.y + body.h < frame.y + frame.h);

        shadow = layout_card_shadow(safe);
        CHECK(shadow.x == frame.x + (int)CARD_SHADOW_DX);
        CHECK(shadow.y == frame.y + (int)CARD_SHADOW_DY);
        CHECK(shadow.w == frame.w && shadow.h == frame.h);
        /* The shadow is solid and bounded inside the safe area. */
        CHECK(shadow.x >= safe.x && shadow.y >= safe.y);
        CHECK(shadow.x + shadow.w <= safe.x + safe.w);
        CHECK(shadow.y + shadow.h <= safe.y + safe.h);
    }

    /* Pin the two settled DESIGN rects, not only their relationship. */
    frame = layout_card_frame(preview);
    CHECK(frame.x == 26 && frame.y == 84 && frame.w == 908 && frame.h == 336);
    body = layout_card_body(preview);
    CHECK(body.x == 40 && body.y == 119 && body.w == 880 && body.h == 287);
    shadow = layout_card_shadow(preview);
    CHECK(shadow.x == 32 && shadow.y == 90);
    CHECK(shadow.x + shadow.w == preview.x + preview.w - 2);
    CHECK(shadow.y + shadow.h == preview.y + preview.h - 2);

    frame = layout_card_frame(confirm);
    CHECK(frame.x == 188 && frame.y == 120 && frame.w == 584 && frame.h == 304);
    body = layout_card_body(confirm);
    CHECK(body.x == 202 && body.y == 155 && body.w == 556 && body.h == 255);
    shadow = layout_card_shadow(confirm);
    CHECK(shadow.x == 194 && shadow.y == 126);
    CHECK(shadow.x + shadow.w == confirm.x + confirm.w - 2);
    CHECK(shadow.y + shadow.h == confirm.y + confirm.h - 2);

    CHECK(LAYOUT_CARD_FLOAT > (int)CARD_SHADOW_DX);
    CHECK(CARD_SHADOW_DX > 0.0f);
    CHECK(CARD_SHADOW_DY > 0.0f);
    CHECK(CARD_SHADOW_ALPHA > 0.0f && CARD_SHADOW_ALPHA <= 1.0f);
    CHECK(CARD_SHADOW_COLOR == C_FIELD);
}

static void test_theme_draws(void)
{
    preview_clear();
    theme_panel((Rect){18, 76, 456, 352}, "LOCAL", C_CYAN,
                CHROME_SATELLITE);
    CHECK(preview_draw_calls() > 0);

    char buf[16];
    CHECK(theme_fmt_int(buf, sizeof(buf), 0, 0) == 0);
    CHECK(strcmp(buf, "--") == 0);
    CHECK(theme_fmt_int(buf, sizeof(buf), 7, 1) == 1);
    CHECK(strcmp(buf, "7") == 0);
}

int main(void)
{
    test_font();
    test_font_spleen();
    test_font_role_tofu();
    test_font_stencil_ink();
    test_text_port();
    test_file_icons();
    test_palette();
    test_layout();
    test_card_geometry();
    test_preview_image();
    test_theme_draws();
    test_font_trace_face();

    if (s_failures != 0) {
        fprintf(stderr, "test_gfx: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_gfx: OK\n");
    return 0;
}
