/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/parts.h"

#include <stdio.h>
#include <string.h>

#include "gfx/font.h"
#include "gfx/layout.h"
#include "gfx/theme.h"

#define KEYCAP_TRAILING 18.0f
#define KEYCAP_TEXT_PAD 8.0f
#define BAND_TITLE_Y 4.0f
#define BAND_METRIC_Y 4.0f
#define BAND_SUBJECT_BASELINE 36.5f
#define BAND_VALUE_Y 22.5f
#define BAND_STRIP_ALPHA_TOP 0.06f
#define BAND_STRIP_ALPHA_BOTTOM 0.02f

void ui_panel_frame(Rect r, int hero, uint32_t accent)
{
    float c = hero ? 28.0f : 14.0f;
    uint32_t outline = draw_dim(accent, 0.45f);

    draw_rect(r.x, r.y, r.w, r.h, C_PANEL);

    draw_tri(r.x + r.w - c, r.y, r.x + r.w, r.y + c, r.x + r.w, r.y, C_FIELD);
    if (hero)
        draw_tri(r.x, r.y + r.h - c, r.x + c, r.y + r.h, r.x, r.y + r.h,
                 C_FIELD);

    draw_line(r.x, r.y, r.x + r.w - c, r.y, outline);
    draw_line(r.x + r.w - c, r.y, r.x + r.w, r.y + c, outline);
    draw_line(r.x + r.w, r.y + c, r.x + r.w, r.y + r.h, outline);

    if (hero) {
        draw_line(r.x + r.w, r.y + r.h, r.x + c, r.y + r.h, outline);
        draw_line(r.x + c, r.y + r.h, r.x, r.y + r.h - c, outline);
        draw_line(r.x, r.y + r.h - c, r.x, r.y, outline);

        draw_rect(r.x, r.y, 16.0f, 2.0f, accent);
        draw_rect(r.x, r.y, 2.0f, 16.0f, accent);
        draw_rect(r.x + r.w - 16.0f, r.y + r.h - 2.0f, 16.0f, 2.0f, accent);
        draw_rect(r.x + r.w - 2.0f, r.y + r.h - 16.0f, 2.0f, 16.0f, accent);
    } else {
        draw_line(r.x + r.w, r.y + r.h, r.x, r.y + r.h, outline);
        draw_line(r.x, r.y + r.h, r.x, r.y, outline);
    }
}

void ui_hair(float x, float y, float w)
{
    draw_rect(x, y, w, 1.0f, C_RULE);
}

void ui_card_rows(Rect body, float *name_y, float *host_y, float *footer_y)
{
    float name = body.y + (float)LAYOUT_CARD_INSET;
    float footer = body.y + body.h - (float)LAYOUT_CARD_INSET -
                   font_height_role(TEXT_LABEL);

    if (name_y != NULL)
        *name_y = name;
    if (host_y != NULL)
        *host_y = name + (float)LAYOUT_CARD_ROW_H;
    if (footer_y != NULL)
        *footer_y = footer;
}

void ui_chamfer_cut(Rect r, float chamfer, uint32_t accent)
{
    draw_tri(r.x + r.w - chamfer, r.y, r.x + r.w, r.y + chamfer,
             r.x + r.w, r.y, C_FIELD);
    draw_line(r.x + r.w - chamfer, r.y, r.x + r.w, r.y + chamfer,
              draw_dim(accent, 0.45f));
}

#define UI_FOCUS_GLOW_ALPHA 0.12f

void ui_focus_bloom(float x, float y, float w, uint32_t color)
{
    draw_fade(x, y - (float)LAYOUT_GLOW_H, w, (float)LAYOUT_GLOW_H, color,
              0.0f, UI_FOCUS_GLOW_ALPHA);
}

Rect ui_band(Rect r, const UiBand *band)
{
    float height = (band != NULL && band->full) ? (float)LAYOUT_BAND_H
                                                : (float)LAYOUT_BAND_COMPACT_H;
    float left = r.x + (float)LAYOUT_INSET;
    float right = r.x + r.w - (float)LAYOUT_INSET;
    float width = right - left;
    Rect body = {r.x, r.y + height, r.w, r.h - height};

    if (body.h < 0.0f)
        body.h = 0.0f;

    /* The strip is inset like the rule, so a panel's top-right chamfer keeps
     * its cut. */
    draw_fade(left, r.y, width, (float)LAYOUT_BAND_STRIP_H, C_WHITE,
              BAND_STRIP_ALPHA_TOP, BAND_STRIP_ALPHA_BOTTOM);

    if (band != NULL) {
        if (band->title != NULL && band->title[0] != '\0')
            font_text_role(TEXT_TITLE, band->title, left, r.y + BAND_TITLE_Y,
                           band->title_color, TEXT_TRACK_TITLE);

        if (band->metric != NULL && band->metric[0] != '\0')
            font_text_role_right(TEXT_LABEL, band->metric, right,
                                 r.y + BAND_METRIC_Y, band->metric_color,
                                 TEXT_TRACK_NONE);

        if (band->full) {
            if (band->subject != NULL && band->subject[0] != '\0')
                font_text_role_baseline(TEXT_READING, band->subject, left,
                                        r.y + BAND_SUBJECT_BASELINE,
                                        band->subject_color, TEXT_TRACK_NONE);

            if (band->value != NULL && band->value[0] != '\0')
                font_text_role_right(TEXT_READING, band->value, right,
                                     r.y + BAND_VALUE_Y, band->value_color,
                                     TEXT_TRACK_NONE);
        }
    }

    ui_hair(left, r.y + height - 1.0f, width);
    return body;
}

