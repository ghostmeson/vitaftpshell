/* SPDX-License-Identifier: GPL-3.0-only */

#include "gfx/layout.h"

#include <stddef.h>

#include "gfx/theme.h"

/*
 * Every region is copied from the geometry table in docs/DESIGN.md. The order
 * is the draw order: header, content, dock, legend.
 */

static const LayoutRect WORKSPACE[] = {
    {0, 0, 960, 64},
    {18, 76, 456, 352},
    {486, 76, 456, 352},
    {18, 440, 924, 64},
    {18, 510, 924, 16},
};

static const LayoutRect SITES[] = {
    {0, 0, 960, 64},
    {18, 76, 924, 110},
    {18, 198, 924, 230},
    {18, 440, 924, 64},
    {18, 510, 924, 16},
};

static const LayoutRect SITE_EDITOR[] = {
    {0, 0, 960, 64},
    {18, 76, 924, 110},
    {18, 198, 924, 230},
    {18, 440, 924, 64},
    {18, 510, 924, 16},
};

static const LayoutRect SERVER[] = {
    {0, 0, 960, 64},
    {18, 76, 552, 352},
    {582, 76, 360, 352},
    {18, 440, 924, 64},
    {18, 510, 924, 16},
};

static const LayoutRect ACTIONS[] = {
    {0, 0, 960, 64},
    {18, 76, 552, 360},
    {582, 76, 360, 360},
    {18, 440, 924, 64},
    {18, 510, 924, 16},
};

/* R11/R19/AE4: the confirm safe area gains 20 px so the 28 px item pitch and
 * the option row stay inside the body; the card bar carries the 34 px shell. */
static const LayoutRect CONFIRM[] = {
    {180, 112, 600, 320},
};

/* The system IME owns the screen; the app draws no region for it. */
static const LayoutRect TEXT_ENTRY[] = {
    {0, 0, 0, 0},
};

/*
 * The preview card covers both panes and the gutter, from the header's foot to
 * the dock's top. The dock and legend below remain visible (R3).
 */
static const LayoutRect PREVIEW[] = {
    {18, 76, 924, 352},
};

/* U11/R37: the password card uses the confirm's settled card size, centred on
 * the pane region, so it floats over the preview card or the two panes. */
static const LayoutRect PASSWORD[] = {
    {180, 122, 600, 300},
};

/* U6/KTD7: the text editor. A 700 px line list and a 212 px rail share the
 * pane band; the dock and legend are the shared regions. */
static const LayoutRect TEXT_EDITOR[] = {
    {0, 0, 960, 64},
    {18, 76, 700, 352},
    {730, 76, 212, 352},
    {18, 440, 924, 64},
    {18, 510, 924, 16},
};

LayoutRect layout_card_frame(LayoutRect safe)
{
    LayoutRect r;

    r.x = safe.x + LAYOUT_CARD_FLOAT;
    r.y = safe.y + LAYOUT_CARD_FLOAT;
    r.w = safe.w - 2 * LAYOUT_CARD_FLOAT;
    r.h = safe.h - 2 * LAYOUT_CARD_FLOAT;
    if (r.w < 0)
        r.w = 0;
    if (r.h < 0)
        r.h = 0;
    return r;
}

LayoutRect layout_card_title_bar(LayoutRect safe)
{
    LayoutRect frame = layout_card_frame(safe);
    LayoutRect r = {frame.x, frame.y, frame.w, LAYOUT_CARD_TITLE_H};

    return r;
}

LayoutRect layout_card_body(LayoutRect safe)
{
    LayoutRect frame = layout_card_frame(safe);
    LayoutRect r;

    r.x = frame.x + LAYOUT_CARD_BODY_INSET;
    r.y = frame.y + LAYOUT_CARD_BODY_TOP;
    r.w = frame.w - 2 * LAYOUT_CARD_BODY_INSET;
    r.h = frame.h - LAYOUT_CARD_BODY_TOP - LAYOUT_CARD_BODY_INSET;
    if (r.w < 0)
        r.w = 0;
    if (r.h < 0)
        r.h = 0;
    return r;
}

/* The shadow is the frame rect moved by the theme offset. The floating inset
 * is larger than the offset, so the shadow stays inside the safe area. */
LayoutRect layout_card_shadow(LayoutRect safe)
{
    LayoutRect frame = layout_card_frame(safe);
    LayoutRect r = {frame.x + (int)CARD_SHADOW_DX,
                    frame.y + (int)CARD_SHADOW_DY, frame.w, frame.h};

    return r;
}

const LayoutRect *layout_regions(LayoutSurface surface, unsigned *count)
{
    const LayoutRect *regions = NULL;
    unsigned n = 0;

    switch (surface) {
    case LAYOUT_WORKSPACE:
        regions = WORKSPACE;
        n = sizeof(WORKSPACE) / sizeof(WORKSPACE[0]);
        break;
    case LAYOUT_SITES:
        regions = SITES;
        n = sizeof(SITES) / sizeof(SITES[0]);
        break;
    case LAYOUT_SITE_EDITOR:
        regions = SITE_EDITOR;
        n = sizeof(SITE_EDITOR) / sizeof(SITE_EDITOR[0]);
        break;
    case LAYOUT_SERVER:
        regions = SERVER;
        n = sizeof(SERVER) / sizeof(SERVER[0]);
        break;
    case LAYOUT_ACTIONS:
        regions = ACTIONS;
        n = sizeof(ACTIONS) / sizeof(ACTIONS[0]);
        break;
    case LAYOUT_CONFIRM:
        regions = CONFIRM;
        n = sizeof(CONFIRM) / sizeof(CONFIRM[0]);
        break;
    case LAYOUT_TEXT_ENTRY:
        regions = TEXT_ENTRY;
        n = 0; /* the zero rect is a placeholder, not a drawable region */
        break;
    case LAYOUT_PREVIEW:
        regions = PREVIEW;
        n = sizeof(PREVIEW) / sizeof(PREVIEW[0]);
        break;
    case LAYOUT_PASSWORD:
        regions = PASSWORD;
        n = sizeof(PASSWORD) / sizeof(PASSWORD[0]);
        break;
    case LAYOUT_TEXT_EDITOR:
        regions = TEXT_EDITOR;
        n = sizeof(TEXT_EDITOR) / sizeof(TEXT_EDITOR[0]);
        break;
    default:
        break;
    }

    if (count != NULL)
        *count = n;
    return regions;
}

const char *layout_surface_name(LayoutSurface surface)
{
    switch (surface) {
    case LAYOUT_WORKSPACE:
        return "WORKSPACE";
    case LAYOUT_SITES:
        return "SITES";
    case LAYOUT_SITE_EDITOR:
        return "SITE EDITOR";
    case LAYOUT_SERVER:
        return "SERVER";
    case LAYOUT_ACTIONS:
        return "ACTIONS";
    case LAYOUT_CONFIRM:
        return "CONFIRM";
    case LAYOUT_TEXT_ENTRY:
        return "TEXT ENTRY";
    case LAYOUT_PREVIEW:
        return "PREVIEW";
    case LAYOUT_PASSWORD:
        return "PASSWORD";
    case LAYOUT_TEXT_EDITOR:
        return "TEXT EDITOR";
    default:
        return "UNKNOWN";
    }
}
