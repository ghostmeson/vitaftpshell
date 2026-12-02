/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/preview.h"

#include <stdio.h>
#include <string.h>

#include "core/fileicon.h"
#include "core/fmt.h"
#include "gfx/file_icons.h"
#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"
#include "ui/parts.h"

/*
 * U7: the card renderer. The rectangle comes from LAYOUT_PREVIEW (KTD14); the
 * insets below are body and line spacing only, following the pane band and
 * the action ledger's anatomy. The card is deliberately not a screen: the
 * workspace draws it between the panes and the dock so R3's dock and legend
 * survive without a compositing rule.
 */

#define CARD_INSET 14.0f
#define CARD_TITLE_Y 4.0f
#define CARD_PATH_BASELINE 36.5f
#define CARD_RULE_Y 43.0f
#define CARD_SUBJECT_Y 50.0f
#define CARD_SUBJECT_RULE_Y 74.0f
#define CARD_BODY_Y 82.0f
#define CARD_BODY_BOTTOM_INSET 14.0f
#define CARD_LINE_H 22.0f
#define CARD_CRUMB_H 26.0f
#define CARD_VALUE_GAP 12.0f

#define CARD_MESSAGE_DROP 20.0f
#define CARD_MESSAGE_DETAIL 24.0f

static int card_visible(const UiState *state)
{
    const UiPreview *preview;

    if (state == NULL)
        return 0;
    preview = &state->preview;
    if (preview->state == UI_PREVIEW_CLOSED)
        return 0;
    if (preview->pane < 0 || preview->pane >= UI_PANE_COUNT)
        return 0;
    /* R23: the reducer never binds at the ALL DRIVES root; this keeps a stale
     * card from painting over the volume list even if one ever survived. */
    if (ui_pane_is_local(preview->pane) &&
        strcmp(state->panes[preview->pane].path, "*") == 0)
        return 0;
    return 1;
}

static int preview_is_archive(const UiPreview *preview)
{
    switch (preview->state) {
    case UI_PREVIEW_ARCHIVE_SUB:
    case UI_PREVIEW_ARCHIVE_ROOT:
    case UI_PREVIEW_ARCHIVE_ENTRY:
        return 1;
    default:
        return 0;
    }
}

/* The reducer moves the card's own cursor in these states (R6). */
static int preview_has_entry_cursor(const UiPreview *preview)
{
    return preview->state == UI_PREVIEW_ARCHIVE_SUB ||
           preview->state == UI_PREVIEW_ARCHIVE_ROOT;
}

static const char *pane_label(UiPane pane)
{
    if (pane == UI_PANE_LOCAL_RIGHT)
        return "LOCAL RIGHT";
    if (pane == UI_PANE_REMOTE)
        return "REMOTE";
    return "LOCAL";
}

static void leaf_name(const char *name, char *out, size_t cap)
{
    size_t len;
    size_t start;
    size_t n;

    if (out == NULL || cap == 0)
        return;
    out[0] = '\0';
    if (name == NULL)
        return;

    len = strlen(name);
    while (len > 0 && name[len - 1] == '/')
        len--;
    start = len;
    while (start > 0 && name[start - 1] != '/')
        start--;
    n = len - start;
    if (n >= cap)
        n = cap - 1;
    memcpy(out, name + start, n);
    out[n] = '\0';
}

/*
 * An archive listing keeps the paths the archive stores. The current folder
 * is therefore the common directory of the rows; at the archive root
 * (archive_depth 0) the breadcrumb is the archive itself. A producer that
 * strips the stored path still draws a valid root breadcrumb.
 */