void ui_slab(TextRole role, float x, float y, float w, float h,
             const char *label, int primary, int focused)
{
    uint32_t fill = primary ? C_YELLOW : 0xFF1A1514u; /* #14151A in ABGR */
    uint32_t text_color = primary ? C_FIELD : C_WHITE;

    if (focused) {
        draw_line(x - 4.0f, y - 4.0f, x + w + 4.0f, y - 4.0f, C_WHITE);
        draw_line(x + w + 4.0f, y - 4.0f, x + w + 4.0f, y + h + 4.0f, C_WHITE);
        draw_line(x + w + 4.0f, y + h + 4.0f, x - 4.0f, y + h + 4.0f, C_WHITE);
        draw_line(x - 4.0f, y + h + 4.0f, x - 4.0f, y - 4.0f, C_WHITE);
    }

    draw_rect(x, y, w, h, fill);
    draw_rect(x, y, w, 1.0f,
              primary ? THEME_RGBA8(0xFF, 0xF2, 0x7A, 0xFF) : C_HAIR);
    draw_rect(x, y + h - 3.0f, w, 3.0f,
              primary ? THEME_RGBA8(0xC9, 0xBD, 0x08, 0xFF) : C_FIELD);

    ui_center(role, label, x, w,
              y + (h - font_height_role(role)) * 0.5f, text_color);
}

void ui_row_select(float x, float y, float w, float h)
{
    draw_rect(x, y, w, h, C_CYAN);
}

void ui_wash(float x, float y, float w, float h, float alpha)
{
    if (alpha <= 0.0f || w <= 0.0f || h <= 0.0f)
        return;
    if (alpha > 1.0f)
        alpha = 1.0f;
    draw_rect(x, y, w, h, draw_alpha(0x00FFFFFFu, alpha));
}

void ui_center(TextRole role, const char *s, float x, float w, float y,
               uint32_t color)
{
    if (s == NULL)
        return;
    font_text_role(role, s, x + (w - font_width_role(role, s, TEXT_TRACK_NONE)) * 0.5f,
                   y, color, TEXT_TRACK_NONE);
}

float ui_keycap_plate_width(const char *glyph)
{
    float width;

    if (glyph == NULL)
        return UI_KEYCAP_SIZE;
    if (strcmp(glyph, "SQUARE") == 0 || strcmp(glyph, "TRIANGLE") == 0)
        return UI_KEYCAP_SIZE;

    width = font_width_role(TEXT_SMALL, glyph, TEXT_TRACK_NONE) +
            KEYCAP_TEXT_PAD;
    return width > UI_KEYCAP_SIZE ? width : UI_KEYCAP_SIZE;
}

static void keycap_shape(const char *glyph, float x, float y, float width)
{
    if (glyph == NULL)
        return;

    if (strcmp(glyph, "SQUARE") == 0) {
        float cx = x + width * 0.5f;
        draw_rect(cx - 4.0f, y + 5.0f, 8.0f, 8.0f, C_WHITE);
    } else if (strcmp(glyph, "TRIANGLE") == 0) {
        ui_triangle(x, y);
    } else {
        float gw = font_width_role(TEXT_SMALL, glyph, TEXT_TRACK_NONE);
        font_text_role(TEXT_SMALL, glyph, x + (width - gw) * 0.5f, y + 2.0f,
                       C_WHITE, TEXT_TRACK_NONE);
    }
}

static float ui_keycap_color(const char *glyph, const char *label, float x,
                             float y, uint32_t label_color);

float ui_keycap(const char *glyph, const char *label, float x, float y)
{
    return ui_keycap_color(glyph, label, x, y, C_DIM);
}

void ui_triangle(float x, float y)
{
    float cx = x + UI_KEYCAP_SIZE * 0.5f;
    draw_tri(cx, y + 4.0f, cx + 6.0f, y + 13.0f, cx - 6.0f, y + 13.0f,
             C_WHITE);
}

