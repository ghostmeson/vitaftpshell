/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "core/uistate.h"
#include "gfx/draw.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/card.h"
#include "ui/render.h"
#include "vita2d.h"

/*
 * Host preview. Every settled state is built from a UiState and drawn through
 * the real screen layer and the software vita2d shim, then written as a PNG.
 * This is evidence that the screens render from state alone, not a golden
 * image.
 *
 * Run with tools/preview/run.sh [output-dir] [scale]; scale 2 writes
 * 1920x1088 captures of the same states.
 */

static int s_files;

static void be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void png_chunk(FILE *f, const char *type, const uint8_t *data,
                      uint32_t len)
{
    uint8_t hdr[8];
    be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    fwrite(hdr, 1, sizeof(hdr), f);
    if (len > 0)
        fwrite(data, 1, len, f);

    uint32_t c = (uint32_t)crc32(0L, Z_NULL, 0);
    c = (uint32_t)crc32(c, (const Bytef *)type, 4);
    if (len > 0)
        c = (uint32_t)crc32(c, data, len);

    uint8_t cb[4];
    be32(cb, c);
    fwrite(cb, 1, sizeof(cb), f);
}

static int write_png(const char *path)
{
    int w = preview_width();
    int h = preview_height();
    const uint32_t *fb = preview_pixels();

    size_t stride = 1 + (size_t)w * 3;
    size_t raw_len = (size_t)h * stride;
    uint8_t *raw = malloc(raw_len);
    if (raw == NULL)
        return 0;

    for (int y = 0; y < h; ++y) {
        uint8_t *row = raw + (size_t)y * stride;
        row[0] = 0;
        for (int x = 0; x < w; ++x) {
            uint32_t c = fb[(size_t)y * (size_t)w + (size_t)x];
            row[1 + x * 3 + 0] = (uint8_t)(c & 0xFF);
            row[1 + x * 3 + 1] = (uint8_t)((c >> 8) & 0xFF);
            row[1 + x * 3 + 2] = (uint8_t)((c >> 16) & 0xFF);
        }
    }

    uLongf comp_len = compressBound((uLong)raw_len);
    uint8_t *comp = malloc(comp_len);
    if (comp == NULL) {
        free(raw);
        return 0;
    }
    if (compress2(comp, &comp_len, raw, (uLong)raw_len, 9) != Z_OK) {
        free(raw);
        free(comp);
        return 0;
    }

    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        free(raw);
        free(comp);
        return 0;
    }

    static const uint8_t SIG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    fwrite(SIG, 1, sizeof(SIG), f);

    uint8_t ihdr[13];
    be32(ihdr, (uint32_t)w);
    be32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8;
    ihdr[9] = 2;
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;

    png_chunk(f, "IHDR", ihdr, sizeof(ihdr));
    png_chunk(f, "IDAT", comp, (uint32_t)comp_len);
    png_chunk(f, "IEND", NULL, 0);

    fclose(f);
    free(raw);
    free(comp);
    return 1;
}

static int layout_is_inside(void)
{
    for (int s = 0; s < LAYOUT_SURFACE_COUNT; ++s) {
        unsigned n = 0;
        const LayoutRect *r = layout_regions((LayoutSurface)s, &n);
        for (unsigned i = 0; i < n; ++i) {
            if (r[i].x < 0 || r[i].y < 0 || r[i].w < 0 || r[i].h < 0 ||
                r[i].x + r[i].w > LAYOUT_SCREEN_W ||
                r[i].y + r[i].h > LAYOUT_SCREEN_H) {
                fprintf(stderr, "layout: %s region %u escapes the field\n",
                        layout_surface_name((LayoutSurface)s), i);
                return 0;
            }
        }
    }
    return 1;
}

static const char *s_out_dir;

static void save_frame(const char *name)
{
    char path[1024];

    if (preview_draw_calls() == 0) {
        fprintf(stderr, "preview: %s drew nothing\n", name);
        return;
    }
    snprintf(path, sizeof(path), "%s/%s.png", s_out_dir, name);
    if (!write_png(path)) {
        fprintf(stderr, "preview: could not write %s\n", path);
        return;
    }
    s_files++;
    printf("preview: %s (%d draw calls)\n", path, preview_draw_calls());
}

static void save_state(const char *name, const UiState *state)
{
    preview_clear();
    preview_trace_reset();
    ui_render(state);
    save_frame(name);
}

static UiRow s_rows[16];
static UiMark s_local_marks[16];
static UiMark s_remote_marks[16];
static UiMark s_local_right_marks[16];

static void row(int i, const char *name, UiRowType type, uint64_t size,
                int known, int risk)
{
    memset(&s_rows[i], 0, sizeof(s_rows[i]));
    snprintf(s_rows[i].name, sizeof(s_rows[i].name), "%s", name);
    s_rows[i].type = (uint8_t)type;
    s_rows[i].size = size;
    s_rows[i].size_known = known;
    s_rows[i].risk = (uint8_t)risk;
}

static void base(UiState *state)
{
    memset(state, 0, sizeof(*state));
    memset(s_rows, 0, sizeof(s_rows));
    memset(s_local_marks, 0, sizeof(s_local_marks));
    memset(s_remote_marks, 0, sizeof(s_remote_marks));
    memset(s_local_right_marks, 0, sizeof(s_local_right_marks));

    UiMark *marks[UI_PANE_COUNT] = {s_local_marks, s_remote_marks,
                                    s_local_right_marks};
    int caps[UI_PANE_COUNT] = {16, 16, 16};
    ui_state_init(state, marks, caps);

    row(0, "..", UI_ROW_UP, 0, 0, 0);
    row(1, "VITAFTPSHELL", UI_ROW_DIR, 0, 0, 0);
    row(2, "VITASHELL", UI_ROW_DIR, 0, 0, 0);
    row(3, "ADRENALINE", UI_ROW_DIR, 0, 0, 0);
    row(4, "EMULATORS", UI_ROW_DIR, 0, 0, 0);
    row(5, "README", UI_ROW_FILE, 2458, 1, 0);
    row(6, "EMACS-29.4.TAR.XZ", UI_ROW_FILE, 124465971, 1, 0);
    row(7, "EMACS-29.3.TAR.XZ", UI_ROW_FILE, 121844121, 1, 0);
    row(8, "SHA256SUMS", UI_ROW_FILE, 1126, 1, 0);

    ui_state_set_rows(state, UI_PANE_LOCAL, s_rows, 9, 0);
    ui_state_set_rows(state, UI_PANE_REMOTE, s_rows, 9, 0);

    UiPaneState *local = &state->panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path), "ux0:data");
    snprintf(local->free_text, sizeof(local->free_text), "23.4 GB");
    local->free_known = 1;
    local->selected = 1;

    UiPaneState *remote = &state->panes[UI_PANE_REMOTE];
    remote->connected = 1;
    snprintf(remote->path, sizeof(remote->path), "/GNU/");
    snprintf(remote->site, sizeof(remote->site), "FTP.GNU.ORG");
    remote->selected = 4;

    snprintf(state->site_name, sizeof(state->site_name), "FTP.GNU.ORG");
    snprintf(state->site_host, sizeof(state->site_host), "ftp.gnu.org");
    state->site_port = 21;
    state->site_known = 1;

    state->server.run = UI_SERVER_ON;
    state->server.clients = 1;
    state->server.port = 1337;
    snprintf(state->server.address, sizeof(state->server.address),
             "192.168.1.10");
    state->server.address_known = 1;
}