static void archive_dir_prefix(const UiPreview *preview, char *out, size_t cap)
{
    const UiPreviewPayload *payload = &preview->payload;
    const char *first;
    const char *slash;
    size_t n;

    if (out == NULL || cap == 0)
        return;
    out[0] = '\0';
    if (preview->archive_depth <= 0 || payload->entries == NULL ||
        payload->entry_count <= 0)
        return;

    first = payload->entries[0].name;
    slash = strrchr(first, '/');
    if (slash == NULL)
        return;
    n = (size_t)(slash - first);
    if (n == 0 || n >= cap)
        return;

    for (int i = 0; i < payload->entry_count; ++i) {
        const char *name = payload->entries[i].name;
        if (strncmp(name, first, n) != 0 || name[n] != '/')
            return;
    }
    memcpy(out, first, n);
    out[n] = '\0';
}

static void crumb_text(const UiPreview *preview, char *out, size_t cap)
{
    if (out == NULL || cap == 0)
        return;
    out[0] = '\0';

    if (preview->state == UI_PREVIEW_FOLDER ||
        preview->state == UI_PREVIEW_UP ||
        preview->state == UI_PREVIEW_EMPTY_FOLDER) {
        if (preview->path[0] != '\0')
            snprintf(out, cap, "%s", preview->path);
        else
            snprintf(out, cap, "%s", preview->name);
        return;
    }

    if (preview_is_archive(preview) || preview->state == UI_PREVIEW_PACKAGE) {
        char prefix[PATH_MAX_LEN];
        archive_dir_prefix(preview, prefix, sizeof(prefix));
        if (prefix[0] != '\0')
            snprintf(out, cap, "%s / %s", preview->name, prefix);
        else
            snprintf(out, cap, "%s", preview->name);
    }
}

static const UiPreviewEntry *cursor_entry(const UiPreview *preview)
{
    if (!preview_is_archive(preview))
        return NULL;
    if (preview->payload.entries == NULL || preview->entry_count <= 0)
        return NULL;
    if (preview->entry_selected < 0 ||
        preview->entry_selected >= preview->entry_count)
        return NULL;
    return &preview->payload.entries[preview->entry_selected];
}

/* R3: position follows the entry cursor inside an archive and the pane's
 * selection everywhere else. */
static void row_position(const UiState *state, int *row, int *total)
{
    const UiPreview *preview = &state->preview;

    if (preview_is_archive(preview)) {
        int count = preview->payload.entry_total > 0
                        ? preview->payload.entry_total
                        : preview->entry_count;
        *total = count;
        *row = preview->entry_count > 0 && preview->entry_selected >= 0
                   ? preview->entry_selected + 1
                   : 0;
        if (*row > count)
            *row = count;
        return;
    }

    {
        const UiPaneState *pane = &state->panes[preview->pane];
        *total = pane->row_count;
        *row = pane->row_count > 0 && pane->selected >= 0 &&
                       pane->selected < pane->row_count
                   ? pane->selected + 1
                   : 0;
    }
}

