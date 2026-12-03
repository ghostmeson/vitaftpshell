/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/confirm.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/parts.h"

#define CONFIRM_X 180.0f
#define CONFIRM_Y 122.0f
#define CONFIRM_W 600.0f
#define CONFIRM_H 300.0f
#define CONFIRM_ITEM_X 210.0f
#define CONFIRM_INNER_RIGHT (CONFIRM_X + CONFIRM_W - 14.0f)
#define CONFIRM_ITEM_TOP 190.0f
#define CONFIRM_ITEM_PITCH 24.0f
#define CONFIRM_ITEM_VIEW 5

static void item_size(const UiConfirmItem *item, char *out, size_t cap,
                      uint32_t *color)
{
    /* An already-here item in a mixed batch is named so the user sees it, but
     * it is never replaced; the size column says so (R19, KTD6). */
    if (item->stays) {
        snprintf(out, cap, "STAYS");
        *color = C_DIM;
        return;
    }
    if (item->size_known) {
        fmt_size(out, cap, item->size, 1);
        *color = C_WHITE;
    } else {
        snprintf(out, cap, "DIR");
        *color = C_DIM;
    }
}

static void items_draw(const UiConfirm *confirm)
{
    static char sizes[CONFIRM_ITEM_VIEW][32];
    static char names[CONFIRM_ITEM_VIEW][PATH_NAME_MAX + 4];

    int shown = 0;
    for (int i = 0; i < CONFIRM_ITEM_VIEW; ++i) {
        int index = confirm->item_scroll + i;
        if (index >= confirm->item_count)
            break;
        const UiConfirmItem *item = &confirm->items[index];
        float y = CONFIRM_ITEM_TOP + (float)i * CONFIRM_ITEM_PITCH;

        uint32_t color = C_WHITE;
        item_size(item, sizes[i], sizeof(sizes[i]), &color);

        float size_w = font_width_role(TEXT_LABEL, sizes[i], TEXT_TRACK_NONE);
        float name_max = 750.0f - size_w - 12.0f - CONFIRM_ITEM_X;
        if (name_max < 24.0f)
            name_max = 24.0f;
        font_fit_role(TEXT_READING, item->name, name_max, names[i], sizeof(names[i]), TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, names[i], CONFIRM_ITEM_X, y + 14.0f, C_WHITE, TEXT_TRACK_NONE);

        font_text_role_right(TEXT_LABEL, sizes[i], 750.0f, y + 3.5f, color, TEXT_TRACK_NONE);
        shown++;
    }

    if (confirm->item_count > CONFIRM_ITEM_VIEW) {
        float track = (float)CONFIRM_ITEM_VIEW * CONFIRM_ITEM_PITCH;
        float thumb = track * (float)CONFIRM_ITEM_VIEW /
                      (float)confirm->item_count;
        if (thumb < 24.0f)
            thumb = 24.0f;
        float max_scroll = (float)(confirm->item_count - CONFIRM_ITEM_VIEW);
        float pos = (track - thumb) * (float)confirm->item_scroll /
                    (max_scroll > 0.0f ? max_scroll : 1.0f);
        draw_rect(758.0f, CONFIRM_ITEM_TOP, 2.0f, track, C_HAIR);
        draw_rect(758.0f, CONFIRM_ITEM_TOP + pos, 2.0f, thumb, C_DIM);
    }

    if (shown > 0) {
        uint64_t total = 0;
        int known = 0;
        for (int i = 0; i < confirm->item_count; ++i) {
            if (confirm->items[i].size_known) {
                total += confirm->items[i].size;
                known = 1;
            }
        }
        char line[64];
        if (known) {
            char size[32];
            fmt_size(size, sizeof(size), total, 1);
            snprintf(line, sizeof(line), "%d ITEMS - %s KNOWN",
                     confirm->item_count, size);
        } else {
            snprintf(line, sizeof(line), "%d ITEMS", confirm->item_count);
        }
        font_text_role(TEXT_LABEL, line, CONFIRM_ITEM_X, 314.0f, C_DIM, TEXT_TRACK_NONE);
    }
}

