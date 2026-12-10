/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/uistate.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "render_trace.h"
#include "ui/parts.h"
#include "ui/card.h"
#include "ui/confirm.h"
#include "ui/preview.h"
#include "ui/render.h"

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
static UiConfirmItem s_items[12];

static void row_init(int i, const char *name, UiRowType type, uint64_t size,
                     int size_known)
{
    memset(&s_rows[i], 0, sizeof(s_rows[i]));
    snprintf(s_rows[i].name, sizeof(s_rows[i].name), "%s", name);
    s_rows[i].type = (uint8_t)type;
    s_rows[i].size = size;
    s_rows[i].size_known = size_known;
}

/* Find the first traced run with this prefix on the given top y, so the card
 * LOGIN value and the SITE FIELDS username can be checked separately. */
static const TraceText *find_text_run_at_y(const char *prefix, float y)
{
    size_t n = strlen(prefix);

    for (int i = 0; i < s_trace_text_count; ++i) {
        if (strncmp(s_trace_text[i].text, prefix, n) == 0 &&
            near(s_trace_text[i].y, y))
            return &s_trace_text[i];
    }
    return NULL;
}

/* True when the run was drawn with its top inside [y0, y1). The preview band
 * uses this to prove the old subject row is gone while the same name may still
 * appear in the body. */
static int trace_has_text_in_band(const char *text, float y0, float y1)
{
    for (int i = 0; i < s_trace_text_count; ++i) {
        if (strcmp(s_trace_text[i].text, text) == 0 &&
            s_trace_text[i].y >= y0 - 0.51f &&
            s_trace_text[i].y < y1 - 0.51f)
            return 1;
    }
    return 0;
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
    row_init(0, "..", UI_ROW_UP, 0, 0);
    row_init(1, "FILE.BIN", UI_ROW_FILE, 1024, 1);
    row_init(2, "FOLDER", UI_ROW_DIR, 0, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 3, 0);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_rows, 3, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_rows, 3, 0);

    UiPaneState *local = &s_state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path), "ux0:data");
    UiPaneState *local_right = &s_state.panes[UI_PANE_LOCAL_RIGHT];
    snprintf(local_right->path, sizeof(local_right->path), "ur0:data");

    UiPaneState *remote = &s_state.panes[UI_PANE_REMOTE];
    remote->connected = 1;
    snprintf(remote->path, sizeof(remote->path), "/GNU/");
    snprintf(remote->site, sizeof(remote->site), "FTP.GNU.ORG");

    snprintf(s_state.site_name, sizeof(s_state.site_name), "FTP.GNU.ORG");
    snprintf(s_state.site_host, sizeof(s_state.site_host), "ftp.gnu.org");
    s_state.site_port = 21;
    s_state.site_known = 1;
    s_state.server.port = 1337;
    trace_reset();
}

/* KTD6/R35/AE8: a floating card fills its own frame with one opaque rectangle
 * before it draws its title or body, so the pane text under it cannot show
 * through. The check runs from render(), so every state a suite draws that
 * carries a card is covered instead of one hand-picked case. */
static void check_card_occlusion(void)
{
    LayoutSurface surface;
    unsigned n = 0;
    const LayoutRect *r;
    LayoutRect frame;
    int fill = -1;
    const TraceText *first = NULL;

    if (s_state.screen == UI_SCREEN_CONFIRM) {
        surface = LAYOUT_CONFIRM;
    } else if (s_state.screen == UI_SCREEN_PASSWORD) {
        surface = LAYOUT_PASSWORD;
    } else if (s_state.screen == UI_SCREEN_WORKSPACE &&
               s_state.preview.state != UI_PREVIEW_CLOSED &&
               s_state.preview.pane >= 0 &&
               s_state.preview.pane < UI_PANE_COUNT &&
               !(ui_pane_is_local(s_state.preview.pane) &&
                 strcmp(s_state.panes[s_state.preview.pane].path, "*") == 0)) {
        surface = LAYOUT_PREVIEW;
    } else {
        return;
    }

    r = layout_regions(surface, &n);
    CHECK(r != NULL && n >= 1);
    if (r == NULL || n < 1)
        return;
    frame = layout_card_frame(r[0]);

    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;

        if (!preview_trace_get(i, &t))
            continue;
        if (t.kind == PREVIEW_TRACE_RECT &&
            near(t.x, (float)frame.x) && near(t.y, (float)frame.y) &&
            near(t.w, (float)frame.w) && near(t.h, (float)frame.h) &&
            t.color == C_PANEL) {
            fill = i;
            break;
        }
    }
    CHECK(fill >= 0);

    /* The shell's first text run after the fill is its own keycap label or
     * title, inside the title bar. Pane text drawn before the fill is covered
     * by the opaque frame. */
    if (fill >= 0) {
        for (int i = 0; i < s_trace_text_count; ++i) {
            const TraceText *t = &s_trace_text[i];
            float w;

            if (t->seq <= fill)
                continue;
            w = font_width_role((TextRole)t->role, t->text, t->track);
            if (t->x + w < (float)frame.x - 0.51f ||
                t->x > (float)(frame.x + frame.w) + 0.51f ||
                t->y + font_height_role((TextRole)t->role) <
                    (float)frame.y - 0.51f ||
                t->y > (float)(frame.y + frame.h) + 0.51f)
                continue;
            if (first == NULL || t->seq < first->seq)
                first = t;
        }
        CHECK(first != NULL);
        if (first != NULL) {
            CHECK(first->y >= (float)frame.y - 0.51f);
            CHECK(first->y <
                  (float)frame.y + (float)LAYOUT_CARD_TITLE_H - 0.51f);
        }
    }
}

static void render(void)
{
    trace_reset();
    ui_render(&s_state);
    check_card_occlusion();
}

static void arm_clip(UiClipOrigin origin, const char *path)
{
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_origin = origin;
    s_state.clip_count = 1;
    snprintf(s_state.clip_paths[0].text, sizeof(s_state.clip_paths[0].text),
             "%s", path);
}

static void site_row(int i, const char *name, const char *host, int anon,
                     int password_set)
{
    UiSiteRow *row = &s_state.sites.rows[i];
    memset(row, 0, sizeof(*row));
    snprintf(row->name, sizeof(row->name), "%s", name);
    snprintf(row->host, sizeof(row->host), "%s", host);
    row->port = (uint16_t)(anon ? 21 : 2121);
    row->anonymous = anon;
    row->password_set = password_set;
    if (!anon)
        snprintf(row->username, sizeof(row->username), "user");
}

static void test_sites(void)
{
    setup();
    s_state.screen = UI_SCREEN_SITES;
    s_state.sites.count = 3;
    s_state.sites.selected = 1;
    site_row(0, "FTP.GNU.ORG", "ftp.gnu.org", 1, 0);
    site_row(1, "HOME NAS", "192.168.1.20", 0, 1);
    site_row(2, "ARCHIVE", "archive.example", 0, 1);
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 924.0f, 110.0f, C_PANEL));
    CHECK(trace_has_rect(18.0f, 198.0f, 924.0f, 230.0f, C_PANEL));
    CHECK(trace_text_at("SITES", 18.0f, 42.0f));

    /* R12/R26: the hero card takes the compact band, its site name is the
     * subject line, and the redundant SELECTED SITE heading is gone. */
    CHECK(!trace_has_text("SELECTED SITE"));
    CHECK(trace_has_rect(32.0f, 76.0f, 896.0f, 22.0f, C_WHITE));
    CHECK(trace_has_rect(32.0f, 104.0f, 896.0f, 1.0f, C_RULE));
    CHECK(trace_text_at("HOME NAS", 32.0f, 113.0f));
    CHECK(trace_has_text_role("HOME NAS", TEXT_READING));
    CHECK(trace_text_at_face("192.168.1.20:2121", 32.0f, 137.0f, FONT_SYSTEM));
    CHECK(trace_has_text_role("ftp.gnu.org:21", TEXT_READING));
    CHECK(trace_text_at("LOGIN", 600.0f, 113.0f));
    CHECK(trace_has_text_role("LOGIN", TEXT_TITLE));
    CHECK(trace_text_at("PASSWORD", 600.0f, 137.0f));
    CHECK(trace_text_right("user", 928.0f, 113.0f, TEXT_READING, C_WHITE));
    CHECK(trace_text_right("STORED", 928.0f, 137.0f, TEXT_TITLE, C_WHITE));
    CHECK(trace_text_at("PASSWORDS ARE STORED UNENCRYPTED", 32.0f, 167.5f));
    CHECK(trace_text_right("SQUARE TO EDIT", 928.0f, 167.5f, TEXT_LABEL,
                           C_DIM));

    /* R15: the first and last content lines share one inset from the body top
     * and the card bottom. */
    CHECK(near(113.0f - (76.0f + (float)LAYOUT_BAND_COMPACT_H),
               186.0f - (167.5f + font_height_role(TEXT_LABEL))));

    CHECK(trace_text_at("ALL SITES", 32.0f, 202.0f));
    CHECK(trace_text_right("3 SAVED", 928.0f, 202.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_has_rect(32.0f, 226.0f, 896.0f, 1.0f, C_RULE));
    CHECK(trace_text_at("FTP.GNU.ORG", 50.0f, 235.0f));
    CHECK(trace_text_at("ARCHIVE",
                        50.0f, 235.0f + 2.0f * (float)LAYOUT_ROW_H));
    CHECK(trace_text_at_face("ftp.gnu.org:21", 318.0f, 235.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("192.168.1.20:2121", 318.0f, 267.5f, FONT_SYSTEM));
    CHECK(trace_text_right("LOGIN", 928.0f, 270.5f, TEXT_LABEL, C_FIELD));
    CHECK(!trace_has_rect_at(936.0f, 227.0f, C_HAIR));

    /* R11/AE5: a long row name ends in `..` before the 318 px host column. */
    site_row(0, "A VERY LONG SITE NAME THAT DOES NOT FIT THE ROW COLUMN",
             "ftp.gnu.org", 1, 0);
    render();
    {
        const TraceText *name = trace_find_text_prefix("A VERY LONG SITE");

        CHECK(name != NULL);
        if (name != NULL) {
            CHECK(strcmp(name->text + strlen(name->text) - 2, "..") == 0);
            CHECK(name->x >= 50.0f - 0.51f);
            CHECK(name->x + font_width_role((TextRole)name->role, name->text,
                                            TEXT_TRACK_NONE) <=
                  306.0f + 0.51f);
        }
        CHECK(trace_text_at_face("ftp.gnu.org:21", 318.0f, 235.5f,
                                 FONT_SYSTEM));
    }

    /* R12: a long card LOGIN value stays clear of its label and ends at 928. */
    snprintf(s_state.sites.rows[1].username,
             sizeof(s_state.sites.rows[1].username),
             "A VERY LONG USERNAME THAT DOES NOT FIT THE CARD LOGIN COLUMN");
    render();
    {
        const TraceText *login =
            find_text_run_at_y("A VERY LONG USERNAME", 113.0f);
        float label_right = 600.0f +
            font_width_role(TEXT_TITLE, "LOGIN", TEXT_TRACK_NONE);

        CHECK(login != NULL);
        if (login != NULL) {
            float w = font_width_role((TextRole)login->role, login->text,
                                      TEXT_TRACK_NONE);

            CHECK(login->x >= label_right + 12.0f - 0.51f);
            CHECK(login->x + w <= 928.0f + 0.51f);
            CHECK(login->x + w >= 928.0f - 0.51f);
        }
    }

    s_state.sites.rows[1].anonymous = 1;
    s_state.sites.rows[1].password_set = 0;
    render();
    CHECK(trace_text_at("NO PASSWORD STORED", 32.0f, 167.5f));
    CHECK(trace_text_right("NOT NEEDED", 928.0f, 137.0f, TEXT_TITLE, C_WHITE));

    s_state.sites.login_failed = 1;
    snprintf(s_state.sites.reply, sizeof(s_state.sites.reply),
             "530 LOGIN INCORRECT");
    render();
    CHECK(trace_has_text_prefix("LOGIN FAILED  -  "));
    CHECK(trace_has_text_role("LOGIN FAILED  -  530 LOGIN INCORRECT",
                              TEXT_LABEL));
    CHECK(trace_has_text_face_px("LOGIN FAILED  -  530 LOGIN INCORRECT",
                                 FONT_STENCIL, 1.5f));

    snprintf(s_state.sites.reply, sizeof(s_state.sites.reply),
             "530 Login incorrect");
    render();
    CHECK(trace_has_text_role("LOGIN FAILED  -  530 Login incorrect",
                              TEXT_READING));
    CHECK(trace_has_text_face_px("LOGIN FAILED  -  530 Login incorrect",
                                 FONT_SYSTEM, 18.0f));

    /* Every failure class keeps its reason on the card, not only a login
     * failure (R22). */
    snprintf(s_state.sites.reply, sizeof(s_state.sites.reply),
             "RESOLVE FAILED");
    render();
    CHECK(trace_has_text("LOGIN FAILED  -  RESOLVE FAILED"));

    snprintf(s_state.sites.reply, sizeof(s_state.sites.reply),
             "CONNECT REFUSED");
    render();
    CHECK(trace_has_text("LOGIN FAILED  -  CONNECT REFUSED"));

    setup();
    s_state.screen = UI_SCREEN_SITES;
    s_state.sites.count = 0;
    render();
    CHECK(trace_has_rect(18.0f, 76.0f, 924.0f, 352.0f, C_PANEL));
    CHECK(trace_text_at("ALL SITES", 32.0f, 80.0f));
    CHECK(trace_text_right("0 SAVED", 928.0f, 80.0f, TEXT_LABEL, C_DIM));
    {
        float body_y = 76.0f + (float)LAYOUT_BAND_COMPACT_H;
        float body_h = 352.0f - (float)LAYOUT_BAND_COMPACT_H;
        float block_h = font_height_role(TEXT_TITLE) + 8.0f + UI_KEYCAP_SIZE;
        float y = body_y + (body_h - block_h) * 0.5f;
        float hint_y = y + font_height_role(TEXT_TITLE) + 8.0f;
        float hint_w = ui_keycap_plate_width("TRIANGLE") +
                       UI_KEYCAP_LABEL_GAP +
                       font_width_role(TEXT_SMALL, "ADD YOUR FIRST SITE",
                                       TEXT_TRACK_NONE);
        float hint_x = 18.0f + (924.0f - hint_w) * 0.5f;

        CHECK(trace_text_at_face("NO SITES",
                                 18.0f + (924.0f - font_width_role(TEXT_TITLE,
                                  "NO SITES", TEXT_TRACK_NONE)) * 0.5f,
                                 y, FONT_STENCIL));
        /* R29: the empty state does not repeat the dock's hint, and its key
         * draws as a keycap plate. */
        CHECK(trace_has_text("TRIANGLE TO ADD A SITE"));
        CHECK(trace_has_text("ADD YOUR FIRST SITE"));
        CHECK(trace_has_rect(hint_x + 1.0f, hint_y + 1.0f, 16.0f, 16.0f,
                             C_FIELD));
        CHECK(trace_text_at("ADD YOUR FIRST SITE",
                            hint_x + UI_KEYCAP_SIZE + UI_KEYCAP_LABEL_GAP,
                            hint_y + 2.0f));
    }

    setup();
    s_state.screen = UI_SCREEN_SITES;
    s_state.sites.count = 7;
    s_state.sites.selected = 0;
    for (int i = 0; i < 7; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "SITE%d", i);
        site_row(i, name, "host.test", i == 0, 0);
    }
    s_state.sites.save_unavailable = 1;
    render();
    CHECK(trace_text_at_color("SAVE UNAVAILABLE", 178.0f, 202.0f, C_RED));
    CHECK(trace_text_right("7 IN MEMORY", 928.0f, 202.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_has_rect(936.0f, 227.0f, 2.0f, 192.0f, C_HAIR));
    CHECK(trace_text_at("SITE0", 50.0f, 235.0f));
    CHECK(!trace_has_text("SITE6"));

    s_state.sites.selected = 6;
    s_state.sites.first = 1;
    render();
    CHECK(!trace_text_at("SITE0", 50.0f, 235.0f));
    CHECK(trace_text_at("SITE6", 50.0f, 235.0f + 5.0f * (float)LAYOUT_ROW_H));
}

/* A connect failure that arrives after the user left SITES lands on the
 * dock's message line, so the reason is not only on a screen they left. */
static void test_dock_message(void)
{
    setup();
    s_state.screen = UI_SCREEN_WORKSPACE;
    s_state.active_pane = UI_PANE_LOCAL;
    snprintf(s_state.status, sizeof(s_state.status), "RESOLVE FAILED");
    render();
    CHECK(trace_text_at_color("RESOLVE FAILED", 32.0f, 483.0f, C_YELLOW));
    CHECK(trace_has_text_role("RESOLVE FAILED", TEXT_LABEL));

    snprintf(s_state.status, sizeof(s_state.status), "resolve failed");
    render();
    CHECK(trace_has_text_role("resolve failed", TEXT_READING));
}

static void test_editor(void)
{
    setup();
    s_state.screen = UI_SCREEN_SITE_EDITOR;
    UiEditor *editor = &s_state.editor;
    snprintf(editor->name, sizeof(editor->name), "HOME NAS");
    snprintf(editor->host, sizeof(editor->host), "192.168.1.20");
    editor->port = 2121;
    editor->anonymous = 0;
    editor->password_set = 1;
    editor->username[0] = 'u';
    editor->field = UI_FIELD_PORT;
    editor->dirty = 1;
    editor->new_site = 1;
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 924.0f, 110.0f, C_PANEL));
    CHECK(trace_has_rect(18.0f, 198.0f, 924.0f, 230.0f, C_PANEL));
    CHECK(trace_text_at("SITE PREVIEW", 32.0f, 80.0f));
    CHECK(trace_has_text_role("SITE PREVIEW", TEXT_TITLE));
    CHECK(trace_has_rect(32.0f, 104.0f, 896.0f, 1.0f, C_RULE));
    CHECK(trace_text_at("HOME NAS", 32.0f, 113.0f));
    CHECK(trace_has_text_role("HOME NAS", TEXT_READING));
    CHECK(trace_text_at_face("192.168.1.20:2121", 32.0f, 137.0f,
                             FONT_SYSTEM));
    CHECK(trace_has_text_role_face("192.168.1.20:2121", TEXT_READING,
                                   FONT_SYSTEM));
    CHECK(trace_text_at("LOGIN", 600.0f, 113.0f));
    CHECK(trace_text_right("SET", 928.0f, 137.0f, TEXT_TITLE, C_WHITE));
    CHECK(trace_text_at("PASSWORDS ARE STORED UNENCRYPTED", 32.0f, 167.5f));
    CHECK(trace_text_right("UNSAVED", 928.0f, 167.5f, TEXT_LABEL, C_WHITE));
    CHECK(trace_text_at("SITE FIELDS", 32.0f, 202.0f));
    CHECK(trace_has_rect(32.0f, 226.0f, 896.0f, 1.0f, C_RULE));

    /* R16: six rows on the shared pitch, and the dirty editor offers SAVE. */
    CHECK(trace_text_at("NAME", 50.0f, 235.0f));
    CHECK(trace_text_at("HOST",
                        50.0f, 235.0f + 1.0f * (float)LAYOUT_ROW_H));
    CHECK(trace_text_at("PORT",
                        50.0f, 235.0f + 2.0f * (float)LAYOUT_ROW_H));
    CHECK(trace_text_right_role(TEXT_TITLE, "2121", 928.0f,
                                235.0f + 2.0f * (float)LAYOUT_ROW_H,
                                C_WHITE));
    CHECK(trace_has_rect(26.0f, 291.0f, 2.0f, (float)LAYOUT_ROW_H, C_WHITE));
    CHECK(trace_text_at_color("PORT",
                              50.0f, 235.0f + 2.0f * (float)LAYOUT_ROW_H,
                              C_WHITE));
    CHECK(trace_text_right_role(TEXT_TITLE, "..........", 928.0f,
                                235.0f + 5.0f * (float)LAYOUT_ROW_H, C_DIM));
    CHECK(trace_has_text("SAVE"));
    CHECK(trace_has_text("CANCEL"));

    /* R4: the sixth field clears the panel floor by the shared token. */
    {
        unsigned count = 0;
        const LayoutRect *regions =
            layout_regions(LAYOUT_SITE_EDITOR, &count);
        CHECK(regions != NULL && count >= 3);
        if (regions != NULL && count >= 3) {
            const LayoutRect *panel = &regions[2];
            float last_bottom = (float)(panel->y + LAYOUT_BAND_COMPACT_H) +
                                (float)UI_FIELD_COUNT * (float)LAYOUT_ROW_H;
            CHECK((float)(panel->y + panel->h) - last_bottom >=
                  (float)LAYOUT_FLOOR_CLEARANCE);
        }
    }

    /* R16: with HOST focused, only its label is white and its row is the one
     * with the focus bar; the other labels stay dim. */
    editor->field = UI_FIELD_HOST;
    render();
    CHECK(trace_text_at_color("HOST",
                              50.0f, 235.0f + 1.0f * (float)LAYOUT_ROW_H,
                              C_WHITE));
    CHECK(trace_text_at_color("NAME", 50.0f, 235.0f, C_DIM));
    CHECK(trace_count_rect_at(26.0f, 259.0f, C_WHITE) == 1);
    CHECK(!trace_has_rect(26.0f, 227.0f, 2.0f, (float)LAYOUT_ROW_H, C_WHITE));

    editor->anonymous = 1;
    editor->password_set = 0;
    editor->dirty = 0;
    render();
    CHECK(trace_count_text_color("NOT USED", C_DIM) == 2);
    CHECK(trace_text_at("NO PASSWORD STORED", 32.0f, 167.5f));
    CHECK(trace_text_right("NO CHANGES", 928.0f, 167.5f, TEXT_LABEL, C_DIM));
    /* R16: a clean editor does not offer SAVE. */
    CHECK(!trace_has_text("SAVE"));
    CHECK(trace_has_text("CLOSE"));

    editor->anonymous = 0;
    editor->field = UI_FIELD_NAME;
    editor->error[0] = '\0';
    snprintf(editor->error, sizeof(editor->error), "NAME IS REQUIRED");
    render();
    CHECK(trace_text_at_color("NAME IS REQUIRED", 32.0f, 167.5f, C_RED));
    CHECK(trace_text_at_color("NAME", 50.0f, 235.0f, C_RED));

    /* R12/AE6: a long HOST and USERNAME fit between the label and 928. */
    snprintf(editor->host, sizeof(editor->host),
             "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
             "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
    snprintf(editor->username, sizeof(editor->username),
             "A VERY LONG USERNAME THAT DOES NOT FIT THE EDITOR VALUE COLUMN");
    editor->field = UI_FIELD_HOST;
    render();
    {
        const TraceText *host =
            find_text_run_at_y("AAAAAAAAAAAAAAAA", 267.0f);
        float label_right = 50.0f +
            font_width_role(TEXT_TITLE, "HOST", TEXT_TRACK_NONE);

        CHECK(host != NULL);
        if (host != NULL) {
            float w = font_width_role((TextRole)host->role, host->text,
                                      TEXT_TRACK_NONE);

            CHECK(host->x >= label_right + 12.0f - 0.51f);
            CHECK(host->x + w <= 928.0f + 0.51f);
        }
    }
    {
        const TraceText *user =
            find_text_run_at_y("A VERY LONG USERNAME", 363.0f);
        float label_right = 50.0f +
            font_width_role(TEXT_TITLE, "USERNAME", TEXT_TRACK_NONE);

        CHECK(user != NULL);
        if (user != NULL) {
            float w = font_width_role((TextRole)user->role, user->text,
                                      TEXT_TRACK_NONE);

            CHECK(user->x >= label_right + 12.0f - 0.51f);
            CHECK(user->x + w <= 928.0f + 0.51f);
        }
    }
    {
        const TraceText *card =
            find_text_run_at_y("A VERY LONG USERNAME", 113.0f);
        float label_right = 600.0f +
            font_width_role(TEXT_TITLE, "LOGIN", TEXT_TRACK_NONE);

        CHECK(card != NULL);
        if (card != NULL) {
            float w = font_width_role((TextRole)card->role, card->text,
                                      TEXT_TRACK_NONE);

            CHECK(card->x >= label_right + 12.0f - 0.51f);
            CHECK(card->x + w <= 928.0f + 0.51f);
        }
    }

    /* The reducer skips the credential rows while anonymous is on. */
    editor->anonymous = 1;
    editor->field = UI_FIELD_ANONYMOUS;
    UiCommand commands[4];
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_KEY;
    event.key = UI_KEY_DOWN;
    CHECK(ui_state_handle(&s_state, &event, commands, 4) == 0);
    CHECK(s_state.editor.field == UI_FIELD_NAME);
}

