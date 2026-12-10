/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/listing.h"
#include "core/uistate.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "render_trace.h"
#include "ui/dock.h"
#include "ui/parts.h"
#include "ui/render.h"
#include "ui/workspace.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static UiState s_state;
static UiRow s_rows[16];
static UiMark s_local_marks[16];
static UiMark s_remote_marks[16];
static UiMark s_local_right_marks[16];

static uint32_t trace_tint(uint32_t color, float alpha)
{
    return ((uint32_t)(alpha * 255.0f + 0.5f) << 24) |
           (color & 0x00FFFFFFu);
}

/* A mask-backed quad must draw through the alpha path, not the console's
 * ONE/ONE additive path (D155). */
static int trace_rect_is_alpha(float x, float y, float w, float h,
                               uint32_t color)
{
    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;

        if (!preview_trace_get(i, &t))
            continue;
        if (t.kind == PREVIEW_TRACE_RECT && near(t.x, x) && near(t.y, y) &&
            near(t.w, w) && near(t.h, h) && t.color == color)
            return t.additive == 0;
    }
    return 0;
}

static void row_init(int i, const char *name, UiRowType type, uint64_t size,
                     int size_known, int risk)
{
    memset(&s_rows[i], 0, sizeof(s_rows[i]));
    snprintf(s_rows[i].name, sizeof(s_rows[i].name), "%s", name);
    s_rows[i].type = (uint8_t)type;
    s_rows[i].size = size;
    s_rows[i].size_known = size_known;
    s_rows[i].risk = (uint8_t)risk;
}

static void setup(void)
{
    memset(&s_state, 0, sizeof(s_state));
    memset(s_rows, 0, sizeof(s_rows));
    memset(s_local_marks, 0, sizeof(s_local_marks));
    memset(s_remote_marks, 0, sizeof(s_remote_marks));
    memset(s_local_right_marks, 0, sizeof(s_local_right_marks));

    UiMark *marks[UI_PANE_COUNT] = {s_local_marks, s_remote_marks,
                                    s_local_right_marks};
    int caps[UI_PANE_COUNT] = {16, 16, 16};
    ui_state_init(&s_state, marks, caps);
    (void)draw_init();
    draw_text_set_ready_for_test(1);

    row_init(0, "..", UI_ROW_UP, 0, 0, 0);
    row_init(1, "VITAFTPSHELL", UI_ROW_DIR, 0, 0, 0);
    row_init(2, "A.TXT", UI_ROW_FILE, 10, 1, 0);
    for (int i = 3; i < 12; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "F%02d", i - 3);
        row_init(i, name, UI_ROW_FILE, (uint64_t)i, 1, 0);
    }

    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 12, 0);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_rows, 3, 0);

    UiPaneState *local = &s_state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path), "ux0:data");
    snprintf(local->free_text, sizeof(local->free_text), "23.4 GB");
    local->free_known = 1;

    UiPaneState *remote = &s_state.panes[UI_PANE_REMOTE];
    remote->connected = 1;
    snprintf(remote->path, sizeof(remote->path), "/GNU/");
    snprintf(remote->site, sizeof(remote->site), "FTP.GNU.ORG");

    snprintf(s_state.site_name, sizeof(s_state.site_name), "FTP.GNU.ORG");
    snprintf(s_state.site_host, sizeof(s_state.site_host), "ftp.gnu.org");
    s_state.site_port = 21;
    s_state.site_known = 1;

    s_state.server.run = UI_SERVER_OFF;
    s_state.server.port = 1337;

    trace_reset();
}

static int s_wordmark_text_seen;
static int s_wordmark_marks_before_text;

/* The font trace and the draw trace are separate arrays, so the header's draw
 * order is observed live: when the first wordmark run is traced, the glow must
 * already be in the draw trace (R40). */
static void trace_order_hook(const char *text, float x, float y, float px,
                             uint32_t color, FontFace face, int role,
                             float track)
{
    if (!s_wordmark_text_seen && text != NULL && face == FONT_STENCIL &&
        strcmp(text, "VITAFTPSHELL") == 0) {
        s_wordmark_text_seen = 1;
        s_wordmark_marks_before_text = preview_trace_count();
    }
    trace_text_hook(text, x, y, px, color, face, role, track);
}

static void render(void)
{
    s_wordmark_text_seen = 0;
    s_wordmark_marks_before_text = 0;
    trace_reset();
    font_set_trace(trace_order_hook);
    ui_render(&s_state);
}

static void test_nine_rows_and_scroll(void)
{
    setup();
    for (int i = 0; i < 12; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "F%02d", i);
        row_init(i, name, UI_ROW_FILE, (uint64_t)i, 1, 0);
    }
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 12, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    s_state.panes[UI_PANE_LOCAL].scroll = 0;
    render();

    /* Nine rows at the shared pitch from the band's body top y+52; the name's
     * draw origin is y+8.5 (R3). The tenth row scrolls. */
    CHECK(trace_text_at("F00", 60.0f, 136.5f));
    CHECK(trace_text_at_face("F00", 60.0f, 136.5f, FONT_SYSTEM));
    CHECK(trace_text_at("F07", 60.0f, 136.5f + 7.0f * (float)LAYOUT_ROW_H));
    CHECK(trace_text_at("F08", 60.0f, 136.5f + 8.0f * (float)LAYOUT_ROW_H));
    CHECK(!trace_has_text("F09"));
    CHECK(!trace_has_text("F10"));

    /* R4: the ninth row's bottom clears the pane floor by the shared token,
     * and the drawn window is the reducer's one scroll step. */
    {
        unsigned count = 0;
        const LayoutRect *regions =
            layout_regions(LAYOUT_WORKSPACE, &count);
        CHECK(regions != NULL && count >= 3);
        if (regions != NULL && count >= 3) {
            const LayoutRect *pane = &regions[1];
            float last_bottom = (float)(pane->y + LAYOUT_BAND_H) +
                                (float)UI_ROWS_VISIBLE *
                                    (float)LAYOUT_ROW_H;
            CHECK(UI_ROWS_VISIBLE == 9);
            CHECK((float)(pane->y + pane->h) - last_bottom >=
                  (float)LAYOUT_FLOOR_CLEARANCE);
        }
    }

    /* The overflow draws the scrollbar: track over the nine-row window, thumb
     * at the top for scroll 0. */
    CHECK(trace_has_rect(468.0f, 128.0f, 2.0f,
                         (float)UI_ROWS_VISIBLE * (float)LAYOUT_ROW_H,
                         C_HAIR));
    CHECK(trace_has_rect(468.0f, 128.0f, 2.0f, 216.0f, C_DIM));

    s_state.panes[UI_PANE_LOCAL].scroll = 2;
    render();
    CHECK(trace_text_at("F02", 60.0f, 136.5f));
    CHECK(trace_text_at("F09", 60.0f, 136.5f + 7.0f * (float)LAYOUT_ROW_H));
    CHECK(trace_text_at("F10", 60.0f, 136.5f + 8.0f * (float)LAYOUT_ROW_H));
    CHECK(!trace_text_at("F00", 60.0f, 136.5f));
    CHECK(!trace_has_text("F11"));

    /* Three steps of headroom: the thumb sits two thirds down the track. */
    CHECK(trace_has_rect(468.0f, 176.0f, 2.0f, 216.0f, C_DIM));
}

