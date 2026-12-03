/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "gfx/type.h"

#include <stddef.h>

/*
 * The role table. The five fixed-chrome roles are the 5x7 stencil at the old
 * 5.0/3.0/2.0/1.5/1.5 ladder. READING is the system PVF face at 18 px; its
 * fallback is the stencil at 1.5. The wordmark is the one direct stencil step
 * at 4.0, owned by the wrapper in font.c.
 */
static const TypeSpec SPECS[TEXT_ROLE_COUNT] = {
    {FONT_STENCIL, 5.0f, 5.0f},   /* HERO */
    {FONT_STENCIL, 3.0f, 3.0f},   /* EMPHASIS */
    {FONT_STENCIL, 2.0f, 2.0f},   /* TITLE */
    {FONT_SYSTEM, 18.0f, 1.5f},   /* READING */
    {FONT_STENCIL, 1.5f, 1.5f},   /* LABEL */
    {FONT_STENCIL, 1.5f, 1.5f}    /* SMALL */
};

static const char *const NAMES[TEXT_ROLE_COUNT] = {
    "hero", "emphasis", "title", "reading", "label", "small"
};

const TypeSpec *type_spec(TextRole role)
{
    if (role >= TEXT_ROLE_COUNT)
        return NULL;
    return &SPECS[role];
}

const char *type_role_name(TextRole role)
{
    if (role >= TEXT_ROLE_COUNT)
        return "none";
    return NAMES[role];
}