static void test_actions(void)
{
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1; /* FILE.BIN */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 12);
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 552.0f, 360.0f, C_PANEL));
    CHECK(trace_has_rect(582.0f, 76.0f, 360.0f, 360.0f, C_PANEL));
    CHECK(trace_text_at("LOCAL ACTIONS", 32.0f, 80.0f));
    CHECK(trace_text_at_face("ux0:data/FILE.BIN", 32.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_text_right("1 ITEM", 556.0f, 80.0f, TEXT_LABEL, C_DIM));

    /* R22/R24: one 30 px row per action. Label left, description right as a
     * value; the selected row's slab is one whole row. U9 adds NEW TEXT FILE
     * after NEW FOLDER, so the fold moves one row. */
    CHECK(trace_has_rect(19.0f, 128.0f, 550.0f, 30.0f, C_CYAN));
    CHECK(trace_text_at_face("COPY", 50.0f, 136.0f, FONT_STENCIL));
    CHECK(trace_has_text_role("COPY", TEXT_TITLE));
    CHECK(trace_text_right("TO CLIPBOARD", 556.0f, 136.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_at("MOVE", 50.0f, 166.0f));
    CHECK(trace_text_right("TO CLIPBOARD", 556.0f, 166.5f, TEXT_READING,
                           C_DIM));
    CHECK(trace_text_at("UPLOAD", 50.0f, 196.0f));
    CHECK(trace_text_at("NEW FOLDER", 50.0f, 226.0f));
    CHECK(trace_text_at("NEW TEXT FILE", 50.0f, 256.0f));
    CHECK(trace_text_at("RENAME", 50.0f, 286.0f));
    CHECK(trace_text_at("COMPRESS TO ZIP", 50.0f, 316.0f));
    CHECK(trace_text_at("INSTALL", 50.0f, 346.0f));
    CHECK(trace_text_at("PREVIEW", 50.0f, 376.0f));
    CHECK(trace_text_at("EDIT", 50.0f, 406.0f));
    CHECK(!trace_has_text("EXTRACT"));
    CHECK(!trace_has_text("DELETE"));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 300.0f, C_HAIR));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 250.0f, C_DIM));

    /* One row down the window starts at MOVE and shows EXTRACT at the floor. */
    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("RENAME", 50.0f, 256.0f));
    CHECK(trace_text_at("COMPRESS TO ZIP", 50.0f, 286.0f));
    CHECK(trace_text_at("INSTALL", 50.0f, 316.0f));
    CHECK(trace_text_at("PREVIEW", 50.0f, 346.0f));
    CHECK(trace_text_at("EDIT", 50.0f, 376.0f));
    CHECK(trace_text_at("EXTRACT", 50.0f, 406.0f));
    CHECK(!trace_has_text("DELETE"));
    CHECK(trace_has_rect(564.0f, 153.0f, 2.0f, 250.0f, C_DIM));
    CHECK(!trace_has_text("SWITCH TO LOCAL"));
    CHECK(!trace_has_text("SWITCH TO REMOTE"));

    /* R26: the ledger title already says LOCAL, so no standalone LOCAL is
     * drawn a second or third time. */
    CHECK(!trace_has_text("LOCAL"));
    CHECK(trace_text_at("TARGET", 596.0f, 80.0f));
    CHECK(trace_text_at_face("ux0:data", 596.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_text_at("FILE.BIN", 596.0f, 148.0f));
    CHECK(trace_text_at("COPY", 596.0f, 300.0f));

    /* R9/R14: the consequence wraps at a space, never mid-word, and the
     * final line is a phrase rather than an orphan. */
    CHECK(trace_text_at("COPIES THE MARKS OR THIS ITEM TO THE", 596.0f,
                        318.0f));
    CHECK(trace_text_at("CLIPBOARD. THEN PASTE.", 596.0f, 336.0f));
    CHECK(!trace_has_text("PASTE."));

    /* The MOVE consequence uses the same grammatical form; Down is the
     * reducer path from COPY to MOVE. */
    {
        UiStateEvent ev;
        UiCommand cmd;

        memset(&ev, 0, sizeof(ev));
        ev.kind = UI_EVT_KEY;
        ev.key = UI_KEY_DOWN;
        CHECK(ui_state_handle(&s_state, &ev, &cmd, 1) == 0);
        CHECK(s_state.actions.selected == UI_ACTION_MOVE);
    }
    render();
    CHECK(trace_text_at("MOVES THE MARKS OR THIS ITEM TO THE", 596.0f,
                        318.0f));
    CHECK(trace_text_at("CLIPBOARD. THEN PASTE.", 596.0f, 336.0f));
    CHECK(!trace_has_text("PASTE."));

    s_state.panes[UI_PANE_LOCAL].mark_count = 2;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/FILE.BIN");
    s_local_marks[0].size = 1024;
    s_local_marks[0].size_known = 1;
    snprintf(s_local_marks[1].path.text, sizeof(s_local_marks[1].path.text),
             "ux0:data/FOLDER");
    s_local_marks[1].size_known = 0;
    s_state.panes[UI_PANE_LOCAL].marked_bytes = 1024;
    s_state.panes[UI_PANE_LOCAL].marked_bytes_known = 1;
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_text_right("2 MARKED", 556.0f, 80.0f, TEXT_LABEL, C_YELLOW));
    CHECK(trace_text_at_color("2", 596.0f, 148.0f, C_WHITE));
    CHECK(!trace_has_rect_any(592.0f, 148.0f,
                              font_width_role(TEXT_HERO, "2",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    CHECK(trace_text_at("MARKED", 635.0f, 169.0f));
    CHECK(trace_text_right("1.0 KB", 928.0f, 169.0f, TEXT_LABEL, C_WHITE));
    /* The note follows the wrapped consequence on the same 18 px stride. */
    CHECK(trace_text_at("CLIPBOARD. THEN PASTE.", 596.0f, 336.0f));
    CHECK(trace_text_at("MARKS STAY AFTER THE OPERATION", 596.0f, 354.0f));

    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    static const UiRow volume_rows[] = {
        {.name = "ux0:", .type = UI_ROW_VOLUME},
    };
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, volume_rows, 1, 0);
    s_state.panes[UI_PANE_LOCAL].selected = 0;
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_has_text("VOLUME ROOT"));
    CHECK(trace_text_at_color("VOLUME ROOT", 596.0f, 178.0f, C_YELLOW));

    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 0; /* the folder itself */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 12);
    render();
    CHECK(trace_text_at("REMOTE ACTIONS", 32.0f, 80.0f));
    CHECK(trace_text_at("DOWNLOAD", 50.0f, 136.0f));
    CHECK(trace_text_right("NO SELECTION", 556.0f, 136.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_at("COPY", 50.0f, 166.0f));
    CHECK(trace_text_at("MOVE", 50.0f, 196.0f));
    CHECK(trace_text_at("NEW FOLDER", 50.0f, 226.0f));
    CHECK(trace_text_at("NEW TEXT FILE", 50.0f, 256.0f));
    CHECK(!trace_has_text("DISCONNECT"));
    CHECK(!trace_has_text("SWITCH TO LOCAL"));
    CHECK(!trace_has_text("EDIT"));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 300.0f, C_HAIR));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 250.0f, C_DIM));

    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("RENAME", 50.0f, 256.0f));
    CHECK(trace_text_at("INSTALL", 50.0f, 286.0f));
    CHECK(trace_text_at("PREVIEW", 50.0f, 316.0f));
    CHECK(trace_text_at("DELETE", 50.0f, 346.0f));
    CHECK(trace_text_at("REFRESH", 50.0f, 376.0f));
    CHECK(trace_text_at("DISCONNECT", 50.0f, 406.0f));
    CHECK(trace_has_rect(564.0f, 153.0f, 2.0f, 250.0f, C_DIM));

    /* A remote file adds EDIT after PREVIEW for twelve rows; the tenth row is
     * REFRESH and DISCONNECT sits below the fold. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 1; /* FILE.BIN */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 13);
    render();
    CHECK(trace_text_right("TO LOCAL PANE", 556.0f, 136.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_at("NEW TEXT FILE", 50.0f, 256.0f));
    CHECK(!trace_has_text("REFRESH"));

    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("PREVIEW", 50.0f, 316.0f));
    CHECK(trace_text_at("EDIT", 50.0f, 346.0f));
    CHECK(trace_text_at("DELETE", 50.0f, 376.0f));
    CHECK(trace_text_at("REFRESH", 50.0f, 406.0f));
    CHECK(!trace_has_text("DISCONNECT"));
    CHECK(!trace_has_text("SWITCH TO LOCAL"));

    /* R10/R12: the remote MOVE row targets the left local view and its
     * consequence wraps as two whole-word lines. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 0;
    ui_actions_prepare(&s_state);
    s_state.actions.selected = UI_ACTION_MOVE;
    render();
    CHECK(trace_text_at("MOVE", 50.0f, 196.0f));
    CHECK(trace_text_right("NO SELECTION", 556.0f, 196.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_right_face(FONT_SYSTEM, "ux0:data", 928.0f, 224.0f,
                                TEXT_READING, C_CYAN));
    CHECK(trace_text_at("DELETES THE SOURCE AFTER THE COPY", 596.0f,
                        318.0f));
    CHECK(trace_text_at("VERIFIES.", 596.0f, 336.0f));

    /* The remote COPY string is unchanged. */
    s_state.actions.selected = UI_ACTION_COPY;
    render();
    CHECK(trace_text_at("ARMS THE SET. PASTE IN A LOCAL PANE.", 596.0f,
                        318.0f));

    /* Scrolled one row, the window starts at COPY; the switch needs three
     * rows of scroll to reach the last visible row. */
    s_state.actions.first = 1;
    s_state.actions.selected = UI_ACTION_COPY;
    render();
    CHECK(!trace_has_text("DOWNLOAD"));
    CHECK(trace_text_at("COPY", 50.0f, 136.0f));

    s_state.actions.first = 2;
    s_state.actions.selected = UI_ACTION_SWITCH_LOCAL;
    render();
    CHECK(trace_text_at("SWITCH TO LOCAL", 50.0f, 406.0f));
    CHECK(trace_text_right("THE RIGHT PANE", 556.0f, 406.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_has_rect(564.0f, 178.0f, 2.0f, 250.0f, C_DIM));

    /* The last row is inside the frame and its target is a pane. */
    CHECK(trace_has_rect(19.0f, 398.0f, 550.0f, 30.0f, C_CYAN));
    CHECK(!trace_has_text("REMOTE"));
    CHECK(trace_text_at_face("--", 596.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_text_at("--", 596.0f, 148.0f));
    CHECK(trace_text_at("PANE", 596.0f, 178.0f));
    CHECK(trace_text_right_face(FONT_SYSTEM, "--", 928.0f, 224.0f,
                                TEXT_READING, C_CYAN));
    CHECK(trace_text_at("SWITCH TO LOCAL", 596.0f, 300.0f));
    CHECK(trace_text_at("THE OTHER VIEW KEEPS ITS PLACE.", 596.0f, 318.0f));

    /* A folder is exactly ten rows: DELETE is the last visible row. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 2; /* FOLDER */
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 11);
    render();
    CHECK(trace_text_at("COPY", 50.0f, 136.0f));
    CHECK(trace_text_at("MOVE", 50.0f, 166.0f));
    CHECK(trace_text_at("UPLOAD", 50.0f, 196.0f));
    CHECK(trace_text_at("NEW FOLDER", 50.0f, 226.0f));
    CHECK(trace_text_at("NEW TEXT FILE", 50.0f, 256.0f));
    CHECK(!trace_has_text("DELETE"));
    CHECK(!trace_has_text("EDIT"));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 300.0f, C_HAIR));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 272.73f, C_DIM));

    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("RENAME", 50.0f, 256.0f));
    CHECK(trace_text_at("COMPRESS TO ZIP", 50.0f, 286.0f));
    CHECK(trace_text_at("INSTALL", 50.0f, 316.0f));
    CHECK(trace_text_at("PREVIEW", 50.0f, 346.0f));
    CHECK(trace_text_at("EXTRACT", 50.0f, 376.0f));
    CHECK(trace_text_at("DELETE", 50.0f, 406.0f));
    CHECK(trace_has_rect(564.0f, 155.27f, 2.0f, 272.73f, C_DIM));

    /* R24: the fitted value is short, the focused row's full reason is the
     * dock's third line. */
    s_state.actions.selected = UI_ACTION_EXTRACT;
    render();
    CHECK(trace_text_right("FOLDER", 556.0f, 376.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_at_color("FOLDER", 32.0f, 483.0f, C_YELLOW));

    /* An overlong cursor name is fitted with `..` in the value column. */
    setup();
    snprintf(s_rows[1].name, sizeof(s_rows[1].name),
             "THIS IS A VERY LONG FILE NAME THAT CANNOT FIT THE LEDGER");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 3, 0);
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    ui_actions_prepare(&s_state);
    s_state.actions.selected = UI_ACTION_PREVIEW;
    s_state.actions.first = 1;
    render();
    {
        const TraceText *v = NULL;
        for (int i = 0; i < s_trace_text_count; ++i) {
            if (strncmp(s_trace_text[i].text, "THIS IS A VERY LONG", 19) ==
                0) {
                v = &s_trace_text[i];
                break;
            }
        }
        CHECK(v != NULL);
        if (v != NULL) {
            size_t len = strlen(v->text);
            CHECK(v->role == (int)TEXT_READING);
            CHECK(len >= 2 && v->text[len - 1] == '.' &&
                  v->text[len - 2] == '.');
            CHECK(v->x + font_width_role(TEXT_READING, v->text,
                                         TEXT_TRACK_NONE) <= 556.51f);
            CHECK(v->y == 346.5f);
            CHECK(!trace_has_text(s_rows[1].name));
        }
    }

    /* D111: the armed left local file ledger is thirteen rows and scrolls;
     * the thumb is ten thirteenths of the track. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    arm_clip(UI_CLIP_ORIGIN_LOCAL, "ux0:data/FILE.BIN");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 14);
    render();
    CHECK(trace_text_at("PASTE", 50.0f, 136.0f));
    CHECK(trace_text_at("COPY", 50.0f, 166.0f));
    CHECK(trace_text_at("MOVE", 50.0f, 196.0f));
    CHECK(trace_text_at("CLEAR", 50.0f, 226.0f));
    CHECK(!trace_has_text("PREVIEW"));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 300.0f, C_HAIR));
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 214.29f, C_DIM));

    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("PREVIEW", 50.0f, 406.0f));
    CHECK(trace_has_rect(564.0f, 149.43f, 2.0f, 214.29f, C_DIM));

    /* The armed right local file view is fourteen rows with the switch last. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 1;
    arm_clip(UI_CLIP_ORIGIN_LOCAL, "ux0:data/FILE.BIN");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 15);
    CHECK(s_state.actions.visible[14] == UI_ACTION_SWITCH_REMOTE);
    render();
    CHECK(trace_has_rect(564.0f, 128.0f, 2.0f, 200.0f, C_DIM));

    /* D108: a remote-origin set refuses the remote pane's PASTE, and that
     * reason is applied last so no other refusal can mask it. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    arm_clip(UI_CLIP_ORIGIN_REMOTE, "/FILE.BIN");
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_text_at("PASTE", 50.0f, 136.0f));
    CHECK(trace_text_right("SAME SERVER", 556.0f, 136.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_at("COPY", 50.0f, 166.0f));
    CHECK(trace_text_at("CLEAR", 50.0f, 226.0f));

    /* D108: the same set on a local pane reads as a download and names the
     * server as its source. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    arm_clip(UI_CLIP_ORIGIN_REMOTE, "/FILE.BIN");
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_text_at("PASTE", 50.0f, 136.0f));
    CHECK(trace_text_right("DOWNLOAD HERE", 556.0f, 136.5f, TEXT_READING,
                           C_FIELD));
}

static void test_archive_actions(void)
{
    setup();
    row_init(3, "GAME.ZIP", UI_ROW_FILE, 303202, 1);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 4, 0);
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 3; /* GAME.ZIP */
    s_state.panes[UI_PANE_LOCAL].mark_count = 2;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/FILE.BIN");
    s_local_marks[0].size = 1024;
    s_local_marks[0].size_known = 1;
    snprintf(s_local_marks[1].path.text, sizeof(s_local_marks[1].path.text),
             "ux0:data/FOLDER");
    s_state.panes[UI_PANE_LOCAL].marked_bytes = 1024;
    s_state.panes[UI_PANE_LOCAL].marked_bytes_known = 1;
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.compress_count == 2);
    CHECK(strcmp(s_state.actions.compress_name, "data.zip") == 0);

    /* COMPRESS is a create-class row after RENAME, and reads the marks while
     * naming the derived ZIP as the destination. */
    CHECK(s_state.actions.visible[6] == UI_ACTION_COMPRESS);
    s_state.actions.selected = UI_ACTION_COMPRESS;
    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("COMPRESS TO ZIP", 50.0f, 286.0f));
    CHECK(trace_text_right("TO A NEW ZIP", 556.0f, 286.5f, TEXT_READING,
                           C_FIELD));
    CHECK(trace_text_at_color("2", 596.0f, 148.0f, C_WHITE));
    CHECK(trace_text_at("MARKED", 635.0f, 169.0f));
    CHECK(trace_text_right_face(FONT_SYSTEM, "data.zip", 928.0f, 224.0f,
                                TEXT_READING, C_CYAN));
    CHECK(trace_text_at("WRITES ONE NEW ZIP.", 596.0f, 318.0f));

    /* EXTRACT is the last inspect row, after PREVIEW (and EDIT on a text
     * file); it reads the cursor archive even while the marks are armed. */
    CHECK(s_state.actions.visible[9] == UI_ACTION_EXTRACT);
    s_state.actions.selected = UI_ACTION_EXTRACT;
    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("EXTRACT", 50.0f, 376.0f));
    CHECK(trace_text_at("GAME.ZIP", 596.0f, 148.0f));
    CHECK(trace_text_right_face(FONT_SYSTEM, "ux0:data", 928.0f, 224.0f,
                                TEXT_READING, C_CYAN));
    CHECK(trace_text_at("UNPACKS THE WHOLE ARCHIVE.", 596.0f, 318.0f));
    CHECK(!trace_has_rect_any(592.0f, 148.0f,
                              font_width_role(TEXT_HERO, "2",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));

    /* The two read-only mounts refuse both archive rows by name at the
     * ledger's value column and on the dock. */
    setup();
    row_init(3, "GAME.ZIP", UI_ROW_FILE, 303202, 1);
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "gro0:data");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 4, 0);
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 3;
    ui_actions_prepare(&s_state);
    s_state.actions.selected = UI_ACTION_EXTRACT;
    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("EXTRACT", 50.0f, 376.0f));
    CHECK(trace_text_right("READ-ONLY MOUNT", 556.0f, 376.5f, TEXT_READING,
                           C_FIELD));

    s_state.actions.selected = UI_ACTION_COMPRESS;
    s_state.actions.first = 1;
    render();
    CHECK(trace_text_at("COMPRESS TO ZIP", 50.0f, 286.0f));
    CHECK(trace_text_right("READ-ONLY MOUNT", 556.0f, 286.5f, TEXT_READING,
                           C_FIELD));

    /* A remote pane offers neither archive row. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    ui_actions_prepare(&s_state);
    render();
    CHECK(!trace_has_text("COMPRESS TO ZIP"));
    CHECK(!trace_has_text("EXTRACT"));
    CHECK(!trace_has_text("INSTALL ALL"));
}

/* The confirm helpers are defined below with the other shell checks; the
 * archive kinds use the same assertions. */