/* A kept aside names itself instead of showing a size (D81). */
static void test_aside_debris_mark(void)
{
    setup();
    row_init(2, "K.BIN.VFTP.OLD", UI_ROW_FILE, 5, 1, 0);
    s_rows[2].debris = 1;
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 3, 0);
    render();
    CHECK(trace_has_text("K.BIN.VFTP.OLD"));
    CHECK(trace_has_text_color("ASIDE", C_YELLOW));
    CHECK(!trace_has_text("5 B"));
}

static void test_truncation_and_value(void)
{
    setup();
    row_init(0, "THIS IS A VERY LONG FILE NAME THAT CANNOT FIT IN THE COLUMN",
             UI_ROW_FILE, 13002343, 1, 0);
    row_init(1, "SHORT.BIN", UI_ROW_FILE, 0, 0, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    s_state.panes[UI_PANE_LOCAL].scroll = 0;
    render();

    CHECK(trace_has_text_suffix(".."));
    CHECK(trace_text_at_face("SHORT.BIN", 60.0f, 168.5f, FONT_SYSTEM));
    CHECK(!trace_has_text("THIS IS A VERY LONG FILE NAME THAT CANNOT FIT IN THE COLUMN"));
    CHECK(trace_text_right("12.4 MB", 460.0f, 136.0f, TEXT_READING, C_WHITE));
    CHECK(trace_text_right("--", 460.0f, 168.0f, TEXT_READING, C_DIM));
}

static void test_active_pane(void)
{
    setup();
    s_state.active_pane = UI_PANE_LOCAL;
    render();
    CHECK(trace_has_line(18.0f, 76.0f, 18.0f + 456.0f - 14.0f, 76.0f,
                         C_YELLOW));
    CHECK(!trace_has_line(486.0f, 76.0f, 486.0f + 456.0f - 14.0f, 76.0f,
                          C_YELLOW));
    CHECK(trace_text_at_color("LOCAL", 32.0f, 80.0f, C_YELLOW));
    CHECK(trace_text_at_color("REMOTE", 500.0f, 80.0f, C_DIM));
    CHECK(trace_has_text_role("LOCAL", TEXT_TITLE));

    /* R36/KTD12: one fade above the active pane, its base at the pane's top
     * edge, and the two additive offset outlines are gone. */
    CHECK(trace_has_rect(18.0f, 76.0f - (float)LAYOUT_GLOW_H, 456.0f,
                         (float)LAYOUT_GLOW_H, C_YELLOW));
    CHECK(trace_rect_is_alpha(18.0f, 76.0f - (float)LAYOUT_GLOW_H, 456.0f,
                              (float)LAYOUT_GLOW_H, C_YELLOW));
    CHECK(!trace_has_rect(486.0f, 76.0f - (float)LAYOUT_GLOW_H, 456.0f,
                          (float)LAYOUT_GLOW_H, C_YELLOW));
    CHECK(!trace_has_line(16.0f, 74.0f, 16.0f + 456.0f - 14.0f, 74.0f,
                          draw_dim(C_YELLOW, 0.22f)));
    CHECK(!trace_has_line(17.0f, 75.0f, 17.0f + 456.0f - 14.0f, 75.0f,
                          draw_dim(C_YELLOW, 0.14f)));
    /* R5: one 1 px stroke. The offset-1 second pass is gone, so no yellow
     * line sits at y=77 or x=19 and the pixel column shows one run. */
    CHECK(!trace_has_line(19.0f, 77.0f, 461.0f, 77.0f, C_YELLOW));
    CHECK(!trace_has_line(19.0f, 429.0f, 19.0f, 77.0f, C_YELLOW));
    {
        const uint32_t *fb = preview_pixels();
        int width = preview_width();

        CHECK((fb[76 * width + 250] & 0xFFu) > 200);
        CHECK((fb[77 * width + 250] & 0xFFu) < 64);
        CHECK((fb[200 * width + 18] & 0xFFu) > 200);
        CHECK((fb[200 * width + 19] & 0xFFu) < 64);
    }
    /* The fade's base is the bright end: the pixel beside the pane's top edge
     * is warmer than the one at the header gap. */
    {
        const uint32_t *fb = preview_pixels();
        int width = preview_width();
        int gap = (int)(fb[65 * width + 250] & 0xFFu);
        int base = (int)(fb[75 * width + 250] & 0xFFu);

        CHECK(base > gap);
    }

    s_state.active_pane = UI_PANE_REMOTE;
    render();
    CHECK(trace_has_line(486.0f, 76.0f, 486.0f + 456.0f - 14.0f, 76.0f,
                         C_YELLOW));
    CHECK(!trace_has_line(18.0f, 76.0f, 18.0f + 456.0f - 14.0f, 76.0f,
                          C_YELLOW));
    CHECK(trace_text_at_color("REMOTE", 500.0f, 80.0f, C_YELLOW));
    CHECK(trace_text_at_face("REMOTE", 500.0f, 80.0f, FONT_STENCIL));
    CHECK(trace_text_at_color("LOCAL", 32.0f, 80.0f, C_DIM));
    /* The inactive pane keeps its single cyan-dim stroke. */
    CHECK(trace_has_line(18.0f, 76.0f, 460.0f, 76.0f,
                         draw_dim(C_CYAN, 0.45f)));
    CHECK(!trace_has_line(487.0f, 77.0f, 929.0f, 77.0f, C_YELLOW));
    CHECK(!trace_has_line(487.0f, 429.0f, 487.0f, 77.0f, C_YELLOW));
    {
        const uint32_t *fb = preview_pixels();
        int width = preview_width();

        CHECK((fb[76 * width + 700] & 0xFFu) > 200);
        CHECK((fb[77 * width + 700] & 0xFFu) < 64);
        CHECK((fb[200 * width + 486] & 0xFFu) > 200);
        CHECK((fb[200 * width + 487] & 0xFFu) < 64);
    }
    CHECK(trace_has_rect(486.0f, 76.0f - (float)LAYOUT_GLOW_H, 456.0f,
                         (float)LAYOUT_GLOW_H, C_YELLOW));
    CHECK(!trace_has_rect(18.0f, 76.0f - (float)LAYOUT_GLOW_H, 456.0f,
                          (float)LAYOUT_GLOW_H, C_YELLOW));
}

static void test_first_2000(void)
{
    setup();
    s_state.panes[UI_PANE_LOCAL].truncated = 1;
    s_state.active_pane = UI_PANE_LOCAL;
    render();

    CHECK(trace_text_right("FIRST 2000", 460.0f, 80.0f, TEXT_LABEL,
                           C_YELLOW));

    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.panes[UI_PANE_LOCAL].marks = s_local_marks;
    s_state.panes[UI_PANE_LOCAL].mark_count = 1;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/A.TXT");
    s_local_marks[0].size = 10;
    s_local_marks[0].size_known = 1;
    s_state.panes[UI_PANE_LOCAL].marked_bytes = 10;
    s_state.panes[UI_PANE_LOCAL].marked_bytes_known = 1;
    render();
    CHECK(trace_has_text_prefix("1 MARKED"));
    CHECK(trace_has_text_prefix_color("FIRST 2000", C_YELLOW));
    CHECK(trace_text_right("FIRST 2000  1 MARKED  10 B", 460.0f, 80.0f,
                           TEXT_LABEL, C_YELLOW));
}

static void test_risk_mark(void)
{
    setup();
    row_init(1, "BOOT_CONFIG.TXT", UI_ROW_FILE, 4, 1, 1);
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    render();

    CHECK(trace_has_rect_within(49.0f, 164.0f, 8.0f, 8.0f, C_RED));
    CHECK(!trace_has_rect_within(49.0f, 164.0f, 8.0f, 8.0f, C_YELLOW));
    CHECK(trace_has_rect_within(48.0f, 163.0f, 10.0f, 10.0f, C_FIELD));
    CHECK(trace_text_at("BOOT_CONFIG.TXT", 60.0f, 168.5f));
    CHECK(!trace_has_rect_within(49.0f, 132.0f, 8.0f, 8.0f, C_RED));
}

/* R21: the dock's third line is the runtime runs at y 483 plus the
 * reading-face badge name on the same baseline (traced 3 px higher). */
static int dock_line3_run_count(void)
{
    int n = 0;

    for (int i = 0; i < s_trace_text_count; ++i) {
        if (near(s_trace_text[i].y, 483.0f) || near(s_trace_text[i].y, 480.0f))
            n++;
    }
    return n;
}

static void test_dock_states(void)
{
    setup();
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.dock.state = UI_DOCK_IDLE;
    render();
    CHECK(trace_text_at_color("IDLE", 32.0f, 450.0f, C_DIM));
    CHECK(trace_text_at_face("IDLE", 32.0f, 450.0f, FONT_STENCIL));
    CHECK(trace_has_text_role("LOCAL", TEXT_TITLE));
    CHECK(trace_has_text_role("ux0:data", TEXT_READING));
    CHECK(trace_has_text("NO MARKS"));

    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.active = 1;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "FILE.BIN");
    s_state.dock.done = 50;
    s_state.dock.total = 100;
    s_state.dock.total_known = 1;
    s_state.dock.item_index = 1;
    s_state.dock.item_total = 2;
    s_state.dock.rate = 1024;
    s_state.dock.rate_known = 1;
    render();
    CHECK(trace_text_at_color("DOWNLOAD", 32.0f, 450.0f, C_YELLOW));
    CHECK(trace_text_at_face("DOWNLOAD", 32.0f, 450.0f, FONT_STENCIL));
    CHECK(trace_has_text_role("FILE.BIN", TEXT_READING));
    CHECK(trace_has_text("FILE.BIN"));
    CHECK(trace_has_text("1 OF 2"));
    CHECK(trace_has_text("50 B OF 100 B"));
    CHECK(trace_has_text("50%"));
    CHECK(trace_has_text("1.0 KB/S"));

    s_state.dock.total_known = 0;
    render();
    CHECK(trace_has_text("50 B OF --"));
    CHECK(trace_has_text_color("--", C_WHITE));

    /* KTD5/R24: the folder job's phase word comes first and hides the bar. */
    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.active = 1;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "SRC");
    s_state.dock.item_total = 3;
    s_state.dock.phase = XFER_PHASE_SCAN;
    s_state.dock.phase_known = 1;
    s_state.dock.phase_count = 7;
    s_state.dock.phase_count_known = 1;
    render();
    CHECK(trace_text_at_color("SCANNING", 32.0f, 450.0f, C_YELLOW));
    /* R24/DESIGN: a phase reports its count, never a byte figure. */
    CHECK(trace_has_text("7 FOLDERS"));
    CHECK(!trace_has_text("7 B OF"));

    s_state.dock.phase = XFER_PHASE_VERIFY;
    render();
    CHECK(trace_text_at_color("VERIFYING", 32.0f, 450.0f, C_YELLOW));

    s_state.dock.phase = XFER_PHASE_DELETE;
    s_state.dock.item_total = 5;
    s_state.dock.phase_count = 3;
    s_state.dock.phase_count_known = 1;
    render();
    CHECK(trace_text_at_color("DELETING", 32.0f, 450.0f, C_YELLOW));
    CHECK(trace_has_text("3 SOURCES"));

    /* A verified move's terminal is MOVED. */
    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_DONE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.move = 1;
    s_state.dock.phase = XFER_PHASE_DELETE;
    s_state.dock.phase_known = 1;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "SRC");
    s_state.dock.item_index = 1;
    s_state.dock.item_total = 1;
    render();
    CHECK(trace_text_at_color("MOVED", 32.0f, 450.0f, C_GREEN));

    /* R24: a cancelled job keeps its terminal: CANCELLED n OF m in white. */
    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_DONE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    s_state.dock.cancelled = 1;
    s_state.dock.item_index = 2;
    s_state.dock.item_total = 5;
    s_state.dock.notice = 1;
    snprintf(s_state.dock.message, sizeof(s_state.dock.message), "CANCELLED");
    render();
    CHECK(trace_has_text_color("CANCELLED", C_WHITE));
    CHECK(trace_has_text("2 OF 5 ITEMS"));

    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_DONE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "FILE.BIN");
    s_state.dock.total = 1024;
    s_state.dock.total_known = 1;
    s_state.dock.item_index = 2;
    s_state.dock.item_total = 2;
    s_state.dock.elapsed_ms = 64000;
    s_state.dock.elapsed_known = 1;
    s_state.dock.rate = 1024;
    s_state.dock.rate_known = 1;
    render();
    CHECK(trace_text_at_color("DOWNLOADED", 32.0f, 450.0f, C_GREEN));
    CHECK(trace_has_text("2 ITEMS"));
    CHECK(trace_has_text_face("2 ITEMS", FONT_STENCIL));
    CHECK(trace_has_text("1.0 KB IN 00:01:04"));
    CHECK(trace_has_text("1.0 KB/S AVG"));

    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_DONE;
    s_state.dock.direction = XFER_DIR_LOCAL_COPY;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "FILE.BIN");
    snprintf(s_state.dock.message, sizeof(s_state.dock.message),
             "DESTINATION RENAME FAILED");
    s_state.dock.item_total = 3;
    s_state.dock.failed = 1;
    render();
    CHECK(trace_text_at_color("FAILED", 32.0f, 450.0f, C_RED));
    CHECK(!trace_has_text("COPIED"));
    CHECK(trace_has_text("DESTINATION RENAME FAILED"));

    /* A partial batch keeps the operation word, in yellow. */
    s_state.dock.item_index = 2;
    render();
    CHECK(trace_text_at_color("COPIED", 32.0f, 450.0f, C_YELLOW));
    CHECK(trace_has_text("2 OF 3 ITEMS"));

    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_FAILED;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "FILE.BIN");
    snprintf(s_state.dock.message, sizeof(s_state.dock.message),
             "DATA CONNECTION TIMED OUT");
    s_state.dock.done = 50;
    s_state.dock.total = 100;
    s_state.dock.total_known = 1;
    render();
    CHECK(trace_text_at_color("FAILED", 32.0f, 450.0f, C_RED));
    CHECK(trace_has_text("DATA CONNECTION TIMED OUT"));
    CHECK(trace_text_at_color("NO PARTIAL KEPT", 928.0f -
                              font_width_role(TEXT_LABEL, "NO PARTIAL KEPT", TEXT_TRACK_NONE),
                              483.0f, C_DIM));

    /* A complete download whose final reply never arrived keeps the file, so
     * the dock keeps the operation word in yellow and drops the no-partial
     * claim (D89). */
    s_state.dock.file_kept = 1;
    snprintf(s_state.dock.message, sizeof(s_state.dock.message),
             "FINAL REPLY MISSING");
    render();
    CHECK(trace_text_at_color("DOWNLOADED", 32.0f, 450.0f, C_YELLOW));
    CHECK(trace_has_text("FINAL REPLY MISSING"));
    CHECK(!trace_has_text("NO PARTIAL KEPT"));

    /* Both lanes: the network lane keeps the full dock and the local lane is a
     * cyan badge on line three. */
    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "REMOTE.BIN");
    s_state.dock.total = 100;
    s_state.dock.total_known = 1;
    memset(&s_state.local_dock, 0, sizeof(s_state.local_dock));
    s_state.local_dock.active = 1;
    s_state.local_dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.direction = XFER_DIR_LOCAL_COPY;
    snprintf(s_state.local_dock.name, sizeof(s_state.local_dock.name),
             "LOCAL.BIN");
    s_state.local_dock.item_index = 1;
    s_state.local_dock.item_total = 2;
    s_state.local_shown = 1;
    s_state.dock_primary = UI_DOCK_LANE_NETWORK;
    render();
    CHECK(trace_text_at_color("DOWNLOAD", 32.0f, 450.0f, C_YELLOW));
    CHECK(trace_has_text("LOCAL 1/2"));
    CHECK(trace_has_text_color("LOCAL 1/2", C_CYAN));
    CHECK(trace_has_text_face("LOCAL 1/2", FONT_STENCIL));
    /* R21: both lanes run, so the badge keeps its count and drops the local
     * filename; the network lane already owns the subject. The line goes from
     * five runs (bytes, percent, rate, count, name) to four. */
    CHECK(!trace_has_text("LOCAL.BIN"));
    {
        float prefix_w = font_width_role(TEXT_LABEL, "LOCAL 1/2",
                                        TEXT_TRACK_NONE);
        CHECK(trace_text_at("LOCAL 1/2", 928.0f - prefix_w, 483.0f));
    }
    CHECK(dock_line3_run_count() == 4);

    /* The local lane alone takes the full dock. */
    s_state.dock.active = 0;
    s_state.dock.state = UI_DOCK_IDLE;
    s_state.dock_primary = UI_DOCK_LANE_LOCAL;
    render();
    CHECK(trace_text_at_color("COPY", 32.0f, 450.0f, C_YELLOW));
    CHECK(!trace_has_text("LOCAL 1/2"));

    /* Its terminal persists with its own word. */
    s_state.local_dock.active = 0;
    s_state.local_dock.state = UI_DOCK_DONE;
    s_state.local_dock.item_index = 2;
    s_state.local_dock.failed = 0;
    render();
    CHECK(trace_text_at_color("COPIED", 32.0f, 450.0f, C_GREEN));

    /* A waiting local lane shows its yellow badge even before it starts. */
    memset(&s_state.local_dock, 0, sizeof(s_state.local_dock));
    s_state.local_dock.waiting = 1;
    s_state.local_shown = 1;
    s_state.dock.active = 0;
    s_state.dock.state = UI_DOCK_IDLE;
    s_state.dock_primary = UI_DOCK_LANE_NETWORK;
    render();
    CHECK(trace_has_text("LOCAL WAITING"));
    CHECK(trace_has_text_color("LOCAL WAITING", C_YELLOW));

    /* A finished local batch keeps its terminal badge while the network lane
     * runs; the word is past tense once the batch has stopped. */
    s_state.dock.active = 1;
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock_primary = UI_DOCK_LANE_NETWORK;
    s_state.local_dock.waiting = 0;
    s_state.local_dock.active = 0;
    s_state.local_dock.state = UI_DOCK_DONE;
    render();
    CHECK(trace_has_text("LOCAL DONE"));
    CHECK(trace_has_text_color("LOCAL DONE", C_DIM));

    s_state.local_dock.state = UI_DOCK_FAILED;
    render();
    CHECK(trace_has_text("LOCAL FAILED"));
    CHECK(trace_has_text_color("LOCAL FAILED", C_RED));

    s_state.local_dock.state = UI_DOCK_DONE;
    s_state.local_dock.cancelled = 1;
    render();
    CHECK(trace_has_text("LOCAL CANCELLED"));
    CHECK(trace_has_text_color("LOCAL CANCELLED", C_WHITE));

    s_state.dock.active = 0;
    s_state.dock.state = UI_DOCK_IDLE;
    s_state.local_dock.cancelled = 0;
    s_state.local_dock.waiting = 1;

    /* A solo waiting lane owns the panel, not a badge over the idle dock. */
    s_state.dock.active = 0;
    s_state.dock.state = UI_DOCK_IDLE;
    s_state.dock_primary = UI_DOCK_LANE_LOCAL;
    render();
    CHECK(trace_text_at_color("WAITING", 32.0f, 450.0f, C_YELLOW));
    CHECK(!trace_has_text("LOCAL WAITING"));

    /* The network lane can wait on a held path too. */
    s_state.local_shown = 0;
    s_state.local_dock.waiting = 0;
    s_state.dock.waiting = 1;
    s_state.dock_primary = UI_DOCK_LANE_NETWORK;
    render();
    CHECK(trace_text_at_color("WAITING", 32.0f, 450.0f, C_YELLOW));
    CHECK(trace_has_text("NETWORK"));

    /* R7: a long active name is fitted before the right readouts. */
    setup();
    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_ACTIVE;
    s_state.dock.active = 1;
    s_state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name),
             "A VERY LONG TRANSFER NAME THAT HAS TO END IN DOTS SOMEWHERE BECAUSE IT KEEPS GOING.TXT");
    s_state.dock.item_index = 1;
    s_state.dock.item_total = 2;
    render();
    const TraceText *subject = trace_find_text_prefix("A VERY LONG");
    CHECK(subject != NULL);
    if (subject != NULL) {
        CHECK(subject->role == TEXT_READING);
        CHECK(strcmp(subject->text + strlen(subject->text) - 2, "..") == 0);
        float readout = font_width_role(TEXT_LABEL, "1 OF 2",
                                        TEXT_TRACK_NONE);
        CHECK(subject->x + font_width_role(TEXT_READING, subject->text,
                                            TEXT_TRACK_NONE) <=
              928.0f - readout - 12.0f);
    }
    CHECK(trace_has_text("1 OF 2"));

    setup();
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    s_state.dock.state = UI_DOCK_IDLE;
    render();
    CHECK(trace_text_at_color("IDLE", 32.0f, 450.0f, C_DIM));
    CHECK(trace_has_text("REMOTE"));
    CHECK(trace_has_text("NO MARKS"));
    CHECK(trace_has_text("NO SELECTION"));
}

