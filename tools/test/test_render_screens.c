/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/uistate.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "render_trace.h"
#include "ui/card.h"
#include "ui/parts.h"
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
    (void)draw_text_init();
    draw_text_set_ready_for_test(1);
    row_init(0, "..", UI_ROW_UP, 0, 0);
    row_init(1, "FILE.BIN", UI_ROW_FILE, 1024, 1);
    row_init(2, "FOLDER", UI_ROW_DIR, 0, 0);
    ui_state_set_rows(&s_state, UI_PANE_LOCAL, s_rows, 3, 0);
    ui_state_set_rows(&s_state, UI_PANE_REMOTE, s_rows, 3, 0);

    UiPaneState *local = &s_state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path), "ux0:data");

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

static void render(void)
{
    trace_reset();
    ui_render(&s_state);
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
    CHECK(trace_text_at("SELECTED SITE", 32.0f, 86.0f));
    CHECK(trace_has_text_role("SELECTED SITE", TEXT_LABEL));
    CHECK(trace_text_at("HOME NAS", 32.0f, 104.0f));
    CHECK(trace_has_text_role("HOME NAS", TEXT_READING));
    CHECK(trace_text_at_face("192.168.1.20:2121", 32.0f, 125.0f, FONT_SYSTEM));
    CHECK(trace_has_text_role("ftp.gnu.org:21", TEXT_READING));
    CHECK(trace_text_at("LOGIN", 600.0f, 104.0f));
    CHECK(trace_has_text_role("LOGIN", TEXT_TITLE));
    CHECK(trace_text_at("PASSWORD", 600.0f, 134.0f));
    CHECK(trace_text_right("user", 928.0f, 104.0f, TEXT_READING, C_WHITE));
    CHECK(trace_text_right("STORED", 928.0f, 134.0f, TEXT_TITLE, C_WHITE));
    CHECK(trace_text_at("PASSWORDS ARE STORED UNENCRYPTED", 32.0f, 160.0f));
    CHECK(trace_text_right("SQUARE TO EDIT", 928.0f, 160.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at("ALL SITES", 32.0f, 206.0f));
    CHECK(trace_text_right("3 SAVED", 928.0f, 206.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_has_rect(32.0f, 241.0f, 896.0f, 1.0f, C_HAIR));
    CHECK(trace_text_at("FTP.GNU.ORG", 50.0f, 254.0f));
    CHECK(trace_text_at_face("ftp.gnu.org:21", 318.0f, 254.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("192.168.1.20:2121", 318.0f, 284.5f, FONT_SYSTEM));
    CHECK(trace_text_right("LOGIN", 928.0f, 287.5f, TEXT_LABEL, C_FIELD));
    CHECK(!trace_has_rect_at(936.0f, 246.0f, C_HAIR));

    s_state.sites.rows[1].anonymous = 1;
    s_state.sites.rows[1].password_set = 0;
    render();
    CHECK(trace_text_at("NO PASSWORD STORED", 32.0f, 160.0f));
    CHECK(trace_text_right("NOT NEEDED", 928.0f, 134.0f, TEXT_TITLE, C_WHITE));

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
    CHECK(trace_text_at("ALL SITES", 32.0f, 84.0f));
    CHECK(trace_text_right("0 SAVED", 928.0f, 84.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at_face("NO SITES",
                             18.0f + (924.0f - font_width_role(TEXT_TITLE, "NO SITES", TEXT_TRACK_NONE)) * 0.5f,
                             222.0f, FONT_STENCIL));
    CHECK(trace_has_text("TRIANGLE TO ADD A SITE"));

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
    CHECK(trace_text_at_color("SAVE UNAVAILABLE", 178.0f, 206.0f, C_RED));
    CHECK(trace_text_right("7 IN MEMORY", 928.0f, 206.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_has_rect(936.0f, 246.0f, 2.0f, 180.0f, C_HAIR));
    CHECK(trace_text_at("SITE0", 50.0f, 254.0f));
    CHECK(!trace_has_text("SITE6"));

    s_state.sites.selected = 6;
    s_state.sites.first = 1;
    render();
    CHECK(!trace_text_at("SITE0", 50.0f, 254.0f));
    CHECK(trace_text_at("SITE6", 50.0f, 254.0f + 5.0f * 30.0f));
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
    CHECK(trace_text_at("SITE PREVIEW", 32.0f, 86.0f));
    CHECK(trace_has_text_role("SITE PREVIEW", TEXT_LABEL));
    CHECK(trace_text_at("HOME NAS", 32.0f, 104.0f));
    CHECK(trace_has_text_role("HOME NAS", TEXT_READING));
    CHECK(trace_text_at_face("192.168.1.20:2121", 32.0f, 128.0f,
                             FONT_SYSTEM));
    CHECK(trace_has_text_role_face("192.168.1.20:2121", TEXT_READING,
                                   FONT_SYSTEM));
    CHECK(trace_text_right("SET", 928.0f, 134.0f, TEXT_TITLE, C_WHITE));
    CHECK(trace_text_at("PASSWORDS ARE STORED UNENCRYPTED", 32.0f, 160.0f));
    CHECK(trace_text_right("UNSAVED", 928.0f, 160.0f, TEXT_LABEL, C_WHITE));
    CHECK(trace_text_at("SITE FIELDS", 32.0f, 206.0f));
    CHECK(trace_has_rect(32.0f, 241.0f, 896.0f, 1.0f, C_HAIR));
    CHECK(trace_text_at("NAME", 50.0f, 254.0f));
    CHECK(trace_text_at("HOST", 50.0f, 284.0f));
    CHECK(trace_text_at("PORT", 50.0f, 314.0f));
    CHECK(trace_text_right_role(TEXT_TITLE, "2121", 928.0f, 314.0f, C_WHITE));
    CHECK(trace_has_rect(26.0f, 306.0f, 2.0f, 30.0f, C_WHITE));
    CHECK(trace_text_at_color("PORT", 50.0f, 314.0f, C_WHITE));
    CHECK(trace_text_right_role(TEXT_TITLE, "..........", 928.0f, 404.0f, C_DIM));

    editor->anonymous = 1;
    editor->password_set = 0;
    editor->dirty = 0;
    render();
    CHECK(trace_count_text_color("NOT USED", C_DIM) == 2);
    CHECK(trace_text_at("NO PASSWORD STORED", 32.0f, 160.0f));
    CHECK(trace_text_right("NO CHANGES", 928.0f, 160.0f, TEXT_LABEL, C_DIM));

    editor->anonymous = 0;
    editor->field = UI_FIELD_NAME;
    editor->error[0] = '\0';
    snprintf(editor->error, sizeof(editor->error), "NAME IS REQUIRED");
    render();
    CHECK(trace_text_at_color("NAME IS REQUIRED", 32.0f, 160.0f, C_RED));
    CHECK(trace_text_at_color("NAME", 50.0f, 254.0f, C_RED));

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
    s_state.panes[UI_PANE_LOCAL].selected = 1;
    ui_actions_prepare(&s_state);
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 552.0f, 360.0f, C_PANEL));
    CHECK(trace_has_rect(582.0f, 76.0f, 360.0f, 360.0f, C_PANEL));
    CHECK(trace_text_at("LOCAL ACTIONS", 32.0f, 84.0f));
    CHECK(trace_text_at_face("ux0:data/FILE.BIN", 32.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_text_right("1 ITEM", 556.0f, 84.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at_face("COPY", 50.0f, 128.0f, FONT_STENCIL));
    CHECK(trace_has_text_role("COPY", TEXT_TITLE));
    CHECK(trace_text_at("TO CLIPBOARD", 50.0f, 148.0f));
    CHECK(trace_has_text_role("TO CLIPBOARD", TEXT_LABEL));
    CHECK(trace_text_at("MOVE", 50.0f, 172.0f));
    CHECK(trace_text_at("TO CLIPBOARD", 50.0f, 192.0f));
    CHECK(trace_text_at("DELETE", 50.0f, 348.0f));
    CHECK(trace_text_at_color("CANNOT BE UNDONE", 50.0f, 368.0f, C_YELLOW));
    CHECK(trace_text_at("PREVIEW", 50.0f, 392.0f));
    CHECK(trace_text_at("FILE.BIN", 50.0f, 412.0f));
    CHECK(!trace_has_text("SWITCH TO LOCAL"));
    CHECK(!trace_has_text("SWITCH TO REMOTE"));
    CHECK(trace_text_at("TARGET", 596.0f, 84.0f));
    CHECK(trace_text_at("LOCAL", 596.0f, 108.0f));
    CHECK(trace_text_at_face("ux0:data", 596.0f, 123.0f, FONT_SYSTEM));
    CHECK(trace_text_at("FILE.BIN", 596.0f, 148.0f));
    CHECK(trace_text_at("DESTINATION", 596.0f, 224.0f));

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
    CHECK(trace_text_right("2 MARKED", 556.0f, 84.0f, TEXT_LABEL, C_YELLOW));
    CHECK(trace_text_at_color("2", 596.0f, 148.0f, C_WHITE));
    CHECK(!trace_has_rect_any(592.0f, 148.0f,
                              font_width_role(TEXT_HERO, "2",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    CHECK(trace_text_at("MARKED", 635.0f, 169.0f));
    CHECK(trace_text_right("1.0 KB", 928.0f, 169.0f, TEXT_LABEL, C_WHITE));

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
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_text_at("REMOTE ACTIONS", 32.0f, 84.0f));
    CHECK(trace_text_at("DOWNLOAD", 50.0f, 128.0f));
    CHECK(trace_text_at("TO LOCAL PANE", 50.0f, 148.0f));
    CHECK(trace_text_at("COPY", 50.0f, 172.0f));
    CHECK(trace_text_at("TO CLIPBOARD", 50.0f, 192.0f));
    CHECK(trace_text_at("MOVE", 50.0f, 216.0f));
    CHECK(trace_text_at("NEW FOLDER", 50.0f, 260.0f));
    CHECK(trace_text_at("RENAME", 50.0f, 304.0f));
    CHECK(trace_text_at("DELETE", 50.0f, 348.0f));
    CHECK(trace_text_at("REFRESH", 50.0f, 392.0f));
    /* Ten rows at the unchanged pitch: DISCONNECT, PREVIEW, and the switch
     * sit below the panel until the window follows the selection (KTD6). */
    CHECK(!trace_has_text("DISCONNECT"));
    CHECK(!trace_has_text("SWITCH TO LOCAL"));
    CHECK(trace_has_rect(564.0f, 124.0f, 2.0f, 308.0f, C_HAIR));
    CHECK(trace_has_rect(564.0f, 124.0f, 2.0f, 215.6f, C_DIM));

    /* R10/R12: the MOVE row targets the left local view and its consequence
     * says the source is deleted only after the copy verifies. */
    s_state.actions.selected = UI_ACTION_MOVE;
    render();
    CHECK(trace_text_at("MOVE", 50.0f, 216.0f));
    CHECK(trace_text_at("TO LOCAL PANE", 50.0f, 236.0f));
    CHECK(trace_text_right_face(FONT_SYSTEM, "ux0:data", 928.0f, 224.0f, TEXT_READING, C_CYAN));
    CHECK(trace_text_at("DELETES THE SOURCE AFTER", 596.0f, 320.0f));
    CHECK(trace_text_at("THE COPY VERIFIES.", 596.0f, 338.0f));

    /* Scrolled three rows, the window starts at NEW FOLDER and the switch
     * fits at the bottom. */
    s_state.actions.first = 3;
    s_state.actions.selected = UI_ACTION_SWITCH_LOCAL;
    render();
    CHECK(!trace_has_text("MOVE"));
    CHECK(trace_text_at("NEW FOLDER", 50.0f, 128.0f));
    CHECK(trace_text_at("SWITCH TO LOCAL", 50.0f, 392.0f));
    CHECK(trace_text_at("THE RIGHT PANE", 50.0f, 412.0f));
    CHECK(trace_has_rect(564.0f, 216.4f, 2.0f, 215.6f, C_DIM));

    /* The last row is inside the frame and its target is a pane. */
    CHECK(trace_has_rect(19.0f, 388.0f, 550.0f, 44.0f, C_CYAN));
    CHECK(trace_text_at("PANE", 596.0f, 108.0f));
    CHECK(trace_text_at_face("--", 596.0f, 123.0f, FONT_SYSTEM));
    CHECK(trace_text_at("--", 596.0f, 148.0f));
    CHECK(trace_text_at("PANE", 596.0f, 178.0f));
    CHECK(trace_text_right_face(FONT_SYSTEM, "--", 928.0f, 224.0f, TEXT_READING, C_CYAN));
    CHECK(trace_text_at("SWITCH TO LOCAL", 596.0f, 300.0f));
    CHECK(trace_text_at("THE OTHER VIEW KEEPS ITS PLACE.", 596.0f, 320.0f));

    /* R10/R19: a local clipboard armed puts PASTE in DOWNLOAD's first slot;
     * DOWNLOAD is not drawn at all. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    s_state.clip_mode = UI_CLIP_COPY;
    s_state.clip_count = 2;
    ui_actions_prepare(&s_state);
    render();
    CHECK(s_state.actions.visible_count == 11);
    CHECK(trace_text_at("PASTE", 50.0f, 128.0f));
    CHECK(trace_text_at("COPY HERE", 50.0f, 148.0f));
    CHECK(!trace_has_text("DOWNLOAD"));
    CHECK(trace_text_at("COPY", 50.0f, 172.0f));
    CHECK(trace_text_at("MOVE", 50.0f, 216.0f));
    CHECK(trace_text_at("CLEAR", 50.0f, 260.0f));
    CHECK(trace_text_at("2", 596.0f, 148.0f));
    CHECK(!trace_has_rect_any(592.0f, 148.0f,
                              font_width_role(TEXT_HERO, "2",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    CHECK(trace_text_at("CLIPBOARD", 635.0f, 169.0f));

    /* The right local view is still a LOCAL ledger and a LOCAL target. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 1;
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_has_rect(18.0f, 76.0f, 552.0f, 360.0f, C_PANEL));
    CHECK(trace_text_at("LOCAL ACTIONS", 32.0f, 84.0f));
    CHECK(trace_text_at("LOCAL", 596.0f, 108.0f));
    CHECK(trace_text_at_face("COPY", 50.0f, 128.0f, FONT_STENCIL));
    CHECK(trace_has_text_role("COPY", TEXT_TITLE));
    CHECK(trace_text_at("UPLOAD", 50.0f, 216.0f));
    CHECK(trace_text_at("DELETE", 50.0f, 348.0f));
    /* Eight rows: the switch is one row below the window; the selection
     * scrolls it in. */
    s_state.actions.first = 1;
    s_state.actions.selected = UI_ACTION_SWITCH_REMOTE;
    render();
    CHECK(trace_text_at("SWITCH TO REMOTE", 50.0f, 392.0f));
    CHECK(trace_text_at("THE RIGHT PANE", 50.0f, 412.0f));

    /* D108: a remote-origin set refuses the remote pane's PASTE, and that
     * reason is applied last so no other refusal can mask it. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    arm_clip(UI_CLIP_ORIGIN_REMOTE, "/FILE.BIN");
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_text_at("PASTE", 50.0f, 128.0f));
    CHECK(trace_text_at("SAME SERVER", 50.0f, 148.0f));
    CHECK(trace_text_at("COPY", 50.0f, 172.0f));
    CHECK(trace_text_at("CLEAR", 50.0f, 260.0f));

    /* D108: the same set on a local pane reads as a download and names the
     * server as its source. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    arm_clip(UI_CLIP_ORIGIN_REMOTE, "/FILE.BIN");
    ui_actions_prepare(&s_state);
    render();
    CHECK(trace_text_at("DOWNLOAD HERE", 50.0f, 148.0f));
    CHECK(trace_text_at("PASTE", 596.0f, 300.0f));
    CHECK(trace_text_at("RECEIVES THE SERVER ITEMS HERE.", 596.0f, 320.0f));

    /* D108: COPY on the server arms the set rather than copying into place. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_REMOTE;
    s_state.panes[UI_PANE_REMOTE].selected = 1;
    arm_clip(UI_CLIP_ORIGIN_LOCAL, "ux0:data/FILE.BIN");
    ui_actions_prepare(&s_state);
    s_state.actions.selected = UI_ACTION_COPY;
    render();
    CHECK(trace_text_at("TO CLIPBOARD", 50.0f, 192.0f));
    CHECK(trace_text_at("ARMS THE SET. PASTE IN A LOCAL PANE.", 596.0f,
                        320.0f));

    /* D111: the armed left local ledger is nine rows and scrolls; the thumb is
     * seven ninths of the track. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.active_pane = UI_PANE_LOCAL;
    arm_clip(UI_CLIP_ORIGIN_LOCAL, "ux0:data/FILE.BIN");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 9);
    render();
    CHECK(trace_text_at("PASTE", 50.0f, 128.0f));
    CHECK(trace_text_at("COPY", 50.0f, 172.0f));
    CHECK(trace_text_at("MOVE", 50.0f, 216.0f));
    CHECK(trace_text_at("CLEAR", 50.0f, 260.0f));
    CHECK(trace_has_rect(564.0f, 124.0f, 2.0f, 308.0f, C_HAIR));
    CHECK(trace_has_rect(564.0f, 124.0f, 2.0f, 239.56f, C_DIM));

    /* The armed right local view is ten rows with the switch last. */
    setup();
    s_state.screen = UI_SCREEN_ACTIONS;
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.active_pane = UI_PANE_LOCAL_RIGHT;
    arm_clip(UI_CLIP_ORIGIN_LOCAL, "ux0:data/FILE.BIN");
    ui_actions_prepare(&s_state);
    CHECK(s_state.actions.visible_count == 10);
    CHECK(s_state.actions.visible[9] == UI_ACTION_SWITCH_REMOTE);
    render();
    CHECK(trace_has_rect(564.0f, 124.0f, 2.0f, 215.6f, C_DIM));
}

static void test_server(void)
{
    setup();
    s_state.screen = UI_SCREEN_SERVER;
    s_state.server.run = UI_SERVER_OFF;
    s_state.server.port = 1337;
    s_state.server.focus_start = 1;
    snprintf(s_state.server.address, sizeof(s_state.server.address),
             "192.168.1.10");
    s_state.server.address_known = 1;
    render();

    CHECK(trace_has_rect(18.0f, 76.0f, 552.0f, 352.0f, C_PANEL));
    CHECK(trace_has_rect(582.0f, 76.0f, 360.0f, 352.0f, C_PANEL));
    CHECK(trace_text_at("STATUS", 32.0f, 84.0f));
    CHECK(trace_text_at_color("OFF", 32.0f, 108.0f, C_DIM));
    CHECK(trace_has_text_role("OFF", TEXT_HERO));
    CHECK(!trace_has_rect_any(28.0f, 108.0f,
                              font_width_role(TEXT_HERO, "OFF",
                                              TEXT_TRACK_NONE) +
                                  8.0f,
                              TEXT_PX));
    CHECK(trace_text_at("FTP://", 32.0f, 166.5f));
    CHECK(trace_has_text_role("FTP://", TEXT_LABEL));
    float ip_x = 32.0f + font_width_role(TEXT_LABEL, "FTP://", TEXT_TRACK_NONE) + 8.0f;
    CHECK(trace_text_at("192.168.1.10", ip_x, 156.0f));
    CHECK(trace_has_text_role("192.168.1.10", TEXT_EMPHASIS));
    CHECK(trace_text_at(":1337",
                        ip_x + font_width_role(TEXT_EMPHASIS, "192.168.1.10", TEXT_TRACK_NONE) + 6.0f,
                        166.5f));
    CHECK(trace_text_at("PORT", 32.0f, 214.0f));
    CHECK(trace_has_text_role("PORT", TEXT_TITLE));
    CHECK(trace_text_right("1337", 538.0f, 214.0f, TEXT_EMPHASIS, C_WHITE));
    CHECK(trace_text_at("CLIENTS", 32.0f, 244.0f));
    CHECK(trace_text_right("0", 538.0f, 244.0f, TEXT_EMPHASIS, C_WHITE));
    CHECK(trace_text_at("ACCESS", 32.0f, 274.0f));
    CHECK(trace_text_right("READ-WRITE", 538.0f, 274.0f, TEXT_EMPHASIS, C_WHITE));
    CHECK(trace_text_at("CLIENT", 596.0f, 84.0f));
    CHECK(trace_has_text("NO CLIENT"));
    CHECK(trace_text_at("NO CLIENT", 596.0f, 108.0f));
    CHECK(trace_text_at("UP TO 4 CLIENTS", 596.0f, 130.0f));
    CHECK(trace_text_at_color("START SERVER", 32.0f + (488.0f -
                              font_width_role(TEXT_TITLE, "START SERVER", TEXT_TRACK_NONE)) * 0.5f,
                              340.0f + (40.0f - font_height_role(TEXT_TITLE)) * 0.5f, C_FIELD));
    CHECK(trace_text_at_color("IDLE", 32.0f, 450.0f, C_DIM));
    CHECK(trace_has_text("SERVER OFF"));
    CHECK(trace_has_text_face("SERVER OFF", FONT_STENCIL));
    CHECK(trace_has_text("PORT 1337"));
    CHECK(trace_has_text("X TO START"));
    CHECK(trace_has_text_color("OFF", C_DIM));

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

    s_state.server.run = UI_SERVER_ON;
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
    CHECK(trace_text_right("CONNECTED", 928.0f, 84.0f, TEXT_LABEL, C_GREEN));
    CHECK(trace_text_at("192.168.1.50", 596.0f, 108.0f));
    CHECK(trace_text_at("UPLOAD", 596.0f, 130.0f));
    CHECK(trace_text_at_face("/UX0:/DATA/FILE.VPK",
                             596.0f + font_width_role(TEXT_TITLE, "UPLOAD", TEXT_TRACK_NONE) + 10.0f,
                             130.5f, FONT_SYSTEM));
    CHECK(trace_has_text("1.2 MB OF 29.5 MB"));
    CHECK(trace_text_at("UP TO 4 CLIENTS", 596.0f, 170.0f));
    CHECK(trace_has_text_color("1 CLIENT", C_WHITE));

    snprintf(s_state.server.client_addr,
             sizeof(s_state.server.client_addr), "fe80::1");
    render();
    CHECK(trace_has_text_role("fe80::1", TEXT_READING));

    s_state.server.run = UI_SERVER_OFF;
    s_state.server.clients = 0;
    s_state.server.client_active = 0;
    s_state.server.port_focus = 1;
    snprintf(s_state.server.error, sizeof(s_state.server.error),
             "PORT 1337 BUSY - ANOTHER SERVER MAY USE IT");
    render();
    CHECK(trace_text_at_color("PORT 1337 BUSY - ANOTHER SERVER MAY USE IT",
                              32.0f, 190.0f, C_RED));
    CHECK(trace_has_rect(26.0f, 210.0f, 2.0f, 30.0f, C_WHITE));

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
    CHECK(trace_text_at("--", 32.0f + font_width_role(TEXT_LABEL, "FTP://", TEXT_TRACK_NONE) + 8.0f, 156.0f));
}

static void test_confirm(void)
{
    setup();
    s_state.screen = UI_SCREEN_CONFIRM;
    UiConfirm *confirm = &s_state.confirm;
    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_DELETE;
    snprintf(confirm->title, sizeof(confirm->title), "DELETE 3 ITEMS");
    snprintf(confirm->context, sizeof(confirm->context), "UX0:/DATA/");
    snprintf(confirm->warning, sizeof(confirm->warning),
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

    CHECK(trace_has_rect(180.0f, 122.0f, 600.0f, 300.0f, C_PANEL));
    CHECK(trace_text_at("DELETE 3 ITEMS", 210.0f, 140.0f));
    CHECK(trace_text_at_face("UX0:/DATA/", 210.0f, 165.0f, FONT_SYSTEM));
    CHECK(trace_text_at_face("SCREENSHOTS/", 210.0f, 190.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("CONFIG.TXT", 210.0f, 214.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("NOTES.TXT", 210.0f, 238.5f, FONT_SYSTEM));
    CHECK(trace_text_right("DIR", 750.0f, 193.5f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at("4 ITEMS - 1.5 KB KNOWN", 210.0f, 314.0f));
    CHECK(trace_has_text_face("4 ITEMS - 1.5 KB KNOWN", FONT_STENCIL));
    CHECK(trace_text_at_color("THIS CANNOT BE UNDONE.", 210.0f, 336.0f,
                              C_YELLOW));
    CHECK(trace_has_text("CANCEL"));
    CHECK(trace_has_text("DELETE"));
    CHECK(trace_has_line(256.0f, 362.0f, 464.0f, 362.0f, C_WHITE));

    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_CONFLICT;
    snprintf(confirm->title, sizeof(confirm->title),
             "2 DESTINATIONS EXIST");
    snprintf(confirm->context, sizeof(confirm->context),
             "UPLOADING 5 ITEMS");
    snprintf(confirm->warning, sizeof(confirm->warning),
             "THE REPLACED FILES CANNOT BE RESTORED.");
    confirm->item_count = 5;
    confirm->existing_count = 2;
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_SKIP;
    confirm->choices[2] = UI_CHOICE_OVERWRITE;
    confirm->choice_count = 3;
    render();
    CHECK(trace_text_at("2 OF 5 DESTINATIONS ALREADY EXIST.", 210.0f, 196.0f));
    CHECK(trace_text_at("SKIP KEEPS THE EXISTING FILES.", 210.0f, 220.0f));
    CHECK(trace_text_at("OVERWRITE REPLACES THEM.", 210.0f, 244.0f));
    CHECK(trace_text_at_color("THE REPLACED FILES CANNOT BE RESTORED.",
                              210.0f, 336.0f, C_YELLOW));
    CHECK(trace_has_text("SKIP EXISTING"));
    CHECK(trace_has_text("OVERWRITE ALL"));
    CHECK(trace_has_text("CANCEL"));

    /* R16/KTD6: the duplicate question keeps its context, warning, and list
     * together, with CANCEL focused first and SAVE DUPLICATES as the yellow
     * commit. */
    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_DUPLICATE;
    snprintf(confirm->title, sizeof(confirm->title), "ITEMS ALREADY HERE");
    snprintf(confirm->context, sizeof(confirm->context), "ux0:data");
    snprintf(confirm->warning, sizeof(confirm->warning),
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
    CHECK(trace_text_at("ITEMS ALREADY HERE", 210.0f, 140.0f));
    CHECK(trace_text_at_face("ux0:data", 210.0f, 165.0f, FONT_SYSTEM));
    CHECK(trace_text_at_face("A.TXT", 210.0f, 190.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("B.TXT", 210.0f, 214.5, FONT_SYSTEM));
    CHECK(trace_text_right("STAYS", 750.0f, 217.5f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at_color("SAVE DUPLICATES KEEPS THE ORIGINAL.", 210.0f,
                              336.0f, C_YELLOW));
    CHECK(trace_has_text("CANCEL"));
    CHECK(trace_has_text("SAVE DUPLICATES"));
    /* Two slabs: CANCEL focused first, SAVE DUPLICATES painted yellow. */
    CHECK(trace_has_line(256.0f, 362.0f, 464.0f, 362.0f, C_WHITE));
    CHECK(trace_has_rect(500.0f, 366.0f, 200.0f, 40.0f, C_YELLOW));

    /* R15: the move question names the roots and the walk's count, and its
     * warning is the one rule that keeps every source when anything is
     * missing. */
    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_MOVE;
    snprintf(confirm->title, sizeof(confirm->title), "MOVE");
    snprintf(confirm->context, sizeof(confirm->context), "4 ENTRIES");
    snprintf(confirm->warning, sizeof(confirm->warning),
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
    CHECK(trace_text_at("MOVE", 210.0f, 140.0f));
    CHECK(trace_text_at_face("4 ENTRIES", 210.0f, 164.5f, FONT_STENCIL));
    CHECK(trace_text_at_face("SRC", 210.0f, 190.5f, FONT_SYSTEM));
    CHECK(trace_text_at_face("OTHER", 210.0f, 214.5, FONT_SYSTEM));
    CHECK(trace_text_right("DIR", 750.0f, 193.5f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at("2 ITEMS", 210.0f, 314.0f));
    CHECK(trace_text_at_color(
        "IF ANY ENTRY IS SKIPPED OR UNVERIFIED, NO SOURCE IS DELETED.",
        210.0f, 336.0f, C_YELLOW));
    CHECK(trace_has_text("CANCEL"));
    CHECK(trace_has_text("MOVE"));
    CHECK(trace_has_rect(500.0f, 366.0f, 200.0f, 40.0f, C_YELLOW));

    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_CANCEL_XFER;
    snprintf(confirm->title, sizeof(confirm->title), "CANCEL THE TRANSFER");
    snprintf(confirm->context, sizeof(confirm->context), "FILE.BIN");
    snprintf(confirm->warning, sizeof(confirm->warning),
             "THE TRANSFERRED FILE IS REMOVED.");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_CANCEL;
    confirm->choice_count = 2;
    render();
    CHECK(trace_text_at("CANCEL THE TRANSFER", 210.0f, 140.0f));
    CHECK(trace_text_at_face("FILE.BIN", 210.0f, 196.5f, FONT_SYSTEM));
    CHECK(trace_has_text("KEEP DOWNLOADING"));
    CHECK(trace_text_at("KEEP LEAVES IT RUNNING.", 210.0f, 220.0f));
    CHECK(trace_text_at_color("THE TRANSFERRED FILE IS REMOVED.", 210.0f,
                              336.0f, C_YELLOW));

    /* R3: the phase copy rides the same warning slot. */
    snprintf(confirm->warning, sizeof(confirm->warning),
             "THE COPIES STAY. NO SOURCE IS DELETED.");
    render();
    CHECK(trace_text_at_color("THE COPIES STAY. NO SOURCE IS DELETED.", 210.0f,
                              336.0f, C_YELLOW));

    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_STOP_SERVER;
    snprintf(confirm->title, sizeof(confirm->title), "STOP THE SERVER");
    snprintf(confirm->context, sizeof(confirm->context), "1 CLIENT");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_STOP;
    confirm->choice_count = 2;
    render();
    CHECK(trace_text_at("STOP THE SERVER", 210.0f, 140.0f));
    CHECK(trace_has_text("KEEP RUNNING"));
    CHECK(trace_has_text("STOP SERVER"));
    CHECK(trace_text_at_face("1 CLIENT", 210.0f, 196.0f, FONT_STENCIL));
    CHECK(trace_text_at("THE WRITE IS INTERRUPTED.", 210.0f, 220.0f));

    /* The app's server-transfer context is a label plus the name: the label
       stays stencil and the name takes the reading face on both lines. */
    snprintf(confirm->context_label, sizeof(confirm->context_label),
             "DOWNLOAD");
    snprintf(confirm->context, sizeof(confirm->context), "FILE.BIN");
    render();
    CHECK(trace_text_at_face("DOWNLOAD", 210.0f, 164.5f, FONT_STENCIL));
    CHECK(trace_has_text_role("FILE.BIN", TEXT_READING));
    CHECK(trace_text_at_face("DOWNLOAD", 210.0f, 196.0f, FONT_STENCIL));
    CHECK(trace_has_text_role("FILE.BIN", TEXT_READING));

    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_DISCARD;
    snprintf(confirm->title, sizeof(confirm->title), "DISCARD CHANGES");
    snprintf(confirm->context, sizeof(confirm->context), "HOME NAS");
    confirm->choices[0] = UI_CHOICE_KEEP;
    confirm->choices[1] = UI_CHOICE_DISCARD;
    confirm->choice_count = 2;
    render();
    CHECK(trace_text_at_color("UNSAVED CHANGES ARE LOST.", 210.0f, 196.0f,
                              C_YELLOW));
    CHECK(trace_has_text("KEEP EDITING"));
    CHECK(trace_has_text("DISCARD"));

    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_DELETE_SITE;
    snprintf(confirm->title, sizeof(confirm->title), "DELETE SITE");
    snprintf(confirm->warning, sizeof(confirm->warning),
             "THIS CANNOT BE UNDONE.");
    confirm->choices[0] = UI_CHOICE_CANCEL;
    confirm->choices[1] = UI_CHOICE_DELETE;
    confirm->choice_count = 2;
    render();
    CHECK(trace_text_at("DELETE SITE", 210.0f, 140.0f));
    CHECK(trace_text_at("THE SITE IS REMOVED FROM THE BOOK.", 210.0f, 196.0f));

    /* R24: a package row's Cross reports the install refusal. The panel names
     * the file, offers one CLOSE, and states nothing else. */
    memset(confirm, 0, sizeof(*confirm));
    confirm->kind = UI_CONFIRM_INSTALL;
    snprintf(confirm->title, sizeof(confirm->title),
             "INSTALLING APPLICATIONS IS NOT SUPPORTED");
    snprintf(confirm->context, sizeof(confirm->context),
             "ux0:data/GAME.VPK");
    confirm->choices[0] = UI_CHOICE_CLOSE;
    confirm->choice_count = 1;
    confirm->choice_focus = 0;
    render();
    CHECK(trace_text_at("INSTALLING APPLICATIONS IS NOT SUPPORTED", 210.0f,
                        140.0f));
    CHECK(trace_text_at_face("ux0:data/GAME.VPK", 210.0f, 165.0f,
                             FONT_SYSTEM));
    CHECK(trace_has_text("CLOSE"));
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
                         (float)frame.w - 1.0f - 14.0f, 31.0f, C_HAIR));
    CHECK(trace_has_rect((float)frame.x + (float)LAYOUT_CARD_BODY_INSET,
                         (float)frame.y + (float)LAYOUT_CARD_TITLE_H,
                         (float)frame.w -
                             2.0f * (float)LAYOUT_CARD_BODY_INSET,
                         1.0f, C_HAIR));

    title_top = (float)frame.y + (float)LAYOUT_CARD_TITLE_BASELINE -
                font_ascent_role(TEXT_TITLE);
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
                         (float)frame.w - 1.0f - 14.0f, 31.0f, C_HAIR));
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
            strcmp(s_trace_text[i].text, "O") == 0)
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
    float gw = font_width_role(TEXT_SMALL, glyph, TEXT_TRACK_NONE);
    return trace_text_at_color(glyph, x + (18.0f - gw) * 0.5f, 512.0f,
                               C_WHITE);
}

static float legend_key(const char *glyph, const char *label, float x)
{
    CHECK(keycap_glyph_at(glyph, x));
    CHECK(legend_label_at(label, x + 22.0f));
    return x + 22.0f + font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) +
           18.0f;
}

static void legend_expect(const char *key1, const char *label1,
                          const char *key2, const char *label2, int scroll)
{
    float x = (float)LAYOUT_MARGIN;
    int runs = 0;

    if (label1 != NULL) {
        x = legend_key(key1, label1, x);
        runs++;
    }
    if (label2 != NULL) {
        x = legend_key(key2, label2, x);
        runs++;
    }
    if (scroll) {
        CHECK(legend_label_at("STICK SCROLL", x));
        runs++;
    }
    CHECK(legend_run_count() == runs);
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

    setup();
    s_state.screen = UI_SCREEN_WORKSPACE;
    s_state.active_pane = UI_PANE_LOCAL;
    s_state.panes[UI_PANE_LOCAL].selected = 1;

    /* R3: the card covers the pane region, the band names the pane, folder,
     * ROW n OF m, the bound row's name, and its size and type. */
    preview_band(UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    render();
    CHECK(trace_has_rect(18.0f, 76.0f, 924.0f, 352.0f, C_PANEL));
    CHECK(trace_count_text_color("LOCAL", C_YELLOW) == 1); /* the band; the covered panes are skipped */
    CHECK(trace_has_text_role("LOCAL", TEXT_TITLE));
    CHECK(trace_text_right("ROW 2 OF 3", 928.0f, 80.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_at_face("ux0:data/PHOTOS", 32.0f, 99.0f, FONT_SYSTEM));
    CHECK(trace_has_text_role("ux0:data/PHOTOS", TEXT_READING));
    CHECK(trace_text_at("PHOTO.JPG", 32.0f, 126.0f));
    CHECK(trace_has_text_role("PHOTO.JPG", TEXT_READING));
    CHECK(trace_text_right("4.5 MB  FILE", 928.0f, 129.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_has_text_role("4.5 MB  FILE", TEXT_LABEL));
    CHECK(trace_has_text("DECODING"));
    CHECK(trace_has_text_role("DECODING", TEXT_READING));

    preview_band(UI_PREVIEW_DECODING,
                 "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT", UI_ROW_FILE, 1, 1);
    render();
    CHECK(trace_has_text_face("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT",
                              FONT_SYSTEM));
    CHECK(trace_has_text_face_px("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.TXT",
                                 FONT_SYSTEM, 18.0f));
    legend_expect("O", "CLOSE", NULL, NULL, 0);
    /* R3: the dock and the legend stay visible under the card. */
    CHECK(trace_has_rect(18.0f, 440.0f, 924.0f, 64.0f, C_PANEL));

    /* The slot label names the right local view (R3). */
    preview_band(UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    s_state.right_view = UI_PANE_LOCAL_RIGHT;
    s_state.preview.pane = UI_PANE_LOCAL_RIGHT;
    snprintf(s_state.panes[UI_PANE_LOCAL_RIGHT].path,
             sizeof(s_state.panes[UI_PANE_LOCAL_RIGHT].path), "ur0:data");
    ui_state_set_rows(&s_state, UI_PANE_LOCAL_RIGHT, s_rows, 3, 0);
    s_state.panes[UI_PANE_LOCAL_RIGHT].selected = 1;
    render();
    CHECK(trace_text_at("LOCAL RIGHT", 32.0f, 80.0f));
    CHECK(trace_text_right("ROW 2 OF 3", 928.0f, 80.0f, TEXT_LABEL, C_DIM));
    s_state.right_view = UI_PANE_REMOTE;

    preview_band(UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    s_state.preview.pane = UI_PANE_REMOTE;
    snprintf(s_state.preview.folder, sizeof(s_state.preview.folder), "/GNU/");
    render();
    CHECK(trace_text_at("REMOTE", 32.0f, 80.0f));

    preview_band(UI_PREVIEW_READING, "INBOX", UI_ROW_DIR, 0, 0);
    render();
    CHECK(trace_has_text("READING"));
    CHECK(trace_count_text_color("INBOX", C_DIM) == 1);
    legend_expect("O", "CLOSE", NULL, NULL, 0);

    preview_band(UI_PREVIEW_QUEUED, "EMACS.TAR.XZ", UI_ROW_FILE, 124465971, 1);
    render();
    CHECK(trace_has_text("WAITING FOR NETWORK LANE"));
    legend_expect("O", "CANCEL", NULL, NULL, 0);

    /* Fetching text draws the prefix and offers the stick only when it
     * scrolls; the same body without scroll metadata stays inert (R22). */
    preview_band(UI_PREVIEW_FETCHING_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    preview_text_payload("ALPHA\nBRAVO\nCHARLIE\n");
    render();
    CHECK(trace_has_text("ALPHA"));
    CHECK(trace_has_text("CHARLIE"));
    legend_expect("O", "CANCEL", NULL, NULL, 0);

    preview_band(UI_PREVIEW_FETCHING_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    preview_text_payload(LINES);
    s_state.preview.scroll_max = 3;
    render();
    CHECK(trace_has_text("FIRST LINE"));
    legend_expect("O", "CANCEL", NULL, NULL, 1);

    preview_band(UI_PREVIEW_FETCHING_IMAGE, "PHOTO.JPG", UI_ROW_FILE, 4821130,
                 1);
    {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.len = 1258292;
        ui_state_set_preview_payload(&s_state, &payload);
    }
    render();
    CHECK(trace_has_text("FETCHING 1.2 MB OF 4.5 MB"));
    legend_expect("O", "CANCEL", NULL, NULL, 0);

    preview_band(UI_PREVIEW_TRUNCATED, "BIG.BIN", UI_ROW_FILE, 0, 0);
    preview_text_payload(LINES);
    s_state.preview.scroll_max = 3;
    render();
    CHECK(trace_has_text("FIRST LINE"));
    CHECK(trace_has_text("TRUNCATED AT 5 MB"));
    CHECK(trace_has_text_role("TRUNCATED AT 5 MB", TEXT_READING));
    legend_expect("O", "CLOSE", NULL, NULL, 0);

    /* R8/KTD13: the image body is one texture rectangle fitted inside it. */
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
    CHECK(trace_has_rect(352.0f, 158.0f, 256.0f, 256.0f, 0xFFFFFFFFu));
    CHECK(trace_count_texture_rect() == 1);
    legend_expect("O", "CLOSE", NULL, NULL, 0);
    draw_image_release();

    preview_band(UI_PREVIEW_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    preview_text_payload(LINES);
    s_state.preview.scroll_max = 3;
    render();
    CHECK(trace_has_text("FIRST LINE"));
    legend_expect("O", "CLOSE", NULL, NULL, 1);

    preview_band(UI_PREVIEW_HEX, "DATA.BIN", UI_ROW_FILE, 4, 1);
    preview_hex_payload("TEST");
    s_state.preview.scroll_max = 1;
    render();
    CHECK(trace_has_text("0000  54 45 53 54  TEST"));
    legend_expect("O", "CLOSE", NULL, NULL, 1);

    preview_band(UI_PREVIEW_EMPTY, "EMPTY.TXT", UI_ROW_FILE, 0, 1);
    render();
    CHECK(trace_has_text("EMPTY FILE"));
    legend_expect("O", "CLOSE", NULL, NULL, 0);

    /* R20: a folder peek lists entries under its breadcrumb and opens. */
    preview_band(UI_PREVIEW_FOLDER, "GAMES", UI_ROW_DIR, 0, 0);
    preview_entry(0, "A.TXT", 0, 1229, 1);
    preview_entry(1, "SAVES", 1, 0, 0);
    preview_entries_payload(2, 2);
    render();
    CHECK(trace_text_at_face("ux0:data/PHOTOS/GAMES", 32.0f, 158.0f,
                             FONT_SYSTEM));
    CHECK(trace_text_at("A.TXT", 74.0f, 192.5f));
    CHECK(trace_has_text_role("A.TXT", TEXT_READING));
    CHECK(trace_has_text_role("1.2 KB  FILE", TEXT_READING));
    legend_expect("X", "OPEN", "O", "CLOSE", 0);

    preview_band(UI_PREVIEW_UP, "..", UI_ROW_UP, 0, 0);
    snprintf(s_state.preview.path, sizeof(s_state.preview.path), "ux0:data");
    preview_entry(0, "PHOTOS", 1, 0, 0);
    preview_entries_payload(1, 1);
    render();
    CHECK(trace_text_at_face("ux0:data", 32.0f, 158.0f, FONT_SYSTEM));
    legend_expect("X", "UP", "O", "CLOSE", 0);

    preview_band(UI_PREVIEW_EMPTY_FOLDER, "EMPTY", UI_ROW_DIR, 0, 0);
    render();
    CHECK(trace_has_text("EMPTY FOLDER"));
    legend_expect("X", "OPEN", "O", "CLOSE", 0);

    /* R10: an archive listing carries its breadcrumb and entry cursor. */
    preview_band(UI_PREVIEW_ARCHIVE_SUB, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    s_state.preview.archive_depth = 1;
    s_state.preview.entry_selected = 1;
    preview_entry(0, "DOCS/README.TXT", 0, 2048, 1);
    preview_entry(1, "DOCS/HELP.TXT", 0, 1024, 1);
    preview_entries_payload(2, 5);
    render();
    CHECK(trace_text_at_face("GAME.VPK / DOCS", 32.0f, 158.0f, FONT_SYSTEM));
    CHECK(trace_has_rect(32.0f, 214.0f, 896.0f, 30.0f, C_CYAN));
    CHECK(trace_text_at("HELP.TXT", 74.0f, 222.5f));
    CHECK(trace_text_right("1.0 KB  FILE", 928.0f, 129.0f, TEXT_LABEL, C_DIM));
    CHECK(trace_text_right("ROW 2 OF 5", 928.0f, 80.0f, TEXT_LABEL, C_DIM));
    legend_expect("X", "OPEN", "O", "BACK", 0);

    preview_band(UI_PREVIEW_ARCHIVE_ROOT, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    s_state.preview.entry_selected = 0;
    preview_entry(0, "DOCS/", 1, 0, 0);
    preview_entry(1, "README.TXT", 0, 512, 1);
    preview_entries_payload(2, 2);
    render();
    CHECK(trace_text_at_face("GAME.VPK", 32.0f, 158.0f, FONT_SYSTEM));
    legend_expect("X", "OPEN", "O", "CLOSE", 0);

    preview_band(UI_PREVIEW_ARCHIVE_ENTRY, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    s_state.preview.archive_depth = 1;
    s_state.preview.entry_selected = 1;
    preview_entry(0, "DOCS/README.TXT", 0, 2048, 1);
    preview_entry(1, "DOCS/HELP.TXT", 0, 1024, 1);
    preview_entry_text_payload("HELP BODY\n", 2, 5);
    render();
    CHECK(trace_text_at_face("GAME.VPK / DOCS", 32.0f, 158.0f, FONT_SYSTEM));
    CHECK(trace_has_text("HELP BODY"));
    legend_expect("O", "BACK", NULL, NULL, 0);

    preview_band(UI_PREVIEW_ARCHIVE_EMPTY, "EMPTY.ZIP", UI_ROW_FILE, 22, 1);
    render();
    CHECK(trace_has_text("EMPTY ARCHIVE - 0 ENTRIES"));
    legend_expect("O", "CLOSE", NULL, NULL, 0);

    preview_band(UI_PREVIEW_PACKAGE, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    preview_entry(0, "EBOOT.BIN", 0, 4096, 1);
    preview_entries_payload(1, 1);
    render();
    CHECK(trace_text_at_face("GAME.VPK", 32.0f, 158.0f, FONT_SYSTEM));
    legend_expect("X", "OPEN", "O", "CLOSE", 0);

    preview_band(UI_PREVIEW_PACKAGE_UNLISTABLE, "GAME.PKG", UI_ROW_FILE, 303202,
                 1);
    render();
    CHECK(trace_has_text("PACKAGE CONTENTS CANNOT BE LISTED"));
    legend_expect("O", "CLOSE", NULL, NULL, 0);

    preview_band(UI_PREVIEW_REFUSED, "GAMES", UI_ROW_DIR, 0, 0);
    render();
    CHECK(trace_has_text("NETWORK BUSY"));
    legend_expect("X", "OPEN", "O", "CLOSE", 0);

    preview_band(UI_PREVIEW_FAILURE, "BROKEN.BIN", UI_ROW_FILE, 0, 0);
    snprintf(s_state.preview.reason, sizeof(s_state.preview.reason),
             "SPOOL IS FULL");
    render();
    CHECK(trace_has_text("SPOOL IS FULL"));
    legend_expect("O", "CLOSE", NULL, NULL, 0);

    /* R23: no card is drawn over the ALL DRIVES root. */
    preview_band(UI_PREVIEW_TEXT, "NOTES.TXT", UI_ROW_FILE, 2458, 1);
    snprintf(s_state.panes[UI_PANE_LOCAL].path,
             sizeof(s_state.panes[UI_PANE_LOCAL].path), "*");
    render();
    CHECK(!trace_has_rect(18.0f, 76.0f, 924.0f, 352.0f, C_PANEL));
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

int main(void)
{
    test_sites();
    test_dock_message();
    test_editor();
    test_actions();
    test_server();
    test_confirm();
    test_card_shell();
    test_textentry();
    test_preview();
    test_font_failure_render();

    if (s_failures != 0) {
        fprintf(stderr, "test_render_screens: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_render_screens: OK\n");
    return 0;
}