static void confirm_reset(UiConfirmKind kind, const char *title,
                          const char *context, const char *warning);
static void check_confirm_shell(const char *title);
static void check_confirm_context_data(const char *text);
static void check_three_choices(const char *first, const char *second,
                                const char *third, uint32_t first_fill,
                                uint32_t second_fill, uint32_t third_fill);

/* R5/R16/R22/R23: the three archive confirm kinds draw in the shared shell. */
static void test_archive_confirms(void)
{
    static const uint32_t DARK = 0xFF1A1514u;

    setup();
    s_state.screen = UI_SCREEN_CONFIRM;
    UiConfirm *confirm = &s_state.confirm;

    confirm_reset(UI_CONFIRM_ARCHIVE_CONFLICT, "FILES ALREADY EXIST", "game",
                  "THE REPLACED FILES CANNOT BE RESTORED.");
    confirm->items = s_items;
    confirm->item_count = 2;
    s_items[0].name = "ux0:data/game/readme.txt";
    s_items[0].size = 12;
    s_items[0].size_known = 1;
    s_items[1].name = "ux0:data/game/data.bin";
    s_items[1].size = 4096;
    s_items[1].size_known = 1;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_SKIP;
    confirm->choices[2] = UI_CHOICE_OVERWRITE;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("FILES ALREADY EXIST");
    check_confirm_context_data("game");
    CHECK(trace_text_at_face("ux0:data/game/readme.txt", 210.0f, 179.5f,
                             FONT_SYSTEM));
    CHECK(trace_text_at("2 FILES WOULD BE REPLACED.", 210.0f, 321.0f));
    CHECK(trace_text_at_color("THE REPLACED FILES CANNOT BE RESTORED.",
                              210.0f, 333.0f, C_YELLOW));
    check_three_choices("CANCEL", "SKIP ALL", "OVERWRITE ALL", DARK, DARK,
                        C_YELLOW);

    /* A capped list names its window and the true total, never the window
     * alone (R5, R19). */
    confirm->item_total = 20;
    render();
    CHECK(trace_text_at("2 OF 20 FILES WOULD BE REPLACED", 210.0f, 321.0f));
    confirm->item_total = 0;

    confirm_reset(UI_CONFIRM_ARCHIVE_TARGET, "TARGET EXISTS",
                  "ux0:data/game.zip", "");
    confirm->items = s_items;
    confirm->item_count = 1;
    s_items[0].name = "ux0:data/game.zip";
    s_items[0].size = 0;
    s_items[0].size_known = 0;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_OVERWRITE;
    confirm->choices[2] = UI_CHOICE_SAVE_DUPLICATE;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("TARGET EXISTS");
    check_confirm_context_data("ux0:data/game.zip");
    CHECK(trace_text_at("REPLACE SWAPS ONLY WHEN THE JOB SUCCEEDS.", 210.0f,
                        188.0f));
    CHECK(trace_text_at("KEEP BOTH USES A COPY NAME.", 210.0f, 212.0f));
    /* The one-row list is suppressed so an unknown target size cannot print
     * DIR; the context names the target instead. */
    CHECK(!trace_has_text("DIR"));
    check_three_choices("CANCEL", "REPLACE", "KEEP BOTH", DARK, C_YELLOW,
                        DARK);

}

/* R10/R21: the local dock's archive words and count. */
static void test_archive_dock(void)
{
    setup();
    s_state.screen = UI_SCREEN_WORKSPACE;
    s_state.local_shown = 1;
    s_state.dock_primary = UI_DOCK_LANE_LOCAL;
    s_state.local_dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.active = 1;
    s_state.local_dock.direction = XFER_DIR_LOCAL_EXTRACT;
    snprintf(s_state.local_dock.name, sizeof(s_state.local_dock.name),
             "GAME.ZIP");
    s_state.local_dock.item_index = 3;
    s_state.local_dock.item_total = 5;
    render();
    CHECK(trace_has_text("EXTRACT"));
    CHECK(trace_has_text("3 OF 5"));

    s_state.local_dock.state = UI_DOCK_DONE;
    s_state.local_dock.active = 0;
    s_state.local_dock.item_index = 5;
    s_state.local_dock.item_total = 5;
    s_state.local_dock.elapsed_ms = 4000;
    s_state.local_dock.elapsed_known = 1;
    render();
    CHECK(trace_has_text("EXTRACTED"));
    CHECK(trace_has_text("5 OF 5"));

    s_state.local_dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.active = 1;
    s_state.local_dock.direction = XFER_DIR_LOCAL_COMPRESS;
    s_state.local_dock.item_index = 2;
    s_state.local_dock.item_total = 4;
    snprintf(s_state.local_dock.name, sizeof(s_state.local_dock.name),
             "data.zip");
    render();
    CHECK(trace_has_text("COMPRESS"));
    CHECK(trace_has_text("2 OF 4"));

    s_state.local_dock.state = UI_DOCK_DONE;
    s_state.local_dock.active = 0;
    s_state.local_dock.item_index = 4;
    s_state.local_dock.item_total = 4;
    render();
    CHECK(trace_has_text("COMPRESSED"));

    /* A partial extraction with completed entries keeps its verb, never the
     * red FAILED / NO PARTIAL KEPT pair. */
    s_state.local_dock.state = UI_DOCK_FAILED;
    s_state.local_dock.active = 0;
    s_state.local_dock.direction = XFER_DIR_LOCAL_EXTRACT;
    s_state.local_dock.item_index = 2;
    s_state.local_dock.item_total = 5;
    snprintf(s_state.local_dock.message, sizeof(s_state.local_dock.message),
             "CORRUPT ARCHIVE");
    render();
    CHECK(trace_has_text("EXTRACTED"));
    CHECK(trace_has_text_color("EXTRACTED", C_YELLOW));
    CHECK(!trace_has_text("NO PARTIAL KEPT"));
}

/* R13: feed the screen a local root listing the way the app does, so the idle
 * panel is drawn from the live mount set rather than only the exposure table. */
static void give_mounts(const char *const *names, int count)
{
    UiPaneState *local = &s_state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path), "*");
    for (int i = 0; i < count; ++i)
        row_init(i, names[i], UI_ROW_VOLUME, 0, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, count, 0);
}