static void workspace_states(void)
{
    UiState state;

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.dock.state = UI_DOCK_IDLE;
    snprintf(state.dock.message, sizeof(state.dock.message), "IDLE");
    state.panes[UI_PANE_REMOTE].mark_count = 2;
    snprintf(s_remote_marks[0].path.text, sizeof(s_remote_marks[0].path.text),
             "/GNU/README");
    s_remote_marks[0].size = 2458;
    s_remote_marks[0].size_known = 1;
    snprintf(s_remote_marks[1].path.text, sizeof(s_remote_marks[1].path.text),
             "/GNU/EMACS-29.4.TAR.XZ");
    s_remote_marks[1].size = 124465971;
    s_remote_marks[1].size_known = 1;
    state.panes[UI_PANE_REMOTE].marked_bytes = 124468429;
    state.panes[UI_PANE_REMOTE].marked_bytes_known = 1;
    save_state("workspace-idle", &state);

    /* The right slot holding the second local view. The ACTIONS switch is a
     * reducer action (U4), so this workspace state constructs the view
     * directly. */
    base(&state);
    state.right_view = UI_PANE_LOCAL_RIGHT;
    state.active_pane = UI_PANE_LOCAL_RIGHT;
    UiPaneState *right = &state.panes[UI_PANE_LOCAL_RIGHT];
    snprintf(right->path, sizeof(right->path), "ur0:data");
    snprintf(right->free_text, sizeof(right->free_text), "3.1 GB");
    right->free_known = 1;
    right->selected = 2;
    ui_state_set_rows(&state, UI_PANE_LOCAL_RIGHT, s_rows, 9, 0);
    state.dock.state = UI_DOCK_IDLE;
    snprintf(state.dock.message, sizeof(state.dock.message), "IDLE");
    save_state("workspace-local-local", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.dock.state = UI_DOCK_ACTIVE;
    state.dock.active = 1;
    state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(state.dock.name, sizeof(state.dock.name), "EMACS-29.4.TAR.XZ");
    state.dock.done = 52219084;
    state.dock.total = 124465971;
    state.dock.total_known = 1;
    state.dock.item_index = 1;
    state.dock.item_total = 2;
    state.dock.rate = 1887437;
    state.dock.rate_known = 1;
    state.dock.elapsed_ms = 27600;
    state.dock.elapsed_known = 1;
    save_state("workspace-active", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.dock.state = UI_DOCK_DONE;
    state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(state.dock.name, sizeof(state.dock.name), "EMACS-29.4.TAR.XZ");
    state.dock.done = 124465971;
    state.dock.total = 124465971;
    state.dock.total_known = 1;
    state.dock.item_index = 2;
    state.dock.item_total = 2;
    state.dock.elapsed_ms = 64000;
    state.dock.elapsed_known = 1;
    state.dock.rate = 1887437;
    state.dock.rate_known = 1;
    save_state("workspace-done", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.dock.state = UI_DOCK_FAILED;
    state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(state.dock.name, sizeof(state.dock.name), "EMACS-29.4.TAR.XZ");
    snprintf(state.dock.message, sizeof(state.dock.message),
             "DATA CONNECTION TIMED OUT  -  RUN IT AGAIN");
    state.dock.done = 52219084;
    state.dock.total = 124465971;
    state.dock.total_known = 1;
    state.dock.item_index = 1;
    state.dock.item_total = 2;
    state.dock.focused = 1;
    save_state("workspace-failed", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.dock.state = UI_DOCK_FAILED;
    state.dock.direction = XFER_DIR_DOWNLOAD;
    state.dock.file_kept = 1;
    snprintf(state.dock.name, sizeof(state.dock.name), "EMACS-29.4.TAR.XZ");
    snprintf(state.dock.message, sizeof(state.dock.message),
             "FINAL REPLY MISSING");
    state.dock.done = 124465971;
    state.dock.total = 124465971;
    state.dock.total_known = 1;
    state.dock.item_index = 1;
    state.dock.item_total = 1;
    save_state("workspace-kept", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.dock.active = 1;
    state.dock.state = UI_DOCK_ACTIVE;
    state.dock.direction = XFER_DIR_DOWNLOAD;
    snprintf(state.dock.name, sizeof(state.dock.name), "EMACS-29.4.TAR.XZ");
    state.dock.done = 52219084;
    state.dock.total = 124465971;
    state.dock.total_known = 1;
    state.dock.item_index = 1;
    state.dock.item_total = 2;
    state.dock.rate = 1887437;
    state.dock.rate_known = 1;
    state.local_dock.active = 1;
    state.local_dock.state = UI_DOCK_ACTIVE;
    state.local_dock.direction = XFER_DIR_LOCAL_COPY;
    snprintf(state.local_dock.name, sizeof(state.local_dock.name),
             "GBS/TRACKS");
    state.local_dock.item_index = 2;
    state.local_dock.item_total = 6;
    state.local_shown = 1;
    state.dock_primary = UI_DOCK_LANE_NETWORK;
    save_state("workspace-two-lanes", &state);

    base(&state);
    state.local_shown = 1;
    state.local_dock.waiting = 1;
    state.local_dock.direction = XFER_DIR_LOCAL_COPY;
    state.dock_primary = UI_DOCK_LANE_LOCAL;
    save_state("workspace-waiting", &state);

    /* U4: the install lane in its PROMOTING phase. The package utility has no
     * byte denominator, so the phase word and the package name are the whole
     * readout (R17, D124). */
    base(&state);
    state.local_shown = 1;
    state.dock_primary = UI_DOCK_LANE_LOCAL;
    UiDock *install_dock = &state.local_dock;
    install_dock->active = 1;
    install_dock->state = UI_DOCK_ACTIVE;
    install_dock->direction = XFER_DIR_LOCAL_INSTALL;
    snprintf(install_dock->name, sizeof(install_dock->name), "GAME.VPK");
    install_dock->item_index = 2;
    install_dock->item_total = 5;
    install_dock->done = 1024;
    install_dock->total = 4096;
    install_dock->total_known = 1;
    install_dock->phase = XFER_PHASE_VERIFY;
    install_dock->phase_known = 1;
    save_state("dock-promoting", &state);

    base(&state);
    state.active_pane = UI_PANE_LOCAL;
    state.panes[UI_PANE_LOCAL].empty = 1;
    state.panes[UI_PANE_LOCAL].row_count = 0;
    state.panes[UI_PANE_LOCAL].rows = NULL;
    state.dock.state = UI_DOCK_IDLE;
    save_state("workspace-empty", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.panes[UI_PANE_REMOTE].loading = 1;
    state.panes[UI_PANE_REMOTE].rows = NULL;
    state.panes[UI_PANE_REMOTE].row_count = 0;
    state.dock.state = UI_DOCK_IDLE;
    save_state("workspace-reading", &state);

    base(&state);
    state.active_pane = UI_PANE_REMOTE;
    state.panes[UI_PANE_REMOTE].session_lost = 1;
    state.panes[UI_PANE_REMOTE].connected = 0;
    snprintf(state.panes[UI_PANE_REMOTE].error,
             sizeof(state.panes[UI_PANE_REMOTE].error),
             "THE SERVER CLOSED THE CONTROL CHANNEL");
    state.dock.state = UI_DOCK_IDLE;
    save_state("workspace-lost", &state);

    base(&state);
    state.active_pane = UI_PANE_LOCAL;
    state.panes[UI_PANE_REMOTE].connected = 0;
    state.panes[UI_PANE_REMOTE].session_lost = 0;
    state.dock.state = UI_DOCK_IDLE;
    save_state("workspace-no-session", &state);

    base(&state);
    state.font_ready = 0;
    draw_text_set_ready_for_test(0);
    save_state("workspace-font-failure", &state);
    draw_text_set_ready_for_test(1);
}

/* The reading face's proof: case-preserving names, accents, CJK, a tofu box,
 * a long name, and both paths fitted beside their readouts and the pane edge. */
static void reading_face_state(void)
{
    UiState state;

    base(&state);
    state.active_pane = UI_PANE_LOCAL;

    row(0, "..", UI_ROW_UP, 0, 0, 0);
    row(1, "Readme.md", UI_ROW_FILE, 2458, 1, 0);
    row(2, "README.md", UI_ROW_FILE, 2458, 1, 0);
    row(3, "R\xC3\xA9sum\xC3\xA9 \xC3\xA0 jour.TXT", UI_ROW_FILE, 1229, 1, 0);
    row(4, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", UI_ROW_DIR, 0, 0, 0);
    row(5, "\xF0\x9D\x84\x9E SONG.MID", UI_ROW_FILE, 4096, 1, 0);
    row(6, "A very long mixed-case name that has to be truncated.txt",
        UI_ROW_FILE, 13002343, 1, 0);
    row(7, "SHA256SUMS", UI_ROW_FILE, 1126, 1, 0);

    ui_state_set_rows(&state, UI_PANE_LOCAL, s_rows, 8, 0);
    ui_state_set_rows(&state, UI_PANE_REMOTE, s_rows, 8, 0);

    UiPaneState *local = &state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path),
             "ux0:data/SOME/VERY/LONG/PATH/THAT/KEEPS/GOING/AND/GOING");
    snprintf(local->free_text, sizeof(local->free_text), "23.4 GB");
    local->free_known = 1;
    local->selected = 3;

    UiPaneState *remote = &state.panes[UI_PANE_REMOTE];
    remote->connected = 1;
    snprintf(remote->site, sizeof(remote->site),
             "FTP.SOME.VERY.LONG.HOSTNAME.EXAMPLE.ORG");
    snprintf(remote->path, sizeof(remote->path),
             "/A/VERY/DEEP/DIRECTORY/THAT/GOES/ON/FOREVER/AND/EVER");
    remote->selected = 5;

    state.dock.state = UI_DOCK_IDLE;
    snprintf(state.dock.message, sizeof(state.dock.message), "IDLE");
    save_state("workspace-reading-face", &state);
}

/* The icon rail's proof: the storage classes, every category, the debris
 * aside, a marked row, a red risk row, and a selected row. */
static void icon_rail_states(void)
{
    UiState state;

    base(&state);
    state.active_pane = UI_PANE_LOCAL;
    row(0, "..", UI_ROW_UP, 0, 0, 0);
    row(1, "ux0:", UI_ROW_VOLUME, 0, 0, 0);
    row(2, "imc0:", UI_ROW_VOLUME, 0, 0, 0);
    row(3, "ur0:", UI_ROW_VOLUME, 0, 0, 0);
    row(4, "uma0:", UI_ROW_VOLUME, 0, 0, 0);
    row(5, "app0:", UI_ROW_VOLUME, 1, 0, 0);
    row(6, "gro0:", UI_ROW_VOLUME, 0, 0, 0);
    row(7, "grw0:", UI_ROW_VOLUME, 0, 0, 0);
    row(8, "GAMES", UI_ROW_DIR, 0, 0, 0);
    s_rows[5].readonly = 1;
    s_rows[6].readonly = 1;
    ui_state_set_rows(&state, UI_PANE_LOCAL, s_rows, 9, 0);
    snprintf(state.panes[UI_PANE_LOCAL].path,
             sizeof(state.panes[UI_PANE_LOCAL].path), "*");
    state.panes[UI_PANE_LOCAL].free_known = 0;
    state.panes[UI_PANE_LOCAL].selected = 1;

    row(10, "..", UI_ROW_UP, 0, 0, 0);
    row(11, "EMULATORS", UI_ROW_DIR, 0, 0, 0);
    row(12, "README", UI_ROW_FILE, 1126, 1, 0);
    ui_state_set_rows(&state, UI_PANE_REMOTE, s_rows + 10, 3, 0);
    state.panes[UI_PANE_REMOTE].connected = 1;
    snprintf(state.panes[UI_PANE_REMOTE].site,
             sizeof(state.panes[UI_PANE_REMOTE].site), "FTP.GNU.ORG");
    snprintf(state.panes[UI_PANE_REMOTE].path,
             sizeof(state.panes[UI_PANE_REMOTE].path), "/GNU/");
    state.panes[UI_PANE_REMOTE].selected = 1;
    save_state("workspace-icons-drives", &state);

    /* U4: the ALL DRIVES root the README names. The mounted rows for this
     * PCH-1000 are the original seven-mount set minus imc0:, which the model
     * does not expose (D125), and no ".." row belongs at the virtual root.
     * gro0: and app0: read DRIVE RO; savedata0: never appears. os0: and vs0:
     * stay out while their visibility is unverified. */
    base(&state);
    state.active_pane = UI_PANE_LOCAL;
    row(10, "ux0:", UI_ROW_VOLUME, 0, 0, 0);
    row(11, "ur0:", UI_ROW_VOLUME, 0, 0, 0);
    row(12, "uma0:", UI_ROW_VOLUME, 0, 0, 0);
    row(13, "gro0:", UI_ROW_VOLUME, 0, 0, 0);
    row(14, "grw0:", UI_ROW_VOLUME, 0, 0, 0);
    row(15, "app0:", UI_ROW_VOLUME, 0, 0, 0);
    s_rows[13].readonly = 1;
    s_rows[15].readonly = 1;
    ui_state_set_rows(&state, UI_PANE_LOCAL, s_rows + 10, 6, 0);
    snprintf(state.panes[UI_PANE_LOCAL].path,
             sizeof(state.panes[UI_PANE_LOCAL].path), "*");
    state.panes[UI_PANE_LOCAL].free_known = 0;
    state.panes[UI_PANE_LOCAL].selected = 0;
    save_state("workspace-drives-full", &state);

    base(&state);
    state.active_pane = UI_PANE_LOCAL;
    row(0, "NOTES.TXT", UI_ROW_FILE, 1229, 1, 0);
    row(1, "PHOTO.JPG", UI_ROW_FILE, 482113, 1, 0);
    row(2, "SONG.MP3", UI_ROW_FILE, 8388608, 1, 0);
    row(3, "MOVIE.MP4", UI_ROW_FILE, 734003200, 1, 0);
    row(4, "BUNDLE.TAR.GZ", UI_ROW_FILE, 124465971, 1, 0);
    row(5, "MAIN.C", UI_ROW_FILE, 2048, 1, 0);
    row(6, "APP.SELF", UI_ROW_FILE, 30932992, 1, 0);
    row(7, "PLUGIN.SKPRX", UI_ROW_FILE, 65536, 1, 0);
    row(8, "APP.VPK", UI_ROW_FILE, 303202, 1, 0);
    ui_state_set_rows(&state, UI_PANE_LOCAL, s_rows, 9, 0);
    UiPaneState *local = &state.panes[UI_PANE_LOCAL];
    snprintf(local->path, sizeof(local->path), "ux0:data/DOWNLOADS");
    snprintf(local->free_text, sizeof(local->free_text), "23.4 GB");
    local->free_known = 1;
    local->selected = 5;
    local->marks = s_local_marks;
    local->mark_count = 1;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/DOWNLOADS/NOTES.TXT");
    s_local_marks[0].size = 1229;
    s_local_marks[0].size_known = 1;

    row(9, "ROM.GBA", UI_ROW_FILE, 8388608, 1, 0);
    row(10, "GAME.ISO", UI_ROW_FILE, 734003200, 1, 0);
    row(11, "SETUP.EXE", UI_ROW_FILE, 482113, 1, 0);
    row(12, "README", UI_ROW_FILE, 1126, 1, 0);
    row(13, "MYSTERY.XYZ", UI_ROW_FILE, 4096, 1, 0);
    row(14, "K.BIN.VFTP.OLD", UI_ROW_FILE, 5, 1, 0);
    s_rows[14].debris = 1;
    row(15, "BOOT_CONFIG.TXT", UI_ROW_FILE, 4, 1, 1);
    ui_state_set_rows(&state, UI_PANE_REMOTE, s_rows + 9, 7, 0);
    state.panes[UI_PANE_REMOTE].connected = 1;
    snprintf(state.panes[UI_PANE_REMOTE].site,
             sizeof(state.panes[UI_PANE_REMOTE].site), "FTP.GNU.ORG");
    snprintf(state.panes[UI_PANE_REMOTE].path,
             sizeof(state.panes[UI_PANE_REMOTE].path), "/GNU/");
    state.panes[UI_PANE_REMOTE].selected = 1;
    save_state("workspace-icons-types", &state);
}

static void site_row(UiSiteList *list, int i, const char *name,
                     const char *host, int port, int anon, int password)
{
    UiSiteRow *row = &list->rows[i];
    memset(row, 0, sizeof(*row));
    snprintf(row->name, sizeof(row->name), "%s", name);
    snprintf(row->host, sizeof(row->host), "%s", host);
    row->port = (uint16_t)port;
    row->anonymous = anon;
    row->password_set = password;
    if (!anon)
        snprintf(row->username, sizeof(row->username), "user");
}

static void index_sites(UiState *state)
{
    state->sites.count = 3;
    state->sites.selected = 1;
    site_row(&state->sites, 0, "FTP.GNU.ORG", "ftp.gnu.org", 21, 1, 0);
    site_row(&state->sites, 1, "HOME NAS", "192.168.1.20", 2121, 0, 1);
    site_row(&state->sites, 2, "ARCHIVE", "archive.example", 21, 0, 1);
}

static void sites_states(void)
{
    UiState state;
    base(&state);
    state.screen = UI_SCREEN_SITES;
    index_sites(&state);
    save_state("sites-populated", &state);

    base(&state);
    state.screen = UI_SCREEN_SITES;
    state.sites.count = 1;
    state.sites.selected = 0;
    site_row(&state.sites, 0, "FTP.GNU.ORG", "ftp.gnu.org", 21, 1, 0);
    save_state("sites-first-run", &state);

    base(&state);
    state.screen = UI_SCREEN_SITES;
    state.sites.count = 0;
    save_state("sites-empty", &state);

    base(&state);
    state.screen = UI_SCREEN_SITES;
    index_sites(&state);
    state.sites.login_failed = 1;
    snprintf(state.sites.reply, sizeof(state.sites.reply),
             "530 LOGIN INCORRECT");
    save_state("sites-login-failed", &state);

    base(&state);
    state.screen = UI_SCREEN_SITES;
    index_sites(&state);
    state.sites.save_unavailable = 1;
    save_state("sites-save-unavailable", &state);

    base(&state);
    state.screen = UI_SCREEN_SITES;
    state.sites.count = 7;
    state.sites.selected = 6;
    state.sites.first = 1;
    for (int i = 0; i < 7; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "SITE%d", i);
        site_row(&state.sites, i, name, "host.test", 21, i == 0, 0);
    }
    save_state("sites-seven", &state);
}

static void editor_states(void)
{
    UiState state;

    base(&state);
    state.screen = UI_SCREEN_SITE_EDITOR;
    snprintf(state.editor.name, sizeof(state.editor.name), "NEW SITE");
    state.editor.port = 21;
    state.editor.anonymous = 1;
    state.editor.field = UI_FIELD_NAME;
    state.editor.new_site = 1;
    state.editor.dirty = 1;
    save_state("editor-new-anonymous", &state);

    base(&state);
    state.screen = UI_SCREEN_SITE_EDITOR;
    snprintf(state.editor.name, sizeof(state.editor.name), "HOME NAS");
    snprintf(state.editor.host, sizeof(state.editor.host), "192.168.1.20");
    state.editor.port = 2121;
    state.editor.username[0] = 'u';
    state.editor.password_set = 1;
    state.editor.field = UI_FIELD_HOST;
    save_state("editor-edit-clean", &state);

    base(&state);
    state.screen = UI_SCREEN_SITE_EDITOR;
    snprintf(state.editor.name, sizeof(state.editor.name), "HOME NAS");
    snprintf(state.editor.host, sizeof(state.editor.host), "192.168.1.20");
    state.editor.port = 2121;
    state.editor.password_set = 1;
    state.editor.field = UI_FIELD_NAME;
    state.editor.dirty = 1;
    snprintf(state.editor.error, sizeof(state.editor.error),
             "NAME IS REQUIRED");
    save_state("editor-invalid", &state);

    base(&state);
    state.screen = UI_SCREEN_SITE_EDITOR;
    snprintf(state.editor.name, sizeof(state.editor.name), "HOME NAS");
    snprintf(state.editor.host, sizeof(state.editor.host), "192.168.1.20");
    state.editor.port = 2121;
    state.editor.password_set = 1;
    state.editor.anonymous = 0;
    state.editor.field = UI_FIELD_PASSWORD;
    state.editor.new_site = 1;
    state.editor.dirty = 1;
    save_state("editor-first-save", &state);
}

static void server_states(void)
{
    UiState state;

    base(&state);
    state.screen = UI_SCREEN_SERVER;
    state.server.run = UI_SERVER_OFF;
    state.server.clients = 0;
    state.server.focus_start = 1;
    snprintf(state.server.address, sizeof(state.server.address),
             "192.168.1.10");
    state.server.address_known = 1;
    save_state("server-off", &state);

    base(&state);
    state.screen = UI_SCREEN_SERVER;
    state.server.run = UI_SERVER_STARTING;
    state.server.clients = 0;
    state.server.focus_start = 1;
    save_state("server-starting", &state);

    base(&state);
    state.screen = UI_SCREEN_SERVER;
    state.server.run = UI_SERVER_ON;
    state.server.clients = 0;
    state.server.focus_start = 1;
    save_state("server-on-idle", &state);

    base(&state);
    state.screen = UI_SCREEN_SERVER;
    state.server.run = UI_SERVER_ON;
    state.server.clients = 1;
    state.server.focus_start = 1;
    state.server.client_active = 1;
    snprintf(state.server.client_addr, sizeof(state.server.client_addr),
             "192.168.1.50");
    snprintf(state.server.client_op, sizeof(state.server.client_op), "UPLOAD");
    snprintf(state.server.client_path, sizeof(state.server.client_path),
             "/UX0:/DATA/FILE.VPK");
    state.server.client_bytes = 1258292;
    state.server.client_total = 30932992;
    state.server.client_total_known = 1;
    save_state("server-on-client", &state);

    base(&state);
    state.screen = UI_SCREEN_SERVER;
    state.server.run = UI_SERVER_OFF;
    state.server.port = 1337;
    /* The bind-failure focus is design evidence only: the server-state event
     * carries no error or refusal, so production cannot focus the port on a
     * bind failure until that signal lands. `focus_start = 0` renders the
     * documented port focus. */
    state.server.focus_start = 0;
    snprintf(state.server.error, sizeof(state.server.error),
             "PORT 1337 BUSY - ANOTHER SERVER MAY USE IT");
    save_state("server-bind-failed", &state);

    snprintf(state.server.error, sizeof(state.server.error),
             "port 1337 busy - another server may use it");
    save_state("server-bind-failed-lower", &state);

    base(&state);
    state.screen = UI_SCREEN_SERVER;
    state.server.run = UI_SERVER_OFF;
    state.server.address[0] = '\0';
    state.server.address_known = 0;
    state.server.focus_start = 1;
    snprintf(state.server.error, sizeof(state.server.error),
             "NO NETWORK - CONNECT TO WI-FI");
    save_state("server-no-network", &state);
}

static void actions_states(void)
{
    UiState state;

    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_LOCAL;
    state.panes[UI_PANE_LOCAL].selected = 1;
    ui_actions_prepare(&state);
    save_state("actions-local-single", &state);

    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_LOCAL;
    state.panes[UI_PANE_LOCAL].selected = 1;
    state.panes[UI_PANE_LOCAL].mark_count = 2;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/README");
    s_local_marks[0].size = 2458;
    s_local_marks[0].size_known = 1;
    snprintf(s_local_marks[1].path.text, sizeof(s_local_marks[1].path.text),
             "ux0:data/EMACS-29.4.TAR.XZ");
    s_local_marks[1].size = 124465971;
    s_local_marks[1].size_known = 1;
    state.panes[UI_PANE_LOCAL].marked_bytes = 124468429;
    state.panes[UI_PANE_LOCAL].marked_bytes_known = 1;
    ui_actions_prepare(&state);
    save_state("actions-local-multi", &state);

    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_REMOTE;
    state.panes[UI_PANE_REMOTE].selected = 5;
    ui_actions_prepare(&state);
    save_state("actions-remote-single", &state);

    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.right_view = UI_PANE_LOCAL_RIGHT;
    state.active_pane = UI_PANE_LOCAL_RIGHT;
    UiPaneState *right = &state.panes[UI_PANE_LOCAL_RIGHT];
    snprintf(right->path, sizeof(right->path), "ur0:data");
    snprintf(right->free_text, sizeof(right->free_text), "3.1 GB");
    right->free_known = 1;
    right->selected = 1;
    ui_state_set_rows(&state, UI_PANE_LOCAL_RIGHT, s_rows, 9, 0);
    ui_actions_prepare(&state);
    save_state("actions-local-right", &state);

    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_LOCAL;
    snprintf(state.panes[UI_PANE_LOCAL].path,
             sizeof(state.panes[UI_PANE_LOCAL].path), "ux0:");
    state.panes[UI_PANE_LOCAL].selected = 0;
    ui_actions_prepare(&state);
    save_state("actions-protected", &state);

    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_REMOTE;
    state.clip_mode = UI_CLIP_COPY;
    state.clip_origin = UI_CLIP_ORIGIN_REMOTE;
    state.clip_count = 1;
    snprintf(state.clip_paths[0].text, sizeof(state.clip_paths[0].text),
             "/GNU/EMACS-29.4");
    state.clip_types[0] = UI_ROW_DIR;
    state.panes[UI_PANE_REMOTE].selected = 5;
    ui_actions_prepare(&state);
    save_state("actions-remote-armed", &state);

    /* U10/R1: the whole-archive row reads the cursor archive. */
    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_LOCAL;
    state.panes[UI_PANE_LOCAL].selected = 6; /* EMACS-29.4.TAR.XZ */
    ui_actions_prepare(&state);
    state.actions.selected = UI_ACTION_EXTRACT;
    save_state("actions-local-archive", &state);

    /* U10/R13: the marks name the set and the derived ZIP is the target. */
    base(&state);
    state.screen = UI_SCREEN_ACTIONS;
    state.active_pane = UI_PANE_LOCAL;
    state.panes[UI_PANE_LOCAL].selected = 6;
    state.panes[UI_PANE_LOCAL].mark_count = 2;
    snprintf(s_local_marks[0].path.text, sizeof(s_local_marks[0].path.text),
             "ux0:data/README");
    s_local_marks[0].size = 2458;
    s_local_marks[0].size_known = 1;
    snprintf(s_local_marks[1].path.text, sizeof(s_local_marks[1].path.text),
             "ux0:data/EMACS-29.4.TAR.XZ");
    s_local_marks[1].size = 124465971;
    s_local_marks[1].size_known = 1;
    state.panes[UI_PANE_LOCAL].marked_bytes = 124468429;
    state.panes[UI_PANE_LOCAL].marked_bytes_known = 1;
    ui_actions_prepare(&state);
    state.actions.selected = UI_ACTION_COMPRESS;
    save_state("actions-local-compress", &state);

    /* U10/R1: EXTRACT still names the cursor archive with the set armed. */
    state.actions.selected = UI_ACTION_EXTRACT;
    save_state("actions-local-extract-marks", &state);
}

static UiConfirmItem s_confirm_items[12];

static void confirm_state(UiState *state, UiConfirmKind kind, const char *title,
                          const char *context, const char *warning)
{
    base(state);
    state->screen = UI_SCREEN_CONFIRM;
    UiConfirm *c = &state->confirm;
    memset(c, 0, sizeof(*c));
    c->kind = kind;
    snprintf(c->title, sizeof(c->title), "%s", title);
    snprintf(c->context, sizeof(c->context), "%s", context);
    snprintf(c->warning, sizeof(c->warning), "%s", warning);
    c->choice_count = 2;
    c->choices[0] = UI_CHOICE_CANCEL;
    c->choices[1] = UI_CHOICE_DELETE;
}

static void confirm_states(void)
{
    UiState state;

    confirm_state(&state, UI_CONFIRM_DELETE, "DELETE 3 ITEMS", "UX0:/DATA/",
                  "THIS CANNOT BE UNDONE.");
    state.confirm.items = s_confirm_items;
    state.confirm.item_count = 3;
    s_confirm_items[0].name = "SCREENSHOTS/";
    s_confirm_items[0].size_known = 0;
    s_confirm_items[1].name = "CONFIG.TXT";
    s_confirm_items[1].size = 1229;
    s_confirm_items[1].size_known = 1;
    s_confirm_items[2].name = "NOTES.TXT";
    s_confirm_items[2].size = 340;
    s_confirm_items[2].size_known = 1;
    save_state("confirm-delete", &state);

    confirm_state(&state, UI_CONFIRM_CONFLICT, "2 DESTINATIONS EXIST",
                  "UPLOADING 5 ITEMS",
                  "THE REPLACED FILES CANNOT BE RESTORED.");
    state.confirm.choice_count = 3;
    state.confirm.choices[0] = UI_CHOICE_CANCEL;
    state.confirm.choices[1] = UI_CHOICE_SKIP;
    state.confirm.choices[2] = UI_CHOICE_OVERWRITE;
    state.confirm.item_count = 5;
    state.confirm.existing_count = 2;
    save_state("confirm-conflict", &state);

    confirm_state(&state, UI_CONFIRM_CANCEL_XFER, "CANCEL THE TRANSFER",
                  "EMACS-29.4.TAR.XZ", "THE PARTIAL FILE IS REMOVED.");
    state.confirm.choices[0] = UI_CHOICE_KEEP;
    state.confirm.choices[1] = UI_CHOICE_CANCEL;
    save_state("confirm-cancel-transfer", &state);

    confirm_state(&state, UI_CONFIRM_CANCEL_LANES, "CANCEL WHICH TRANSFER",
                  "EMACS-29.4.TAR.XZ  +  GBS/TRACKS",
                  "THE CANCELLED PARTIAL FILE IS REMOVED.");
    state.confirm.choices[0] = UI_CHOICE_KEEP;
    state.confirm.choices[1] = UI_CHOICE_CANCEL_NETWORK;
    state.confirm.choices[2] = UI_CHOICE_CANCEL_LOCAL;
    state.confirm.choice_count = 3;
    save_state("confirm-cancel-lanes", &state);

    confirm_state(&state, UI_CONFIRM_PATH_BUSY, "PATH IN USE", "", "");
    state.confirm.choices[0] = UI_CHOICE_WAIT;
    state.confirm.choices[1] = UI_CHOICE_SKIP;
    state.confirm.choices[2] = UI_CHOICE_CANCEL;
    state.confirm.choice_count = 3;
    state.confirm.item_count = 1;
    {
        static const UiConfirmItem item = {
            .name = "ux0:data/GBS/TRACKS/01.VGM", .size = 0, .size_known = 0};
        state.confirm.items = &item;
    }
    save_state("confirm-path-busy", &state);

    confirm_state(&state, UI_CONFIRM_STOP_SERVER, "STOP THE SERVER",
                  "1 CLIENT", "THE PARTIAL FILE IS REMOVED.");
    state.confirm.choices[0] = UI_CHOICE_KEEP;
    state.confirm.choices[1] = UI_CHOICE_STOP;
    save_state("confirm-stop-server", &state);

    confirm_state(&state, UI_CONFIRM_DISCARD, "DISCARD CHANGES", "HOME NAS",
                  "");
    state.confirm.choices[0] = UI_CHOICE_KEEP;
    state.confirm.choices[1] = UI_CHOICE_DISCARD;
    save_state("confirm-discard", &state);

    confirm_state(&state, UI_CONFIRM_DELETE_SITE, "DELETE SITE", "HOME NAS",
                  "THIS CANNOT BE UNDONE.");
    save_state("confirm-delete-site", &state);

    confirm_state(&state, UI_CONFIRM_ARCHIVE_CONFLICT, "FILES ALREADY EXIST",
                  "game", "THE REPLACED FILES CANNOT BE RESTORED.");
    state.confirm.items = s_confirm_items;
    state.confirm.item_count = 2;
    s_confirm_items[0].name = "ux0:data/game/readme.txt";
    s_confirm_items[0].size = 1229;
    s_confirm_items[0].size_known = 1;
    s_confirm_items[1].name = "ux0:data/game/data.bin";
    s_confirm_items[1].size = 4096;
    s_confirm_items[1].size_known = 1;
    state.confirm.choices[0] = UI_CHOICE_CANCEL;
    state.confirm.choices[1] = UI_CHOICE_SKIP;
    state.confirm.choices[2] = UI_CHOICE_OVERWRITE;
    state.confirm.choice_count = 3;
    save_state("confirm-archive-conflict", &state);

    confirm_state(&state, UI_CONFIRM_ARCHIVE_TARGET, "TARGET EXISTS",
                  "ux0:data/game.zip", "");
    state.confirm.choices[0] = UI_CHOICE_CANCEL;
    state.confirm.choices[1] = UI_CHOICE_OVERWRITE;
    state.confirm.choices[2] = UI_CHOICE_SAVE_DUPLICATE;
    state.confirm.choice_count = 3;
    save_state("confirm-archive-target", &state);

    confirm_state(&state, UI_CONFIRM_ARCHIVE_PASSWORD, "PASSWORD",
                  "ux0:data/game.zip", "");
    state.confirm.choices[0] = UI_CHOICE_NO_PASSWORD;
    state.confirm.choices[1] = UI_CHOICE_SET_PASSWORD;
    state.confirm.choice_count = 2;
    save_state("confirm-archive-password", &state);

    /* U4: the single VPK install card (R38, D124). The package facts fill the
     * two four-row columns and FULL draws red beside its diamond. */
    {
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
        confirm_state(&state, UI_CONFIRM_INSTALL, "INSTALL PACKAGE",
                      info.title, "");
        state.confirm.install_items = &info;
        state.confirm.install_count = 1;
        state.confirm.choices[0] = UI_CHOICE_CANCEL;
        state.confirm.choices[1] = UI_CHOICE_INSTALL;
        save_state("confirm-install", &state);
    }

    /* U4: the marked-batch card: the count, up to sixteen names, the FULL
     * marks, and the FULL count in the body summary (R38). */
    {
        static InstallInfo batch[2];
        memset(batch, 0, sizeof(batch));
        snprintf(batch[0].title, sizeof(batch[0].title), "Vita FTP Shell");
        batch[0].permission = INSTALL_PERM_FULL;
        snprintf(batch[1].title, sizeof(batch[1].title), "Second Package");
        batch[1].permission = INSTALL_PERM_STANDARD;
        confirm_state(&state, UI_CONFIRM_INSTALL, "INSTALL 2 PACKAGES",
                      "2 MARKED PACKAGES", "");
        UiConfirm *c = &state.confirm;
        c->install_items = batch;
        c->install_count = 2;
        c->install_full_count = 1;
        snprintf(c->local_names[0], sizeof(c->local_names[0]), "%s",
                 batch[0].title);
        snprintf(c->local_names[1], sizeof(c->local_names[1]), "%s",
                 batch[1].title);
        c->local_items[0].name = c->local_names[0];
        c->local_items[0].full = 1;
        c->local_items[1].name = c->local_names[1];
        c->items = c->local_items;
        c->item_count = 2;
        c->item_total = 2;
        c->choices[0] = UI_CHOICE_CANCEL;
        c->choices[1] = UI_CHOICE_INSTALL_ALL;
        save_state("confirm-install-batch", &state);
    }
}

static void textentry_state(void)
{
    UiState state;

    base(&state);
    state.screen = UI_SCREEN_SITE_EDITOR;
    snprintf(state.editor.name, sizeof(state.editor.name), "HOME NAS");
    snprintf(state.editor.host, sizeof(state.editor.host), "192.168.1.20");
    state.editor.port = 2121;
    state.editor.password_set = 1;
    state.text.unavailable = 1;
    save_state("text-entry-unavailable", &state);
}

/* U11/R25-R37: the one-field archive read prompt. */
static void pv_setup(UiState *state, UiPreviewState preview_state,
                     const char *name, UiRowType type, uint64_t size,
                     int size_known);
static void pv_entry(int i, const char *name, int is_dir, uint64_t size,
                     int size_known);
static void pv_entries(UiState *state, int count, int total);

static void password_state_base(UiState *state, int wrong, const char *error)
{
    base(state);
    state->screen = UI_SCREEN_PASSWORD;
    state->return_screen = UI_SCREEN_WORKSPACE;
    state->password.origin = UI_PASSWORD_ORIGIN_EXTRACT;
    state->password.pane = UI_PANE_LOCAL;
    state->password.token = 1;
    state->password.wrong = wrong;
    snprintf(state->password.archive, sizeof(state->password.archive),
             "ZIPCRYPTO.ZIP");
    snprintf(state->password.path, sizeof(state->password.path),
             "ux0:data/zipcrypto.zip");
    snprintf(state->password.error, sizeof(state->password.error), "%s",
             error);
}

static void password_states(void)
{
    UiState state;

    password_state_base(&state, 0, "PASSWORD REQUIRED");
    save_state("password-required", &state);

    password_state_base(&state, 1, "WRONG PASSWORD");
    save_state("password-wrong", &state);

    password_state_base(&state, 0, "TEXT ENTRY UNAVAILABLE");
    state.text.unavailable = 1;
    save_state("password-ime-unavailable", &state);

    /* The preview origin: the card stays behind the prompt. */
    pv_setup(&state, UI_PREVIEW_ARCHIVE_ROOT, "ZIPCRYPTO.ZIP", UI_ROW_FILE,
             217, 1);
    state.screen = UI_SCREEN_PASSWORD;
    state.return_screen = UI_SCREEN_WORKSPACE;
    state.password.origin = UI_PASSWORD_ORIGIN_PREVIEW;
    state.password.pane = UI_PANE_LOCAL;
    state.password.token = 2;
    snprintf(state.password.archive, sizeof(state.password.archive),
             "ZIPCRYPTO.ZIP");
    snprintf(state.password.path, sizeof(state.password.path),
             "ux0:data/zipcrypto.zip");
    snprintf(state.password.error, sizeof(state.password.error),
             "PASSWORD REQUIRED");
    pv_entry(0, "secret.txt", 0, 19, 1);
    pv_entries(&state, 1, 1);
    save_state("password-preview-required", &state);
}

/* --- Preview card (U7) ---------------------------------------------------- */

static char s_pv_text[4096];
static unsigned char s_pv_hex[256];
static unsigned char s_pv_rgba[32 * 24 * 4];
static UiPreviewEntry s_pv_entries[8];

static void pv_setup(UiState *state, UiPreviewState preview_state, const char *name,
                     UiRowType type, uint64_t size, int size_known)
{
    base(state);
    state->screen = UI_SCREEN_WORKSPACE;
    state->active_pane = UI_PANE_LOCAL;
    state->panes[UI_PANE_LOCAL].selected = 1;

    UiPreview *p = &state->preview;
    p->state = preview_state;
    p->pane = UI_PANE_LOCAL;
    p->type = (uint8_t)type;
    p->size = size;
    p->size_known = size_known;
    snprintf(p->name, sizeof(p->name), "%s", name);
    snprintf(p->folder, sizeof(p->folder), "ux0:data");
    snprintf(p->path, sizeof(p->path), "ux0:data/%s", name);
}

static void pv_text(UiState *state, const char *text)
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
    ui_state_set_preview_payload(state, &payload);
}

static void pv_hex(UiState *state)
{
    UiPreviewPayload payload;
    for (size_t i = 0; i < sizeof(s_pv_hex); ++i)
        s_pv_hex[i] = (unsigned char)(i * 7u);
    memset(&payload, 0, sizeof(payload));
    payload.data = s_pv_hex;
    payload.len = sizeof(s_pv_hex);
    payload.scrolling = 1;
    ui_state_set_preview_payload(state, &payload);
}

static void pv_entry(int i, const char *name, int is_dir, uint64_t size,
                     int size_known)
{
    UiPreviewEntry *entry = &s_pv_entries[i];
    memset(entry, 0, sizeof(*entry));
    snprintf(entry->name, sizeof(entry->name), "%s", name);
    entry->is_dir = is_dir;
    entry->size = size;
    entry->size_known = size_known;
}

static void pv_entries(UiState *state, int count, int total)
{
    UiPreviewPayload payload;
    memset(&payload, 0, sizeof(payload));
    payload.entries = s_pv_entries;
    payload.entry_count = count;
    payload.entry_total = total;
    ui_state_set_preview_payload(state, &payload);
    state->preview.entry_count = count;
}

static void preview_states(void)
{
    static const char *const LINES =
        "THE PREVIEW CARD SHOWS THE FILE IT READS.\n"
        "TEXT IS WRAPPED BY THE DECODER AT THE CARD WIDTH.\n"
        "\n"
        "FTP PASSIVE MODE OPENS ONE DATA CONNECTION.\n"
        "THE SERVER EXPOSES UX0, UR0, AND UMA0 READ-WRITE.\n"
        "THE TRANSFER DOCK STAYS VISIBLE UNDER THE CARD.\n"
        "THE LEGEND NAMES ONLY THE KEYS THIS STATE ACCEPTS.\n"
        "THE STICK SCROLLS THE BODY WHEN IT OVERFLOWS.\n"
        "CIRCLE CLOSES THE CARD AND RESTORES THE PANE.\n"
        "AN ARCHIVE LISTS ITS ENTRIES WITH SIZE AND TYPE.\n"
        "AN IMAGE FITS INSIDE THE BODY WITHOUT ZOOM.\n"
        "AN EMPTY FILE SAYS SO INSTEAD OF DRAWING NOTHING.\n";
    UiState state;

    pv_setup(&state, UI_PREVIEW_DECODING, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    save_state("preview-decoding", &state);

    pv_setup(&state, UI_PREVIEW_DECODING,
             "THIS-NAME-IS-VERY-LONG-AND-WILL-BE-TRUNCATED-BECAUSE-THE-BAND-"
             "ONLY-HAS-THE-WIDTH-LEFT-BY-THE-FACTS.TXT",
             UI_ROW_FILE, 4821130, 1);
    save_state("preview-long-name", &state);

    pv_setup(&state, UI_PREVIEW_READING, "INBOX", UI_ROW_DIR, 0, 0);
    save_state("preview-reading", &state);

    pv_setup(&state, UI_PREVIEW_QUEUED, "EMACS-29.4.TAR.XZ", UI_ROW_FILE,
             124465971, 1);
    save_state("preview-queued", &state);

    pv_setup(&state, UI_PREVIEW_FETCHING_TEXT, "README", UI_ROW_FILE, 2458, 1);
    pv_text(&state,
            "THE PREFIX ARRIVES WHILE THE FILE DOWNLOADS.\n"
            "THE STICK SCROLLS ONLY WHEN IT OVERFLOWS.\n"
            "CIRCLE CANCELS THE FETCH AND CLOSES.\n");
    state.preview.scroll_max = 0;
    save_state("preview-fetching-text", &state);

    pv_setup(&state, UI_PREVIEW_FETCHING_IMAGE, "PHOTO.JPG", UI_ROW_FILE,
             4821130, 1);
    {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.len = 1258292;
        ui_state_set_preview_payload(&state, &payload);
    }
    save_state("preview-fetching-image", &state);

    pv_setup(&state, UI_PREVIEW_TRUNCATED, "EMACS-29.4.TAR.XZ", UI_ROW_FILE,
             0, 0);
    pv_text(&state, LINES);
    state.preview.scroll_max = 3;
    save_state("preview-truncated", &state);

    pv_setup(&state, UI_PREVIEW_IMAGE, "PHOTO.JPG", UI_ROW_FILE, 4821130, 1);
    for (int y = 0; y < 24; ++y) {
        for (int x = 0; x < 32; ++x) {
            unsigned char *px = &s_pv_rgba[(y * 32 + x) * 4];
            int light = ((x / 4) + (y / 4)) % 2 == 0;
            px[0] = light ? (unsigned char)(32 + x * 6) : 20;
            px[1] = light ? (unsigned char)(216 - y * 6) : 24;
            px[2] = light ? 232 : 40;
            px[3] = 255;
        }
    }
    {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.data = s_pv_rgba;
        payload.len = sizeof(s_pv_rgba);
        payload.width = 32;
        payload.height = 24;
        ui_state_set_preview_payload(&state, &payload);
    }
    if (draw_image_upload(s_pv_rgba, 32, 24))
        save_state("preview-image", &state);
    else
        fprintf(stderr, "preview: image upload failed\n");
    draw_image_release();

    pv_setup(&state, UI_PREVIEW_TEXT, "README", UI_ROW_FILE, 2458, 1);
    pv_text(&state, LINES);
    state.preview.scroll_max = 3;
    save_state("preview-text", &state);

    pv_setup(&state, UI_PREVIEW_HEX, "DATA.BIN", UI_ROW_FILE, 256, 1);
    pv_hex(&state);
    state.preview.scroll_max = 7;
    save_state("preview-hex", &state);

    pv_setup(&state, UI_PREVIEW_EMPTY, "EMPTY.TXT", UI_ROW_FILE, 0, 1);
    save_state("preview-empty", &state);

    pv_setup(&state, UI_PREVIEW_FOLDER, "GAMES", UI_ROW_DIR, 0, 0);
    pv_entry(0, "A.TXT", 0, 1229, 1);
    pv_entry(1, "SAVES", 1, 0, 0);
    pv_entries(&state, 2, 2);
    save_state("preview-folder", &state);

    pv_setup(&state, UI_PREVIEW_UP, "..", UI_ROW_UP, 0, 0);
    snprintf(state.preview.path, sizeof(state.preview.path), "ux0:data");
    pv_entry(0, "PHOTOS", 1, 0, 0);
    pv_entries(&state, 1, 1);
    save_state("preview-up", &state);

    pv_setup(&state, UI_PREVIEW_EMPTY_FOLDER, "EMPTY", UI_ROW_DIR, 0, 0);
    save_state("preview-empty-folder", &state);

    pv_setup(&state, UI_PREVIEW_ARCHIVE_SUB, "GAME.VPK", UI_ROW_FILE, 303202,
             1);
    state.preview.archive_depth = 1;
    state.preview.entry_selected = 1;
    pv_entry(0, "DOCS/README.TXT", 0, 2048, 1);
    pv_entry(1, "DOCS/HELP.TXT", 0, 1024, 1);
    pv_entries(&state, 2, 5);
    save_state("preview-archive-sub", &state);

    pv_setup(&state, UI_PREVIEW_ARCHIVE_ROOT, "GAME.VPK", UI_ROW_FILE, 303202,
             1);
    state.preview.entry_selected = 0;
    pv_entry(0, "DOCS/", 1, 0, 0);
    pv_entry(1, "README.TXT", 0, 512, 1);
    pv_entries(&state, 2, 2);
    save_state("preview-archive-root", &state);

    pv_setup(&state, UI_PREVIEW_ARCHIVE_ENTRY, "GAME.VPK", UI_ROW_FILE, 303202,
             1);
    state.preview.archive_depth = 1;
    state.preview.entry_selected = 1;
    pv_entry(0, "DOCS/README.TXT", 0, 2048, 1);
    pv_entry(1, "DOCS/HELP.TXT", 0, 1024, 1);
    pv_text(&state, "HELP IS A TEXT ENTRY INSIDE THE ARCHIVE.\n");
    {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.data = (const unsigned char *)s_pv_text;
        payload.len = strlen(s_pv_text);
        payload.scrolling = 1;
        payload.entries = s_pv_entries;
        payload.entry_count = 2;
        payload.entry_total = 5;
        ui_state_set_preview_payload(&state, &payload);
        state.preview.entry_count = 2;
    }
    save_state("preview-archive-entry", &state);

    pv_setup(&state, UI_PREVIEW_ARCHIVE_EMPTY, "EMPTY.ZIP", UI_ROW_FILE, 22, 1);
    save_state("preview-archive-empty", &state);

    pv_setup(&state, UI_PREVIEW_PACKAGE, "GAME.VPK", UI_ROW_FILE, 303202, 1);
    pv_entry(0, "EBOOT.BIN", 0, 4096, 1);
    pv_entry(1, "SCE_SYS/", 1, 0, 0);
    pv_entries(&state, 2, 2);
    save_state("preview-package", &state);

    pv_setup(&state, UI_PREVIEW_PACKAGE_UNLISTABLE, "GAME.PKG", UI_ROW_FILE,
             303202, 1);
    save_state("preview-package-unlistable", &state);

    pv_setup(&state, UI_PREVIEW_REFUSED, "GAMES", UI_ROW_DIR, 0, 0);
    save_state("preview-refused", &state);

    pv_setup(&state, UI_PREVIEW_FAILURE, "BROKEN.BIN", UI_ROW_FILE, 0, 0);
    snprintf(state.preview.reason, sizeof(state.preview.reason),
             "THE SERVER CLOSED THE DATA CONNECTION");
    save_state("preview-failure", &state);

    /* R2: an unsafe row is a failure card and keeps the two-key legend. */
    pv_setup(&state, UI_PREVIEW_FAILURE, "A/B", UI_ROW_FILE, 0, 0);
    snprintf(state.preview.reason, sizeof(state.preview.reason),
             "UNSAFE NAME");
    save_state("preview-unsafe", &state);

    /* R2: the key is state-based, so a remote archive card shows it and the
     * dock names the refusal; pressing it does not extract a remote path. */
    pv_setup(&state, UI_PREVIEW_ARCHIVE_ROOT, "GAME.VPK", UI_ROW_FILE, 303202,
             1);
    state.preview.pane = UI_PANE_REMOTE;
    snprintf(state.preview.folder, sizeof(state.preview.folder), "/GNU/");
    snprintf(state.preview.path, sizeof(state.preview.path), "/GNU/GAME.VPK");
    pv_entry(0, "EBOOT.BIN", 0, 4096, 1);
    pv_entry(1, "SCE_SYS/", 1, 0, 0);
    pv_entries(&state, 2, 2);
    snprintf(state.status, sizeof(state.status), "DOWNLOAD FIRST");
    save_state("preview-archive-remote", &state);
}

/* The shared shell at both settled rects. A flat stand-in field is painted
 * first so the offset shadow is visible; these are component proofs, not
 * product screens. */
static void texteditor_base(UiState *state)
{
    memset(state, 0, sizeof(*state));
    base(state);
    state->screen = UI_SCREEN_TEXT_EDITOR;
    state->focus = UI_FOCUS_TEXT_EDITOR;
    state->active_pane = UI_PANE_LOCAL;
    state->texteditor.state = UI_TEXTEDITOR_OPEN;
    state->texteditor.pane = UI_PANE_LOCAL;
    state->texteditor.origin_screen = UI_SCREEN_WORKSPACE;
    snprintf(state->texteditor.path, sizeof(state->texteditor.path),
             "ur0:tai/config.txt");
    state->texteditor.cursor_line = 1;
    state->texteditor.rail_index = 2;
    state->texteditor.view_valid = 1;
    state->texteditor.view.generation = 1;
    state->texteditor.view.state = UI_TEXTEDITOR_OPEN;
    snprintf(state->texteditor.view.path, sizeof(state->texteditor.view.path),
             "%s", state->texteditor.path);
    state->texteditor.view.line_count = 4;
    state->texteditor.view.cursor_line = 1;
    state->texteditor.view.visible_lines = 4;
    static const char *const lines[] = {
        "# taiHEN config", "*KERNEL", "ur0:tai/plugin.skprx", "# end"};
    for (int i = 0; i < 4; ++i) {
        UiTextEditorLine *line = &state->texteditor.view.lines[i];
        snprintf(line->text, sizeof(line->text), "%s", lines[i]);
        line->len = (uint16_t)strlen(lines[i]);
    }
}

static void texteditor_states(void)
{
    UiState state;

    texteditor_base(&state);
    state.texteditor.view.lines[1].match_count = 1;
    state.texteditor.view.lines[1].matches[0].start = 1;
    state.texteditor.view.lines[1].matches[0].end = 7;
    state.texteditor.find_active = 1;
    snprintf(state.texteditor.find_term, sizeof(state.texteditor.find_term),
             "KERNEL");
    save_state("text-editor", &state);

    texteditor_base(&state);
    state.texteditor.rail_focus = 1;
    state.texteditor.rail_index = 2;
    save_state("text-editor-rail", &state);

    texteditor_base(&state);
    state.texteditor.dirty = 1;
    state.texteditor.view.dirty = 1;
    snprintf(state.texteditor.view.message,
             sizeof(state.texteditor.view.message), "UNSAVED");
    save_state("text-editor-dirty", &state);

    texteditor_base(&state);
    state.texteditor.overlong = 1;
    state.texteditor.view.overlong = 1;
    memset(state.texteditor.view.lines[2].text, 'a',
           sizeof(state.texteditor.view.lines[2].text) - 1);
    state.texteditor.view.lines[2].len =
        (uint16_t)(sizeof(state.texteditor.view.lines[2].text) - 1);
    save_state("text-editor-overlong", &state);

    texteditor_base(&state);
    state.screen = UI_SCREEN_CONFIRM;
    state.confirm_return = UI_SCREEN_TEXT_EDITOR;
    confirm_state(&state, UI_CONFIRM_TEXTEDIT_FIND, "FIND", "", "");
    state.texteditor.find_term[0] = '\0';
    snprintf(state.texteditor.find_term, sizeof(state.texteditor.find_term),
             "kernel");
    state.texteditor.match_case = 0;
    state.texteditor.find_focus = 0;
    state.texteditor.find_slab = 0;
    state.confirm.choice_count = 2;
    state.confirm.choices[0] = UI_CHOICE_FIND;
    state.confirm.choices[1] = UI_CHOICE_CANCEL;
    save_state("text-editor-find", &state);

    texteditor_base(&state);
    state.screen = UI_SCREEN_CONFIRM;
    state.confirm_return = UI_SCREEN_TEXT_EDITOR;
    confirm_state(&state, UI_CONFIRM_TEXTEDIT_REPLACE, "REPLACE", "", "");
    snprintf(state.texteditor.find_term, sizeof(state.texteditor.find_term),
             "old.skprx");
    snprintf(state.texteditor.replace_text,
             sizeof(state.texteditor.replace_text), "new.skprx");
    state.texteditor.find_focus = 1;
    state.texteditor.find_slab = 0;
    state.confirm.choice_count = 3;
    state.confirm.choices[0] = UI_CHOICE_REPLACE;
    state.confirm.choices[1] = UI_CHOICE_REPLACE_ALL;
    state.confirm.choices[2] = UI_CHOICE_CANCEL;
    save_state("text-editor-replace", &state);

    texteditor_base(&state);
    state.texteditor.state = UI_TEXTEDITOR_SESSION_LOST;
    state.texteditor.view.state = UI_TEXTEDITOR_SESSION_LOST;
    snprintf(state.texteditor.view.message,
             sizeof(state.texteditor.view.message), "SESSION LOST");
    save_state("text-editor-session", &state);
}

static void card_shell_states(void)
{
    unsigned n = 0;
    const LayoutRect *r;
    Rect card;

    preview_clear();
    preview_trace_reset();
    draw_rect(0, 0, (float)LAYOUT_SCREEN_W, (float)LAYOUT_SCREEN_H, C_HAIR);
    draw_rect(18, 76, 456, 352, C_PANEL);
    draw_rect(486, 76, 456, 352, C_PANEL);
    r = layout_regions(LAYOUT_PREVIEW, &n);
    if (r != NULL && n > 0) {
        card.x = (float)r[0].x;
        card.y = (float)r[0].y;
        card.w = (float)r[0].w;
        card.h = (float)r[0].h;
        (void)ui_card_draw(card, "PREVIEW", TEXT_TITLE, "O", "CLOSE");
    }
    save_frame("card-shell-preview");

    preview_clear();
    preview_trace_reset();
    draw_rect(0, 0, (float)LAYOUT_SCREEN_W, (float)LAYOUT_SCREEN_H, C_HAIR);
    draw_rect(18, 76, 456, 352, C_PANEL);
    draw_rect(486, 76, 456, 352, C_PANEL);
    r = layout_regions(LAYOUT_CONFIRM, &n);
    if (r != NULL && n > 0) {
        card.x = (float)r[0].x;
        card.y = (float)r[0].y;
        card.w = (float)r[0].w;
        card.h = (float)r[0].h;
        (void)ui_card_draw(card, "DELETE 3 ITEMS", TEXT_EMPHASIS, NULL, NULL);
    }
    save_frame("card-shell-confirm");
}

int main(int argc, char **argv)
{
    s_out_dir = argc > 1 ? argv[1] : "build/preview";

    int scale = argc > 2 ? atoi(argv[2]) : 1;
    if (scale < 1 || scale > 2) {
        fprintf(stderr, "preview: scale must be 1 or 2\n");
        return 1;
    }
    preview_set_scale(scale);
    (void)draw_init();

    if (!layout_is_inside())
        return 1;

    workspace_states();
    reading_face_state();
    icon_rail_states();
    sites_states();
    editor_states();
    server_states();
    actions_states();
    confirm_states();
    textentry_state();
    password_states();
    preview_states();
    texteditor_states();
    card_shell_states();

    if (s_files == 0) {
        fprintf(stderr, "preview: no states rendered\n");
        return 1;
    }
    printf("preview: %d states\n", s_files);
    return 0;
}
