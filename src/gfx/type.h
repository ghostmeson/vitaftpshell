/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#ifndef VFTP_GFX_TYPE_H
#define VFTP_GFX_TYPE_H

/*
 * The D113 type classes. A role owns the line-box target, the starting PGF
 * pixel size, and the fallback stencil scale. The C2 sizes are the starting
 * points; the D95 measurement replaces a starting size with the measured line
 * box. Track is a per-call value, not a role property: the screen name tracks
 * 1 px, panel titles and dock words track 2 px, and paths and values are
 * untracked.
 */

typedef enum {
    TEXT_HERO = 0,
    TEXT_EMPHASIS,
    TEXT_TITLE,
    TEXT_READING,
    TEXT_LABEL,
    TEXT_SMALL,
    TEXT_ROLE_COUNT
} TextRole;

#define TEXT_TRACK_NONE 0.0f
#define TEXT_TRACK_SCREEN 1.0f
#define TEXT_TRACK_TITLE 2.0f

typedef struct {
    float line_box;
    float start_px;
    float fallback_px;
} TypeSpec;

/* NULL for a role outside TEXT_HERO..TEXT_SMALL. */
const TypeSpec *type_spec(TextRole role);
const char *type_role_name(TextRole role);

#endif