static void band_draw(const UiState *state, const LayoutRect *r)
{
    const UiPreview *preview = &state->preview;
    const UiPreviewEntry *entry = cursor_entry(preview);
    float left = (float)r->x + CARD_INSET;
    float right = (float)(r->x + r->w) - CARD_INSET;
    float width = (float)r->w - 2.0f * CARD_INSET;
    int row = 0;
    int total = 0;

    row_position(state, &row, &total);

    font_text_role(TEXT_TITLE, pane_label(preview->pane), left,
                   (float)r->y + CARD_TITLE_Y, C_YELLOW, TEXT_TRACK_TITLE);

    char position[40];
    snprintf(position, sizeof(position), "ROW %d OF %d", row, total);
    font_text_role_right(TEXT_LABEL, position, right,
                         (float)r->y + CARD_TITLE_Y, C_DIM,
                         TEXT_TRACK_NONE);

    char fitted[PATH_MAX_LEN + 4];
    font_fit_role(TEXT_READING, preview->folder, width, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    font_text_role_baseline(TEXT_READING, fitted, left,
                            (float)r->y + CARD_PATH_BASELINE, C_CYAN,
                            TEXT_TRACK_NONE);

    ui_hair(left, (float)r->y + CARD_RULE_Y, width);

    char subject[PATH_NAME_MAX + 4];
    if (entry != NULL)
        leaf_name(entry->name, subject, sizeof(subject));
    else
        snprintf(subject, sizeof(subject), "%s", preview->name);

    char size[32];
    const char *type;
    if (entry != NULL) {
        fmt_size(size, sizeof(size), entry->size, entry->size_known);
        type = entry->is_dir ? "DIR" : "FILE";
    } else if (preview->state == UI_PREVIEW_PACKAGE ||
               preview->state == UI_PREVIEW_PACKAGE_UNLISTABLE) {
        fmt_size(size, sizeof(size), preview->size, preview->size_known);
        type = "PACKAGE";
    } else if (preview->type == UI_ROW_DIR) {
        fmt_size(size, sizeof(size), 0, 0);
        type = "DIR";
    } else if (preview->type == UI_ROW_UP) {
        fmt_size(size, sizeof(size), 0, 0);
        type = "UP";
    } else {
        fmt_size(size, sizeof(size), preview->size, preview->size_known);
        type = "FILE";
    }

    char facts[64];
    snprintf(facts, sizeof(facts), "%s  %s", size, type);
    font_text_role_right(TEXT_LABEL, facts, right,
                         (float)r->y + CARD_SUBJECT_Y, C_DIM,
                         TEXT_TRACK_NONE);

    float facts_w = font_width_role(TEXT_LABEL, facts, TEXT_TRACK_NONE);
    float name_max = width - facts_w - CARD_VALUE_GAP;
    if (name_max < 24.0f)
        name_max = 24.0f;
    font_fit_role(TEXT_EMPHASIS, subject, name_max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_EMPHASIS, fitted, left,
                   (float)r->y + CARD_SUBJECT_Y, C_WHITE, TEXT_TRACK_NONE);

    ui_hair(left, (float)r->y + CARD_SUBJECT_RULE_Y, width);
}

static Rect body_rect(const LayoutRect *r)
{
    Rect b;
    b.x = (float)r->x + CARD_INSET;
    b.y = (float)r->y + CARD_BODY_Y;
    b.w = (float)r->w - 2.0f * CARD_INSET;
    b.h = (float)r->h - CARD_BODY_Y - CARD_BODY_BOTTOM_INSET;
    return b;
}

static void body_message(const Rect *b, const char *word, uint32_t color,
                         const char *detail)
{
    char fitted[160];
    float y = b->y + b->h * 0.5f - CARD_MESSAGE_DROP;

    font_fit_role(TEXT_TITLE, word, b->w, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    ui_center(TEXT_TITLE, fitted, b->x, b->w, y, color);

    if (detail != NULL && detail[0] != '\0') {
        font_fit_role(TEXT_LABEL, detail, b->w, fitted, sizeof(fitted),
                      TEXT_TRACK_NONE);
        ui_center(TEXT_LABEL, fitted, b->x, b->w, y + CARD_MESSAGE_DETAIL,
                  C_DIM);
    }
}

static int text_line_count(const unsigned char *data, size_t len)
{
    int lines;

    if (data == NULL || len == 0)
        return 0;
    lines = 1;
    for (size_t i = 0; i < len; ++i) {
        if (data[i] == '\n')
            lines++;
    }
    if (data[len - 1] == '\n')
        lines--;
    return lines;
}

static int hex_line_count(size_t len)
{
    return (int)((len + 15u) / 16u);
}

/*
 * The payload view has no tag. The body state names the role for TEXT and HEX;
 * the fetching, truncated, and archive-entry states carry either, so a quick
 * UTF-8 check picks the same split the decoder made (R9/R12).
 */
static int payload_looks_text(const unsigned char *data, size_t len)
{
    size_t i = 0;

    if (data == NULL)
        return 0;
    while (i < len) {
        unsigned char c = data[i];
        size_t need;
        uint32_t cp;

        if (c == 0)
            return 0;
        if (c < 0x80) {
            i++;
            continue;
        }
        if ((c & 0xE0) == 0xC0) {
            need = 1;
            cp = c & 0x1Fu;
        } else if ((c & 0xF0) == 0xE0) {
            need = 2;
            cp = c & 0x0Fu;
        } else if ((c & 0xF8) == 0xF0) {
            need = 3;
            cp = c & 0x07u;
        } else {
            return 0;
        }
        if (i + need >= len)
            return 0;
        for (size_t k = 1; k <= need; ++k) {
            if ((data[i + k] & 0xC0) != 0x80)
                return 0;
            cp = (cp << 6) | (data[i + k] & 0x3Fu);
        }
        if ((need == 1 && cp < 0x80u) || (need == 2 && cp < 0x800u) ||
            (need == 3 && cp < 0x10000u) || cp > 0x10FFFFu)
            return 0;
        i += need + 1;
    }
    return 1;
}

static void draw_text_line(const unsigned char *data, size_t len, float x,
                           float y, float max_w, uint32_t color)
{
    char raw[512];
    char fitted[512];
    size_t n = len;

    /* decode_text wraps to the card width, so a line is far below this cap;
     * the guard keeps a malformed payload from overrunning the buffer. */
    if (n >= sizeof(raw))
        n = sizeof(raw) - 1;
    memcpy(raw, data, n);
    raw[n] = '\0';
    font_fit_role(TEXT_READING, raw, max_w, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, fitted, x, y, color, TEXT_TRACK_NONE);
}

static void text_body(const Rect *b, const unsigned char *data, size_t len,
                      int scroll, const char *footer)
{
    int lines = text_line_count(data, len);
    float avail = b->h - (footer != NULL ? CARD_LINE_H : 0.0f);
    int visible = (int)(avail / CARD_LINE_H);
    int drawn = 0;
    int index = 0;
    const unsigned char *p = data;
    const unsigned char *end = data != NULL ? data + len : NULL;
    int start = scroll < 0 ? 0 : scroll;

    if (visible < 1)
        visible = 1;
    if (lines > visible && start > lines - visible)
        start = lines - visible;
    if (start < 0)
        start = 0;

    while (p != NULL && p < end && drawn < visible) {
        const unsigned char *nl = memchr(p, '\n', (size_t)(end - p));
        const unsigned char *line_end = nl != NULL ? nl : end;

        if (index >= start) {
            draw_text_line(p, (size_t)(line_end - p), b->x,
                           b->y + (float)drawn * CARD_LINE_H, b->w, C_WHITE);
            drawn++;
        }
        index++;
        p = nl != NULL ? nl + 1 : end;
    }

    if (footer != NULL) {
        ui_center(TEXT_LABEL, footer, b->x, b->w,
                  b->y + b->h - CARD_LINE_H, C_YELLOW);
    }
}

static void hex_body(const Rect *b, const unsigned char *data, size_t len,
                     int scroll, const char *footer)
{
    int lines = hex_line_count(len);
    float avail = b->h - (footer != NULL ? CARD_LINE_H : 0.0f);
    int visible = (int)(avail / CARD_LINE_H);
    int start = scroll < 0 ? 0 : scroll;

    if (visible < 1)
        visible = 1;
    if (lines > visible && start > lines - visible)
        start = lines - visible;
    if (start < 0)
        start = 0;

    for (int row = 0; row < visible && start + row < lines; ++row) {
        size_t offset = (size_t)(start + row) * 16u;
        size_t n = len > offset ? len - offset : 0;
        char line[96];
        char *out = line;
        size_t cap = sizeof(line);

        if (n > 16)
            n = 16;
        int used = snprintf(out, cap, "%04X  ", (unsigned)offset);
        out += used;
        cap -= (size_t)used;
        for (size_t i = 0; i < n; ++i) {
            used = snprintf(out, cap, "%02X%s", data[offset + i],
                            i + 1 < n ? " " : "");
            out += used;
            cap -= (size_t)used;
        }
        used = snprintf(out, cap, "  ");
        out += used;
        cap -= (size_t)used;
        for (size_t i = 0; i < n; ++i) {
            unsigned char c = data[offset + i];
            if (c < 0x20 || c > 0x7E)
                c = '.';
            used = snprintf(out, cap, "%c", c);
            out += used;
            cap -= (size_t)used;
        }
        font_text_role(TEXT_READING, line, b->x,
                       b->y + (float)row * CARD_LINE_H, C_WHITE,
                       TEXT_TRACK_NONE);
    }

    if (footer != NULL) {
        ui_center(TEXT_LABEL, footer, b->x, b->w,
                  b->y + b->h - CARD_LINE_H, C_YELLOW);
    }
}

static void image_body(const Rect *b, const UiPreviewPayload *payload)
{
    float scale;
    float w;
    float h;

    if (payload->data == NULL || payload->width <= 0 || payload->height <= 0)
        return;

    scale = b->w / (float)payload->width;
    if (b->h / (float)payload->height < scale)
        scale = b->h / (float)payload->height;
    w = (float)payload->width * scale;
    h = (float)payload->height * scale;
    draw_image(b->x + (b->w - w) * 0.5f, b->y + (b->h - h) * 0.5f, w, h);
}

/* The letterboxed image keeps its body and the caller owns the texture slot
 * (KTD13); a failed upload reaches the card as a FAILURE state, never here. */
static void content_body(const Rect *b, const UiPreview *preview)
{
    const UiPreviewPayload *payload = &preview->payload;

    if (preview->state == UI_PREVIEW_TEXT ||
        preview->state == UI_PREVIEW_HEX) {
        if (payload->data == NULL || payload->len == 0) {
            body_message(b, "EMPTY FILE", C_DIM, NULL);
            return;
        }
        if (preview->state == UI_PREVIEW_TEXT)
            text_body(b, payload->data, payload->len, preview->scroll, NULL);
        else
            hex_body(b, payload->data, payload->len, preview->scroll, NULL);
        return;
    }
    if (payload->data == NULL || payload->len == 0) {
        body_message(b, "EMPTY FILE", C_DIM, NULL);
        return;
    }
    if (payload->width > 0 && payload->height > 0) {
        image_body(b, payload);
        return;
    }
    if (payload_looks_text(payload->data, payload->len)) {
        text_body(b, payload->data, payload->len, preview->scroll, NULL);
        return;
    }
    hex_body(b, payload->data, payload->len, preview->scroll, NULL);
}

static void draw_crumb(const UiPreview *preview, const Rect *b)
{
    char crumb[PATH_MAX_LEN + 4];
    char fitted[PATH_MAX_LEN + 4];

    crumb_text(preview, crumb, sizeof(crumb));
    font_fit_role(TEXT_READING, crumb, b->w, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, fitted, b->x, b->y, C_CYAN,
                   TEXT_TRACK_NONE);
}

static void entries_body(const UiState *state, const Rect *b)
{
    const UiPreview *preview = &state->preview;
    const UiPreviewPayload *payload = &preview->payload;
    int count = payload->entry_count;
    int cursor = preview_has_entry_cursor(preview);
    float list_y;
    int visible;
    int first;

    draw_crumb(preview, b);
    list_y = b->y + CARD_CRUMB_H;

    if (payload->entries == NULL || count <= 0) {
        Rect below = *b;
        below.y = list_y;
        below.h = b->h - CARD_CRUMB_H;
        if (preview->state == UI_PREVIEW_ARCHIVE_SUB ||
            preview->state == UI_PREVIEW_ARCHIVE_ROOT ||
            preview->state == UI_PREVIEW_PACKAGE)
            body_message(&below, "EMPTY ARCHIVE - 0 ENTRIES", C_DIM, NULL);
        else
            body_message(&below, "EMPTY FOLDER", C_DIM, NULL);
        return;
    }

    visible = (int)((b->h - CARD_CRUMB_H) / (float)LAYOUT_ROW_H);
    if (visible < 1)
        visible = 1;

    first = 0;
    if (cursor && preview->entry_selected >= visible)
        first = preview->entry_selected - visible + 1;
    if (first > count - visible)
        first = count > visible ? count - visible : 0;

    for (int i = first; i < count && i < first + visible; ++i) {
        const UiPreviewEntry *entry = &payload->entries[i];
        float row_y = list_y + (float)(i - first) * (float)LAYOUT_ROW_H;
        int selected = cursor && i == preview->entry_selected;
        char name[PATH_NAME_MAX + 4];
        char value[48];
        char size[32];

        if (selected)
            ui_row_select(b->x, row_y, b->w, (float)LAYOUT_ROW_H);

        leaf_name(entry->name, name, sizeof(name));
        FileIcon icon = file_icon_for(entry->name,
                                      entry->is_dir ? UI_ROW_DIR : UI_ROW_FILE,
                                      0);
        uint32_t icon_color =
            selected ? C_FIELD : (entry->is_dir ? C_WHITE : C_DIM);
        file_icon_draw(icon, b->x + (float)LAYOUT_ROW_ICON_X,
                       row_y + (float)LAYOUT_ROW_ICON_Y, icon_color);

        fmt_size(size, sizeof(size), entry->size, entry->size_known);
        snprintf(value, sizeof(value), "%s  %s", size,
                 entry->is_dir ? "DIR" : "FILE");

        float value_right = b->x + b->w - CARD_INSET;
        float name_x = b->x + (float)LAYOUT_ROW_NAME_X;
        float name_max = value_right -
                         font_width_role(TEXT_LABEL, value, TEXT_TRACK_NONE) -
                         CARD_VALUE_GAP - name_x;
        if (name_max < 24.0f)
            name_max = 24.0f;
        char fitted[PATH_NAME_MAX + 4];
        font_fit_role(TEXT_READING, name, name_max, fitted, sizeof(fitted),
                      TEXT_TRACK_NONE);
        font_text_role_baseline(TEXT_READING, fitted, name_x, row_y + 22.0f,
                                selected ? C_FIELD
                                         : (entry->is_dir ? C_WHITE : C_DIM),
                                TEXT_TRACK_NONE);
        font_text_role_right(TEXT_LABEL, value, value_right, row_y + 8.0f,
                             selected ? C_FIELD : C_DIM, TEXT_TRACK_NONE);
    }

    if (count > visible) {
        float track_h = (float)visible * (float)LAYOUT_ROW_H;
        float thumb = track_h * (float)visible / (float)count;
        float max_first = (float)(count - visible);
        float pos;
        float x = b->x + b->w - 6.0f;

        if (thumb < 24.0f)
            thumb = 24.0f;
        pos = (track_h - thumb) * (float)first /
              (max_first > 0.0f ? max_first : 1.0f);
        draw_rect(x, list_y, 2.0f, track_h, C_HAIR);
        draw_rect(x, list_y + pos, 2.0f, thumb, C_DIM);
    }
}

static void card_body(const UiState *state, const Rect *b)
{
    const UiPreview *preview = &state->preview;
    const UiPreviewPayload *payload = &preview->payload;

    switch (preview->state) {
    case UI_PREVIEW_DECODING:
        body_message(b, "DECODING", C_WHITE, preview->name);
        break;
    case UI_PREVIEW_READING: {
        char folder[PATH_NAME_MAX + 4];
        leaf_name(preview->path, folder, sizeof(folder));
        body_message(b, "READING", C_WHITE,
                     folder[0] != '\0' ? folder : preview->name);
        break;
    }
    case UI_PREVIEW_QUEUED:
        body_message(b, "WAITING FOR NETWORK LANE", C_WHITE, NULL);
        break;
    case UI_PREVIEW_FETCHING_TEXT:
        if (payload->data != NULL && payload->len > 0) {
            if (payload_looks_text(payload->data, payload->len))
                text_body(b, payload->data, payload->len, preview->scroll,
                          NULL);
            else
                hex_body(b, payload->data, payload->len, preview->scroll,
                         NULL);
        } else {
            body_message(b, "FETCHING", C_DIM, NULL);
        }
        break;
    case UI_PREVIEW_FETCHING_IMAGE: {
        char word[64];
        char done[32];
        if (payload->len > 0) {
            fmt_size(done, sizeof(done), (uint64_t)payload->len, 1);
            if (preview->size_known) {
                char total[32];
                fmt_size(total, sizeof(total), preview->size, 1);
                snprintf(word, sizeof(word), "FETCHING %s OF %s", done,
                         total);
            } else {
                snprintf(word, sizeof(word), "FETCHING %s", done);
            }
        } else {
            snprintf(word, sizeof(word), "FETCHING");
        }
        body_message(b, word, C_WHITE, NULL);
        break;
    }
    case UI_PREVIEW_TRUNCATED:
        if (payload->data != NULL && payload->len > 0 &&
            payload->width <= 0) {
            if (payload_looks_text(payload->data, payload->len))
                text_body(b, payload->data, payload->len, preview->scroll,
                          "TRUNCATED AT 5 MB");
            else
                hex_body(b, payload->data, payload->len, preview->scroll,
                         "TRUNCATED AT 5 MB");
        } else if (payload->width > 0 && payload->height > 0) {
            image_body(b, payload);
            ui_center(TEXT_LABEL, "TRUNCATED AT 5 MB", b->x, b->w,
                      b->y + b->h - CARD_LINE_H, C_YELLOW);
        } else {
            body_message(b, "TRUNCATED AT 5 MB", C_YELLOW, NULL);
        }
        break;
    case UI_PREVIEW_IMAGE:
        if (payload->data == NULL || payload->width <= 0 ||
            payload->height <= 0)
            body_message(b,
                         preview->reason[0] != '\0' ? preview->reason
                                                    : "PREVIEW FAILED",
                         C_RED, NULL);
        else
            image_body(b, payload);
        break;
    case UI_PREVIEW_TEXT:
    case UI_PREVIEW_HEX:
        content_body(b, preview);
        break;
    case UI_PREVIEW_EMPTY:
        body_message(b, "EMPTY FILE", C_DIM, NULL);
        break;
    case UI_PREVIEW_FOLDER:
    case UI_PREVIEW_UP:
        entries_body(state, b);
        break;
    case UI_PREVIEW_EMPTY_FOLDER:
        body_message(b, "EMPTY FOLDER", C_DIM, NULL);
        break;
    case UI_PREVIEW_ARCHIVE_SUB:
    case UI_PREVIEW_ARCHIVE_ROOT:
        entries_body(state, b);
        break;
    case UI_PREVIEW_ARCHIVE_ENTRY: {
        Rect content = *b;
        draw_crumb(preview, b);
        content.y = b->y + CARD_CRUMB_H;
        content.h = b->h - CARD_CRUMB_H;
        content_body(&content, preview);
        break;
    }
    case UI_PREVIEW_ARCHIVE_EMPTY:
        body_message(b, "EMPTY ARCHIVE - 0 ENTRIES", C_DIM, NULL);
        break;
    case UI_PREVIEW_PACKAGE:
        entries_body(state, b);
        break;
    case UI_PREVIEW_PACKAGE_UNLISTABLE:
        body_message(b, "PACKAGE CONTENTS CANNOT BE LISTED", C_WHITE, NULL);
        break;
    case UI_PREVIEW_REFUSED:
        body_message(b, "NETWORK BUSY", C_YELLOW, NULL);
        break;
    case UI_PREVIEW_FAILURE:
        body_message(b,
                     preview->reason[0] != '\0' ? preview->reason
                                                : "PREVIEW FAILED",
                     C_RED, NULL);
        break;
    case UI_PREVIEW_CLOSED:
    default:
        break;
    }
}

static void legend_spec(const UiPreview *preview, const char **key1,
                        const char **label1, const char **key2,
                        const char **label2, int *scroll)
{
    *key1 = NULL;
    *label1 = NULL;
    *key2 = NULL;
    *label2 = NULL;
    *scroll = 0;

    switch (preview->state) {
    case UI_PREVIEW_DECODING:
    case UI_PREVIEW_READING:
    case UI_PREVIEW_TRUNCATED:
    case UI_PREVIEW_IMAGE:
    case UI_PREVIEW_EMPTY:
    case UI_PREVIEW_ARCHIVE_EMPTY:
    case UI_PREVIEW_PACKAGE_UNLISTABLE:
    case UI_PREVIEW_FAILURE:
        *key1 = "O";
        *label1 = "CLOSE";
        break;
    case UI_PREVIEW_QUEUED:
        *key1 = "O";
        *label1 = "CANCEL";
        break;
    case UI_PREVIEW_FETCHING_TEXT:
        *key1 = "O";
        *label1 = "CANCEL";
        *scroll = preview->scroll_max > 0;
        break;
    case UI_PREVIEW_FETCHING_IMAGE:
        *key1 = "O";
        *label1 = "CANCEL";
        break;
    case UI_PREVIEW_TEXT:
    case UI_PREVIEW_HEX:
        *key1 = "O";
        *label1 = "CLOSE";
        *scroll = preview->scroll_max > 0;
        break;
    case UI_PREVIEW_FOLDER:
    case UI_PREVIEW_EMPTY_FOLDER:
    case UI_PREVIEW_PACKAGE:
    case UI_PREVIEW_REFUSED:
        *key1 = "X";
        *label1 = "OPEN";
        *key2 = "O";
        *label2 = "CLOSE";
        break;
    case UI_PREVIEW_UP:
        *key1 = "X";
        *label1 = "UP";
        *key2 = "O";
        *label2 = "CLOSE";
        break;
    case UI_PREVIEW_ARCHIVE_SUB:
        *key1 = "X";
        *label1 = "OPEN";
        *key2 = "O";
        *label2 = "BACK";
        break;
    case UI_PREVIEW_ARCHIVE_ROOT:
        *key1 = "X";
        *label1 = "OPEN";
        *key2 = "O";
        *label2 = "CLOSE";
        break;
    case UI_PREVIEW_ARCHIVE_ENTRY:
        *key1 = "O";
        *label1 = "BACK";
        break;
    case UI_PREVIEW_CLOSED:
    default:
        break;
    }
}

void preview_draw(const UiState *state)
{
    unsigned count = 0;
    const LayoutRect *r;
    Rect body;

    if (!card_visible(state))
        return;

    r = layout_regions(LAYOUT_PREVIEW, &count);
    if (r == NULL || count < 1)
        return;

    Rect card = {(float)r[0].x, (float)r[0].y, (float)r[0].w,
                 (float)r[0].h};
    ui_panel_frame(card, 0, C_CYAN);
    band_draw(state, &r[0]);
    body = body_rect(&r[0]);
    card_body(state, &body);
}

void preview_legend_draw(const UiState *state)
{
    const UiPreview *preview;
    const char *key1;
    const char *label1;
    const char *key2;
    const char *label2;
    int scroll;
    float x = (float)LAYOUT_MARGIN;

    if (!card_visible(state))
        return;

    preview = &state->preview;
    legend_spec(preview, &key1, &label1, &key2, &label2, &scroll);

    if (label1 != NULL)
        x = ui_keycap(key1, label1, x, (float)LAYOUT_LEGEND_Y);
    if (label2 != NULL)
        x = ui_keycap(key2, label2, x, (float)LAYOUT_LEGEND_Y);
    /* R22: the stick appears only when the body actually scrolls. */
    if (scroll)
        font_text_role(TEXT_SMALL, "STICK SCROLL", x,
                       (float)LAYOUT_LEGEND_Y + 2.0f, C_DIM,
                       TEXT_TRACK_NONE);
}
