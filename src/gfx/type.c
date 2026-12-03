/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "gfx/type.h"

#include <stddef.h>

/*
 * The D115 fallback ladder only. Every role draws at TEXT_PX in the system
 * face; the stencil sizes below are the failure state's deliberate exception.
 */
static const TypeSpec SPECS[TEXT_ROLE_COUNT] = {
    {5.0f},   /* HERO */
    {3.0f},   /* EMPHASIS */
    {2.0f},   /* TITLE */
    {1.5f},   /* READING */
    {1.5f},   /* LABEL */
    {1.5f}    /* SMALL */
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
