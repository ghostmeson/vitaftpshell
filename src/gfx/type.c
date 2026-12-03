/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "gfx/type.h"

#include <stddef.h>

/*
 * The role table. The five fixed-chrome roles draw the 5x7 stencil; READING
 * draws PVF at 18 px with a 1.5 stencil fallback. The wordmark's 4.0 step is
 * owned by font_wordmark.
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