/* The identity lines are the runs at y 22, 25.5, and 46. Runs on one line must
 * not overlap horizontally; the two lines are separated vertically. */
static int header_identity_runs_disjoint(void)
{
    for (int i = 0; i < s_trace_text_count; ++i) {
        float yi = s_trace_text[i].y;
        if (!near(yi, 22.0f) && !near(yi, 25.5f) && !near(yi, 46.0f))
            continue;
        for (int j = i + 1; j < s_trace_text_count; ++j) {
            float yj = s_trace_text[j].y;
            int line_i;
            int line_j;
            float wi;
            float wj;

            if (!near(yj, 22.0f) && !near(yj, 25.5f) && !near(yj, 46.0f))
                continue;
            line_i = yi < 32.0f ? 0 : 1;
            line_j = yj < 32.0f ? 0 : 1;
            if (line_i != line_j)
                continue;
            wi = font_width_role((TextRole)s_trace_text[i].role,
                                 s_trace_text[i].text,
                                 s_trace_text[i].track);
            wj = font_width_role((TextRole)s_trace_text[j].role,
                                 s_trace_text[j].text,
                                 s_trace_text[j].track);
            if (s_trace_text[i].x < s_trace_text[j].x + wj &&
                s_trace_text[j].x < s_trace_text[i].x + wi)
                return 0;
        }
    }
    return 1;
}