static float ui_keycap_color(const char *glyph, const char *label, float x,
                             float y, uint32_t label_color)
{
    float width = ui_keycap_plate_width(glyph);
    float label_x = x + width + UI_KEYCAP_LABEL_GAP;

    draw_rect(x, y, width, UI_KEYCAP_SIZE, C_HAIR);
    draw_rect(x + 1.0f, y + 1.0f, width - 2.0f, UI_KEYCAP_SIZE - 2.0f,
              C_FIELD);
    keycap_shape(glyph, x, y, width);

    font_text_role(TEXT_SMALL, label, label_x, y + 2.0f, label_color,
                   TEXT_TRACK_NONE);
    return label_x + font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) +
           KEYCAP_TRAILING;
}

float ui_keycap_right(const char *glyph, const char *label, float x_right,
                      float y, float min_x)
{
    return ui_keycap_right_color(glyph, label, x_right, y, min_x, C_DIM);
}

float ui_keycap_right_color(const char *glyph, const char *label,
                            float x_right, float y, float min_x,
                            uint32_t label_color)
{
    char fitted[64];
    float plate;
    float label_max;
    float label_w;
    float x;

    if (glyph == NULL || glyph[0] == '\0' || label == NULL || label[0] == '\0')
        return x_right;

    plate = ui_keycap_plate_width(glyph);
    if (x_right - min_x < plate + UI_KEYCAP_LABEL_GAP)
        return x_right;

    label_max = x_right - min_x - plate - UI_KEYCAP_LABEL_GAP;
    font_fit_role(TEXT_SMALL, label, label_max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    if (fitted[0] == '\0')
        return x_right;

    label_w = font_width_role(TEXT_SMALL, fitted, TEXT_TRACK_NONE);
    x = x_right - plate - UI_KEYCAP_LABEL_GAP - label_w;
    if (x < min_x)
        x = min_x;
    ui_keycap_color(glyph, fitted, x, y, label_color);
    return x;
}

float ui_legend_right(TextRole role, const char *text, float x_right, float y,
                      uint32_t color)
{
    float w = font_width_role(role, text, TEXT_TRACK_NONE);
    font_text_role(role, text, x_right - w, y, color, TEXT_TRACK_NONE);
    return x_right - w;
}

void ui_lines(TextRole role, const char *const *lines, int count, float x,
              float y, float stride, uint32_t color)
{
    if (lines == NULL)
        return;
    for (int i = 0; i < count; ++i) {
        if (lines[i] != NULL)
            font_text_role(role, lines[i], x, y + (float)i * stride, color,
                           TEXT_TRACK_NONE);
    }
}

void ui_header_identity(const char *host, int port)
{
    char port_text[16];
    char fitted[192];
    float port_w;
    float port_x;
    float host_max;
    float host_w;

    if (host == NULL || host[0] == '\0')
        return;

    snprintf(port_text, sizeof(port_text), ":%d", port);
    port_w = font_width_role(TEXT_SMALL, port_text, TEXT_TRACK_NONE);
    port_x = (float)LAYOUT_RIGHT - port_w;
    font_text_role(TEXT_SMALL, port_text, port_x, 25.5f, C_CYAN_DIM,
                   TEXT_TRACK_NONE);

    host_max = port_x - (float)LAYOUT_MARGIN;
    if (host_max < 24.0f)
        return;

    font_fit_role(TEXT_READING, host, host_max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    host_w = font_width_role(TEXT_READING, fitted, TEXT_TRACK_NONE);
    font_text_role(TEXT_READING, fitted, port_x - host_w, 22.0f, C_CYAN,
                   TEXT_TRACK_NONE);
}

void ui_login_value(const char *username, int anonymous, float y)
{
    if (anonymous) {
        font_text_role_right(TEXT_TITLE, "ANONYMOUS", (float)LAYOUT_RIGHT, y,
                             C_WHITE, TEXT_TRACK_NONE);
        return;
    }
    if (username != NULL && username[0] != '\0') {
        char fitted[128];
        float label_right =
            UI_LOGIN_LABEL_X +
            font_width_role(TEXT_TITLE, "LOGIN", TEXT_TRACK_NONE);
        float max_w = (float)LAYOUT_RIGHT - (label_right + 12.0f);

        font_fit_role(TEXT_READING, username, max_w, fitted, sizeof(fitted),
                      TEXT_TRACK_NONE);
        font_text_role_right(TEXT_READING, fitted, (float)LAYOUT_RIGHT, y,
                             C_WHITE, TEXT_TRACK_NONE);
        return;
    }
    font_text_role_right(TEXT_TITLE, "--", (float)LAYOUT_RIGHT, y, C_WHITE,
                         TEXT_TRACK_NONE);
}
