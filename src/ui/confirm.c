/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/confirm.h"

#include <stdio.h>
#include <string.h>

#include "core/fmt.h"

#include "gfx/draw.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/card.h"
#include "ui/parts.h"

/*
 * The shell draws the title bar and returns the body rect; these are the
 * confirm's own rows, measured from that rect. The context sits 8 px inside
 * the body, the five-row list starts 24 px down, the count and warning sit
 * above the choices, and the 40 px choice slabs end on the body's bottom
 * edge. Nothing here draws the frame, shadow, title bar, hairline, or inset.
 */
#define CONFIRM_BODY_PAD 8.0f
#define CONFIRM_CONTEXT_Y 8.0f
#define CONFIRM_CONTEXT_BASELINE (CONFIRM_CONTEXT_Y + 14.0f)
#define CONFIRM_LABEL_GAP 8.0f
#define CONFIRM_ITEM_TOP 24.0f
#define CONFIRM_ITEM_PITCH 24.0f
#define CONFIRM_ITEM_BASELINE 14.0f
#define CONFIRM_SIZE_Y 3.5f
#define CONFIRM_SIZE_GAP 12.0f
#define CONFIRM_ITEM_VIEW 5
#define CONFIRM_BODY_COPY_Y 33.0f
#define CONFIRM_COUNT_Y 151.0f
#define CONFIRM_WARNING_Y 173.0f
/* The 3.0 warning needs its own row: the choices sit in the shell's bottom
 * inset so the warning's last glyph row clears the focus outline. */
#define CONFIRM_FACT_PITCH 22.0f
#define CONFIRM_FACT_RIGHT_X 280.0f
#define CONFIRM_FACT_VALUE_GAP 96.0f
#define CONFIRM_FACT_BASELINE 14.0f
#define CONFIRM_FACT_DIAMOND 6.0f
#define CONFIRM_OPTIONS_Y 203.0f
#define CONFIRM_OPTIONS_H 40.0f
#define CONFIRM_SLAB_W 200.0f
#define CONFIRM_SLAB_W3 170.0f
#define CONFIRM_SCROLLBAR_W 2.0f
#define CONFIRM_SCROLLBAR_MIN 24.0f