static float header_server_x(const char *word)
{
    float rx = (float)LAYOUT_RIGHT;

    rx -= font_width_role(TEXT_SMALL, "1 CLIENT", TEXT_TRACK_NONE) + 12.0f;
    rx -= font_width_role(TEXT_SMALL, word, TEXT_TRACK_NONE);
    return rx - 12.0f -
           font_width_role(TEXT_SMALL, "SERVER", TEXT_TRACK_NONE);
}

static void test_header(void)
{
    setup();
    s_state.server.run = UI_SERVER_ON;
    s_state.server.clients = 1;
    s_state.panes[UI_PANE_REMOTE].connected = 1;
    render();

    CHECK(trace_text_at("WORKSPACE", 18.0f, 42.0f));
    CHECK(trace_has_text_role("WORKSPACE", TEXT_TITLE));

    /* R36/R40/KTD12: one radial glow behind the stencil, the chromatic pair at
     * +-2, the solid run, and no hard-offset copy. The glow must already be in
     * the draw trace when the first wordmark run is measured. */
    {
        const float pad = 20.0f;
        float text_w = font_width("VITAFTPSHELL", PX_HERO);
        float text_h = (float)FONT_GLYPH_H * PX_HERO;
        uint32_t glow = trace_tint(C_YELLOW, 0.12f);
        int glow_index = -1;

        CHECK(trace_has_rect(18.0f - pad, 8.0f - pad,
                             text_w + 2.0f * pad, text_h + 2.0f * pad, glow));
        CHECK(trace_count_text_face("VITAFTPSHELL", FONT_STENCIL) == 3);
        CHECK(trace_text_at_color_face("VITAFTPSHELL", 16.0f, 8.0f,
                                       trace_tint(C_YELLOW, 0.45f),
                                       FONT_STENCIL));
        CHECK(trace_text_at_color_face("VITAFTPSHELL", 20.0f, 8.0f,
                                       trace_tint(C_CYAN, 0.35f),
                                       FONT_STENCIL));
        CHECK(trace_text_at_color_face("VITAFTPSHELL", 18.0f, 8.0f, C_YELLOW,
                                       FONT_STENCIL));
        CHECK(!trace_text_at("VITAFTPSHELL", 18.0f, 6.0f));
        CHECK(!trace_text_at("VITAFTPSHELL", 18.0f, 10.0f));

        for (int i = 0; i < preview_trace_count(); ++i) {
            PreviewTrace t;

            if (!preview_trace_get(i, &t))
                continue;
            if (t.kind == PREVIEW_TRACE_RECT && t.color == glow &&
                near(t.x, 18.0f - pad) && near(t.y, 8.0f - pad) &&
                near(t.w, text_w + 2.0f * pad) &&
                near(t.h, text_h + 2.0f * pad))
                glow_index = i;
        }
        CHECK(glow_index >= 0);
        CHECK(s_wordmark_text_seen);
        CHECK(glow_index < s_wordmark_marks_before_text);
        {
            PreviewTrace glow_trace;
            const uint32_t *fb = preview_pixels();
            int width = preview_width();
            uint32_t pool = fb[4 * width + 160];

            CHECK(preview_trace_get(glow_index, &glow_trace) == 1);
            CHECK(glow_trace.additive == 0);
            /* Above the glyphs the pool is a faint yellow, not the full tint. */
            CHECK((pool & 0xFFu) >= 4 && (pool & 0xFFu) < 64);
            CHECK(((pool >> 16) & 0xFFu) < 4);
        }
    }

    /* Line one is one address ending on the shared right edge. */
    {
        float port_w = font_width_role(TEXT_SMALL, ":21", TEXT_TRACK_NONE);
        float port_x = (float)LAYOUT_RIGHT - port_w;
        float host_w = font_width_role(TEXT_READING, "ftp.gnu.org",
                                       TEXT_TRACK_NONE);
        CHECK(trace_text_at(":21", port_x, 25.5f));
        CHECK(trace_has_text_role(":21", TEXT_SMALL));
        CHECK(trace_text_at("ftp.gnu.org", port_x - host_w, 22.0f));
        CHECK(trace_has_text_role("ftp.gnu.org", TEXT_READING));
        CHECK(trace_text_at_face("ftp.gnu.org", port_x - host_w, 22.0f,
                                 FONT_SYSTEM));
    }

    /* Line two is the connection state beside the server block. */
    {
        float server_x = header_server_x("ON");
        float connection_w = font_width_role(TEXT_SMALL, "CONNECTED",
                                             TEXT_TRACK_NONE);
        float connection_x = server_x - 24.0f - connection_w;
        float word_x = (float)LAYOUT_RIGHT -
                       font_width_role(TEXT_SMALL, "1 CLIENT",
                                       TEXT_TRACK_NONE) - 12.0f -
                       font_width_role(TEXT_SMALL, "ON", TEXT_TRACK_NONE);
        float clients_x = (float)LAYOUT_RIGHT -
                          font_width_role(TEXT_SMALL, "1 CLIENT",
                                          TEXT_TRACK_NONE);

        CHECK(trace_text_at("CONNECTED", connection_x, 46.0f));
        CHECK(trace_has_text_role("CONNECTED", TEXT_SMALL));
        CHECK(trace_text_at("SERVER", server_x, 46.0f));
        CHECK(trace_has_text_role("SERVER", TEXT_SMALL));
        CHECK(trace_text_at_color("ON", word_x, 46.0f, C_GREEN));
        CHECK(trace_has_text_role("ON", TEXT_SMALL));
        CHECK(trace_text_at("1 CLIENT", clients_x, 46.0f));
        CHECK(trace_has_text_role("1 CLIENT", TEXT_SMALL));
        CHECK(header_identity_runs_disjoint());
    }
    CHECK(trace_count_text_face("VITAFTPSHELL", FONT_STENCIL) == 3);

    /* A fitted host still ends at the port, and no line crosses another. */
    snprintf(s_state.site_host, sizeof(s_state.site_host),
             "FTP.A.VERY.LONG.HOSTNAME.THAT.CANNOT.FIT.EXAMPLE.ORG.AND.MORE.AND.MORE.AND.MORE.AND.MORE.AND.MORE.AND.MORE.AND.MORE.AND.MORE.AND.MORE");
    render();
    {
        const TraceText *host = trace_find_text_prefix("FTP.A.VERY");
        CHECK(host != NULL);
        if (host != NULL) {
            CHECK(strcmp(host->text + strlen(host->text) - 2, "..") == 0);
            float port_w = font_width_role(TEXT_SMALL, ":21",
                                           TEXT_TRACK_NONE);
            float port_x = (float)LAYOUT_RIGHT - port_w;
            CHECK(host->x + font_width_role(TEXT_READING, host->text,
                                            TEXT_TRACK_NONE) <= port_x);
            CHECK(host->x >= 18.0f);
        }
        CHECK(header_identity_runs_disjoint());
    }

    s_state.server.run = UI_SERVER_OFF;
    s_state.server.clients = 0;
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    s_state.site_known = 0;
    render();
    CHECK(trace_has_text_color("OFF", C_DIM));
    CHECK(trace_has_text("NOT CONNECTED"));
    CHECK(!trace_has_text("ftp.gnu.org"));
    CHECK(trace_has_text_role("NOT CONNECTED", TEXT_SMALL));
    CHECK(header_identity_runs_disjoint());
}

