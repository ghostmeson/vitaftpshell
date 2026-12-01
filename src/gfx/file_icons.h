/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#ifndef VFTP_GFX_FILE_ICONS_H
#define VFTP_GFX_FILE_ICONS_H

#include <stdint.h>

#include "core/fileicon.h"

/*
 * 16x16 1-bit type masks (D105, R22-R29). The masks are generated from the
 * vendored SVGs into file_icons.c; drawing uses the existing rect primitives,
 * with no runtime asset load and no per-frame allocation.
 */

/* The 16 rows, bit 15 is the leftmost column; NULL for an unknown value. */
const uint16_t *file_icon_mask(FileIcon icon);

void file_icon_draw(FileIcon icon, float x, float y, uint32_t color);

#endif
