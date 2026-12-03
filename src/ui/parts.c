/* SPDX-License-Identifier: GPL-3.0-only */

#include "ui/parts.h"

#include <stdio.h>
#include <string.h>

#include "gfx/font.h"
#include "gfx/theme.h"

#define KEYCAP_TRAILING 18.0f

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
    draw_rect(x, y, w, 1.0f, C_HAIR);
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
    uint32_t a = (uint32_t)(alpha * 255.0f + 0.5f);
    draw_rect(x, y, w, h, (a << 24) | 0x00FFFFFFu);
}

void ui_center(TextRole role, const char *s, float x, float w, float y,
               uint32_t color)
{
    if (s == NULL)
        return;
    font_text_role(role, s, x + (w - font_width_role(role, s, TEXT_TRACK_NONE)) * 0.5f,
                   y, color, TEXT_TRACK_NONE);
}

static void keycap_shape(const char *glyph, float x, float y)
{
    if (glyph == NULL)
        return;

    if (strcmp(glyph, "SQUARE") == 0) {
        draw_rect(x + 5.0f, y + 5.0f, 8.0f, 8.0f, C_WHITE);
    } else if (strcmp(glyph, "TRIANGLE") == 0) {
        draw_tri(x + 9.0f, y + 4.0f, x + 15.0f, y + 13.0f, x + 3.0f, y + 13.0f,
                 C_WHITE);
    } else {
        float gw = font_width_role(TEXT_SMALL, glyph, TEXT_TRACK_NONE);
        font_text_role(TEXT_SMALL, glyph, x + (UI_KEYCAP_SIZE - gw) * 0.5f,
                       y + 2.0f, C_WHITE, TEXT_TRACK_NONE);
    }
}

float ui_keycap(const char *glyph, const char *label, float x, float y)
{
    draw_rect(x, y, UI_KEYCAP_SIZE, UI_KEYCAP_SIZE, C_HAIR);
    draw_rect(x + 1.0f, y + 1.0f, UI_KEYCAP_SIZE - 2.0f, UI_KEYCAP_SIZE - 2.0f,
              C_FIELD);
    keycap_shape(glyph, x, y);

    float label_x = x + UI_KEYCAP_LABEL_X;
    font_text_role(TEXT_SMALL, label, label_x, y + 2.0f, C_DIM,
                   TEXT_TRACK_NONE);
    return label_x + font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE) +
           KEYCAP_TRAILING;
}

float ui_keycap_right(const char *glyph, const char *label, float x_right,
                      float y, float min_x)
{
    char fitted[64];
    float label_max;
    float label_w;
    float x;

    if (glyph == NULL || glyph[0] == '\0' || label == NULL || label[0] == '\0')
        return x_right;
    if (x_right - min_x < UI_KEYCAP_LABEL_X)
        return x_right;

    label_max = x_right - min_x - UI_KEYCAP_LABEL_X;
    font_fit_role(TEXT_SMALL, label, label_max, fitted, sizeof(fitted),
                  TEXT_TRACK_NONE);
    if (fitted[0] == '\0')
        return x_right;

    label_w = font_width_role(TEXT_SMALL, fitted, TEXT_TRACK_NONE);
    x = x_right - UI_KEYCAP_LABEL_X - label_w;
    if (x < min_x)
        x = min_x;
    ui_keycap(glyph, fitted, x, y);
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

void ui_header_identity(const char *host, int port, const char *state,
                        int connected)
{    const char *label = connected ? state : "NOT CONNECTED";
    if (label == NULL || label[0] == '\0')
        label = connected ? "CONNECTED" : "NOT CONNECTED";

    float state_w = font_width_role(TEXT_SMALL, label, TEXT_TRACK_NONE);
    float state_x = 942.0f - state_w;
    font_text_role(TEXT_SMALL, label, state_x, 25.5f, connected ? C_GREEN : C_DIM,
                   TEXT_TRACK_NONE);

    if (!connected || host == NULL || host[0] == '\0')
        return;

    char port_text[8];
    snprintf(port_text, sizeof(port_text), ":%d", port);
    float port_w = font_width_role(TEXT_SMALL, port_text, TEXT_TRACK_NONE);
    float port_x = state_x - 12.0f - port_w;
    font_text_role(TEXT_SMALL, port_text, port_x, 25.5f, C_CYAN_DIM,
                   TEXT_TRACK_NONE);

    float host_max = port_x - 12.0f - 600.0f;
    char fitted[160];
    if (host_max > 24.0f)
        font_fit_role(TEXT_READING, host, host_max, fitted, sizeof(fitted),
                      TEXT_TRACK_NONE);
    else
        fitted[0] = '\0';
    font_text_role(TEXT_READING, fitted, 600.0f, 22.0f, C_CYAN,
                   TEXT_TRACK_NONE);
}

void ui_login_value(const char *username, int anonymous)
{
    if (anonymous) {
        font_text_role_right(TEXT_TITLE, "ANONYMOUS", 928.0f, 104.0f,
                             C_WHITE, TEXT_TRACK_NONE);
        return;
    }
    if (username != NULL && username[0] != '\0') {
        char fitted[128];
        font_fit_role(TEXT_READING, username, 328.0f, fitted, sizeof(fitted),
                      TEXT_TRACK_NONE);
        font_text_role_right(TEXT_READING, fitted, 928.0f, 104.0f, C_WHITE,
                             TEXT_TRACK_NONE);
        return;
    }
    font_text_role_right(TEXT_TITLE, "--", 928.0f, 104.0f, C_WHITE,
                         TEXT_TRACK_NONE);
}