/* U10/R13: the remote band says READ ONLY in red only when the known
 * permissions grant no write bit; unknown or writable draws no badge. */
static void test_remote_read_only_badge(void)
{
    setup();
    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    render();
    CHECK(trace_has_text_color("READ ONLY", C_RED));

    s_state.panes[UI_PANE_REMOTE].perm_known = 0;
    s_state.panes[UI_PANE_REMOTE].perm_mask = 0;
    render();
    CHECK(!trace_has_text("READ ONLY"));

    s_state.panes[UI_PANE_REMOTE].perm_known = 1;
    s_state.panes[UI_PANE_REMOTE].perm_mask = LISTING_PERM_WRITES;
    render();
    CHECK(!trace_has_text("READ ONLY"));
}

static void test_regions(void)
{
    setup();
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 456.0f, 352.0f, C_PANEL));
    CHECK(trace_has_rect(486.0f, 76.0f, 456.0f, 352.0f, C_PANEL));
    CHECK(trace_has_rect(18.0f, 440.0f, 924.0f, 64.0f, C_PANEL));
    CHECK(trace_has_rect(32.0f, 127.0f, 428.0f, 1.0f, C_RULE));
    CHECK(trace_has_rect(500.0f, 127.0f, 428.0f, 1.0f, C_RULE));
    CHECK(trace_has_rect(18.0f, 76.0f, 456.0f, 352.0f, C_PANEL));
}