static void test_server(void)
{
    static const char *const served[] = {"ux0:", "ur0:", "uma0:"};
    static const char *const two_mounts[] = {"ux0:", "ur0:"};

    setup();
    s_state.screen = UI_SCREEN_SERVER;
    s_state.server.run = UI_SERVER_OFF;
    s_state.server.port = 1337;
    s_state.server.focus_start = 1;
    snprintf(s_state.server.address, sizeof(s_state.server.address),
             "192.168.1.10");
    s_state.server.address_known = 1;
    give_mounts(served, 3);
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 552.0f, 352.0f, C_PANEL));
    CHECK(trace_has_rect(582.0f, 76.0f, 360.0f, 352.0f, C_PANEL));
    CHECK(trace_text_at("STATUS", 32.0f, 80.0f));
    CHECK(trace_text_at_color("OFF", 32.0f, 108.0f, C_DIM));
    CHECK(trace_has_text_role("OFF", TEXT_HERO));
    CHECK(!trace_has_rect_any(28.0f, 108.0f,
                              font_width_role(TEXT_HERO, "OFF",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    /* R28: the listen address is a host, not a URL. The protocol prefix is
     * gone and the address starts on the panel's left inset. */
    CHECK(!trace_has_text("FTP://"));
    CHECK(trace_text_at("192.168.1.10", 32.0f, 156.0f));
    CHECK(trace_has_text_role("192.168.1.10", TEXT_EMPHASIS));
    CHECK(trace_text_at(":1337",
                        32.0f + font_width_role(TEXT_EMPHASIS, "192.168.1.10", TEXT_TRACK_NONE),
                        166.5f));
    /* R13: values close at the panel's 14 px inset (556), not 538. */
    CHECK(trace_text_at("PORT", 32.0f, 214.0f));
    CHECK(trace_has_text_role("PORT", TEXT_TITLE));
    CHECK(trace_text_right("1337", 556.0f, 214.0f, TEXT_EMPHASIS, C_WHITE));
    CHECK(trace_text_at("CLIENTS", 32.0f, 244.0f));
    CHECK(trace_text_right("0", 556.0f, 244.0f, TEXT_EMPHASIS, C_WHITE));
    CHECK(trace_text_at("ACCESS", 32.0f, 274.0f));
    CHECK(trace_text_right("READ-WRITE", 556.0f, 274.0f, TEXT_EMPHASIS, C_WHITE));
    CHECK(trace_text_at("CLIENT", 596.0f, 80.0f));
    CHECK(trace_has_text("NO CLIENT"));
    CHECK(trace_text_at("NO CLIENT", 596.0f, 108.0f));
    CHECK(trace_text_at("UP TO 4 CLIENTS", 596.0f, 130.0f));
    /* R13/AE5: the idle panel names the served volumes and the listen
     * address. The volume runs share the reading face and are spaced across
     * one line. */
    CHECK(trace_text_at("SERVING", 596.0f, 160.0f));
    float vol_x = 596.0f;
    CHECK(trace_text_at("UX0:", vol_x, 182.0f));
    CHECK(trace_has_text_role("UX0:", TEXT_READING));
    vol_x += font_width_role(TEXT_READING, "UX0:", TEXT_TRACK_NONE) + 12.0f;
    CHECK(trace_text_at("UR0:", vol_x, 182.0f));
    vol_x += font_width_role(TEXT_READING, "UR0:", TEXT_TRACK_NONE) + 12.0f;
    CHECK(trace_text_at("UMA0:", vol_x, 182.0f));
    CHECK(trace_text_at("LISTEN", 596.0f, 210.0f));
    CHECK(trace_text_at("192.168.1.10:1337", 596.0f, 232.0f));
    CHECK(trace_has_text_role("192.168.1.10:1337", TEXT_READING));
    CHECK(trace_has_text_color("192.168.1.10:1337", C_DIM));

    /* An unmounted volume is an absent name, not a promise. */
    give_mounts(two_mounts, 2);
    render();
    CHECK(trace_has_text("UX0:"));
    CHECK(trace_has_text("UR0:"));
    CHECK(!trace_has_text("UMA0:"));
    give_mounts(served, 3);
    CHECK(trace_text_at_color("START SERVER", 32.0f + (488.0f -
                              font_width_role(TEXT_TITLE, "START SERVER", TEXT_TRACK_NONE)) * 0.5f,
                              340.0f + (40.0f - font_height_role(TEXT_TITLE)) * 0.5f, C_FIELD));
    CHECK(trace_text_at_color("IDLE", 32.0f, 450.0f, C_DIM));
    CHECK(trace_has_text("SERVER OFF"));
    CHECK(trace_has_text_face("SERVER OFF", FONT_STENCIL));
    CHECK(trace_has_text("PORT 1337"));
    CHECK(trace_has_text("X TO START"));
    CHECK(trace_has_text_color("OFF", C_DIM));
    /* R7: the button focus draws the slab ring; the port focus is the
     * reducer's `!focus_start`, not a separately stored flag. */
    CHECK(trace_has_line(28.0f, 336.0f, 524.0f, 336.0f, C_WHITE));
    {
        UiStateEvent ev;
        UiCommand cmd;

        memset(&ev, 0, sizeof(ev));
        ev.kind = UI_EVT_KEY;
        ev.key = UI_KEY_DOWN;
        CHECK(ui_state_handle(&s_state, &ev, &cmd, 1) == 0);
        CHECK(s_state.server.focus_start == 0);
        render();
        CHECK(trace_has_rect(26.0f, 210.0f, 2.0f, 30.0f, C_WHITE));
        CHECK(!trace_has_line(28.0f, 336.0f, 524.0f, 336.0f, C_WHITE));
        CHECK(trace_text_at("EDIT PORT", 40.0f, 512.0f));
        CHECK(trace_has_text("X TO EDIT PORT"));

        ev.key = UI_KEY_UP;
        CHECK(ui_state_handle(&s_state, &ev, &cmd, 1) == 0);
        CHECK(s_state.server.focus_start == 1);
        render();
        CHECK(trace_has_line(28.0f, 336.0f, 524.0f, 336.0f, C_WHITE));
        CHECK(!trace_has_rect(26.0f, 210.0f, 2.0f, 30.0f, C_WHITE));
        CHECK(trace_text_at("START SERVER", 40.0f, 512.0f));
        CHECK(trace_has_text("X TO START"));
    }

    s_state.server.run = UI_SERVER_STARTING;
    s_state.server.focus_start = 1;
    render();
    CHECK(trace_text_at_color("STARTING", 32.0f, 108.0f, C_YELLOW));
    CHECK(!trace_has_rect_any(28.0f, 108.0f,
                              font_width_role(TEXT_HERO, "STARTING",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    CHECK(trace_has_text("CANCEL"));
    CHECK(trace_has_text("X TO CANCEL"));
    CHECK(trace_has_text_color("STARTING", C_YELLOW));
    {
        float host_w = font_width_role(TEXT_EMPHASIS, "192.168.1.10",
                                       TEXT_TRACK_NONE);

        CHECK(trace_text_at("192.168.1.10", 32.0f, 156.0f));
        CHECK(trace_text_at(":1337", 32.0f + host_w, 166.5f));
        CHECK(trace_text_at("192.168.1.10:1337", 596.0f, 232.0f));
    }

    s_state.server.run = UI_SERVER_ON;
    s_state.server.clients = 0;
    s_state.server.client_active = 0;
    s_state.server.focus_start = 1;
    render();
    CHECK(trace_text_at("192.168.1.10:1337", 596.0f, 232.0f));
    CHECK(trace_has_text_color("192.168.1.10:1337", C_CYAN));
    CHECK(trace_text_at(":1337",
                        32.0f + font_width_role(TEXT_EMPHASIS,
                                                "192.168.1.10",
                                                TEXT_TRACK_NONE),
                        166.5f));

    s_state.server.clients = 1;
    s_state.server.client_active = 1;
    s_state.server.focus_start = 1;
    s_state.server.clients = 1;
    s_state.server.client_active = 1;
    s_state.server.focus_start = 1;
    snprintf(s_state.server.client_addr,
             sizeof(s_state.server.client_addr), "192.168.1.50");
    snprintf(s_state.server.client_op, sizeof(s_state.server.client_op),
             "UPLOAD");
    snprintf(s_state.server.client_path, sizeof(s_state.server.client_path),
             "/UX0:/DATA/FILE.VPK");
    s_state.server.client_bytes = 1258292;
    s_state.server.client_total = 30932992;
    s_state.server.client_total_known = 1;
    render();
    CHECK(trace_text_at_color("ON", 32.0f, 108.0f, C_GREEN));
    CHECK(!trace_has_rect_any(28.0f, 108.0f,
                              font_width_role(TEXT_HERO, "ON",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    CHECK(trace_has_text("RUNNING"));
    CHECK(trace_has_text_role("1 CLIENT", TEXT_TITLE));
    CHECK(trace_has_text("X TO STOP"));
    CHECK(trace_text_right("CONNECTED", 928.0f, 80.0f, TEXT_LABEL, C_GREEN));
    CHECK(trace_text_at("192.168.1.50", 596.0f, 108.0f));
    CHECK(trace_text_at("UPLOAD", 596.0f, 130.0f));
    CHECK(trace_text_at_face("/UX0:/DATA/FILE.VPK",
                             596.0f + font_width_role(TEXT_TITLE, "UPLOAD", TEXT_TRACK_NONE) + 10.0f,
                             130.5f, FONT_SYSTEM));
    CHECK(trace_has_text("1.2 MB OF 29.5 MB"));
    CHECK(trace_text_at("UP TO 4 CLIENTS", 596.0f, 170.0f));
    CHECK(trace_has_text_color("1 CLIENT", C_WHITE));
    /* The connected panel keeps its peer block and adds no idle facts. */
    CHECK(!trace_has_text("SERVING"));
    CHECK(!trace_has_text("LISTEN"));
    CHECK(!trace_has_text("UX0:"));

    snprintf(s_state.server.client_addr,
             sizeof(s_state.server.client_addr), "fe80::1");
    render();
    CHECK(trace_has_text_role("fe80::1", TEXT_READING));

    snprintf(s_state.server.client_addr,
             sizeof(s_state.server.client_addr),
             "FE80:0000:0000:0000:0202:B3FF:FE1E:8329");
    render();
    {
        const TraceText *addr = find_text_run_at_y("FE80:0000", 108.0f);

        CHECK(addr != NULL);
        if (addr != NULL) {
            float w = font_width_role((TextRole)addr->role, addr->text,
                                      TEXT_TRACK_NONE);

            CHECK(addr->x >= 596.0f - 0.51f);
            CHECK(addr->x + w <= 928.0f + 0.51f);
        }
    }

    s_state.server.run = UI_SERVER_OFF;
    s_state.server.clients = 0;
    s_state.server.client_active = 0;
    {
        UiStateEvent ev;
        UiCommand cmd;

        memset(&ev, 0, sizeof(ev));
        ev.kind = UI_EVT_KEY;
        ev.key = UI_KEY_DOWN;
        CHECK(ui_state_handle(&s_state, &ev, &cmd, 1) == 0);
        CHECK(s_state.server.focus_start == 0);
    }
    snprintf(s_state.server.error, sizeof(s_state.server.error),
             "PORT 1337 BUSY - ANOTHER SERVER MAY USE IT");
    render();
    CHECK(trace_text_at_color("PORT 1337 BUSY - ANOTHER SERVER MAY USE IT",
                              32.0f, 190.0f, C_RED));
    CHECK(trace_has_rect(26.0f, 210.0f, 2.0f, 30.0f, C_WHITE));
    CHECK(trace_text_at("EDIT PORT", 40.0f, 512.0f));
    CHECK(trace_has_text("X TO EDIT PORT"));

    snprintf(s_state.server.error, sizeof(s_state.server.error),
             "port 1337 busy - another server may use it");
    render();
    CHECK(trace_has_text_role("port 1337 busy - another server may use it",
                              TEXT_READING));

    setup();
    s_state.screen = UI_SCREEN_SERVER;
    s_state.server.run = UI_SERVER_OFF;
    s_state.server.port = 1337;
    s_state.server.focus_start = 1;
    s_state.server.address_known = 0;
    snprintf(s_state.server.error, sizeof(s_state.server.error),
             "NO NETWORK - CONNECT TO WI-FI");
    render();
    CHECK(trace_text_at_color("NO NETWORK - CONNECT TO WI-FI", 32.0f, 190.0f,
                              C_RED));
    CHECK(trace_text_at("--", 32.0f, 156.0f));
    CHECK(trace_text_at(":1337",
                        32.0f + font_width_role(TEXT_EMPHASIS, "--",
                                                TEXT_TRACK_NONE),
                        166.5f));
    CHECK(trace_text_at("--:1337", 596.0f, 232.0f));
}

static uint32_t confirm_shadow_color(void)
{
    return (CARD_SHADOW_COLOR & 0x00FFFFFFu) |
           ((uint32_t)(CARD_SHADOW_ALPHA * 255.0f + 0.5f) << 24);
}

static void test_card_shadow_unchanged(void)
{
    CHECK(CARD_SHADOW_DX == 6.0f);
    CHECK(CARD_SHADOW_DY == 6.0f);
    CHECK(CARD_SHADOW_ALPHA == 0.72f);
    CHECK(CARD_SHADOW_COLOR == C_FIELD);
}

/* The chrome every confirm draws: the offset shadow, the raised frame, the
 * filled title bar with its leading accent edge, the hairline, and no right
 * keycap. The title itself is checked separately because the install refusal's
 * title truncates. */
static void check_confirm_shell_chrome(void)
{
    int keycap_runs = 0;
    int keycap_frames = 0;

    CHECK(trace_has_rect(194.0f, 126.0f, 584.0f, 304.0f,
                         confirm_shadow_color()));
    CHECK(trace_has_rect(188.0f, 120.0f, 584.0f, 304.0f, C_PANEL));
    CHECK(trace_has_rect(189.0f, 121.0f, 569.0f,
                         (float)LAYOUT_CARD_TITLE_H - 1.0f, C_HAIR));
    /* R10: the 4 px leading accent edge is part of the bar, not the frame. */
    CHECK(trace_has_rect(189.0f, 121.0f, 4.0f,
                         (float)LAYOUT_CARD_TITLE_H - 1.0f, C_YELLOW));
    CHECK(trace_has_rect(202.0f, (float)LAYOUT_CARD_TITLE_H + 120.0f, 556.0f,
                         1.0f, C_RULE));

    for (int i = 0; i < s_trace_text_count; ++i) {
        if (s_trace_text[i].role != (int)TEXT_SMALL)
            continue;
        if (s_trace_text[i].y >= 120.0f - 0.51f &&
            s_trace_text[i].y < (float)LAYOUT_CARD_TITLE_H + 120.0f - 0.51f)
            keycap_runs++;
    }
    CHECK(keycap_runs == 0);

    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;

        if (!preview_trace_get(i, &t))
            continue;
        if (t.kind == PREVIEW_TRACE_RECT && near(t.y, 127.0f) &&
            near(t.w, UI_KEYCAP_SIZE) && near(t.h, UI_KEYCAP_SIZE) &&
            t.color == C_HAIR)
            keycap_frames++;
    }
    CHECK(keycap_frames == 0);
}

/* A short title draws whole in the shell's title bar at frame x+14 on the 144
 * baseline, at the confirm's EMPHASIS 3.0 step; the title baseline is inside
 * the 34 px bar. */
static void check_confirm_shell(const char *title)
{
    float title_y = 144.0f - font_ascent_role(TEXT_EMPHASIS);

    check_confirm_shell_chrome();
    CHECK(title_y >= 120.0f);
    CHECK(title_y + font_height_role(TEXT_EMPHASIS) <= 120.0f +
                                                    (float)LAYOUT_CARD_TITLE_H);
    CHECK(trace_text_at_role(title, 202.0f, title_y, TEXT_EMPHASIS));
    CHECK(trace_text_at_color(title, 202.0f, title_y, C_YELLOW));
    CHECK(trace_has_text_face_px(title, FONT_STENCIL, 3.0f));
}

/* User data keeps PVF 18 on the context baseline; a label keeps stencil 1.5
 * on the context row. Both start 8 px inside the shell body. */
static void check_confirm_context_data(const char *text)
{
    float top = 177.0f - font_ascent_role(TEXT_READING);

    CHECK(trace_text_at_face(text, 210.0f, top, FONT_SYSTEM));
    CHECK(trace_has_text_role(text, TEXT_READING));
}

static void check_confirm_context_label(const char *text)
{
    CHECK(trace_text_at_face(text, 210.0f, 163.0f, FONT_STENCIL));
    CHECK(trace_has_text_role(text, TEXT_LABEL));
}

/* The choice labels are the only text in the option band; the legend's
 * CANCEL sits at 510 and must not answer for the slab. */
static float choice_label_x(const char *text)
{
    for (int i = 0; i < s_trace_text_count; ++i) {
        if (strcmp(s_trace_text[i].text, text) != 0)
            continue;
        if (s_trace_text[i].y >= 364.0f - 0.51f &&
            s_trace_text[i].y <= 404.0f + 0.51f)
            return s_trace_text[i].x;
    }
    return -1.0f;
}

static void check_two_choices(const char *left, const char *right,
                              int right_primary)
{
    float lx = choice_label_x(left);
    float rx = choice_label_x(right);

    CHECK(lx >= 260.0f - 0.51f && lx < 460.0f);
    CHECK(rx >= 500.0f - 0.51f && rx < 700.0f);
    CHECK(lx < rx);
    CHECK(trace_has_text_role(left, TEXT_TITLE));
    CHECK(trace_has_text_role(right, TEXT_TITLE));
    CHECK(trace_has_rect(260.0f, 364.0f, 200.0f, 40.0f, 0xFF1A1514u));
    CHECK(trace_has_rect(500.0f, 364.0f, 200.0f, 40.0f,
                         right_primary ? C_YELLOW : 0xFF1A1514u));
    CHECK(trace_has_line(256.0f, 360.0f, 464.0f, 360.0f, C_WHITE));
}

static void check_three_choices(const char *first, const char *second,
                                const char *third, uint32_t first_fill,
                                uint32_t second_fill, uint32_t third_fill)
{
    float ax = choice_label_x(first);
    float bx = choice_label_x(second);
    float cx = choice_label_x(third);

    CHECK(ax >= 210.0f - 0.51f && ax < 380.0f);
    CHECK(bx >= 395.0f - 0.51f && bx < 565.0f);
    CHECK(cx >= 580.0f - 0.51f && cx < 750.0f);
    CHECK(ax < bx && bx < cx);
    CHECK(trace_has_rect(210.0f, 364.0f, 170.0f, 40.0f, first_fill));
    CHECK(trace_has_rect(395.0f, 364.0f, 170.0f, 40.0f, second_fill));
    CHECK(trace_has_rect(580.0f, 364.0f, 170.0f, 40.0f, third_fill));
    CHECK(trace_has_line(206.0f, 360.0f, 384.0f, 360.0f, C_WHITE));
    CHECK(trace_has_text_role(first, TEXT_LABEL));
    CHECK(trace_has_text_role(second, TEXT_LABEL));
    CHECK(trace_has_text_role(third, TEXT_LABEL));
}

static void check_single_close(void)
{
    float x = choice_label_x("CLOSE");

    CHECK(x >= 380.0f - 0.51f && x < 580.0f);
    CHECK(trace_has_rect(380.0f, 364.0f, 200.0f, 40.0f, 0xFF1A1514u));
    CHECK(trace_has_line(376.0f, 360.0f, 584.0f, 360.0f, C_WHITE));
}

/* KTD6/R11/R19/AE4: the 40 px option row and its 4 px focus ring stay inside
 * the 320 px card's body, and the warning's last glyph row clears the option
 * row by at least 12 px. The warning takes the status role, never the title's
 * EMPHASIS 3.0 step. */
static void check_confirm_body_containment(const char *warning)
{
    unsigned n = 0;
    const LayoutRect *r = layout_regions(LAYOUT_CONFIRM, &n);
    LayoutRect b;
    const TraceText *w = NULL;
    float slab_top;
    float slab_bottom;
    float ring_top;
    float ring_bottom;

    CHECK(r != NULL && n == 1);
    if (r == NULL || n < 1)
        return;

    b = layout_card_body(r[0]);
    {
        Rect body = {(float)b.x, (float)b.y, (float)b.w, (float)b.h};
        float slab_h = 0.0f;
        confirm_option_row(body, &slab_top, &slab_h);
        slab_bottom = slab_top + slab_h;
    }
    ring_top = slab_top - 4.0f;
    ring_bottom = slab_bottom + 4.0f;

    CHECK(slab_top > (float)b.y);
    CHECK(slab_bottom < (float)(b.y + b.h));
    CHECK(ring_top > (float)b.y);
    CHECK(ring_bottom < (float)(b.y + b.h));

    for (int i = 0; i < s_trace_text_count; ++i) {
        size_t shown = strlen(s_trace_text[i].text);
        if (shown >= 2 && s_trace_text[i].text[shown - 1] == '.' &&
            s_trace_text[i].text[shown - 2] == '.')
            shown -= 2;
        if (shown > 0 && strncmp(warning, s_trace_text[i].text, shown) == 0) {
            w = &s_trace_text[i];
            break;
        }
    }
    CHECK(w != NULL);
    if (w != NULL) {
        CHECK(w->role == (int)TEXT_LABEL);
        CHECK(w->role != (int)TEXT_EMPHASIS);
        CHECK(w->y + font_height_role(TEXT_LABEL) <=
              slab_top - 12.0f + 0.51f);
        CHECK(w->y + font_height_role(TEXT_LABEL) <= (float)(b.y + b.h));
        CHECK(w->x + font_width_role(TEXT_LABEL, w->text, TEXT_TRACK_NONE) <=
              (float)(b.x + b.w) + 0.51f);
    }
}

static void confirm_reset(UiConfirmKind kind, const char *title,
                          const char *context, const char *warning)
{
    UiConfirm *confirm = &s_state.confirm;

    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = kind;
    snprintf(confirm->title, sizeof(confirm->title), "%s", title);
    snprintf(confirm->context, sizeof(confirm->context), "%s", context);
    snprintf(confirm->warning, sizeof(confirm->warning), "%s", warning);
}

static void test_confirm(void)
{
    setup();
    memset(s_items, 0, sizeof(s_items));
    s_state.screen = UI_SCREEN_CONFIRM;
    UiConfirm *confirm = &s_state.confirm;

    /* Delete: the item rows, count, warning, and the two choice slabs. */
    confirm_reset(UI_CONFIRM_DELETE, "DELETE 3 ITEMS", "UX0:/DATA/",
                  "THIS CANNOT BE UNDONE.");
    confirm->items = s_items;
    confirm->item_count = 4;
    s_items[0].name = "SCREENSHOTS/";
    s_items[0].size_known = 0;
    s_items[1].name = "CONFIG.TXT";
    s_items[1].size = 1229;
    s_items[1].size_known = 1;
    s_items[2].name = "NOTES.TXT";
    s_items[2].size = 340;
    s_items[2].size_known = 1;
    s_items[3].name =
        "A VERY LONG FILE NAME THAT DOES NOT FIT IN THE CONFIRM COLUMN.TXT";
    s_items[3].size_known = 0;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_DELETE;
    confirm->choice_count = 2;
    confirm->choice_focus = 0;
    render();

    check_confirm_shell("DELETE 3 ITEMS");
    check_confirm_context_data("UX0:/DATA/");
    CHECK(trace_text_at_face("SCREENSHOTS/", 210.0f, 179.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("CONFIG.TXT", 210.0f, 207.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("NOTES.TXT", 210.0f, 235.5f, FONT_SYSTEM));
    CHECK(trace_text_right("DIR", 750.0f, 182.5f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at("4 ITEMS - 1.5 KB KNOWN", 210.0f, 321.0f));
    CHECK(trace_has_text_face("4 ITEMS - 1.5 KB KNOWN", FONT_STENCIL));
    CHECK(trace_text_at_color("THIS CANNOT BE UNDONE.", 210.0f, 333.0f,
                              C_YELLOW));
    {
        const TraceText *fit = trace_find_text_prefix("A VERY LONG FILE NAME");
        float size_w = font_width_role(TEXT_LABEL, "DIR", TEXT_TRACK_NONE);

        CHECK(fit != NULL);
        if (fit != NULL) {
            CHECK(strcmp(fit->text + strlen(fit->text) - 2, "..") == 0);
            CHECK(fit->x + font_width_role(TEXT_READING, fit->text,
                                           TEXT_TRACK_NONE) <=
                  750.0f - size_w - 12.0f + 0.51f);
        }
    }
    check_two_choices("CANCEL", "DELETE", 1);
    check_confirm_body_containment("THIS CANNOT BE UNDONE.");

    /* R8: a one-item count singularizes through fmt_count; the title keeps
     * its singular and `1 ITEMS` never draws. */
    confirm_reset(UI_CONFIRM_DELETE, "DELETE 1 ITEM", "UX0:/DATA/",
                  "THIS CANNOT BE UNDONE.");
    confirm->items = s_items;
    confirm->item_count = 1;
    s_items[0].name = "SCREENSHOTS/";
    s_items[0].size = 0;
    s_items[0].size_known = 0;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_DELETE;
    confirm->choice_count = 2;
    confirm->choice_focus = 0;
    render();
    CHECK(trace_text_at("1 ITEM", 210.0f, 321.0f));
    CHECK(!trace_has_text("1 ITEMS"));
    check_confirm_shell("DELETE 1 ITEM");

    /* A one-file delete with a known size keeps the singular in the count. */
    s_items[0].name = "A.TXT";
    s_items[0].size = 1024;
    s_items[0].size_known = 1;
    render();
    CHECK(trace_text_at("1 ITEM - 1.0 KB KNOWN", 210.0f, 321.0f));
    CHECK(!trace_has_text("1 ITEMS"));

    /* A three-item delete stays plural. */
    s_items[1].name = "B.TXT";
    s_items[1].size = 512;
    s_items[1].size_known = 1;
    s_items[2].name = "C.TXT";
    s_items[2].size = 512;
    s_items[2].size_known = 1;
    confirm->item_count = 3;
    render();
    CHECK(trace_text_at("3 ITEMS - 2.0 KB KNOWN", 210.0f, 321.0f));
    CHECK(!trace_has_text("1 ITEM"));

    /* Batch conflict: the three-choice slabs and the body copy. */
    confirm_reset(UI_CONFIRM_CONFLICT, "2 DESTINATIONS EXIST",
                  "UPLOADING 5 ITEMS",
                  "THE REPLACED FILES CANNOT BE RESTORED.");
    confirm->item_count = 5;
    confirm->existing_count = 2;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_SKIP;
    confirm->choices[2] = UI_CHOICE_OVERWRITE;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("2 DESTINATIONS EXIST");
    check_confirm_context_label("UPLOADING 5 ITEMS");
    CHECK(trace_text_at("2 OF 5 DESTINATIONS ALREADY EXIST.", 210.0f, 188.0f));
    CHECK(trace_text_at("SKIP KEEPS THE EXISTING FILES.", 210.0f, 212.0f));
    CHECK(trace_text_at("OVERWRITE REPLACES THEM.", 210.0f, 236.0f));
    CHECK(trace_text_at_color("THE REPLACED FILES CANNOT BE RESTORED.",
                              210.0f, 333.0f, C_YELLOW));
    check_three_choices("CANCEL", "SKIP EXISTING", "OVERWRITE ALL",
                        0xFF1A1514u, 0xFF1A1514u, C_YELLOW);

    /* R16/KTD6: the duplicate question keeps its context, warning, and list
     * together, with CANCEL focused first and SAVE DUPLICATES as the yellow
     * commit. */
    confirm_reset(UI_CONFIRM_DUPLICATE, "ITEMS ALREADY HERE", "ux0:data",
                  "SAVE DUPLICATES KEEPS THE ORIGINAL.");
    confirm->items = s_items;
    confirm->item_count = 2;
    s_items[0].name = "A.TXT";
    s_items[0].size = 3;
    s_items[0].size_known = 1;
    s_items[0].stays = 0;
    s_items[1].name = "B.TXT";
    s_items[1].size = 0;
    s_items[1].size_known = 0;
    s_items[1].stays = 1;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_SAVE_DUPLICATE;
    confirm->choice_count = 2;
    confirm->choice_focus = 0;
    render();
    check_confirm_shell("ITEMS ALREADY HERE");
    check_confirm_context_data("ux0:data");
    CHECK(trace_text_at_face("A.TXT", 210.0f, 179.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("B.TXT", 210.0f, 207.5f, FONT_SYSTEM));
    CHECK(trace_text_right("STAYS", 750.0f, 210.5f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at_color("SAVE DUPLICATES KEEPS THE ORIGINAL.", 210.0f,
                              333.0f, C_YELLOW));
    check_two_choices("CANCEL", "SAVE DUPLICATES", 1);

    /* R15: the move question names the roots and the walk's count, and its
     * warning is the one rule that keeps every source when anything is
     * missing. */
    confirm_reset(UI_CONFIRM_MOVE, "MOVE", "4 ENTRIES",
                  "IF ANY ENTRY IS SKIPPED OR UNVERIFIED, NO SOURCE IS DELETED.");
    confirm->items = s_items;
    confirm->item_count = 2;
    s_items[0].name = "SRC";
    s_items[0].size = 0;
    s_items[0].size_known = 0;
    s_items[0].stays = 0;
    s_items[1].name = "OTHER";
    s_items[1].size = 0;
    s_items[1].size_known = 0;
    s_items[1].stays = 0;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_MOVE;
    confirm->choice_count = 2;
    render();
    check_confirm_shell("MOVE");
    check_confirm_context_label("4 ENTRIES");
    CHECK(trace_text_at_face("SRC", 210.0f, 179.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("OTHER", 210.0f, 207.5f, FONT_SYSTEM));
    CHECK(trace_text_right("DIR", 750.0f, 182.5f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at("2 ITEMS", 210.0f, 321.0f));
    CHECK(trace_has_text_prefix_color("IF ANY ENTRY IS SKIPPED", C_YELLOW));
    check_two_choices("CANCEL", "MOVE", 1);
    check_confirm_body_containment(
        "IF ANY ENTRY IS SKIPPED OR UNVERIFIED, NO SOURCE IS DELETED.");

    confirm_reset(UI_CONFIRM_CANCEL_XFER, "CANCEL THE TRANSFER", "FILE.BIN",
                  "THE TRANSFERRED FILE IS REMOVED.");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_CANCEL;
    confirm->choice_count = 2;
    render();
    check_confirm_shell("CANCEL THE TRANSFER");
    check_confirm_context_data("FILE.BIN");
    CHECK(trace_text_at_face("FILE.BIN", 210.0f, 188.5f, FONT_SYSTEM));
    CHECK(trace_text_at("KEEP LEAVES IT RUNNING.", 210.0f, 212.0f));
    CHECK(trace_text_at_color("THE TRANSFERRED FILE IS REMOVED.", 210.0f,
                              333.0f, C_YELLOW));
    check_two_choices("KEEP DOWNLOADING", "CANCEL", 0);

    /* R3: the phase copy rides the same warning slot. */
    snprintf(confirm->warning, sizeof(confirm->warning),
             "THE COPIES STAY. NO SOURCE IS DELETED.");
    render();
    CHECK(trace_text_at_color("THE COPIES STAY. NO SOURCE IS DELETED.", 210.0f,
                              333.0f, C_YELLOW));

    confirm_reset(UI_CONFIRM_STOP_SERVER, "STOP THE SERVER", "1 CLIENT",
                  "THE PARTIAL FILE IS REMOVED.");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_STOP;
    confirm->choice_count = 2;
    render();
    check_confirm_shell("STOP THE SERVER");
    check_confirm_context_label("1 CLIENT");
    CHECK(trace_text_at_face("1 CLIENT", 210.0f, 188.0f, FONT_STENCIL));
    CHECK(trace_text_at("THE WRITE IS INTERRUPTED.", 210.0f, 212.0f));
    CHECK(trace_text_at("THE PARTIAL FILE IS REMOVED.", 210.0f, 236.0f));
    check_two_choices("KEEP RUNNING", "STOP SERVER", 1);

    /* The app's server-transfer context is a label plus the name: the label
       stays stencil and the name takes the reading face on both lines. */
    snprintf(confirm->context_label, sizeof(confirm->context_label),
             "DOWNLOAD");
    snprintf(confirm->context, sizeof(confirm->context), "FILE.BIN");
    render();
    {
        float label_x;
        float body_x;

        label_x = 210.0f +
                  font_width_role(TEXT_LABEL, "DOWNLOAD", TEXT_TRACK_NONE) +
                  8.0f;
        CHECK(trace_text_at_face("DOWNLOAD", 210.0f, 163.0f, FONT_STENCIL));
        CHECK(trace_text_at_face("FILE.BIN", label_x,
                                 177.0f - font_ascent_role(TEXT_READING),
                                 FONT_SYSTEM));

        body_x = 210.0f +
                 font_width_role(TEXT_TITLE, "DOWNLOAD", TEXT_TRACK_NONE) +
                 8.0f;
        CHECK(trace_text_at_face("DOWNLOAD", 210.0f, 188.0f, FONT_STENCIL));
        CHECK(trace_text_at_face("FILE.BIN", body_x,
                                 202.0f - font_ascent_role(TEXT_READING),
                                 FONT_SYSTEM));
    }

    confirm_reset(UI_CONFIRM_DISCARD, "DISCARD CHANGES", "HOME NAS", "");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_DISCARD;
    confirm->choice_count = 2;
    render();
    check_confirm_shell("DISCARD CHANGES");
    check_confirm_context_data("HOME NAS");
    CHECK(trace_text_at_color("UNSAVED CHANGES ARE LOST.", 210.0f, 188.0f,
                              C_YELLOW));
    check_two_choices("KEEP EDITING", "DISCARD", 1);

    confirm_reset(UI_CONFIRM_DELETE_SITE, "DELETE SITE", "",
                  "THIS CANNOT BE UNDONE.");
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_DELETE;
    confirm->choice_count = 2;
    render();
    check_confirm_shell("DELETE SITE");
    CHECK(trace_text_at("THE SITE IS REMOVED FROM THE BOOK.", 210.0f, 188.0f));
    check_two_choices("CANCEL", "DELETE", 1);

    /* R24: a package row's Cross reports the install refusal. The panel names
     * the file, offers one CLOSE, and states nothing else. The title is longer
     * than the bar, so it truncates and keeps its 3.0 step. */
    confirm_reset(UI_CONFIRM_INSTALL,
                  "INSTALLING APPLICATIONS IS NOT SUPPORTED",
                  "ux0:data/GAME.VPK", "");
    confirm->choices[0] = UI_CHOICE_CLOSE;
    confirm->choice_count = 1;
    confirm->choice_focus = 0;
    render();
    check_confirm_shell_chrome();
    {
        const TraceText *title = trace_find_text_prefix("INSTALLING");

        CHECK(title != NULL);
        if (title != NULL) {
            CHECK(strcmp(title->text + strlen(title->text) - 2, "..") == 0);
            CHECK(near(title->x, 202.0f));
            CHECK(near(title->y, 144.0f -
                                   font_ascent_role(TEXT_EMPHASIS)));
            CHECK(title->role == (int)TEXT_EMPHASIS);
            CHECK(title->face == FONT_STENCIL);
            CHECK(near(title->px, 3.0f));
            CHECK(title->x + font_width_role(TEXT_EMPHASIS, title->text,
                                             TEXT_TRACK_NONE) <= 758.51f);
        }
    }
    check_confirm_context_data("ux0:data/GAME.VPK");
    check_single_close();

    confirm_reset(UI_CONFIRM_PREVIEW_SIZE, "PREVIEW THIS FILE",
                  "GAME.ISO - 4.2 GB",
                  "LARGE FILES TAKE LONGER TO PREVIEW.");
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_PREVIEW;
    confirm->choice_count = 2;
    render();
    check_confirm_shell("PREVIEW THIS FILE");
    check_confirm_context_data("GAME.ISO - 4.2 GB");
    CHECK(trace_text_at_color("LARGE FILES TAKE LONGER TO PREVIEW.", 210.0f,
                              333.0f, C_YELLOW));
    check_two_choices("CANCEL", "PREVIEW", 1);

    confirm_reset(UI_CONFIRM_PATH_BUSY, "PATH IN USE", "",
                  "WAIT RESUMES WHEN THE OTHER OPERATION RELEASES IT.");
    confirm->choices[0] = UI_CHOICE_WAIT;
    confirm->choices[1] = UI_CHOICE_SKIP;
    confirm->choices[2] = UI_CHOICE_CANCEL;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("PATH IN USE");
    CHECK(trace_text_at("THE PATH IS HELD BY ANOTHER OPERATION.", 210.0f,
                        188.0f));
    CHECK(trace_text_at("WAIT RESUMES IT WHEN FREE.", 210.0f, 212.0f));
    CHECK(trace_text_at("SKIP DROPS THIS ITEM. CANCEL ENDS THE SET.", 210.0f,
                        236.0f));
    CHECK(trace_text_at_color(
        "WAIT RESUMES WHEN THE OTHER OPERATION RELEASES IT.", 210.0f, 333.0f,
        C_YELLOW));
    check_three_choices("WAIT", "SKIP EXISTING", "CANCEL", C_YELLOW,
                        0xFF1A1514u, 0xFF1A1514u);

    confirm_reset(UI_CONFIRM_CANCEL_LANES, "CANCEL WHICH TRANSFER",
                  "EMACS-29.4.TAR.XZ  +  GBS/TRACKS",
                  "CANCELLED TRANSFERS REMOVE THEIR FILES.");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_CANCEL_NETWORK;
    confirm->choices[2] = UI_CHOICE_CANCEL_LOCAL;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("CANCEL WHICH TRANSFER");
    check_confirm_context_data("EMACS-29.4.TAR.XZ  +  GBS/TRACKS");
    CHECK(trace_text_at("THE NETWORK TRANSFER AND THE LOCAL JOB BOTH RUN.",
                        210.0f, 188.0f));
    CHECK(trace_text_at("KEEP LEAVES BOTH RUNNING.", 210.0f, 212.0f));
    CHECK(trace_text_at_color("CANCELLED TRANSFERS REMOVE THEIR FILES.",
                              210.0f, 333.0f, C_YELLOW));
    check_three_choices("KEEP", "CANCEL NETWORK", "CANCEL LOCAL", C_YELLOW,
                        0xFF1A1514u, 0xFF1A1514u);

    /* A long title truncates in the title bar and a long context value
     * truncates inside the body's 540 px column. */
    confirm_reset(UI_CONFIRM_DELETE,
                  "DELETE EVERY SELECTED ITEM ON EVERY MOUNTED VOLUME",
                  "UX0:DATA/A VERY LONG FOLDER NAME THAT MUST TRUNCATE INSIDE "
                  "THE BODY/BACKUP/SET/",
                  "THIS CANNOT BE UNDONE.");
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_DELETE;
    confirm->choice_count = 2;
    render();
    check_confirm_shell_chrome();
    {
        const TraceText *title = trace_find_text_prefix("DELETE EVERY");
        const TraceText *context = trace_find_text_prefix("UX0:DATA/A VERY");

        CHECK(title != NULL);
        if (title != NULL) {
            CHECK(strcmp(title->text + strlen(title->text) - 2, "..") == 0);
            CHECK(near(title->x, 202.0f));
            CHECK(near(title->y, 144.0f -
                                   font_ascent_role(TEXT_EMPHASIS)));
            CHECK(title->role == (int)TEXT_EMPHASIS);
            CHECK(near(title->px, 3.0f));
            CHECK(title->x + font_width_role(TEXT_EMPHASIS, title->text,
                                             TEXT_TRACK_NONE) <= 758.51f);
        }
        CHECK(context != NULL);
        if (context != NULL) {
            int context_lines = 0;

            CHECK(strcmp(context->text + strlen(context->text) - 2, "..") ==
                  0);
            CHECK(near(context->x, 210.0f));
            CHECK(near(context->y, 177.0f -
                                   font_ascent_role(TEXT_READING)));
            CHECK(context->role == (int)TEXT_READING);
            CHECK(context->x + font_width_role(TEXT_READING, context->text,
                                               TEXT_TRACK_NONE) <= 750.51f);
            /* AE4: a context wider than one line occupies at most two and its
             * baseline stays above the 28 px item list that starts at +24. */
            for (int i = 0; i < s_trace_text_count; ++i) {
                if (strncmp(s_trace_text[i].text, "UX0:DATA/A VERY", 15) == 0)
                    context_lines++;
            }
            CHECK(context_lines <= 2);
            CHECK(context->y + font_ascent_role(TEXT_READING) <= 179.0f + 0.51f);
        }
    }

    /* A long label plus a long value still fits the body column: the label
     * stays whole and the value takes the remaining run. */
    snprintf(confirm->context_label, sizeof(confirm->context_label),
             "DOWNLOADING ALL");
    snprintf(confirm->context, sizeof(confirm->context),
             "UX0:DATA/A VERY LONG FOLDER NAME THAT MUST TRUNCATE INSIDE THE "
             "BODY/BACKUP/SET/");
    render();
    {
        const TraceText *context = trace_find_text_prefix("UX0:DATA/A VERY");
        float label_w = font_width_role(TEXT_LABEL, "DOWNLOADING ALL",
                                        TEXT_TRACK_NONE);
        float value_x = 210.0f + label_w + 8.0f;

        CHECK(trace_text_at_face("DOWNLOADING ALL", 210.0f, 163.0f,
                                 FONT_STENCIL));
        CHECK(context != NULL);
        if (context != NULL) {
            CHECK(strcmp(context->text + strlen(context->text) - 2, "..") ==
                  0);
            CHECK(near(context->x, value_x));
            CHECK(context->x + font_width_role(TEXT_READING, context->text,
                                               TEXT_TRACK_NONE) <= 750.51f);
        }
    }
}

/* Every traced primitive of a direct shell draw must stay inside the card's
 * safe area. Lines store their second endpoint in w/h, not a size. */
static int trace_inside(float x, float y, float w, float h)
{
    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;
        float x0;
        float y0;
        float x1;
        float y1;

        if (!preview_trace_get(i, &t))
            continue;
        x0 = t.x;
        y0 = t.y;
        if (t.kind == PREVIEW_TRACE_RECT) {
            x1 = t.x + t.w;
            y1 = t.y + t.h;
        } else {
            x1 = t.w;
            y1 = t.h;
        }
        if (x0 > x1) {
            float swap = x0;
            x0 = x1;
            x1 = swap;
        }
        if (y0 > y1) {
            float swap = y0;
            y0 = y1;
            y1 = swap;
        }
        if (x0 < x - 0.51f || y0 < y - 0.51f || x1 > x + w + 0.51f ||
            y1 > y + h + 0.51f)
            return 0;
    }
    return 1;
}

static void test_card_shell(void)
{
    unsigned n = 0;
    const LayoutRect *r;
    LayoutRect frame;
    LayoutRect layout_body;
    Rect safe;
    Rect body;
    uint32_t shadow_color;
    uint32_t outline;
    float title_top;
    float label_w;
    float key_x;
    float title_max;
    const TraceText *title;

    r = layout_regions(LAYOUT_PREVIEW, &n);
    CHECK(r != NULL && n == 1);
    if (r == NULL || n < 1)
        return;

    safe.x = (float)r[0].x;
    safe.y = (float)r[0].y;
    safe.w = (float)r[0].w;
    safe.h = (float)r[0].h;
    frame = layout_card_frame(r[0]);
    shadow_color = (CARD_SHADOW_COLOR & 0x00FFFFFFu) |
                   ((uint32_t)(CARD_SHADOW_ALPHA * 255.0f + 0.5f) << 24);

    trace_reset();
    body = ui_card_draw(safe, "PREVIEW", TEXT_TITLE, "O", "CLOSE");

    CHECK(trace_has_rect((float)frame.x + CARD_SHADOW_DX,
                         (float)frame.y + CARD_SHADOW_DY, (float)frame.w,
                         (float)frame.h, shadow_color));
    CHECK(trace_has_rect((float)frame.x, (float)frame.y, (float)frame.w,
                         (float)frame.h, C_PANEL));
    outline = draw_dim(C_CYAN, 0.45f);
    CHECK(trace_has_line((float)frame.x, (float)frame.y,
                         (float)frame.x + (float)frame.w - 14.0f,
                         (float)frame.y, outline));
    CHECK(trace_has_line((float)frame.x + (float)frame.w - 14.0f,
                         (float)frame.y, (float)frame.x + (float)frame.w,
                         (float)frame.y + 14.0f, outline));
    CHECK(trace_has_line((float)frame.x + (float)frame.w,
                         (float)frame.y + 14.0f,
                         (float)frame.x + (float)frame.w,
                         (float)frame.y + (float)frame.h, outline));
    CHECK(trace_has_line((float)frame.x + (float)frame.w,
                         (float)frame.y + (float)frame.h, (float)frame.x,
                         (float)frame.y + (float)frame.h, outline));
    CHECK(trace_has_line((float)frame.x, (float)frame.y + (float)frame.h,
                         (float)frame.x, (float)frame.y, outline));
    CHECK(trace_has_rect((float)frame.x + 1.0f, (float)frame.y + 1.0f,
                         (float)frame.w - 1.0f - 14.0f,
                         (float)LAYOUT_CARD_TITLE_H - 1.0f, C_HAIR));
    /* R10: the bar's 4 px leading accent edge. */
    CHECK(trace_has_rect((float)frame.x + 1.0f, (float)frame.y + 1.0f,
                         4.0f, (float)LAYOUT_CARD_TITLE_H - 1.0f,
                         C_YELLOW));
    CHECK(trace_has_rect((float)frame.x + (float)LAYOUT_CARD_BODY_INSET,
                         (float)frame.y + (float)LAYOUT_CARD_TITLE_H,
                         (float)frame.w -
                             2.0f * (float)LAYOUT_CARD_BODY_INSET,
                         1.0f, C_RULE));

    title_top = (float)frame.y + (float)LAYOUT_CARD_TITLE_BASELINE -
                font_ascent_role(TEXT_TITLE);
    /* The title baseline sits inside the bar, above its hairline. */
    CHECK(title_top >= (float)frame.y);
    CHECK(title_top + font_height_role(TEXT_TITLE) <=
          (float)frame.y + (float)LAYOUT_CARD_TITLE_H);
    CHECK(trace_text_at_role("PREVIEW",
                             (float)frame.x + (float)LAYOUT_CARD_BODY_INSET,
                             title_top, TEXT_TITLE));
    CHECK(trace_text_at_color("PREVIEW",
                              (float)frame.x + (float)LAYOUT_CARD_BODY_INSET,
                              title_top, C_YELLOW));
    CHECK(trace_has_text_face_px("PREVIEW", FONT_STENCIL, 2.0f));

    label_w = font_width_role(TEXT_SMALL, "CLOSE", TEXT_TRACK_NONE);
    key_x = (float)frame.x + (float)frame.w -
            (float)LAYOUT_CARD_BODY_INSET - UI_KEYCAP_LABEL_X - label_w;
    CHECK(trace_has_rect(key_x,
                         (float)frame.y + (float)LAYOUT_CARD_KEYCAP_Y,
                         UI_KEYCAP_SIZE, UI_KEYCAP_SIZE, C_HAIR));
    CHECK(trace_has_rect(key_x + 1.0f,
                         (float)frame.y + (float)LAYOUT_CARD_KEYCAP_Y + 1.0f,
                         UI_KEYCAP_SIZE - 2.0f, UI_KEYCAP_SIZE - 2.0f,
                         C_FIELD));
    CHECK(trace_text_at_color("CLOSE", key_x + UI_KEYCAP_LABEL_X,
                              (float)frame.y +
                                  (float)LAYOUT_CARD_KEYCAP_Y + 2.0f,
                              C_DIM));
    CHECK(trace_has_text_role("CLOSE", TEXT_SMALL));
    CHECK(trace_has_text_role("O", TEXT_SMALL));
    CHECK(key_x >= (float)frame.x + (float)LAYOUT_CARD_BODY_INSET);
    CHECK(key_x + UI_KEYCAP_LABEL_X + label_w <=
          (float)frame.x + (float)frame.w -
              (float)LAYOUT_CARD_BODY_INSET + 0.51f);

    layout_body = layout_card_body(r[0]);
    CHECK(body.x == (float)layout_body.x);
    CHECK(body.y == (float)layout_body.y);
    CHECK(body.w == (float)layout_body.w);
    CHECK(body.h == (float)layout_body.h);
    CHECK(trace_inside(safe.x, safe.y, safe.w, safe.h));

    /* A title that cannot fit truncates before the keycap and never crosses
     * the frame. */
    trace_reset();
    ui_card_draw(safe,
                 "A VERY LONG PREVIEW TITLE THAT CANNOT FIT BESIDE THE CLOSE "
                 "KEYCAP",
                 TEXT_TITLE, "O", "CLOSE");
    title = trace_find_text_prefix("A VERY LONG PREVIEW");
    CHECK(title != NULL);
    if (title != NULL) {
        CHECK(strlen(title->text) >= 2);
        CHECK(strcmp(title->text + strlen(title->text) - 2, "..") == 0);
        CHECK(near(title->x,
                   (float)frame.x + (float)LAYOUT_CARD_BODY_INSET));
        title_max = key_x - (float)LAYOUT_CARD_TITLE_GAP -
                    ((float)frame.x + (float)LAYOUT_CARD_BODY_INSET);
        CHECK(font_width_role(TEXT_TITLE, title->text, TEXT_TRACK_TITLE) <=
              title_max + 0.51f);
    }
    CHECK(trace_inside(safe.x, safe.y, safe.w, safe.h));

    /* A keycap label that cannot fit truncates at the title bar's right edge. */
    trace_reset();
    ui_card_draw(safe, "PREVIEW", TEXT_TITLE, "O",
                 "A VERY LONG KEYCAP LABEL THAT CANNOT FIT IN THE TITLE BAR "
                 "AND MUST BE TRUNCATED BEFORE THE FRAME EDGE");
    title = trace_find_text_prefix("A VERY LONG KEYCAP LABEL");
    CHECK(title != NULL);
    if (title != NULL) {
        CHECK(strcmp(title->text + strlen(title->text) - 2, "..") == 0);
        CHECK(title->x + font_width_role(TEXT_SMALL, title->text,
                                         TEXT_TRACK_NONE) <=
              (float)frame.x + (float)frame.w -
                  (float)LAYOUT_CARD_BODY_INSET + 0.51f);
    }

    /* The confirm rect draws the same shell at EMPHASIS 3.0 with no keycap. */
    r = layout_regions(LAYOUT_CONFIRM, &n);
    CHECK(r != NULL && n == 1);
    if (r == NULL || n < 1)
        return;

    safe.x = (float)r[0].x;
    safe.y = (float)r[0].y;
    safe.w = (float)r[0].w;
    safe.h = (float)r[0].h;
    frame = layout_card_frame(r[0]);

    trace_reset();
    body = ui_card_draw(safe, "DELETE 3 ITEMS", TEXT_EMPHASIS, NULL, NULL);

    CHECK(trace_has_rect((float)frame.x + CARD_SHADOW_DX,
                         (float)frame.y + CARD_SHADOW_DY, (float)frame.w,
                         (float)frame.h, shadow_color));
    CHECK(trace_has_rect((float)frame.x, (float)frame.y, (float)frame.w,
                         (float)frame.h, C_PANEL));
    outline = draw_dim(C_CYAN, 0.45f);
    CHECK(trace_has_line((float)frame.x, (float)frame.y,
                         (float)frame.x + (float)frame.w - 14.0f,
                         (float)frame.y, outline));
    CHECK(trace_has_line((float)frame.x + (float)frame.w - 14.0f,
                         (float)frame.y, (float)frame.x + (float)frame.w,
                         (float)frame.y + 14.0f, outline));
    CHECK(trace_has_line((float)frame.x + (float)frame.w,
                         (float)frame.y + 14.0f,
                         (float)frame.x + (float)frame.w,
                         (float)frame.y + (float)frame.h, outline));
    CHECK(trace_has_line((float)frame.x + (float)frame.w,
                         (float)frame.y + (float)frame.h, (float)frame.x,
                         (float)frame.y + (float)frame.h, outline));
    CHECK(trace_has_line((float)frame.x, (float)frame.y + (float)frame.h,
                         (float)frame.x, (float)frame.y, outline));
    CHECK(trace_has_rect((float)frame.x + 1.0f, (float)frame.y + 1.0f,
                         (float)frame.w - 1.0f - 14.0f,
                         (float)LAYOUT_CARD_TITLE_H - 1.0f, C_HAIR));
    /* R10: the bar's 4 px leading accent edge. */
    CHECK(trace_has_rect((float)frame.x + 1.0f, (float)frame.y + 1.0f,
                         4.0f, (float)LAYOUT_CARD_TITLE_H - 1.0f,
                         C_YELLOW));
    title_top = (float)frame.y + (float)LAYOUT_CARD_TITLE_BASELINE -
                font_ascent_role(TEXT_EMPHASIS);
    CHECK(trace_text_at_role("DELETE 3 ITEMS",
                             (float)frame.x + (float)LAYOUT_CARD_BODY_INSET,
                             title_top, TEXT_EMPHASIS));
    CHECK(trace_text_at_color("DELETE 3 ITEMS",
                              (float)frame.x +
                                  (float)LAYOUT_CARD_BODY_INSET,
                              title_top, C_YELLOW));
    CHECK(trace_has_text_face_px("DELETE 3 ITEMS", FONT_STENCIL, 3.0f));
    CHECK(!trace_has_text("CLOSE"));
    layout_body = layout_card_body(r[0]);
    CHECK(body.x == (float)layout_body.x);
    CHECK(body.y == (float)layout_body.y);
    CHECK(body.w == (float)layout_body.w);
    CHECK(body.h == (float)layout_body.h);
    CHECK(trace_inside(safe.x, safe.y, safe.w, safe.h));

    /* The password title shares the preview's TITLE 2.0 step. */
    trace_reset();
    ui_card_draw(safe, "PASSWORD", TEXT_TITLE, NULL, NULL);
    CHECK(trace_has_text_face_px("PASSWORD", FONT_STENCIL, 2.0f));
    CHECK(trace_text_at_color(
        "PASSWORD", (float)frame.x + (float)LAYOUT_CARD_BODY_INSET,
        (float)frame.y + (float)LAYOUT_CARD_TITLE_BASELINE -
            font_ascent_role(TEXT_TITLE),
        C_YELLOW));
    CHECK(!trace_has_text("CLOSE"));
}

/* U11/R25-R37: the one-field read card at its settled rect, one masked value,
 * the four footer words, and a preview behind it. */
static void test_password_card(void)
{
    unsigned n = 0;
    const LayoutRect *r;
    LayoutRect frame;
    LayoutRect body_l;
    Rect body;
    float field_y;
    float value_x;

    r = layout_regions(LAYOUT_PASSWORD, &n);
    CHECK(r != NULL && n == 1);
    CHECK(strcmp(layout_surface_name(LAYOUT_PASSWORD), "PASSWORD") == 0);
    if (r == NULL || n < 1)
        return;
    CHECK(r[0].x == 180 && r[0].y == 122 && r[0].w == 600 && r[0].h == 300);
    frame = layout_card_frame(r[0]);
    body_l = layout_card_body(r[0]);
    body.x = (float)body_l.x;
    body.y = (float)body_l.y;
    body.w = (float)body_l.w;
    body.h = (float)body_l.h;
    field_y = body.y + 56.0f;

    setup();
    s_state.screen = UI_SCREEN_PASSWORD;
    s_state.return_screen = UI_SCREEN_WORKSPACE;
    s_state.password.origin = UI_PASSWORD_ORIGIN_EXTRACT;
    s_state.password.token = 5;
    s_state.password.wrong = 0;
    snprintf(s_state.password.archive, sizeof(s_state.password.archive),
             "ZIPCRYPTO.ZIP");
    snprintf(s_state.password.path, sizeof(s_state.password.path),
             "ux0:data/zipcrypto.zip");
    snprintf(s_state.password.value, sizeof(s_state.password.value),
             "vitaftpshell");
    s_state.password.len = strlen("vitaftpshell");
    s_state.password.error_kind = UI_PASSWORD_ERROR_REQUIRED;
    snprintf(s_state.password.error, sizeof(s_state.password.error),
             "PASSWORD REQUIRED");
    render();

    CHECK(trace_has_rect((float)frame.x + CARD_SHADOW_DX,
                         (float)frame.y + CARD_SHADOW_DY, (float)frame.w,
                         (float)frame.h,
                         (CARD_SHADOW_COLOR & 0x00FFFFFFu) |
                             ((uint32_t)(CARD_SHADOW_ALPHA * 255.0f + 0.5f)
                              << 24)));
    CHECK(trace_has_rect((float)frame.x, (float)frame.y, (float)frame.w,
                         (float)frame.h, C_PANEL));

    /* Title: PASSWORD on stencil TITLE 2.0, Circle CANCEL at the right. */
    CHECK(trace_text_at_role("PASSWORD", (float)frame.x + 14.0f,
                             (float)frame.y + 24.0f -
                                 font_ascent_role(TEXT_TITLE),
                             TEXT_TITLE));
    CHECK(trace_text_at_color("PASSWORD", (float)frame.x + 14.0f,
                              (float)frame.y + 24.0f -
                                  font_ascent_role(TEXT_TITLE),
                              C_YELLOW));
    CHECK(trace_has_text_face_px("PASSWORD", FONT_STENCIL, 2.0f));
    CHECK(trace_text_right("CANCEL", (float)frame.x + (float)frame.w - 14.0f,
                           (float)frame.y + (float)LAYOUT_CARD_KEYCAP_Y + 2.0f,
                           TEXT_SMALL, C_DIM));
    CHECK(trace_has_text_role("O", TEXT_SMALL));

    /* Band: a stencil context label and the archive name on PVF 18. */
    CHECK(trace_text_at_role("ARCHIVE", body.x, body.y + 4.0f, TEXT_TITLE));
    CHECK(trace_text_at_role("ZIPCRYPTO.ZIP", body.x,
                             body.y + 36.5f -
                                 font_ascent_role(TEXT_READING),
                             TEXT_READING));
    CHECK(trace_has_rect(body.x, body.y + 43.0f, body.w, 1.0f, C_RULE));

    /* One focused field: label column, ten-dot value right-aligned. */
    CHECK(trace_has_rect(body.x, field_y, body.w, 34.0f,
                         (uint32_t)(0.06f * 255.0f + 0.5f) << 24 |
                             0x00FFFFFFu));
    CHECK(trace_has_rect(body.x, field_y, 2.0f, 34.0f, C_WHITE));
    CHECK(trace_text_at_role("PASSWORD", body.x + 14.0f, field_y + 9.0f,
                             TEXT_TITLE));
    value_x = body.x + body.w - 14.0f;
    CHECK(trace_text_right("..........", value_x, field_y + 10.0f,
                           TEXT_READING, C_WHITE));
    CHECK(trace_count_text_color("..........", C_WHITE) == 1);
    CHECK(!trace_has_text("vitaftpshell"));

    /* Footer: the required word in yellow, then the type hint. */
    CHECK(trace_text_at_role("PASSWORD REQUIRED", body.x, body.y + 148.0f,
                             TEXT_LABEL));
    CHECK(trace_text_at_color("PASSWORD REQUIRED", body.x, body.y + 148.0f,
                              C_YELLOW));
    CHECK(trace_text_at_role("X  TYPE PASSWORD", body.x, body.y + 182.0f,
                             TEXT_SMALL));

    /* An empty field says NOT SET and draws no mask. */
    s_state.password.value[0] = '\0';
    s_state.password.len = 0;
    render();
    CHECK(trace_text_right("NOT SET", value_x, field_y + 10.0f, TEXT_TITLE,
                           C_DIM));
    CHECK(!trace_has_text(".........."));

    /* The wrong and too-long footers are red; the IME notice too. */
    s_state.password.len = 3;
    snprintf(s_state.password.value, sizeof(s_state.password.value), "bad");
    s_state.password.error_kind = UI_PASSWORD_ERROR_WRONG;
    snprintf(s_state.password.error, sizeof(s_state.password.error),
             "WRONG PASSWORD");
    render();
    CHECK(trace_text_at_color("WRONG PASSWORD", body.x, body.y + 148.0f,
                              C_RED));

    s_state.password.error_kind = UI_PASSWORD_ERROR_TOO_LONG;
    snprintf(s_state.password.error, sizeof(s_state.password.error),
             "PASSWORD TOO LONG");
    render();
    CHECK(trace_text_at_color("PASSWORD TOO LONG", body.x,
                              body.y + 148.0f, C_RED));

    s_state.password.error_kind = UI_PASSWORD_ERROR_IME_UNAVAILABLE;
    snprintf(s_state.password.error, sizeof(s_state.password.error),
             "TEXT ENTRY UNAVAILABLE");
    s_state.text.unavailable = 1;
    render();
    CHECK(trace_text_at_color("TEXT ENTRY UNAVAILABLE", body.x,
                              body.y + 148.0f, C_RED));
    /* The card footer owns the notice; no second dimmed panel is drawn. */
    CHECK(!trace_has_text("FIELD UNCHANGED"));
    CHECK(!trace_has_text("CIRCLE TO RETURN"));

    /* A preview origin keeps the card behind the prompt. */
    s_state.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    s_state.preview.pane = UI_PANE_LOCAL;
    snprintf(s_state.preview.name, sizeof(s_state.preview.name), "GAME.VPK");
    snprintf(s_state.preview.path, sizeof(s_state.preview.path),
             "ux0:data/GAME.VPK");
    snprintf(s_state.preview.folder, sizeof(s_state.preview.folder),
             "ux0:data");
    s_state.password.origin = UI_PASSWORD_ORIGIN_PREVIEW;
    s_state.password.remote = 0;
    s_state.text.unavailable = 0;
    s_state.password.error_kind = UI_PASSWORD_ERROR_REQUIRED;
    snprintf(s_state.password.error, sizeof(s_state.password.error),
             "PASSWORD REQUIRED");
    render();
    CHECK(trace_has_text("PREVIEW"));
    CHECK(trace_has_text("PASSWORD"));
    CHECK(trace_text_at_role("PASSWORD", (float)frame.x + 14.0f,
                             (float)frame.y + 24.0f -
                                 font_ascent_role(TEXT_TITLE),
                             TEXT_TITLE));
}

static void test_textentry(void)
{
    setup();
    s_state.screen = UI_SCREEN_SITE_EDITOR;
    s_state.text.unavailable = 1;
    render();
    CHECK(trace_text_at("TEXT ENTRY UNAVAILABLE", 210.0f, 200.0f));
    CHECK(trace_text_at("FIELD UNCHANGED", 210.0f, 240.0f));
    CHECK(trace_text_at("CIRCLE TO RETURN", 210.0f, 330.0f));
}

/* --- Preview card (U7) ---------------------------------------------------- */

static UiPreviewEntry s_pv_entries[8];
static char s_pv_text[4096];
static unsigned char s_pv_hex[64];
static unsigned char s_pv_rgba[4 * 4 * 4];

/*
 * The legend is the only run of TEXT_SMALL at the legend line. Keycap glyphs
 * are single characters; every label and the scroll hint are runs of their
 * own, so counting them catches a keycap that does not act in the state.
 */
static int legend_run_count(void)
{
    int n = 0;
    for (int i = 0; i < s_trace_text_count; ++i) {
        if (s_trace_text[i].role != (int)TEXT_SMALL ||
            !near(s_trace_text[i].y, 512.0f))
            continue;
        if (strcmp(s_trace_text[i].text, "X") == 0 ||
            strcmp(s_trace_text[i].text, "O") == 0 ||
            strcmp(s_trace_text[i].text, "STICK") == 0)
            continue;
        n++;
    }
    return n;
}

static int legend_label_at(const char *label, float x)
{
    for (int i = 0; i < s_trace_text_count; ++i) {
        if (strcmp(s_trace_text[i].text, label) == 0 &&
            near(s_trace_text[i].x, x) && near(s_trace_text[i].y, 512.0f) &&
            s_trace_text[i].role == (int)TEXT_SMALL &&
            s_trace_text[i].color == C_DIM)
            return 1;
    }
    return 0;
}

static int keycap_glyph_at(const char *glyph, float x)
{
    float plate = ui_keycap_plate_width(glyph);
    float gw = font_width_role(TEXT_SMALL, glyph, TEXT_TRACK_NONE);

    return trace_text_at_color(glyph, x + (plate - gw) * 0.5f, 512.0f,
                               C_WHITE);
}

static float legend_key(const char *glyph, const char *label, float x)
{
    float plate = ui_keycap_plate_width(glyph);

    CHECK(keycap_glyph_at(glyph, x));
    CHECK(legend_label_at(label, x + plate + UI_KEYCAP_LABEL_GAP));
    return x + plate + UI_KEYCAP_LABEL_GAP +
           font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) + 18.0f;
}

/* R2: the Square keycap draws the mark rect, not a glyph string, so the
 * legend helper checks the rect and the label run. */
static float legend_square_key(const char *label, float x)
{
    CHECK(trace_has_rect(x + 5.0f, (float)LAYOUT_LEGEND_Y + 5.0f, 8.0f, 8.0f,
                         C_WHITE));
    CHECK(legend_label_at(label, x + 22.0f));
    return x + 22.0f + font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) +
           18.0f;
}

/* R17/R20: every legend label sits beside a keycap plate, so a state can
 * never leave an orphaned word in the legend. */
static int legend_label_is_keyed(const TraceText *t)
{
    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace p;

        if (!preview_trace_get(i, &p))
            continue;
        if (p.kind != PREVIEW_TRACE_RECT || p.color != C_HAIR)
            continue;
        if (!near(p.y, (float)LAYOUT_LEGEND_Y) ||
            !near(p.h, UI_KEYCAP_SIZE))
            continue;
        if (near(t->x, p.x + p.w + UI_KEYCAP_LABEL_GAP))
            return 1;
    }
    return 0;
}

static int legend_labels_all_keyed(void)
{
    for (int i = 0; i < s_trace_text_count; ++i) {
        if (s_trace_text[i].role != (int)TEXT_SMALL ||
            s_trace_text[i].color != C_DIM ||
            !near(s_trace_text[i].y, 512.0f))
            continue;
        if (!legend_label_is_keyed(&s_trace_text[i]))
            return 0;
    }
    return 1;
}

static void legend_expect_full(const char *key1, const char *label1,
                               const char *key2, const char *label2,
                               int extract, int edit, int scroll)
{
    float x = (float)LAYOUT_MARGIN;
    int runs = 0;

    CHECK(legend_labels_all_keyed());

    if (label1 != NULL) {
        x = legend_key(key1, label1, x);
        runs++;
    }
    if (label2 != NULL) {
        x = legend_key(key2, label2, x);
        runs++;
    }
    if (extract) {
        x = legend_square_key("EXTRACT", x);
        runs++;
    }
    /* R2: a text preview's third key is the editor. */
    if (edit) {
        x = legend_square_key("EDIT", x);
        runs++;
    }
    if (scroll) {
        x = legend_key("STICK", "SCROLL", x);
        runs++;
    }
    CHECK(legend_run_count() == runs);
}

static void legend_expect(const char *key1, const char *label1,
                          const char *key2, const char *label2, int scroll)
{
    legend_expect_full(key1, label1, key2, label2, 0, 0, scroll);
}

static void legend_expect_edit(const char *key1, const char *label1, int scroll)
{
    legend_expect_full(key1, label1, NULL, NULL, 0, 1, scroll);
}

static Rect preview_body_rect(void)
{
    unsigned n = 0;
    const LayoutRect *r = layout_regions(LAYOUT_PREVIEW, &n);
    LayoutRect b = {0, 0, 0, 0};
    Rect out;

    if (r != NULL && n > 0)
        b = layout_card_body(r[0]);
    out.x = (float)b.x;
    out.y = (float)b.y;
    out.w = (float)b.w;
    out.h = (float)b.h;
    return out;
}

/* R37: every card state carries exactly one Circle cue, in the title bar. */
static void preview_title_expect(const char *label)
{
    unsigned n = 0;
    const LayoutRect *r = layout_regions(LAYOUT_PREVIEW, &n);
    LayoutRect frame;
    float left;
    float right;
    float key_x;
    float glyph_w;
    uint32_t label_color;

    CHECK(r != NULL && n == 1);
    if (r == NULL || n < 1 || label == NULL)
        return;
    frame = layout_card_frame(r[0]);
    left = (float)frame.x + (float)LAYOUT_CARD_BODY_INSET;
    right = (float)(frame.x + frame.w) - (float)LAYOUT_CARD_BODY_INSET;
    /* R8: only CLOSE is red; CANCEL and BACK keep the dim keycap label. */
    label_color = strcmp(label, "CLOSE") == 0 ? C_RED : C_DIM;

    CHECK(trace_text_at_role("PREVIEW", left,
                             (float)frame.y +
                                 (float)LAYOUT_CARD_TITLE_BASELINE -
                                 font_ascent_role(TEXT_TITLE),
                             TEXT_TITLE));
    CHECK(trace_text_at_color("PREVIEW", left,
                              (float)frame.y +
                                  (float)LAYOUT_CARD_TITLE_BASELINE -
                                  font_ascent_role(TEXT_TITLE),
                              C_YELLOW));
    CHECK(trace_has_text_face_px("PREVIEW", FONT_STENCIL, 2.0f));

    key_x = right - UI_KEYCAP_LABEL_X -
            font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE);
    glyph_w = font_width_role(TEXT_SMALL, "O", TEXT_TRACK_NONE);
    CHECK(trace_text_at_color("O",
                              key_x + (UI_KEYCAP_SIZE - glyph_w) * 0.5f,
                              (float)frame.y +
                                  (float)LAYOUT_CARD_KEYCAP_Y + 2.0f,
                              C_WHITE));
    CHECK(trace_text_at_color(label, key_x + UI_KEYCAP_LABEL_X,
                              (float)frame.y +
                                  (float)LAYOUT_CARD_KEYCAP_Y + 2.0f,
                              label_color));
    /* The legend no longer repeats it: exactly one Circle cue per state. */
    CHECK(trace_count_text_color("O", C_WHITE) == 1);
}

static void preview_band(UiPreviewState preview_state, const char *name,
                         UiRowType type, uint64_t size, int size_known)
{
    UiPreview *p = &s_state.preview;
    memset(p, 0, sizeof(*p));
    p->state = preview_state;
    p->pane = UI_PANE_LOCAL;
    p->type = (uint8_t)type;
    p->size = size;
    p->size_known = size_known;
    snprintf(p->name, sizeof(p->name), "%s", name);
    snprintf(p->folder, sizeof(p->folder), "ux0:data/PHOTOS");
    snprintf(p->path, sizeof(p->path), "ux0:data/PHOTOS/%s", name);
}

static void preview_text_payload(const char *text)
{
    UiPreviewPayload payload;
    size_t n = strlen(text);

    if (n >= sizeof(s_pv_text))
        n = sizeof(s_pv_text) - 1;
    memcpy(s_pv_text, text, n);
    s_pv_text[n] = '\0';
    memset(&payload, 0, sizeof(payload));
    payload.data = (const unsigned char *)s_pv_text;
    payload.len = n;
    payload.is_text = 1;
    payload.scrolling = 1;
    ui_state_set_preview_payload(&s_state, &payload);
}

static void preview_hex_payload(const char *text)
{
    UiPreviewPayload payload;
    size_t n = strlen(text);

    if (n > sizeof(s_pv_hex))
        n = sizeof(s_pv_hex);
    memcpy(s_pv_hex, text, n);
    memset(&payload, 0, sizeof(payload));
    payload.data = s_pv_hex;
    payload.len = n;
    payload.scrolling = 1;
    ui_state_set_preview_payload(&s_state, &payload);
}

/* An archive entry's own body still carries the listing, so the breadcrumb
 * and the entry cursor keep their names while the content draws. */
static void preview_entry_text_payload(const char *text, int count, int total)
{
    UiPreviewPayload payload;
    size_t n = strlen(text);

    if (n >= sizeof(s_pv_text))
        n = sizeof(s_pv_text) - 1;
    memcpy(s_pv_text, text, n);
    s_pv_text[n] = '\0';
    memset(&payload, 0, sizeof(payload));
    payload.data = (const unsigned char *)s_pv_text;
    payload.len = n;
    payload.is_text = 1;
    payload.scrolling = 1;
    payload.entries = s_pv_entries;
    payload.entry_count = count;
    payload.entry_total = total;
    ui_state_set_preview_payload(&s_state, &payload);
    s_state.preview.entry_count = count;
}

static void preview_entry(int i, const char *name, int is_dir, uint64_t size,
                          int size_known)
{
    UiPreviewEntry *entry = &s_pv_entries[i];

    memset(entry, 0, sizeof(*entry));
    snprintf(entry->name, sizeof(entry->name), "%s", name);
    entry->is_dir = is_dir;
    entry->size = size;
    entry->size_known = size_known;
}

static void preview_entries_payload(int count, int total)
{
    UiPreviewPayload payload;

    memset(&payload, 0, sizeof(payload));
    payload.entries = s_pv_entries;
    payload.entry_count = count;
    payload.entry_total = total;
    ui_state_set_preview_payload(&s_state, &payload);
    s_state.preview.entry_count = count;
}

static int trace_count_texture_rect(void)
{
    int n = 0;
    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;
        if (!preview_trace_get(i, &t))
            continue;
        if (t.kind == PREVIEW_TRACE_RECT && t.color == 0xFFFFFFFFu)
            n++;
    }
    return n;
}

static void test_preview(void)
{
    static const char *const LINES =
        "FIRST LINE\nSECOND LINE\nTHIRD LINE\nFOURTH LINE\nFIFTH LINE\n"
        "SIXTH LINE\nSEVENTH LINE\nEIGHTH LINE\nNINTH LINE\nTENTH LINE\n"
        "ELEVENTH LINE\nTWELFTH LINE\n";
    static const char *const LONG_NAME =
        "THIS-NAME-IS-VERY-LONG-AND-WILL-BE-TRUNCATED-BECAUSE-THE-BAND-ONLY-"
        "HAS-THE-WIDTH-LEFT-BY-THE-FACTS-AND-THE-RIGHT-RULE.TXT";
    Rect body;
    uint32_t shadow;
    const TraceText *line;
    char long_line[200];
    float band_baseline;
    float band_label_top;
    float band_path_top;
    float band_facts_top;
    float band_label_w;
    float band_path_x;

    setup();
    s_state.screen = UI_SCREEN_WORKSPACE;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1;

    /* R35/R37: the shell's body is the settled rect, and the one-line band
     * starts its content at +34. At 287 px the text body shows nine rows. */
    body = preview_body_rect();
    CHECK(body.x == 40.0f && body.y == 119.0f);
    CHECK(body.w == 880.0f && body.h == 287.0f);
    /* R8/KTD4: the one-line band closes at +34, so the body keeps nine
     * 26 px text rows (eight when the truncated footer takes one). */
    CHECK(body.y + PREVIEW_BAND_H == 153.0f);
    CHECK((int)((body.h - PREVIEW_BAND_H) / PREVIEW_LINE_H) == 9);

    /* R3: the card covers the pane region, the shell carries the title, and
     * the band is one line: a white `LOCAL:` label, the dim full path with a
     * leading fit, and the row's facts at the right edge. */
    preview_band(UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    render();
    shadow = (CARD_SHADOW_COLOR & 0x00FFFFFFu) |
             ((uint32_t)(CARD_SHADOW_ALPHA * 255.0f + 0.5f) << 24);
    CHECK(trace_has_rect(26.0f, 84.0f, 908.0f, 336.0f, C_PANEL));
    CHECK(trace_has_rect(32.0f, 90.0f, 908.0f, 336.0f, shadow));
    preview_title_expect("CLOSE");
    band_baseline = body.y + 24.0f;
    band_label_top = band_baseline - font_ascent_role(TEXT_TITLE);
    band_path_top = band_baseline - font_ascent_role(TEXT_READING);
    band_facts_top = band_baseline - font_ascent_role(TEXT_LABEL);
    band_label_w = font_width_role(TEXT_TITLE, "LOCAL:", TEXT_TRACK_TITLE);
    band_path_x = body.x + band_label_w + 8.0f;
    CHECK(trace_text_at_role("LOCAL:", body.x, band_label_top, TEXT_TITLE));
    CHECK(trace_text_at_color("LOCAL:", body.x, band_label_top, C_WHITE));
    CHECK(trace_text_at_color("ux0:data/PHOTOS/PHOTO.JPG", band_path_x,
                              band_path_top, C_DIM));
    CHECK(trace_text_right("4.5 MB  FILE", 920.0f, band_facts_top, TEXT_LABEL,
                           C_DIM));
    CHECK(trace_has_text_role("4.5 MB  FILE", TEXT_LABEL));
    /* The row counter and the subject row are gone; the bound name may still
     * appear in the body, never in the band. */
    CHECK(!trace_has_text_prefix("ROW "));
    CHECK(!trace_has_text_in_band("PHOTO.JPG", body.y,
                                  body.y + PREVIEW_BAND_H));
    CHECK(trace_has_text("DECODING"));
    CHECK(trace_has_text_role("DECODING", TEXT_READING));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    /* R18: the one-line band closes with exactly one rule at +33. */
    {
        int rules = 0;

        for (int i = 0; i < preview_trace_count(); ++i) {
            PreviewTrace t;

            if (!preview_trace_get(i, &t))
                continue;
            if (t.kind == PREVIEW_TRACE_RECT && t.color == C_RULE &&
                near(t.w, body.w) && t.y >= body.y - 0.51f &&
                t.y < body.y + PREVIEW_BAND_H) {
                rules++;
                CHECK(near(t.y, body.y + 33.0f));
            }
        }
        CHECK(rules == 1);
    }

    /* A path wider than the band keeps its tail and prefixes `..`, never
     * crossing the facts or the body's right edge. The label stays whole. */
    preview_band(UI_PREVIEW_DECODING, LONG_NAME, UI_ROW_FILE, 4821130, 1);
    render();
    preview_title_expect("CLOSE");
    line = trace_find_text_prefix("..");
    CHECK(line != NULL);
    if (line != NULL) {
        size_t len = strlen(line->text);

        CHECK(near(line->x, body.x + band_label_w + 8.0f));
        CHECK(line->color == C_DIM);
        CHECK(len >= 2 && strncmp(line->text, "..", 2) == 0);
        CHECK(len > 2 && strcmp(line->text + len - 4, ".TXT") == 0);
        CHECK(line->x + font_width_role(TEXT_READING, line->text,
                                        TEXT_TRACK_NONE) <= 920.51f);
    }
    CHECK(trace_has_text_color("LOCAL:", C_WHITE));
    CHECK(!trace_has_text(LONG_NAME));

    preview_band(UI_PREVIEW_DECODING,
                 "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT", UI_ROW_FILE, 1, 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text_face("ux0:data/PHOTOS/\xE6\x97\xA5\xE6\x9C\xAC"
                              "\xE8\xAA\x9E.TXT",
                              FONT_SYSTEM));
    CHECK(trace_has_text_face_px("ux0:data/PHOTOS/\xE6\x97\xA5\xE6\x9C\xAC"
                                 "\xE8\xAA\x9E.TXT",
                                 FONT_SYSTEM, 18.0f));
    legend_expect(NULL, NULL, NULL, NULL, 0);
    /* R3: the dock and the legend stay visible under the card. */
    CHECK(trace_has_rect(18.0f, 440.0f, 924.0f, 64.0f, C_PANEL));

    /* R8: the right local view reads LOCAL, not LOCAL RIGHT. */
    preview_band(UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.preview.pane = UI_PANE_LOCAL_RIGHT;
    snprintf(s_state.panes[UI_PANE_LOCAL_RIGHT].path,
             sizeof(s_state.panes[UI_PANE_LOCAL_RIGHT].path), "ur0:data");
    snprintf(s_state.preview.path, sizeof(s_state.preview.path),
             "ur0:data/PHOTO.JPG");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 1;
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at_color("LOCAL:", 40.0f, band_label_top, C_WHITE));
    CHECK(!trace_has_text("LOCAL RIGHT"));
    s_state.right_view = UI_PANE_REMOTE;

    preview_band(UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    s_state.preview.pane = UI_PANE_REMOTE;
    snprintf(s_state.preview.folder, sizeof(s_state.preview.folder), "/GNU/");
    snprintf(s_state.preview.path, sizeof(s_state.preview.path),
             "/GNU/PHOTO.JPG");
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at_color("REMOTE:", 40.0f, band_label_top, C_WHITE));

    preview_band(UI_PREVIEW_READING, "INBOX", UI_ROW_DIR, 0, 0);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("READING"));
    CHECK(trace_count_text_color("INBOX", C_DIM) == 1);
    legend_expect(NULL, NULL, NULL, NULL, 0);

    preview_band(UI_PREVIEW_QUEUED, "EMACS.TAR.XZ", UI_ROW_FILE, 124465971, 1);
    render();
    preview_title_expect("CANCEL");
    CHECK(trace_has_text("WAITING FOR NETWORK LANE"));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    /* Fetching text draws the prefix and offers the stick only when it
     * scrolls; the same body without scroll metadata stays inert (R22). */
    preview_band(UI_PREVIEW_FETCHING_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    preview_text_payload("ALPHA\nBRAVO\nCHARLIE\n");
    render();
    preview_title_expect("CANCEL");
    CHECK(trace_text_at("ALPHA", 40.0f, 153.0f));
    CHECK(trace_has_text("CHARLIE"));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    preview_band(UI_PREVIEW_FETCHING_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    preview_text_payload(LINES);
    s_state.preview.scroll_max = 3;
    render();
    preview_title_expect("CANCEL");
    CHECK(trace_text_at("FIRST LINE", 40.0f, 153.0f));
    CHECK(trace_text_at("SEVENTH LINE", 40.0f, 309.0f));
    CHECK(trace_text_at("NINTH LINE", 40.0f, 361.0f));
    CHECK(!trace_has_text("TENTH LINE"));
    legend_expect(NULL, NULL, NULL, NULL, 1);

    preview_band(UI_PREVIEW_FETCHING_IMAGE, "PHOTO.JPG", UI_ROW_FILE, 4821130,
                 1);
    {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.len = 1258292;
        ui_state_set_preview_payload(&s_state, &payload);
    }
    render();
    preview_title_expect("CANCEL");
    CHECK(trace_has_text("FETCHING 1.2 MB OF 4.5 MB"));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    preview_band(UI_PREVIEW_TRUNCATED, "BIG.BIN", UI_ROW_FILE, 0, 0);
    preview_text_payload(LINES);
    s_state.preview.scroll_max = 3;
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at("FIRST LINE", 40.0f, 153.0f));
    CHECK(trace_has_text("TRUNCATED AT 5 MB"));
    CHECK(trace_has_text_role("TRUNCATED AT 5 MB", TEXT_READING));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    /* R8/KTD13: the image body is one texture rectangle fitted inside the
     * content rect, which is inside the shell body. */
    preview_band(UI_PREVIEW_IMAGE, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    memset(s_pv_rgba, 0x7F, sizeof(s_pv_rgba));
    {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.data = s_pv_rgba;
        payload.len = sizeof(s_pv_rgba);
        payload.width = 4;
        payload.height = 4;
        ui_state_set_preview_payload(&s_state, &payload);
    }
    CHECK(draw_image_upload(s_pv_rgba, 4, 4) == 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_rect(353.5f, 153.0f, 253.0f, 253.0f, 0xFFFFFFFFu));
    CHECK(trace_has_rect_within(body.x, body.y, body.w, body.h, 0xFFFFFFFFu));
    CHECK(trace_count_texture_rect() == 1);
    legend_expect(NULL, NULL, NULL, NULL, 0);
    draw_image_release();

    /* The text window is the body's nine rows; the scroll moves it by whole
     * rows and clamps at the last page. */
    preview_band(UI_PREVIEW_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    preview_text_payload(LINES);
    s_state.preview.scroll = 0;
    s_state.preview.scroll_max = 3;
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at("FIRST LINE", 40.0f, 153.0f));
    CHECK(trace_text_at("SEVENTH LINE", 40.0f, 309.0f));
    CHECK(trace_text_at("NINTH LINE", 40.0f, 361.0f));
    CHECK(!trace_has_text("TENTH LINE"));
    legend_expect_edit(NULL, NULL, 1);

    s_state.preview.scroll = 3;
    render();
    preview_title_expect("CLOSE");
    CHECK(!trace_has_text("THIRD LINE"));
    CHECK(trace_text_at("FOURTH LINE", 40.0f, 153.0f));
    CHECK(trace_text_at("TWELFTH LINE", 40.0f, 361.0f));
    legend_expect_edit(NULL, NULL, 1);

    /* A wrapped line wider than the body is fitted, not drawn past it. */
    memset(long_line, 'W', sizeof(long_line) - 1);
    long_line[sizeof(long_line) - 1] = '\0';
    preview_band(UI_PREVIEW_TEXT, "LONG.TXT", UI_ROW_FILE, 200, 1);
    preview_text_payload(long_line);
    s_state.preview.scroll = 0;
    s_state.preview.scroll_max = 0;
    render();
    preview_title_expect("CLOSE");
    line = trace_find_text_prefix("WWWW");
    CHECK(line != NULL);
    if (line != NULL) {
        size_t len = strlen(line->text);

        CHECK(len >= 2 && strcmp(line->text + len - 2, "..") == 0);
        CHECK(line->x >= 39.49f);
        CHECK(line->x + font_width_role(TEXT_READING, line->text,
                                        TEXT_TRACK_NONE) <= 920.51f);
        CHECK(line->y == 153.0f);
    }

    preview_band(UI_PREVIEW_HEX, "DATA.BIN", UI_ROW_FILE, 4, 1);
    preview_hex_payload("TEST");
    s_state.preview.scroll_max = 1;
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at("0000  54 45 53 54  TEST", 40.0f, 153.0f));
    legend_expect(NULL, NULL, NULL, NULL, 1);

    preview_band(UI_PREVIEW_EMPTY, "EMPTY.TXT", UI_ROW_FILE, 0, 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("EMPTY FILE"));
    legend_expect_edit(NULL, NULL, 0);

    /* R20: a folder peek lists entries under its breadcrumb and opens. */
    preview_band(UI_PREVIEW_FOLDER, "GAMES", UI_ROW_DIR, 0, 0);
    preview_entry(0, "A.TXT", 0, 1229, 1);
    preview_entry(1, "SAVES", 1, 0, 0);
    preview_entries_payload(2, 2);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at_face("ux0:data/PHOTOS/GAMES", 40.0f, 153.0f,
                             FONT_SYSTEM));
    CHECK(trace_text_at("A.TXT", 82.0f, 187.5f));
    CHECK(trace_has_text_role("A.TXT", TEXT_READING));
    CHECK(trace_has_text_role("1.2 KB  FILE", TEXT_READING));
    legend_expect("X", "OPEN", NULL, NULL, 0);

    preview_band(UI_PREVIEW_UP, "..", UI_ROW_UP, 0, 0);
    snprintf(s_state.preview.path, sizeof(s_state.preview.path), "ux0:data");
    preview_entry(0, "PHOTOS", 1, 0, 0);
    preview_entries_payload(1, 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at_face("ux0:data", 40.0f, 153.0f, FONT_SYSTEM));
    legend_expect("X", "UP", NULL, NULL, 0);

    preview_band(UI_PREVIEW_EMPTY_FOLDER, "EMPTY", UI_ROW_DIR, 0, 0);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("EMPTY FOLDER"));
    legend_expect("X", "OPEN", NULL, NULL, 0);

    /* R10/R37: an archive subfolder carries its breadcrumb, entry cursor, and
     * the BACK keycap in the title bar. */
    preview_band(UI_PREVIEW_ARCHIVE_SUB, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    s_state.preview.archive_depth = 1;
    s_state.preview.entry_selected = 1;
    preview_entry(0, "DOCS/README.TXT", 0, 2048, 1);
    preview_entry(1, "DOCS/HELP.TXT", 0, 1024, 1);
    preview_entries_payload(2, 5);
    render();
    preview_title_expect("BACK");
    /* R8: the band names the archive path, the facts are the current entry's,
     * and the entry name rides the breadcrumb. */
    CHECK(trace_has_text("ux0:data/PHOTOS/GAME.VPK"));
    CHECK(trace_text_at_face("GAME.VPK / DOCS / HELP.TXT", 40.0f, 153.0f,
                             FONT_SYSTEM));
    CHECK(trace_has_rect(40.0f, 211.0f, 880.0f, 32.0f, C_CYAN));
    CHECK(trace_text_at("HELP.TXT", 82.0f, 219.5f));
    CHECK(trace_text_right("1.0 KB  FILE", 920.0f, band_facts_top, TEXT_LABEL,
                           C_DIM));
    CHECK(!trace_has_text_prefix("ROW "));
    legend_expect_full("X", "OPEN", NULL, NULL, 1, 0, 0);

    preview_band(UI_PREVIEW_ARCHIVE_ROOT, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    s_state.preview.entry_selected = 0;
    preview_entry(0, "DOCS/", 1, 0, 0);
    preview_entry(1, "README.TXT", 0, 512, 1);
    preview_entries_payload(2, 2);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at_face("GAME.VPK / DOCS", 40.0f, 153.0f,
                             FONT_SYSTEM));
    legend_expect_full("X", "OPEN", NULL, NULL, 1, 0, 0);

    preview_band(UI_PREVIEW_ARCHIVE_ENTRY, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    s_state.preview.archive_depth = 1;
    s_state.preview.entry_selected = 1;
    preview_entry(0, "DOCS/README.TXT", 0, 2048, 1);
    preview_entry(1, "DOCS/HELP.TXT", 0, 1024, 1);
    preview_entry_text_payload("HELP BODY\n", 2, 5);
    render();
    preview_title_expect("BACK");
    CHECK(trace_text_at_face("GAME.VPK / DOCS / HELP.TXT", 40.0f, 153.0f,
                             FONT_SYSTEM));
    CHECK(trace_text_at("HELP BODY", 40.0f, 179.0f));
    legend_expect_full(NULL, NULL, NULL, NULL, 1, 0, 0);

    preview_band(UI_PREVIEW_ARCHIVE_EMPTY, "EMPTY.ZIP", UI_ROW_FILE, 22, 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("EMPTY ARCHIVE - 0 ENTRIES"));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    preview_band(UI_PREVIEW_PACKAGE, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    preview_entry(0, "EBOOT.BIN", 0, 4096, 1);
    preview_entries_payload(1, 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_text_at_face("GAME.VPK", 40.0f, 153.0f, FONT_SYSTEM));
    legend_expect_full("X", "OPEN", NULL, NULL, 1, 0, 0);

    preview_band(UI_PREVIEW_PACKAGE_UNLISTABLE, "GAME.PKG", UI_ROW_FILE, 303202,
                 1);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("PACKAGE CONTENTS CANNOT BE LISTED"));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    preview_band(UI_PREVIEW_REFUSED, "GAMES", UI_ROW_DIR, 0, 0);
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("NETWORK BUSY"));
    legend_expect("X", "OPEN", NULL, NULL, 0);

    preview_band(UI_PREVIEW_FAILURE, "BROKEN.BIN", UI_ROW_FILE, 0, 0);
    snprintf(s_state.preview.reason, sizeof(s_state.preview.reason),
             "SPOOL IS FULL");
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("SPOOL IS FULL"));
    legend_expect(NULL, NULL, NULL, NULL, 0);

    /* R2: an unsafe row is a failure card, and it never gains the key. */
    preview_band(UI_PREVIEW_FAILURE, "A/B", UI_ROW_FILE, 0, 0);
    snprintf(s_state.preview.reason, sizeof(s_state.preview.reason),
             "UNSAFE NAME");
    render();
    preview_title_expect("CLOSE");
    CHECK(trace_has_text("UNSAFE NAME"));
    legend_expect(NULL, NULL, NULL, NULL, 0);
    CHECK(!trace_has_text("EXTRACT"));

    /* R23: no card is drawn over the ALL DRIVES root. */
    preview_band(UI_PREVIEW_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    render();
    CHECK(!trace_has_rect(26.0f, 84.0f, 908.0f, 336.0f, C_PANEL));
    CHECK(!trace_has_text("PREVIEW"));
}

static void test_font_failure_render(void)
{
    setup();
    s_state.font_ready = 0;
    draw_text_set_ready_for_test(0);
    render();

    CHECK(trace_has_text_face("VITAFTPSHELL", FONT_STENCIL));
    CHECK(trace_has_text_face("WORKSPACE", FONT_STENCIL));
    CHECK(trace_has_text_face_px("LOCAL", FONT_STENCIL, 1.5f));
    CHECK(trace_has_text_face_px("ux0:data", FONT_STENCIL, 1.5f));
    CHECK(trace_has_text_face_px("FILE.BIN", FONT_STENCIL, 1.5f));
    CHECK(trace_has_text_face(
        "FONT FAILURE - NAMES UPPERCASE ONLY. NON-ASCII BOXED", FONT_STENCIL));
    CHECK(trace_count_face(FONT_SYSTEM) == 0);
    draw_text_set_ready_for_test(1);
}

static void test_install_card(void)
{
    setup();
    static InstallInfo info;
    memset(&info, 0, sizeof(info));
    snprintf(info.title, sizeof(info.title), "Vita FTP Shell");
    snprintf(info.title_id, sizeof(info.title_id), "VFTPSHELL");
    snprintf(info.version, sizeof(info.version), "01.00");
    snprintf(info.category, sizeof(info.category), "gd");
    snprintf(info.source, sizeof(info.source), "ux0:data/GAME.VPK");
    info.unpacked_size = 1258291;
    info.unpacked_known = 1;
    info.permission = INSTALL_PERM_FULL;
    info.state = INSTALL_STATE_NEW;

    s_state.screen = UI_SCREEN_CONFIRM;
    UiConfirm *confirm = &s_state.confirm;
    confirm_reset(UI_CONFIRM_INSTALL, "INSTALL PACKAGE", info.title, "");
    confirm->install_items = &info;
    confirm->install_count = 1;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_INSTALL;
    confirm->choice_count = 2;
    confirm->choice_focus = 0;
    render();

    CHECK(trace_has_text("APP"));
    CHECK(trace_has_text("Vita FTP Shell"));
    CHECK(trace_has_text("TITLE ID"));
    CHECK(trace_has_text("VFTPSHELL"));
    CHECK(trace_has_text("VERSION"));
    CHECK(trace_has_text("01.00"));
    CHECK(trace_has_text("CATEGORY"));
    CHECK(trace_has_text("gd"));
    CHECK(trace_has_text("SIZE"));
    CHECK(trace_has_text("1.1 MB"));
    CHECK(trace_has_text("PERMISSION"));
    CHECK(trace_has_text_color("FULL", C_RED));
    CHECK(trace_has_text("STATE"));
    CHECK(trace_has_text_role("INSTALL", TEXT_READING));
    CHECK(trace_has_text("SOURCE"));
    CHECK(trace_has_text("ux0:data/GAME.VPK"));
    check_two_choices("CANCEL", "INSTALL", 1);

    /* An update names both versions and the UPDATE choice. */
    info.state = INSTALL_STATE_UPDATE;
    info.installed_version_known = 1;
    snprintf(info.installed_version, sizeof(info.installed_version), "00.90");
    confirm_reset(UI_CONFIRM_INSTALL, "UPDATE PACKAGE", info.title, "");
    confirm->install_items = &info;
    confirm->install_count = 1;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_UPDATE;
    confirm->choice_count = 2;
    render();
    CHECK(trace_has_text("00.90 TO 01.00"));
    check_two_choices("CANCEL", "UPDATE", 1);

    /* R38: a batch lists the count, up to sixteen names, and the FULL count. */
    setup();
    static InstallInfo batch[2];
    memset(batch, 0, sizeof(batch));
    snprintf(batch[0].title, sizeof(batch[0].title), "Vita FTP Shell");
    batch[0].permission = INSTALL_PERM_FULL;
    snprintf(batch[1].title, sizeof(batch[1].title), "Second Package");
    batch[1].permission = INSTALL_PERM_STANDARD;
    s_state.screen = UI_SCREEN_CONFIRM;
    confirm = &s_state.confirm;
    confirm_reset(UI_CONFIRM_INSTALL, "INSTALL 2 PACKAGES", "2 MARKED PACKAGES",
                  "");
    confirm->install_items = batch;
    confirm->install_count = 2;
    confirm->install_full_count = 1;
    snprintf(confirm->local_names[0], sizeof(confirm->local_names[0]), "%s",
             batch[0].title);
    snprintf(confirm->local_names[1], sizeof(confirm->local_names[1]), "%s",
             batch[1].title);
    confirm->local_items[0].name = confirm->local_names[0];
    confirm->local_items[0].full = 1;
    confirm->local_items[1].name = confirm->local_names[1];
    confirm->items = confirm->local_items;
    confirm->item_count = 2;
    confirm->item_total = 2;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_INSTALL_ALL;
    confirm->choice_count = 2;
    render();
    CHECK(trace_has_text("Vita FTP Shell"));
    CHECK(trace_has_text("Second Package"));
    CHECK(trace_has_text("2 PACKAGES - 1 FULL"));
    CHECK(trace_has_text_color("FULL", C_RED));
    check_two_choices("CANCEL", "INSTALL ALL", 1);
}

static void test_install_dock(void)
{
    /* INSTALL, 2 OF 5, and the extract readout. */
    setup();
    s_state.local_shown = 1;
    s_state.dock_primary = UI_DOCK_LANE_LOCAL;
    UiDock *d = &s_state.local_dock;
    d->active = 1;
    d->state = UI_DOCK_ACTIVE;
    d->direction = XFER_DIR_LOCAL_INSTALL;
    snprintf(d->name, sizeof(d->name), "GAME.VPK");
    d->item_index = 2;
    d->item_total = 5;
    d->done = 1024;
    d->total = 4096;
    d->total_known = 1;
    render();
    CHECK(trace_has_text("INSTALL"));
    CHECK(trace_has_text("2 OF 5"));

    /* PROMOTING is indeterminate: no bar, bytes, percent, or rate. */
    d->phase = XFER_PHASE_VERIFY;
    d->phase_known = 1;
    render();
    CHECK(trace_has_text("PROMOTING"));
    CHECK(!trace_has_text("2 OF 5"));

    /* A batch terminal carries the counts; a self-update adds the notice. */
    d->active = 0;
    d->state = UI_DOCK_DONE;
    d->phase_known = 0;
    d->failed = 1;
    snprintf(d->message, sizeof(d->message), "2 INSTALLED, 1 FAILED");
    render();
    CHECK(trace_has_text("INSTALLED"));
    CHECK(trace_has_text("2 INSTALLED, 1 FAILED"));

    d->failed = 0;
    d->notice = 1;
    d->item_index = 2;
    snprintf(d->message, sizeof(d->message), "2 INSTALLED, 0 FAILED");
    render();
    CHECK(trace_has_text("RESTART THE APP"));

    d->notice = 0;
    d->cancelled = 1;
    d->state = UI_DOCK_DONE;
    snprintf(d->message, sizeof(d->message), "2 INSTALLED, 1 FAILED, CANCELLED");
    render();
    CHECK(trace_has_text("CANCELLED"));

    /* A single update reads UPDATED. */
    d->cancelled = 0;
    d->item_index = 1;
    d->item_total = 1;
    d->failed = 0;
    d->updated = 1;
    snprintf(d->message, sizeof(d->message), "UPDATED");
    render();
    CHECK(trace_has_text("UPDATED"));

    /* A failed promote is FAILED red and claims no partial app. */
    d->state = UI_DOCK_FAILED;
    d->item_index = 0;
    d->item_total = 0;
    d->failed = 1;
    snprintf(d->message, sizeof(d->message), "PROMOTE FAILED -2");
    render();
    CHECK(trace_has_text("FAILED"));
    CHECK(trace_has_text("NO PARTIAL KEPT"));
}

/* --- U6: the text editor screen ------------------------------------------ */

static uint32_t s_te_generation;
static const char *const s_te_lines[] = {
    "ALPHA", "BRAVO", "CHARLIE", "DELTA", "ECHO", "FOXTROT",
    "GOLF", "HOTEL", "INDIA", "JULIET", "KILO", "LIMA",
    "MIKE", "NOVEMBER", "OSCAR", "PAPA",
};

static void render_texteditor(UiTextEditorState state, UiTextEditorSave save,
                              int dirty, int rail_focus, int rail_index)
{
    UiTextEditorView view;
    memset(&view, 0, sizeof(view));
    view.generation = ++s_te_generation;
    view.state = state;
    view.save = save;
    snprintf(view.path, sizeof(view.path), "ux0:data/NOTES.TXT");
    view.line_count = 20;
    view.cursor_line = 2;
    view.cursor_column = 0;
    view.first_line = 1;
    view.dirty = dirty;
    view.visible_lines = UI_TEXTEDITOR_LINES;
    for (int i = 0; i < UI_TEXTEDITOR_LINES; ++i) {
        snprintf(view.lines[i].text, sizeof(view.lines[i].text), "%s",
                 s_te_lines[i]);
        view.lines[i].len = (uint16_t)strlen(view.lines[i].text);
    }
    view.lines[1].match_count = 1;
    view.lines[1].matches[0].start = 0;
    view.lines[1].matches[0].end = 5;
    snprintf(s_state.texteditor.path, sizeof(s_state.texteditor.path),
             "ux0:data/NOTES.TXT");
    ui_state_set_texteditor_view(&s_state, &view);
    s_state.texteditor.rail_focus = rail_focus;
    s_state.texteditor.rail_index = rail_index;
    s_state.texteditor.message[0] = '\0';
}

/* U8/R34: every editor legend key is a keycap plate, including the shoulders
 * and the stick, so the plate proves the key and the label sits 4 px after it. */
static float editor_legend_key(const char *glyph, const char *label, float x)
{
    float plate = ui_keycap_plate_width(glyph);
    float label_x = x + plate + UI_KEYCAP_LABEL_GAP;

    CHECK(trace_has_rect(x, (float)LAYOUT_LEGEND_Y, plate, UI_KEYCAP_SIZE,
                         C_HAIR));
    CHECK(trace_has_rect(x + 1.0f, (float)LAYOUT_LEGEND_Y + 1.0f, plate - 2.0f,
                         UI_KEYCAP_SIZE - 2.0f, C_FIELD));
    if (strcmp(glyph, "TRIANGLE") != 0 && strcmp(glyph, "SQUARE") != 0)
        CHECK(trace_has_text_role(glyph, TEXT_SMALL));
    CHECK(legend_label_at(label, label_x));
    return label_x + font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) +
           18.0f;
}

static void check_editor_legend(const char *shoulder, int rail)
{
    float x = (float)LAYOUT_MARGIN;

    CHECK(legend_labels_all_keyed());
    if (rail) {
        x = editor_legend_key("X", "RUN", x);
        x = editor_legend_key("TRIANGLE", "LINES", x);
        (void)editor_legend_key("O", "BACK", x);
        return;
    }
    x = editor_legend_key("X", "EDIT", x);
    x = editor_legend_key("TRIANGLE", "RAIL", x);
    x = editor_legend_key("O", "CLOSE", x);
    x = editor_legend_key("L/R", shoulder, x);
    (void)editor_legend_key("STICK", "PAN", x);
}

static void test_texteditor(void)
{
    setup();
    render_texteditor(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 1, 0,
                      UI_TEXTEDITOR_ROW_FIND);
    render();

    /* KTD4/R34: the header keeps the path, the position, and the dirty word,
     * on the shared two-line grid at the 928 right edge. */
    CHECK(trace_text_at_face("ux0:data/NOTES.TXT", 18.0f, 22.0f,
                             FONT_SYSTEM));
    CHECK(trace_text_at_color("ux0:data/NOTES.TXT", 18.0f, 22.0f, C_CYAN));
    CHECK(trace_text_at("LINE 3 OF 20", 18.0f, 46.0f));
    CHECK(trace_text_at_color("LINE 3 OF 20", 18.0f, 46.0f, C_DIM));
    CHECK(trace_text_right("UNSAVED", (float)LAYOUT_RIGHT, 22.0f, TEXT_TITLE,
                           C_WHITE));
    CHECK(LAYOUT_RIGHT == 928);

    /* The settled 700 x 352 line list and the 212 px rail. */
    CHECK(trace_has_rect(18.0f, 76.0f, 700.0f, 352.0f, C_PANEL));
    CHECK(trace_has_rect(730.0f, 76.0f, 212.0f, 352.0f, C_PANEL));

    /* R1/R34: the screen header is the list's heading, so the list draws no
     * strip and no rule of its own and starts at the region top. */
    CHECK(!trace_has_rect(32.0f, 76.0f, 672.0f, 22.0f, C_WHITE));
    CHECK(!trace_has_rect(32.0f, 104.0f, 672.0f, 1.0f, C_RULE));
    CHECK(!trace_has_rect(32.0f, 127.0f, 672.0f, 1.0f, C_RULE));

    /* R36/KTD12: the same active-pane fade sits above the focused line list,
     * and no fade is drawn above the unfocused rail. */
    CHECK(trace_has_rect(18.0f, 76.0f - (float)LAYOUT_GLOW_H, 700.0f,
                         (float)LAYOUT_GLOW_H, C_CYAN));
    CHECK(!trace_has_rect(730.0f, 76.0f - (float)LAYOUT_GLOW_H, 212.0f,
                          (float)LAYOUT_GLOW_H, C_CYAN));
    /* R37: the fade's base beside the panel is the bright end, so the light
     * dies into the header gap rather than starting at a hard edge there. */
    {
        const uint32_t *fb = preview_pixels();
        int width = preview_width();
        int gap = (int)((fb[65 * width + 350] >> 8) & 0xFFu);
        int base = (int)((fb[75 * width + 350] >> 8) & 0xFFu);

        CHECK(base > gap);
    }

    /* AE1: fifteen rows at the 22 px pitch from 76; the fifteenth bottom is
     * 406, which clears the 428 floor by 22 px. */
    CHECK(UI_TEXTEDITOR_LINES == 15);
    CHECK(352.0f - (float)UI_TEXTEDITOR_LINES * 22.0f >=
          (float)LAYOUT_FLOOR_CLEARANCE);

    /* Line numbers in the 44 px gutter; the cursor row is the cyan slab. */
    CHECK(trace_text_right("2", 60.0f, 82.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_right("3", 60.0f, 104.0f, TEXT_LABEL, C_WHITE));
    CHECK(trace_text_right("4", 60.0f, 126.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_has_rect(62.0f, 98.0f, 656.0f, 22.0f, C_CYAN));
    CHECK(!trace_has_rect(62.0f, 76.0f, 656.0f, 22.0f, C_CYAN));

    /* The fifteenth row is the last one drawn; with first_line 1 it is
     * document line 16, whose text sits on the 402 baseline. */
    CHECK(trace_text_right("16", 60.0f, 390.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at_face("OSCAR", 70.0f,
                             402.0f - font_ascent_role(TEXT_READING),
                             FONT_SYSTEM));
    CHECK(!trace_has_text("PAPA"));

    /* The sliced text starts at 70 and stays inside the body. */
    CHECK(trace_has_text("ALPHA"));
    CHECK(trace_has_text_role("ALPHA", TEXT_READING));
    CHECK(trace_has_text("BRAVO"));
    CHECK(trace_has_text_color("BRAVO", C_FIELD));
    {
        const TraceText *line = trace_find_text_prefix("ALPHA");
        CHECK(line != NULL);
        if (line != NULL) {
            CHECK(line->x == 70.0f);
            CHECK(line->x + font_width_role(TEXT_READING, line->text,
                                            TEXT_TRACK_NONE) <= 718.0f);
        }
    }

    /* The current line's match is a yellow underline and wash. */
    CHECK(trace_has_rect(70.0f, 115.0f,
                         font_width_role(TEXT_READING, "ALPHA",
                                         TEXT_TRACK_NONE),
                         2.0f, C_YELLOW));

    /* R1/R34: the rail takes the compact band at the 14 px inset, so its
     * strip runs 744..928, its rule closes at 104, and the six 30 px rows
     * start at the returned body top of 105. */
    CHECK(trace_has_rect(744.0f, 76.0f, 184.0f, 22.0f, C_WHITE));
    CHECK(trace_has_rect(744.0f, 104.0f, 184.0f, 1.0f, C_RULE));
    /* R9/KTD5: the bare white triangle marks the rail before COMMANDS. */
    CHECK(trace_has_rect_within(744.0f, 80.0f, 12.0f, 10.0f, C_WHITE));
    CHECK(trace_text_at("COMMANDS", 760.0f, 80.0f));
    CHECK(trace_text_at_color("COMMANDS", 760.0f, 80.0f, C_CYAN));
    CHECK(trace_text_at("FIND", 744.0f, 111.0f));
    CHECK(trace_text_at("REPLACE", 744.0f, 141.0f));
    CHECK(trace_text_at("SAVE", 744.0f, 171.0f));
    CHECK(trace_text_at("REVERT", 744.0f, 201.0f));
    CHECK(trace_text_at("INSERT", 744.0f, 231.0f));
    CHECK(trace_text_at("DELETE", 744.0f, 261.0f));
    CHECK(105.0f + 6.0f * 30.0f <= 428.0f);

    /* The shared dock names the editor and its save state. */
    CHECK(trace_has_text("EDITING"));
    CHECK(trace_has_text("NOTES.TXT"));
    CHECK(trace_has_text("X TO EDIT"));

    /* R20/R34: every key in the line-list legend is a plate, including L/R
     * and STICK; no key is bare text. */
    check_editor_legend("PAGE", 0);

    /* The rail focus draws its slab and swaps the legend. */
    render_texteditor(UI_TEXTEDITOR_OPEN, UI_TEXTEDITOR_SAVE_NONE, 0, 1,
                      UI_TEXTEDITOR_ROW_SAVE);
    render();
    CHECK(trace_has_rect(731.0f, 165.0f, 210.0f, 30.0f, C_CYAN));
    CHECK(trace_has_text_color("SAVE", C_FIELD));
    check_editor_legend(NULL, 1);
    CHECK(trace_text_right("UNSAVED", (float)LAYOUT_RIGHT, 22.0f, TEXT_TITLE,
                           C_DIM));

    /* R36/KTD12: the fade follows focus to the rail, and only the focused
     * panel draws one. */
    CHECK(trace_has_rect(730.0f, 76.0f - (float)LAYOUT_GLOW_H, 212.0f,
                         (float)LAYOUT_GLOW_H, C_CYAN));
    CHECK(!trace_has_rect(18.0f, 76.0f - (float)LAYOUT_GLOW_H, 700.0f,
                          (float)LAYOUT_GLOW_H, C_CYAN));

    /* A held find relabels the shoulder key MATCH, still as a keycap. */
    s_state.texteditor.rail_focus = 0;
    s_state.texteditor.find_active = 1;
    render();
    check_editor_legend("MATCH", 0);
    s_state.texteditor.find_active = 0;

    /* An overlong cursor line marks itself (the stencil arrow); a save
     * makes the dock SAVING. */
    render_texteditor(UI_TEXTEDITOR_SAVING, UI_TEXTEDITOR_SAVE_RUNNING, 1, 0,
                      UI_TEXTEDITOR_ROW_FIND);
    s_state.texteditor.view.overlong = 1;
    s_state.local_shown = 1;
    s_state.local_dock.direction = XFER_DIR_LOCAL_SAVE;
    s_state.local_dock.active = 1;
    s_state.local_dock.state = UI_DOCK_ACTIVE;
    s_state.local_dock.total = 100;
    s_state.local_dock.total_known = 1;
    s_state.local_dock.done = 40;
    render();
    CHECK(trace_text_at_color(">", 700.0f, 104.0f, C_RED));
    CHECK(trace_has_text("SAVING"));
    CHECK(trace_has_rect(32.0f, 473.0f, 896.0f * 0.4f, 4.0f, C_YELLOW));

    /* A save still queued before its upload reads WAITING on line three. */
    s_state.local_dock.active = 0;
    s_state.local_dock.waiting = 0;
    s_state.local_dock.state = UI_DOCK_IDLE;
    render_texteditor(UI_TEXTEDITOR_SAVING, UI_TEXTEDITOR_SAVE_QUEUED, 1, 0,
                      UI_TEXTEDITOR_ROW_FIND);
    render();
    CHECK(trace_has_text("WAITING"));
    CHECK(trace_has_text("WAITING FOR NETWORK LANE"));

    /* A session-lost view keeps the buffer and names it in the header. */
    render_texteditor(UI_TEXTEDITOR_SESSION_LOST, UI_TEXTEDITOR_SAVE_NONE, 1,
                      0, UI_TEXTEDITOR_ROW_FIND);
    render();
    CHECK(trace_text_right("SESSION LOST", (float)LAYOUT_RIGHT, 46.0f,
                           TEXT_TITLE, C_RED));
    CHECK(trace_has_text("BRAVO"));
}

/* R34: the FIND, REPLACE, and dirty-close cards inherit U7's shell, so their
 * option row and labels stay inside the 320 px card's body. */
static void check_editor_card_options(void)
{
    unsigned n = 0;
    const LayoutRect *r = layout_regions(LAYOUT_CONFIRM, &n);
    LayoutRect body;
    int slabs = 0;

    CHECK(r != NULL && n == 1);
    if (r == NULL || n < 1)
        return;
    CHECK(r[0].h == 320);
    body = layout_card_body(r[0]);

    for (int i = 0; i < preview_trace_count(); ++i) {
        PreviewTrace t;

        if (!preview_trace_get(i, &t))
            continue;
        if (t.kind != PREVIEW_TRACE_RECT || !near(t.y, 364.0f) ||
            !near(t.h, 40.0f))
            continue;
        CHECK(t.x >= (float)body.x - 0.51f);
        CHECK(t.x + t.w <= (float)(body.x + body.w) + 0.51f);
        CHECK(t.y >= (float)body.y - 0.51f);
        CHECK(t.y + t.h <= (float)(body.y + body.h) + 0.51f);
        slabs++;
    }
    CHECK(slabs >= 2);

    for (int i = 0; i < s_trace_text_count; ++i) {
        const TraceText *t = &s_trace_text[i];
        float w;

        if (t->y < 364.0f - 0.51f || t->y > 404.0f + 0.51f)
            continue;
        w = font_width_role((TextRole)t->role, t->text, TEXT_TRACK_NONE);
        CHECK(t->x >= (float)body.x - 0.51f);
        CHECK(t->x + w <= (float)(body.x + body.w) + 0.51f);
    }
}

/* The editor's field-focus cards and the close card share the one shell; the
 * body is new, so it gets its own render pass (find/replace/close). */
static void test_texteditor_cards(void)
{
    setup();
    memset(s_items, 0, sizeof(s_items));
    s_state.screen = UI_SCREEN_CONFIRM;
    UiConfirm *confirm = &s_state.confirm;

    confirm_reset(UI_CONFIRM_TEXTEDIT_FIND, "FIND", "", "");
    memset(&s_state.texteditor, 0, sizeof(s_state.texteditor));
    s_state.texteditor.find_focus = 0;
    confirm->choices[0] = UI_CHOICE_FIND;
    confirm->choices[1] = UI_CHOICE_CANCEL;
    confirm->choice_count = 2;
    confirm->choice_focus = -1;
    render();
    check_confirm_shell("FIND");
    check_editor_card_options();
    CHECK(trace_has_text("TERM"));
    CHECK(trace_has_text("<EMPTY>"));
    CHECK(trace_has_text("MATCH CASE"));
    CHECK(trace_has_text("OFF"));
    CHECK(trace_has_text("FIND"));
    CHECK(trace_has_text("CANCEL"));

    confirm_reset(UI_CONFIRM_TEXTEDIT_REPLACE, "REPLACE", "", "");
    snprintf(s_state.texteditor.find_term,
             sizeof(s_state.texteditor.find_term), "ALPHA");
    s_state.texteditor.match_case = 1;
    confirm->choices[0] = UI_CHOICE_REPLACE;
    confirm->choices[1] = UI_CHOICE_REPLACE_ALL;
    confirm->choices[2] = UI_CHOICE_CANCEL;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("REPLACE");
    check_editor_card_options();
    CHECK(trace_has_text("TERM"));
    CHECK(trace_has_text("REPLACE WITH"));
    CHECK(trace_has_text("ALPHA"));
    CHECK(trace_has_text("<EMPTY>"));
    CHECK(trace_has_text("MATCH CASE"));
    CHECK(trace_has_text("ON"));
    CHECK(trace_has_text("REPLACE ALL"));

    confirm_reset(UI_CONFIRM_TEXTEDIT_CLOSE, "CLOSE EDITOR", "", "");
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_SAVE;
    confirm->choices[2] = UI_CHOICE_DISCARD;
    confirm->choice_count = 3;
    render();
    check_confirm_shell("CLOSE EDITOR");
    check_editor_card_options();
    CHECK(trace_has_text("SAVE"));
    CHECK(trace_has_text("DISCARD"));
}

int main(void)
{
    test_sites();
    test_dock_message();
    test_editor();
    test_actions();
    test_archive_actions();
    test_install_card();
    test_install_dock();
    test_server();
    test_confirm();
    test_archive_confirms();
    test_card_shell();
    test_card_shadow_unchanged();
    test_textentry();
    test_password_card();
    test_preview();
    test_archive_dock();
    test_font_failure_render();
    test_texteditor();
    test_texteditor_cards();

    if (s_failures != 0) {
        fprintf(stderr, "test_render_screens: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_render_screens: OK\n");
    return 0;
}