static void item_size(const UiConfirm *confirm, const UiConfirmItem *item,
                      char *out, size_t cap, uint32_t *color)
{
    /* U7/R38: an install batch uses the value column for the permission
     * badge, never a size. */
    if (confirm->kind == UI_CONFIRM_INSTALL) {
        if (item->full) {
            snprintf(out, cap, "FULL");
            *color = C_RED;
        } else {
            out[0] = '\0';
            *color = C_DIM;
        }
        return;
    }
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

static void items_draw(const UiConfirm *confirm, Rect body)
{
    static char sizes[CONFIRM_ITEM_VIEW][32];
    static char names[CONFIRM_ITEM_VIEW][PATH_NAME_MAX + 4];
    float left = body.x + CONFIRM_BODY_PAD;
    float right = body.x + body.w - CONFIRM_BODY_PAD;
    float top = body.y + CONFIRM_ITEM_TOP;

    int shown = 0;
    for (int i = 0; i < CONFIRM_ITEM_VIEW; ++i) {
        int index = confirm->item_scroll + i;
        if (index >= confirm->item_count)
            break;
        const UiConfirmItem *item = &confirm->items[index];
        float y = top + (float)i * CONFIRM_ITEM_PITCH;

        uint32_t color = C_WHITE;
        item_size(confirm, item, sizes[i], sizeof(sizes[i]), &color);

        float size_w = font_width_role(TEXT_LABEL, sizes[i], TEXT_TRACK_NONE);
        float name_max = right - size_w - CONFIRM_SIZE_GAP - left;
        if (name_max < 24.0f)
            name_max = 24.0f;
        font_fit_role(TEXT_READING, item->name, name_max, names[i], sizeof(names[i]), TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, names[i], left, y + CONFIRM_ITEM_BASELINE, C_WHITE, TEXT_TRACK_NONE);

        font_text_role_right(TEXT_LABEL, sizes[i], right, y + CONFIRM_SIZE_Y, color, TEXT_TRACK_NONE);
        shown++;
    }

    if (confirm->item_count > CONFIRM_ITEM_VIEW) {
        float track = (float)CONFIRM_ITEM_VIEW * CONFIRM_ITEM_PITCH;
        float thumb = track * (float)CONFIRM_ITEM_VIEW /
                      (float)confirm->item_count;
        if (thumb < CONFIRM_SCROLLBAR_MIN)
            thumb = CONFIRM_SCROLLBAR_MIN;
        float max_scroll = (float)(confirm->item_count - CONFIRM_ITEM_VIEW);
        float pos = (track - thumb) * (float)confirm->item_scroll /
                    (max_scroll > 0.0f ? max_scroll : 1.0f);
        draw_rect(body.x + body.w, top, CONFIRM_SCROLLBAR_W, track, C_HAIR);
        draw_rect(body.x + body.w, top + pos, CONFIRM_SCROLLBAR_W, thumb,
                  C_DIM);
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
        if (confirm->kind == UI_CONFIRM_ARCHIVE_CONFLICT) {
            /* R5: the count names the replacements, never every scanned
             * entry; the list above names each one. A capped list says how
             * many of the true total it is showing, so a 16-row view never
             * claims the overwrite is only 16 files (R19). */
            int replace_total = confirm->item_total > confirm->item_count
                                    ? confirm->item_total
                                    : confirm->item_count;
            if (replace_total > confirm->item_count) {
                snprintf(line, sizeof(line),
                         "%d OF %d FILES WOULD BE REPLACED",
                         confirm->item_count, replace_total);
            } else {
                snprintf(line, sizeof(line), "%d FILE%s WOULD BE REPLACED.",
                         confirm->item_count,
                         confirm->item_count == 1 ? "" : "S");
            }
        } else if (confirm->kind == UI_CONFIRM_INSTALL) {
            snprintf(line, sizeof(line), "%d PACKAGE%s - %d FULL",
                     confirm->item_total,
                     confirm->item_total == 1 ? "" : "S",
                     confirm->install_full_count);
        } else if (known) {
            char size[32];
            fmt_size(size, sizeof(size), total, 1);
            snprintf(line, sizeof(line), "%d ITEMS - %s KNOWN",
                     confirm->item_count, size);
        } else {
            snprintf(line, sizeof(line), "%d ITEMS", confirm->item_count);
        }
        font_text_role(TEXT_LABEL, line, left, body.y + CONFIRM_COUNT_Y, C_DIM,
                       TEXT_TRACK_NONE);
    }
}

static void texteditor_body(const UiState *state, Rect body)
{
    const UiTextEditor *editor = &state->texteditor;
    const UiConfirm *confirm = &state->confirm;
    int fields = confirm->kind == UI_CONFIRM_TEXTEDIT_REPLACE ? 2 : 1;
    float x = body.x + CONFIRM_BODY_PAD;
    float right = body.x + body.w - CONFIRM_BODY_PAD;
    static const char *const labels[2] = {"TERM", "REPLACE WITH"};
    char fitted[128];

    for (int i = 0; i < fields; ++i) {
        float y = body.y + 26.0f + (float)i * 40.0f;
        const char *value = i == 0 ? editor->find_term : editor->replace_text;
        int focused = !editor->find_slab && editor->find_focus == i;

        if (focused)
            draw_rect(x - 2.0f, y - 4.0f, 2.0f, 22.0f, C_WHITE);

        font_text_role(TEXT_LABEL, labels[i], x, y, C_DIM, TEXT_TRACK_NONE);
        if (value[0] == '\0') {
            font_text_role(TEXT_TITLE, "<EMPTY>", x + 128.0f, y - 2.0f,
                           C_DIM, TEXT_TRACK_NONE);
        } else {
            font_fit_role(TEXT_READING, value, right - x - 128.0f, fitted,
                          sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role(TEXT_READING, fitted, x + 128.0f, y - 2.0f,
                           C_WHITE, TEXT_TRACK_NONE);
        }
    }

    {
        float y = body.y + 26.0f + (float)fields * 40.0f;
        font_text_role(TEXT_LABEL, "MATCH CASE", x, y, C_DIM,
                       TEXT_TRACK_NONE);
        font_text_role(TEXT_LABEL, editor->match_case ? "ON" : "OFF",
                       x + 128.0f, y,
                       editor->match_case ? C_WHITE : C_DIM,
                       TEXT_TRACK_NONE);
    }
}

static void body_draw(const UiState *state, const UiConfirm *confirm, Rect body)
{
    char line[192];
    float x = body.x + CONFIRM_BODY_PAD;
    float right = body.x + body.w - CONFIRM_BODY_PAD;
    float y = body.y + CONFIRM_BODY_COPY_Y;

    switch (confirm->kind) {
    case UI_CONFIRM_TEXTEDIT_FIND:
    case UI_CONFIRM_TEXTEDIT_REPLACE:
        texteditor_body(state, body);
        break;
    case UI_CONFIRM_CONFLICT:
        if (confirm->existing_count > 0 && confirm->item_count > 0) {
            snprintf(line, sizeof(line),
                     "%d OF %d DESTINATIONS ALREADY EXIST.",
                     confirm->existing_count, confirm->item_count);
        } else {
            snprintf(line, sizeof(line), "DESTINATIONS ALREADY EXIST.");
        }
        font_text_role(TEXT_TITLE, line, x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SKIP KEEPS THE EXISTING FILES.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "OVERWRITE REPLACES THEM.", x, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_CANCEL_LANES:
        font_text_role(TEXT_TITLE, "THE NETWORK TRANSFER AND THE LOCAL JOB BOTH RUN.", x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "KEEP LEAVES BOTH RUNNING.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_PATH_BUSY:
        font_text_role(TEXT_TITLE, "THE PATH IS HELD BY ANOTHER OPERATION.", x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "WAIT RESUMES IT WHEN FREE.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SKIP DROPS THIS ITEM. CANCEL ENDS THE SET.", x, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_CANCEL_XFER: {
        if (confirm->context[0] != '\0') {
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, confirm->context, right - x, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, x, y + 14.0f, C_WHITE, TEXT_TRACK_NONE);
        } else {
            font_text_role(TEXT_TITLE, "THE ACTIVE TRANSFER", x, y, C_WHITE, TEXT_TRACK_NONE);
        }
        font_text_role(TEXT_TITLE, "KEEP LEAVES IT RUNNING.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    }
    case UI_CONFIRM_STOP_SERVER: {
        if (confirm->context_label[0] != '\0') {
            font_text_role(TEXT_TITLE, confirm->context_label, x, y, C_WHITE, TEXT_TRACK_NONE);

            float value_x = x + font_width_role(TEXT_TITLE, confirm->context_label, TEXT_TRACK_NONE) + CONFIRM_LABEL_GAP;
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, confirm->context, right - value_x, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, value_x, y + 14.0f, C_WHITE, TEXT_TRACK_NONE);
        } else {
            const char *text = confirm->context[0] != '\0'
                                   ? confirm->context
                                   : "THE ACTIVE CLIENT";
            font_text_role(TEXT_TITLE, text, x, y, C_WHITE, TEXT_TRACK_NONE);
        }
        font_text_role(TEXT_TITLE, "THE WRITE IS INTERRUPTED.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "THE PARTIAL FILE IS REMOVED.", x, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    }
    case UI_CONFIRM_DISCARD:
        font_text_role(TEXT_TITLE, "UNSAVED CHANGES ARE LOST.", x, y, C_YELLOW, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_DELETE_SITE:
        font_text_role(TEXT_TITLE, "THE SITE IS REMOVED FROM THE BOOK.", x, y, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_DUPLICATE:
        /* The list already names the items; this body is the no-list fallback
         * so the question still explains itself (KTD6). */
        font_text_role(TEXT_TITLE, "EVERY ITEM ALREADY LIVES IN THIS FOLDER.", x, y, C_WHITE, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_MOVE:
        /* The list names the roots and the context carries the walk's entry
         * count (R15); this fallback states the one rule that cannot be
         * missed when the list is absent. */
        font_text_role(TEXT_TITLE, "THE COPY IS CHECKED BEFORE ANY SOURCE IS DELETED.", x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "A SKIP OR AN UNVERIFIED ENTRY KEEPS EVERY SOURCE.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_INSTALL: {
        /* U7/R4-R8: the eight labelled facts in two four-row columns. The
         * permission row carries the red diamond before a red FULL. */
        if (confirm->install_items == NULL || confirm->install_count < 1)
            break;
        const InstallInfo *info = &confirm->install_items[0];
        static const char *const left_labels[4] = {"APP", "TITLE ID",
                                                   "VERSION", "CATEGORY"};
        static const char *const right_labels[4] = {"SIZE", "PERMISSION",
                                                    "STATE", "SOURCE"};
        char value[PATH_MAX_LEN];
        char fitted[PATH_MAX_LEN];
        for (int i = 0; i < 4; ++i) {
            float row_y = y + (float)i * CONFIRM_FACT_PITCH;
            float rx = x + CONFIRM_FACT_RIGHT_X;
            font_text_role(TEXT_LABEL, left_labels[i], x, row_y, C_DIM,
                           TEXT_TRACK_NONE);
            font_text_role(TEXT_LABEL, right_labels[i], rx, row_y, C_DIM,
                           TEXT_TRACK_NONE);

            const char *text = "--";
            switch (i) {
            case 0:
                text = info->title[0] != '\0' ? info->title : "--";
                break;
            case 1:
                text = info->title_id[0] != '\0' ? info->title_id : "--";
                break;
            case 2:
                if (info->state == INSTALL_STATE_UPDATE &&
                    info->installed_version_known) {
                    snprintf(value, sizeof(value), "%s TO %s",
                             info->installed_version, info->version);
                    text = value;
                } else {
                    text = info->version[0] != '\0' ? info->version : "--";
                }
                break;
            case 3:
                text = info->category[0] != '\0' ? info->category : "--";
                break;
            }
            font_fit_role(TEXT_READING, text,
                          rx - x - CONFIRM_FACT_VALUE_GAP, fitted,
                          sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted,
                                    x + CONFIRM_FACT_VALUE_GAP,
                                    row_y + CONFIRM_FACT_BASELINE, C_WHITE,
                                    TEXT_TRACK_NONE);

            const char *right_text = "--";
            uint32_t right_color = C_WHITE;
            switch (i) {
            case 0:
                fmt_size(value, sizeof(value), info->unpacked_size,
                         info->unpacked_known);
                right_text = value;
                break;
            case 1:
                if (info->permission == INSTALL_PERM_FULL) {
                    right_text = "FULL";
                    right_color = C_RED;
                    draw_tri(rx + CONFIRM_FACT_VALUE_GAP - 10.0f,
                             row_y + 2.0f,
                             rx + CONFIRM_FACT_VALUE_GAP -
                                 CONFIRM_FACT_DIAMOND + 6.0f,
                             row_y + 8.0f,
                             rx + CONFIRM_FACT_VALUE_GAP -
                                 CONFIRM_FACT_DIAMOND - 6.0f,
                             row_y + 8.0f, C_RED);
                    draw_tri(rx + CONFIRM_FACT_VALUE_GAP -
                                 CONFIRM_FACT_DIAMOND - 6.0f,
                             row_y + 8.0f,
                             rx + CONFIRM_FACT_VALUE_GAP -
                                 CONFIRM_FACT_DIAMOND + 6.0f,
                             row_y + 8.0f,
                             rx + CONFIRM_FACT_VALUE_GAP - 10.0f,
                             row_y + 14.0f, C_RED);
                } else if (info->permission == INSTALL_PERM_STANDARD) {
                    right_text = "STANDARD";
                }
                break;
            case 2:
                right_text = info->state == INSTALL_STATE_UPDATE ? "UPDATE"
                                                                 : "INSTALL";
                break;
            case 3:
                right_text = info->source[0] != '\0' ? info->source : "--";
                break;
            }
            font_fit_role(TEXT_READING, right_text,
                          right - rx - CONFIRM_FACT_VALUE_GAP, fitted,
                          sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted,
                                    rx + CONFIRM_FACT_VALUE_GAP,
                                    row_y + CONFIRM_FACT_BASELINE,
                                    right_color, TEXT_TRACK_NONE);
        }
        break;
    }
    case UI_CONFIRM_ARCHIVE_CONFLICT: {
        /* R5: the list names only the replacements; this fallback still says
         * what the two whole-set answers do. A capped list names its window
         * and the true total rather than passing the window off as all of
         * them (R19). */
        int replace_total = confirm->item_total > confirm->item_count
                                ? confirm->item_total
                                : confirm->item_count;
        if (replace_total > confirm->item_count) {
            snprintf(line, sizeof(line), "%d OF %d FILES WOULD BE REPLACED",
                     confirm->item_count, replace_total);
        } else if (confirm->item_count > 0) {
            snprintf(line, sizeof(line), "%d FILE%s WOULD BE REPLACED.",
                     confirm->item_count,
                     confirm->item_count == 1 ? "" : "S");
        } else {
            snprintf(line, sizeof(line), "SOME ENTRIES ALREADY EXIST.");
        }
        font_text_role(TEXT_TITLE, line, x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SKIP ALL KEEPS THEM.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "OVERWRITE ALL REPLACES THEM.", x, y + 48.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    }
    case UI_CONFIRM_ARCHIVE_TARGET:
        /* R16: REPLACE never touches the old archive before the commit, so a
         * failed or cancelled job leaves it in place. */
        font_text_role(TEXT_TITLE, "REPLACE SWAPS ONLY WHEN THE JOB SUCCEEDS.", x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "KEEP BOTH USES A COPY NAME.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    case UI_CONFIRM_ARCHIVE_PASSWORD:
        /* R22/R23: this build cannot create AES, so the worker answers SET
         * with ENCRYPTION UNAVAILABLE and keeps the question open. */
        font_text_role(TEXT_TITLE, "NO PASSWORD WRITES AN UNPROTECTED ZIP.", x, y, C_WHITE, TEXT_TRACK_NONE);
        font_text_role(TEXT_TITLE, "SET PASSWORD NEEDS AES-256.", x, y + 24.0f, C_DIM, TEXT_TRACK_NONE);
        break;
    default:
        break;
    }
}

static void options_draw(const UiConfirm *confirm, Rect body)
{
    float y = body.y + CONFIRM_OPTIONS_Y;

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
            case UI_CHOICE_DISCARD:
                label = "DISCARD";
                break;
            case UI_CHOICE_CANCEL_NETWORK:
                label = "CANCEL NETWORK";
                break;
            case UI_CHOICE_CANCEL_LOCAL:
                label = "CANCEL LOCAL";
                break;
            case UI_CHOICE_SAVE_DUPLICATE:
                label = "KEEP BOTH";
                break;
            case UI_CHOICE_PREVIEW:
                label = "PREVIEW";
                break;
            case UI_CHOICE_CLOSE:
                label = "CLOSE";
                break;
            case UI_CHOICE_INSTALL:
                label = "INSTALL";
                break;
            case UI_CHOICE_UPDATE:
                label = "UPDATE";
                break;
            case UI_CHOICE_INSTALL_ALL:
                label = "INSTALL ALL";
                break;
            case UI_CHOICE_SAVE:
                label = "SAVE";
                break;
            case UI_CHOICE_REVERT:
                label = "REVERT";
                break;
            case UI_CHOICE_RECONNECT:
                label = "RECONNECT";
                break;
            case UI_CHOICE_EDIT:
                label = "EDIT";
                break;
            case UI_CHOICE_FIND:
                label = "FIND";
                break;
            case UI_CHOICE_REPLACE:
                label = "REPLACE";
                break;
            case UI_CHOICE_REPLACE_ALL:
                label = "REPLACE ALL";
                break;
            default:
                break;
            }
            /* R5/R16: the archive questions name the whole-set answers. */
            if (confirm->kind == UI_CONFIRM_ARCHIVE_CONFLICT && i == 1)
                label = "SKIP ALL";
            if (confirm->kind == UI_CONFIRM_ARCHIVE_TARGET && i == 1)
                label = "REPLACE";
            int primary = confirm->choices[i] == UI_CHOICE_OVERWRITE ||
                          confirm->choices[i] == UI_CHOICE_WAIT ||
                          confirm->choices[i] == UI_CHOICE_KEEP ||
                          confirm->choices[i] == UI_CHOICE_PREVIEW ||
                          confirm->choices[i] == UI_CHOICE_INSTALL ||
                          confirm->choices[i] == UI_CHOICE_UPDATE ||
                          confirm->choices[i] == UI_CHOICE_INSTALL_ALL ||
                          confirm->choices[i] == UI_CHOICE_SAVE ||
                          confirm->choices[i] == UI_CHOICE_REVERT ||
                          confirm->choices[i] == UI_CHOICE_RECONNECT ||
                          confirm->choices[i] == UI_CHOICE_EDIT ||
                          confirm->choices[i] == UI_CHOICE_FIND ||
                          confirm->choices[i] == UI_CHOICE_REPLACE;
            ui_slab(TEXT_LABEL, xs[i], y, CONFIRM_SLAB_W3, CONFIRM_OPTIONS_H,
                    label, primary, confirm->choice_focus == i);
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
        case UI_CHOICE_NO_PASSWORD:
            label = "NO PASSWORD";
            primary = 1;
            break;
        case UI_CHOICE_SET_PASSWORD:
            label = "SET PASSWORD";
            break;
        case UI_CHOICE_PREVIEW:
            label = "PREVIEW";
            primary = 1;
            break;
        case UI_CHOICE_CLOSE:
            label = "CLOSE";
            break;
        case UI_CHOICE_INSTALL:
            label = "INSTALL";
            primary = 1;
            break;
        case UI_CHOICE_UPDATE:
            label = "UPDATE";
            primary = 1;
            break;
        case UI_CHOICE_INSTALL_ALL:
            label = "INSTALL ALL";
            primary = 1;
            break;
        case UI_CHOICE_SAVE:
            label = "SAVE";
            primary = 1;
            break;
        case UI_CHOICE_REVERT:
            label = "REVERT";
            primary = 1;
            break;
        case UI_CHOICE_RECONNECT:
            label = "RECONNECT";
            primary = 1;
            break;
        case UI_CHOICE_EDIT:
            label = "EDIT";
            primary = 1;
            break;
        case UI_CHOICE_FIND:
            label = "FIND";
            primary = 1;
            break;
        case UI_CHOICE_REPLACE:
            label = "REPLACE";
            primary = 1;
            break;
        case UI_CHOICE_REPLACE_ALL:
            label = "REPLACE ALL";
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
        ui_slab(TEXT_TITLE, x, y, CONFIRM_SLAB_W, CONFIRM_OPTIONS_H, label,
                primary, confirm->choice_focus == i);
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
    if (confirm->kind == UI_CONFIRM_TEXTEDIT_CLOSE ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_REVERT ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_SIZE ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_FILE_CHANGED ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_BACKUP_FAILED ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_PATH_BUSY ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_RECONNECT ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_FIND ||
        confirm->kind == UI_CONFIRM_TEXTEDIT_REPLACE) {
        if (confirm->kind == UI_CONFIRM_TEXTEDIT_FIND ||
            confirm->kind == UI_CONFIRM_TEXTEDIT_REPLACE) {
            x = ui_keycap("SQUARE", "MATCH CASE", x,
                          (float)LAYOUT_LEGEND_Y);
            font_text_role(TEXT_SMALL, "UP/DOWN", x, 512.0f, C_DIM,
                           TEXT_TRACK_NONE);
            x += font_width_role(TEXT_SMALL, "UP/DOWN", TEXT_TRACK_NONE) +
                 6.0f;
            font_text_role(TEXT_SMALL, "FIELD", x, 512.0f, C_DIM,
                           TEXT_TRACK_NONE);
            x += font_width_role(TEXT_SMALL, "FIELD", TEXT_TRACK_NONE) + 20.0f;
        }
        font_text_role(TEXT_SMALL, "LEFT/RIGHT", x, 512.0f, C_DIM,
                       TEXT_TRACK_NONE);
        x += font_width_role(TEXT_SMALL, "LEFT/RIGHT", TEXT_TRACK_NONE) + 6.0f;
        font_text_role(TEXT_SMALL, "CHOOSE", x, 512.0f, C_DIM,
                       TEXT_TRACK_NONE);
        return;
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
static void panel_draw(const UiState *state, const UiConfirm *confirm, Rect body)
{
    /* R16: the target question names its path in the context line and explains
     * the two answers; a one-row "list" whose size is unknown would print DIR.
     */
    int has_items = confirm->items != NULL && confirm->item_count > 0 &&
                    confirm->kind != UI_CONFIRM_ARCHIVE_TARGET;
    if (has_items)
        items_draw(confirm, body);
    else
        body_draw(state, confirm, body);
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
    case UI_CONFIRM_INSTALL_REFUSAL:
    case UI_CONFIRM_ARCHIVE_CONFLICT:
    case UI_CONFIRM_ARCHIVE_TARGET:
    case UI_CONFIRM_ARCHIVE_PASSWORD:
        return 1;
    case UI_CONFIRM_TEXTEDIT_CLOSE:
    case UI_CONFIRM_TEXTEDIT_REVERT:
    case UI_CONFIRM_TEXTEDIT_SIZE:
    case UI_CONFIRM_TEXTEDIT_REMOTE_CHANGED:
    case UI_CONFIRM_TEXTEDIT_STATUS_UNKNOWN:
    case UI_CONFIRM_TEXTEDIT_FILE_CHANGED:
    case UI_CONFIRM_TEXTEDIT_BACKUP_FAILED:
    case UI_CONFIRM_TEXTEDIT_SAVE_UNCONFIRMED:
    case UI_CONFIRM_TEXTEDIT_PATH_BUSY:
    case UI_CONFIRM_TEXTEDIT_RECONNECT:
    case UI_CONFIRM_TEXTEDIT_FIND:
    case UI_CONFIRM_TEXTEDIT_REPLACE:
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
    unsigned region_count = 0;
    const LayoutRect *regions;
    Rect safe;
    Rect body;
    float x;
    float right;

    if (state == NULL)
        return;

    const UiConfirm *confirm = &state->confirm;

    regions = layout_regions(LAYOUT_CONFIRM, &region_count);
    if (regions == NULL || region_count == 0)
        return;

    safe.x = (float)regions[0].x;
    safe.y = (float)regions[0].y;
    safe.w = (float)regions[0].w;
    safe.h = (float)regions[0].h;

    /* The shell owns the frame, shadow, title bar, and inset; a confirm has
     * no right keycap and keeps its EMPHASIS 3.0 title step. */
    body = ui_card_draw(safe, confirm->title, TEXT_EMPHASIS, NULL, NULL);

    x = body.x + CONFIRM_BODY_PAD;
    right = body.x + body.w - CONFIRM_BODY_PAD;

    if (confirm->context_label[0] != '\0') {
        font_text_role(TEXT_LABEL, confirm->context_label, x,
                       body.y + CONFIRM_CONTEXT_Y, C_CYAN_DIM,
                       TEXT_TRACK_NONE);

        float value_x = x + font_width_role(TEXT_LABEL,
                                            confirm->context_label,
                                            TEXT_TRACK_NONE) +
                        CONFIRM_LABEL_GAP;
        char fitted[PATH_NAME_MAX + 4];
        font_fit_role(TEXT_READING, confirm->context, right - value_x, fitted, sizeof(fitted), TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, fitted, value_x,
                                body.y + CONFIRM_CONTEXT_BASELINE, C_CYAN_DIM,
                                TEXT_TRACK_NONE);
    } else if (confirm->context[0] != '\0') {
        if (context_is_data(confirm->kind)) {
            char fitted[PATH_NAME_MAX + 4];
            font_fit_role(TEXT_READING, confirm->context, right - x, fitted, sizeof(fitted), TEXT_TRACK_NONE);
            font_text_role_baseline(TEXT_READING, fitted, x,
                                    body.y + CONFIRM_CONTEXT_BASELINE,
                                    C_CYAN_DIM, TEXT_TRACK_NONE);
        } else {
            font_text_role(TEXT_LABEL, confirm->context, x,
                           body.y + CONFIRM_CONTEXT_Y, C_CYAN_DIM,
                           TEXT_TRACK_NONE);
        }
    }

    panel_draw(state, confirm, body);

    if (confirm->warning[0] != '\0')
        font_text_role(TEXT_EMPHASIS, confirm->warning, x,
                       body.y + CONFIRM_WARNING_Y, C_YELLOW, TEXT_TRACK_NONE);

    options_draw(confirm, body);
    legend_draw(confirm);
}