/* R6: the Cross key names the reducer's action for the cursor row. Cross
 * opens a folder or file, installs a VPK, and never sends; a mark does not
 * change the verb. */
static void test_open_verb(void)
{
    UiStateEvent ev;
    UiCommand cmd;
    int n;

    setup();
    s_state.right_view = UI_PANE_REMOTE;
    s_state.active_pane = UI_PANE_REMOTE;

    s_state.panes[UI_PANE_REMOTE].selected = 1; /* a folder */
    render();
    CHECK(trace_text_at("OPEN", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO OPEN"));
    CHECK(!trace_has_text("SEND"));

    s_state.panes[UI_PANE_REMOTE].selected = 2; /* a non-VPK file */
    render();
    CHECK(trace_text_at("OPEN", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO OPEN"));
    CHECK(!trace_has_text("SEND"));

    /* A local file opens too: Cross is the preview card, not a send. */
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* A.TXT */
    render();
    CHECK(trace_text_at("OPEN", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO OPEN"));
    CHECK(!trace_has_text("SEND"));

    /* A remote VPK installs through the gated download-and-preflight. */
    row_init(3, "GAME.VPK", UI_ROW_FILE, 1024, 1, 0);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_rows, 12, 0);
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 3;
    render();
    CHECK(trace_text_at("INSTALL", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO INSTALL"));

    memset(&ev, 0, sizeof(ev));
    ev.kind = UI_EVT_KEY;
    ev.key = UI_KEY_CROSS;
    n = ui_state_handle(&s_state, &ev, &cmd, 1);
    CHECK(n == 1);
    CHECK(cmd.type == UI_CMD_RUN_ACTION);
    CHECK(cmd.action == UI_ACTION_DOWNLOAD);
    CHECK(cmd.install_intent == 1);

    /* The mark does not change the verb: a marked set over a folder stays
     * OPEN, and over a VPK it stays INSTALL. */
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    s_state.panes[UI_PANE_REMOTE].marks = s_remote_marks;
    s_state.panes[UI_PANE_REMOTE].mark_count = 1;
    snprintf(s_remote_marks[0].path.text, sizeof(s_remote_marks[0].path.text),
             "/FILE.BIN");
    render();
    CHECK(trace_text_at("OPEN", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO OPEN"));
    CHECK(!trace_has_text_prefix("X TO SEND"));

    s_state.panes[UI_PANE_REMOTE].selected = 3;
    render();
    CHECK(trace_text_at("INSTALL", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO INSTALL"));
    CHECK(!trace_has_text_prefix("X TO SEND"));
}

/* R20/R29: every workspace key draws the same keycap plate and its label. */
static float expect_legend_key(const char *glyph, const char *label, float x)
{
    float width = ui_keycap_plate_width(glyph);
    float label_x = x + width + UI_KEYCAP_LABEL_GAP;

    CHECK(trace_has_rect(x, (float)LAYOUT_LEGEND_Y, width, UI_KEYCAP_SIZE,
                         C_HAIR));
    CHECK(trace_has_rect(x + 1.0f, (float)LAYOUT_LEGEND_Y + 1.0f,
                         width - 2.0f, UI_KEYCAP_SIZE - 2.0f, C_FIELD));
    if (strcmp(glyph, "SQUARE") != 0 && strcmp(glyph, "TRIANGLE") != 0) {
        float gw = font_width_role(TEXT_SMALL, glyph, TEXT_TRACK_NONE);
        CHECK(trace_text_at_color(glyph, x + (width - gw) * 0.5f,
                                  (float)LAYOUT_LEGEND_Y + 2.0f, C_WHITE));
    }
    CHECK(trace_text_at_color(label, label_x, (float)LAYOUT_LEGEND_Y + 2.0f,
                              C_DIM));
    return label_x + font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) +
           18.0f;
}

static void test_legend_keycaps(void)
{
    float x = (float)LAYOUT_MARGIN;

    setup();
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* a folder: OPEN */
    render();

    x = expect_legend_key("X", "OPEN", x);
    x = expect_legend_key("O", "UP", x);
    x = expect_legend_key("SQUARE", "MARK", x);
    x = expect_legend_key("TRIANGLE", "ACTIONS", x);
    x = expect_legend_key("L/R", "PANE", x);
    x = expect_legend_key("START", "SERVER", x);
    (void)expect_legend_key("SELECT", "SITES", x);

    /* The wide keys are wider than the single-character plate. */
    CHECK(ui_keycap_plate_width("L/R") > UI_KEYCAP_SIZE);
    CHECK(ui_keycap_plate_width("START") > UI_KEYCAP_SIZE);
    CHECK(ui_keycap_plate_width("SELECT") > UI_KEYCAP_SIZE);
}

static void test_pane_band(void)
{
    setup();
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].marks = s_local_marks;
    s_state.panes[UI_PANE_LOCAL].mark_count = 1;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/A.TXT");
    s_local_marks[0].size = 1024;
    s_local_marks[0].size_known = 1;
    s_state.panes[UI_PANE_LOCAL].marked_bytes = 1024;
    s_state.panes[UI_PANE_LOCAL].marked_bytes_known = 1;
    render();

    CHECK(trace_has_rect(32.0f, 76.0f, 428.0f, (float)LAYOUT_BAND_STRIP_H,
                         C_WHITE));
    CHECK(trace_rect_is_alpha(32.0f, 76.0f, 428.0f,
                              (float)LAYOUT_BAND_STRIP_H, C_WHITE));
    /* R1: the strip is a fade whose top is brighter than its bottom and a
     * faint wash, not the solid white the additive path draws. Sample a
     * column clear of the title and metric, below the pane's one top outline;
     * the field under it is C_PANEL. */
    {
        const uint32_t *fb = preview_pixels();
        int width = preview_width();
        int top = (int)(fb[77 * width + 250] & 0xFFu);
        int bottom = (int)(fb[96 * width + 250] & 0xFFu);

        CHECK(top > bottom);
        CHECK(top < 64);
        CHECK(bottom < 64);
    }
    CHECK(trace_text_at("LOCAL", 32.0f, 80.0f));
    CHECK(trace_text_at_role("LOCAL", 32.0f, 80.0f, TEXT_TITLE));
    CHECK(trace_text_at_color("LOCAL", 32.0f, 80.0f, C_YELLOW));
    CHECK(trace_text_right("1 MARKED  1.0 KB", 460.0f, 80.0f, TEXT_LABEL,
                           C_YELLOW));
    CHECK(trace_text_at_face("ux0:data", 32.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_text_right("FREE 23.4 GB", 460.0f, 98.5f, TEXT_READING,
                           C_WHITE));
    CHECK(trace_has_rect(32.0f, 76.0f + (float)LAYOUT_BAND_H - 1.0f, 428.0f,
                         1.0f, C_RULE));
}

static void test_session_lost(void)
{
    setup();
    UiPaneState *remote = &s_state.panes[UI_PANE_REMOTE];
    remote->connected = 0;
    remote->session_lost = 1;
    snprintf(remote->error, sizeof(remote->error), "KEEPALIVE TIMEOUT");
    render();
    CHECK(trace_has_text("SESSION LOST"));
    CHECK(trace_has_text("KEEPALIVE TIMEOUT"));
    CHECK(trace_has_text("X RECONNECT  O DISMISS"));
}

static void test_pane_error(void)
{
    setup();
    s_state.active_pane = UI_PANE_REMOTE;
    snprintf(s_state.panes[UI_PANE_REMOTE].error,
             sizeof(s_state.panes[UI_PANE_REMOTE].error), "CWD FAILED");
    render();

    CHECK(trace_text_at_color("CWD FAILED", 500.0f, 99.0f, C_RED));
    CHECK(trace_text_at_face("CWD FAILED", 500.0f, 99.0f, FONT_SYSTEM));
    CHECK(!trace_text_at("/GNU/", 500.0f, 99.0f));
}

/* A successful rename with a kept aside keeps the green operation word and
 * puts the notice on line three. */
static void test_aside_notice_done(void)
{
    setup();
    memset(&s_state.dock, 0, sizeof(s_state.dock));
    s_state.dock.state = UI_DOCK_DONE;
    s_state.dock.direction = XFER_DIR_LOCAL_RENAME;
    snprintf(s_state.dock.name, sizeof(s_state.dock.name), "NEW.TXT");
    s_state.dock.total = 5;
    s_state.dock.total_known = 1;
    s_state.dock.done = 5;
    s_state.dock.notice = 1;
    snprintf(s_state.dock.message, sizeof(s_state.dock.message),
             "ASIDE CLEANUP FAILED - OLD COPY KEPT AS NEW.TXT.VFTP.OLD");
    render();
    CHECK(trace_text_at_color("RENAMED", 32.0f, 450.0f, C_GREEN));
    /* The dock fits the line, so only the prefix is guaranteed. */
    CHECK(trace_has_text_prefix_color("ASIDE CLEANUP FAILED", C_YELLOW));
}

/* The both-local workspace: both bands read LOCAL, and the right slot draws
 * whatever view it holds, with its own path and free space. */
static void test_both_local(void)
{
    setup();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    UiPaneState *right = &s_state.panes[UI_PANE_LOCAL_RIGHT];
    snprintf(right->path, sizeof(right->path), "ur0:data");
    snprintf(right->free_text, sizeof(right->free_text), "3.1 GB");
    right->free_known = 1;
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_rows, 3, 0);
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    render();

    CHECK(trace_text_at_color("LOCAL", 32.0f, 80.0f, C_DIM));
    CHECK(trace_text_at_color("LOCAL", 500.0f, 80.0f, C_YELLOW));
    CHECK(!trace_has_text("REMOTE"));
    CHECK(trace_text_at_face("ur0:data", 500.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_has_text("FREE 3.1 GB"));
    CHECK(trace_has_line(486.0f, 76.0f, 486.0f + 456.0f - 14.0f, 76.0f,
                         C_YELLOW));
    CHECK(!trace_has_line(18.0f, 76.0f, 18.0f + 456.0f - 14.0f, 76.0f,
                          C_YELLOW));
    CHECK(trace_has_rect(486.0f, 76.0f, 456.0f, 352.0f, C_PANEL));
}

/* R12: both panes local makes the idle hint row-aware and the legend read
 * OPEN, because a local file has no remote destination. */
static void test_both_local_hint(void)
{
    setup();
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_REMOTE].connected = 0;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    UiPaneState *right = &s_state.panes[UI_PANE_LOCAL_RIGHT];
    snprintf(right->path, sizeof(right->path), "ur0:data");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_rows, 3, 0);

    right->selected = 1; /* VITAFTPSHELL, a folder */
    render();
    CHECK(trace_text_at("X TO OPEN", 32.0f, 483.0f));
    CHECK(trace_text_at("OPEN", 40.0f, 512.0f));
    CHECK(!trace_has_text("OPEN/SEND"));
    CHECK(!trace_has_text("REMOTE"));

    right->selected = 2; /* A.TXT, a file */
    render();
    CHECK(trace_text_at("NO REMOTE VIEW", 32.0f, 483.0f));
    CHECK(!trace_has_text("X TO OPEN"));
    CHECK(trace_text_at("OPEN", 40.0f, 512.0f));

    /* A VPK installs in both-local mode too: Cross is not a transfer. */
    row_init(3, "GAME.VPK", UI_ROW_FILE, 1024, 1, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_rows, 12, 0);
    right->selected = 3;
    render();
    CHECK(trace_text_at("X TO INSTALL", 32.0f, 483.0f));
    CHECK(trace_text_at("INSTALL", 40.0f, 512.0f));

    static const UiRow volume_rows[] = {
        {.name = "ux0:", .type = UI_ROW_VOLUME},
        {.name = "os0:", .type = UI_ROW_VOLUME, .readonly = 1},
        {.name = "app0:", .type = UI_ROW_VOLUME, .readonly = 1},
    };
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, volume_rows, 3, 0);
    right->selected = 0;
    render();
    CHECK(trace_text_at("X TO OPEN", 32.0f, 483.0f));
    /* The read-only mount says so in the value column (R2). */
    CHECK(trace_has_text("DRIVE RO"));
    CHECK(trace_has_text("DRIVE"));
}

/* D108: the armed workspace hint names where the paste has to happen, so the
 * remote pane never points at its own refused PASTE row. */
static void test_clipboard_hint(void)
{
    setup();
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 2;
    render();
    CHECK(trace_text_at("COPY 2 - TRIANGLE TO PASTE", 32.0f, 483.0f));

    s_state.active_pane = UI_PANE_REMOTE;
    s_state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    s_state.clip_count = 1;
    render();
    CHECK(trace_text_at("COPY 1 - PASTE IN A LOCAL PANE", 32.0f, 483.0f));

    /* A local set on the remote pane still points at the upload paste. */
    s_state.clip_origin = UI_CLIP_ORIGIN_LOCAL;
    s_state.clip_count = 3;
    render();
    CHECK(trace_text_at("COPY 3 - TRIANGLE TO PASTE", 32.0f, 483.0f));
}

/* R7/U3: the healthy notes are fitted at the reading face's advance, the host
 * before the path, and never run under the FREE readout or the pane edge. */
static void test_reading_face_paths(void)
{
    setup();
    UiPaneState *local = &s_state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path),
             "ux0:data/ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ");
    render();

    const TraceText *p = trace_find_text_prefix("ux0:data/");
    CHECK(p != NULL);
    if (p != NULL) {
        CHECK(p->role == TEXT_READING);
        CHECK(near(p->px, 18.0f));
        CHECK(near(p->x, 32.0f) && near(p->y, 99.0f));
        CHECK(strcmp(p->text + strlen(p->text) - 2, "..") == 0);
        float value_w = font_width_role(TEXT_READING, "FREE 23.4 GB",
                                        TEXT_TRACK_NONE);
        float path_max = 460.0f - 8.0f - value_w - 32.0f;
        CHECK(font_width_role(TEXT_READING, p->text, TEXT_TRACK_NONE) <=
              path_max);
    }
    CHECK(trace_has_text_color("FREE 23.4 GB", C_WHITE));
    CHECK(trace_text_right("FREE 23.4 GB", 460.0f, 98.5f, TEXT_READING,
                           C_WHITE));

    setup();
    UiPaneState *remote = &s_state.panes[UI_PANE_REMOTE];
    snprintf(remote->site, sizeof(remote->site),
             "FTP.SOME.VERY.LONG.HOSTNAME.EXAMPLE.ORG");
    snprintf(remote->path, sizeof(remote->path),
             "/A/VERY/DEEP/DIRECTORY/THAT/GOES/ON/FOREVER/AND/EVER");
    render();

    const TraceText *host = trace_find_text_prefix("FTP.SOME");
    CHECK(host != NULL);
    if (host != NULL) {
        CHECK(host->role == TEXT_READING && host->color == C_CYAN_DIM);
        CHECK(near(host->x, 500.0f));
        CHECK(strstr(host->text, "/A/VERY") != NULL);
        CHECK(strcmp(host->text + strlen(host->text) - 2, "..") == 0);
        CHECK(host->x + font_width_role(TEXT_READING, host->text,
                                        TEXT_TRACK_NONE) <= 928.0f);
    }
}

static void test_icon_rail(void)
{
    setup();
    render();
    CHECK(trace_has_rect(39.0f, 137.0f, 2.0f, 1.0f, C_FIELD));

    s_state.panes[UI_PANE_LOCAL].selected = 2;
    render();
    CHECK(trace_has_rect(39.0f, 137.0f, 2.0f, 1.0f, C_WHITE));
    CHECK(trace_has_rect(35.0f, 201.0f, 7.0f, 1.0f, C_FIELD));
    CHECK(trace_text_at_face("A.TXT", 60.0f, 200.5f, FONT_SYSTEM));

    /* A file mark is dim when the selection is elsewhere. */
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    render();
    CHECK(trace_has_rect(35.0f, 201.0f, 7.0f, 1.0f, C_DIM));

    /* A marked row: the 6x6 square at x+31, y+18, with its field cutout. */
    setup();
    s_state.panes[UI_PANE_LOCAL].selected = 2;
    s_state.panes[UI_PANE_LOCAL].marks = s_local_marks;
    s_state.panes[UI_PANE_LOCAL].mark_count = 1;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/A.TXT");
    s_local_marks[0].size = 10;
    s_local_marks[0].size_known = 1;
    render();
    CHECK(trace_has_rect(49.0f, 210.0f, 6.0f, 6.0f, C_YELLOW));
    CHECK(trace_has_rect(48.0f, 209.0f, 8.0f, 8.0f, C_FIELD));
}

static void test_reading_cjk(void)
{
    setup();
    row_init(1, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT", UI_ROW_FILE, 1, 1, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    render();
    CHECK(trace_has_text_face("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT",
                              FONT_SYSTEM));
    CHECK(trace_has_text_face_px("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT",
                                 FONT_SYSTEM, 18.0f));
}

int main(void)
{
    test_nine_rows_and_scroll();
    test_truncation_and_value();
    test_reading_face_paths();
    test_reading_cjk();
    test_icon_rail();
    test_aside_debris_mark();
    test_active_pane();
    test_both_local();
    test_both_local_hint();
    test_open_verb();
    test_legend_keycaps();
    test_clipboard_hint();
    test_first_2000();
    test_risk_mark();
    test_pane_error();
    test_dock_states();
    test_aside_notice_done();
    test_header();
    test_regions();
    test_remote_read_only_badge();
    test_pane_band();
    test_session_lost();

    if (s_failures != 0) {
        fprintf(stderr, "test_render_workspace: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_render_workspace: OK\n");
    return 0;
}
