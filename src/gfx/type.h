/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#ifndef VFTP_GFX_TYPE_H
#define VFTP_GFX_TYPE_H

/*
 * The two-zone type classes. The fixed chrome is the 5x7 stencil at the
 * pre-D113 ladder; the reading zone is the system PVF face at its native
 * 18 px raster. A role owns its face, its draw size, and its fallback stencil
 * scale. Hierarchy comes from colour, case, tracking, and placement. Track is
 * a per-call value, not a role property: the screen name tracks 1 px, panel
 * titles and dock words track 2 px, and paths and values are untracked.
 */

typedef enum {
    FONT_STENCIL = 0,
    FONT_SYSTEM = 1
} FontFace;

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

#define TEXT_PX 18.0f

typedef struct {
    FontFace face;
    float px;
    float fallback_px;
} TypeSpec;

/* NULL for a role outside TEXT_HERO..TEXT_SMALL. */
const TypeSpec *type_spec(TextRole role);
const char *type_role_name(TextRole role);

#endif