static void body_draw(const UiConfirm *confirm)
{
    char line[192];
    float y = 196.0f;

    switch (confirm->kind) {
    case UI_CONFIRM_CONFLICT:
        if (confirm->existing_count > 0 && confirm->item_count > 0) {
            snprintf(line, sizeof(line),
                     "%d OF %d DESTINATIONS ALREADY EXIST.",
                     confirm->existing_count, confirm->item_count);
        } else {
            snprintf(line, sizeof(line), "DESTINATIONS ALREADY EXIST.");
        }
        font_text_role(TEXT_TITLE, line, CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SKIP KEEPS THE EXISTING FILES.", CONFIRM_ITEM_X, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "OVERWRITE REPLACES THEM.", CONFIRM_ITEM_X, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_CANCEL_LANES:
        font_text_role(TEXT_TITLE, "THE NETWORK TRANSFER AND THE LOCAL JOB BOTH RUN.", CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "KEEP LEAVES BOTH RUNNING.", CONFIRM_ITEM_X, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_PATH_BUSY:
        font_text_role(TEXT_TITLE, "THE PATH IS HELD BY ANOTHER OPERATION.", CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "WAIT RESUMES IT WHEN FREE.", CONFIRM_ITEM_X, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SKIP DROPS THIS ITEM. CANCEL ENDS THE SET.", CONFIRM_ITEM_X, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_CANCEL_XFER: {
        if (confirm->context[0] != '\0') {
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, confirm->context, CONFIRM_INNER_RIGHT - CONFIRM_ITEM_X, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, CONFIRM_ITEM_X, y + 14.0f, C_WHITE, TEXT_TRACK_NONE);
        } else {
            font_text_role(TEXT_TITLE, "THE ACTIVE TRANSFER", CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        }
        font_text_role(TEXT_TITLE, "KEEP LEAVES IT RUNNING.", CONFIRM_ITEM_X, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    }
    case UI_CONFIRM_STOP_SERVER: {
        if (confirm->context_label[0] != '\0') {
            font_text_role(TEXT_TITLE, confirm->context_label, CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);

            float x = CONFIRM_ITEM_X + font_width_role(TEXT_TITLE, confirm->context_label, TEXT_TRACK_NONE) + 8.0f;
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, confirm->context, CONFIRM_INNER_RIGHT - x, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, x, y + 14.0f, C_WHITE, TEXT_TRACK_NONE);
        } else {
            const char *text = confirm->context[0] != '\0'
                                   ? confirm->context
                                   : "THE ACTIVE CLIENT";
            font_text_role(TEXT_TITLE, text, CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        }
        font_text_role(TEXT_TITLE, "THE WRITE IS INTERRUPTED.", CONFIRM_ITEM_X, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "THE PARTIAL FILE IS REMOVED.", CONFIRM_ITEM_X, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    }
    case UI_CONFIRM_DISCARD:
        font_text_role(TEXT_TITLE, "UNSAVED CHANGES ARE LOST.", CONFIRM_ITEM_X, y, C_YELLOW, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_DELETE_SITE:
        font_text_role(TEXT_TITLE, "THE SITE IS REMOVED FROM THE BOOK.", CONFIRM_ITEM_X, y, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_DUPLICATE:
        /* The list already names the items; this body is the no-list fallback
         * so the question still explains itself (KTD6). */
        font_text_role(TEXT_TITLE, "EVERY ITEM ALREADY LIVES IN THIS FOLDER.", CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_MOVE:
        /* The list names the roots and the context carries the walk's entry
         * count (R15); this fallback states the one rule that cannot be
         * missed when the list is absent. */
        font_text_role(TEXT_TITLE, "THE COPY IS CHECKED BEFORE ANY SOURCE IS DELETED.", CONFIRM_ITEM_X, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "A SKIP OR AN UNVERIFIED ENTRY KEEPS EVERY SOURCE.", CONFIRM_ITEM_X, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    default:
        break;
    }
}

static void options_draw(const UiConfirm *confirm)
{
    if (confirm->choice_count == 3) {
        static const float xs[3] = {210.0f, 395.0f, 580.0f};
        for (int i = 0; i < 3; ++i) {
            const char *label = "";
            switch (confirm->choices[i]) {
            case UI_CHOICE_CANCEL:
                label = "CANCEL";
                break;
            case UI_CHOICE_SKIP:
                label = "SKIP EXISTING";
                break;
            case UI_CHOICE_OVERWRITE:
                label = "OVERWRITE ALL";
                break;
            case UI_CHOICE_WAIT:
                label = "WAIT";
                break;
            case UI_CHOICE_KEEP:
                label = "KEEP";
                break;
            case UI_CHOICE_CANCEL_NETWORK:
                label = "CANCEL NETWORK";
                break;
            case UI_CHOICE_CANCEL_LOCAL:
                label = "CANCEL LOCAL";
                break;
            case UI_CHOICE_PREVIEW:
                label = "PREVIEW";
                break;
            case UI_CHOICE_CLOSE:
                label = "CLOSE";
                break;
            default:
                break;
            }
            int primary = confirm->choices[i] == UI_CHOICE_OVERWRITE ||
                          confirm->choices[i] == UI_CHOICE_WAIT ||
                          confirm->choices[i] == UI_CHOICE_KEEP ||
                          confirm->choices[i] == UI_CHOICE_PREVIEW;
            ui_slab(TEXT_LABEL, xs[i], 366.0f, 170.0f, 40.0f, label, primary,
                    confirm->choice_focus == i);
        }
        return;
    }

    static const float xs[2] = {260.0f, 500.0f};
    for (int i = 0; i < 2 && i < confirm->choice_count; ++i) {
        const char *label = "";
        int primary = 0;
        switch (confirm->choices[i]) {
        case UI_CHOICE_CANCEL:
            label = "CANCEL";
            break;
        case UI_CHOICE_DELETE:
            label = "DELETE";
            primary = 1;
            break;
        case UI_CHOICE_KEEP:
            label = "KEEP";
            break;
        case UI_CHOICE_DISCARD:
            label = "DISCARD";
            primary = 1;
            break;
        case UI_CHOICE_STOP:
            label = "STOP SERVER";
            primary = 1;
            break;
        case UI_CHOICE_WAIT:
            label = "WAIT";
            primary = 1;
            break;
        case UI_CHOICE_CANCEL_NETWORK:
            label = "CANCEL NETWORK";
            break;
        case UI_CHOICE_CANCEL_LOCAL:
            label = "CANCEL LOCAL";
            break;
        case UI_CHOICE_SKIP:
            label = "SKIP";
            break;
        case UI_CHOICE_OVERWRITE:
            label = "OVERWRITE";
            primary = 1;
            break;
        case UI_CHOICE_SAVE_DUPLICATE:
            label = "SAVE DUPLICATES";
            primary = 1;
            break;
        case UI_CHOICE_MOVE:
            label = "MOVE";
            primary = 1;
            break;
        case UI_CHOICE_PREVIEW:
            label = "PREVIEW";
            primary = 1;
            break;
        case UI_CHOICE_CLOSE:
            label = "CLOSE";
            break;
        default:
            break;
        }
        if (confirm->kind == UI_CONFIRM_CANCEL_XFER && i == 0)
            label = "KEEP DOWNLOADING";
        if (confirm->kind == UI_CONFIRM_STOP_SERVER && i == 0)
            label = "KEEP RUNNING";
        if (confirm->kind == UI_CONFIRM_DISCARD && i == 0)
            label = "KEEP EDITING";

        /* R24: the install refusal has one answer, so it sits centered. */
        float x = confirm->choice_count == 1 ? 380.0f : xs[i];
        ui_slab(TEXT_TITLE, x, 366.0f, 200.0f, 40.0f, label, primary,
                confirm->choice_focus == i);
    }
}

static void legend_draw(const UiConfirm *confirm)
{
    float x = (float)LAYOUT_MARGIN;
    x = ui_keycap("X", "SELECT", x, 510.0f);
    x = ui_keycap("O", "CANCEL", x, 510.0f);
    if (confirm->item_count > CONFIRM_ITEM_VIEW) {
        font_text_role(TEXT_SMALL, "UP/DOWN", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
        x += font_width_role(TEXT_SMALL, "UP/DOWN", TEXT_TRACK_NONE) + 6.0f;
        font_text_role(TEXT_SMALL, "SCROLL", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
        x += font_width_role(TEXT_SMALL, "SCROLL", TEXT_TRACK_NONE) + 20.0f;
    }
    font_text_role(TEXT_SMALL, "LEFT/RIGHT", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
    x += font_width_role(TEXT_SMALL, "LEFT/RIGHT", TEXT_TRACK_NONE) + 6.0f;
    font_text_role(TEXT_SMALL, "CHOOSE", x, 512.0f, C_DIM, TEXT_TRACK_NONE);
}

/* A prompt shows its item list when it has one and its body otherwise. The
 * context line and the warning are drawn outside that choice on purpose: the
 * duplicate question keeps its destination and its "keeps the original"
 * warning beside the list it explains (R16, KTD6), and every other kind keeps
 * the list-or-body layout it had. */
static void panel_draw(const UiConfirm *confirm)
{
    int has_items = confirm->items != NULL && confirm->item_count > 0;
    if (has_items)
        items_draw(confirm);
    else
        body_draw(confirm);
}

/* R11: the context is user data for these kinds; the conflict and server
 * contexts are labels and stay stencil. */
static int context_is_data(UiConfirmKind kind)
{
    switch (kind) {
    case UI_CONFIRM_DELETE:
    case UI_CONFIRM_CANCEL_XFER:
    case UI_CONFIRM_CANCEL_LANES:
    case UI_CONFIRM_DISCARD:
    case UI_CONFIRM_DELETE_SITE:
    case UI_CONFIRM_DUPLICATE:
    case UI_CONFIRM_PREVIEW_SIZE:
    case UI_CONFIRM_INSTALL:
        return 1;
    case UI_CONFIRM_NONE:
    case UI_CONFIRM_CONFLICT:
    case UI_CONFIRM_STOP_SERVER:
    case UI_CONFIRM_PATH_BUSY:
    case UI_CONFIRM_MOVE:
        return 0;
    }
    return 0;
}

void confirm_draw(const UiState *state)
{
    if (state == NULL)
        return;

    const UiConfirm *confirm = &state->confirm;

    Rect panel = {CONFIRM_X, CONFIRM_Y, CONFIRM_W, CONFIRM_H};
    ui_panel_frame(panel, 0, C_YELLOW);

    font_text_role(TEXT_EMPHASIS, confirm->title, CONFIRM_ITEM_X, 140.0f, C_YELLOW, TEXT_TRACK_NONE);

    if (confirm->context_label[0] != '\0') {
        font_text_role(TEXT_LABEL, confirm->context_label, CONFIRM_ITEM_X, 164.5f, C_CYAN_DIM, TEXT_TRACK_NONE);

        float x = CONFIRM_ITEM_X + font_width_role(TEXT_LABEL, confirm->context_label, TEXT_TRACK_NONE) + 8.0f;
        char fitted[PATH_NAME_MAX + 4];
        font_fit_role(TEXT_READING, confirm->context, CONFIRM_INNER_RIGHT - x, fitted, sizeof(fitted), TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, fitted, x, 178.5f, C_CYAN_DIM, TEXT_TRACK_NONE);
    } else if (confirm->context[0] != '\0') {
        if (context_is_data(confirm->kind)) {
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, confirm->context, CONFIRM_INNER_RIGHT - CONFIRM_ITEM_X, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, CONFIRM_ITEM_X, 178.5f, C_CYAN_DIM, TEXT_TRACK_NONE);
        } else {
            font_text_role(TEXT_LABEL, confirm->context, CONFIRM_ITEM_X, 164.5f, C_CYAN_DIM, TEXT_TRACK_NONE);
        }
    }

    panel_draw(confirm);

    if (confirm->warning[0] != '\0')
        font_text_role(TEXT_EMPHASIS, confirm->warning, CONFIRM_ITEM_X, 336.0f, C_YELLOW, TEXT_TRACK_NONE);

    options_draw(confirm);
    legend_draw(confirm);
}
