/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "gfx/type.h"

#include <stddef.h>

/*
 * The C2 starting sizes: 18 reading, 15 title, 13 label, 12 small. Hero and
 * emphasis start at their line-box targets. The targets are the old ladder's
 * rendered line boxes, not cap heights; the D95 measurement records the PGF
 * line box each role produces.
 */
static const TypeSpec SPECS[TEXT_ROLE_COUNT] = {
    {35.0f, 35.0f, 5.0f},   /* HERO */
    {21.0f, 21.0f, 3.0f},   /* EMPHASIS */
    {14.0f, 15.0f, 2.0f},   /* TITLE */
    {18.0f, 18.0f, 1.5f},   /* READING */
    {10.5f, 13.0f, 1.5f},   /* LABEL */
    {10.5f, 12.0f, 1.5f}    /* SMALL */
};

static const char *const NAMES[TEXT_ROLE_COUNT] = {
    "hero", "emphasis", "title", "reading", "label", "small"
};

const TypeSpec *type_spec(TextRole role)
{
    if (role < TEXT_HERO || role >= TEXT_ROLE_COUNT)
        return NULL;
    return &SPECS[role];
}

const char *type_role_name(TextRole role)
{
    if (role < TEXT_HERO || role >= TEXT_ROLE_COUNT)
        return "none";
    return NAMES[role];
}
