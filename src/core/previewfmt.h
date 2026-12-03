/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#ifndef VFTP_CORE_PREVIEWFMT_H
#define VFTP_CORE_PREVIEWFMT_H

#include <stddef.h>

/*
 * The preview card's format policy (R9-R12, R24). Pure classification: the
 * caller reads name and a bounded probe; nothing here touches a file, a codec,
 * or the platform.
 */

/* The probe the classifier reads before it decides (U1). */
#define PREVIEW_PROBE_BYTES 4096u
/* The text renderer's ceiling; a longer file truncates at a line boundary. */
#define PREVIEW_TEXT_MAX (64u * 1024u)
/* The worker's bounded mirror while a remote preview downloads (KTD6). */
#define PREVIEW_MIRROR_BYTES (128u * 1024u)
/* One archive entry decompresses into at most this much memory (R11). */
#define PREVIEW_ENTRY_MAX (4u * 1024u * 1024u)
/* A local image file may be larger than an archive entry; the frame itself is
 * bounded by PREVIEW_PIXEL_MAX, so this only bounds the compressed read. */
#define PREVIEW_IMAGE_FILE_MAX (16u * 1024u * 1024u)
/* The image decoder refuses a header above this pixel count (U5). */
#define PREVIEW_PIXEL_MAX (24u * 1000u * 1000u)

typedef enum {
    PREVIEW_KIND_TEXT = 0,
    PREVIEW_KIND_IMAGE,
    PREVIEW_KIND_ARCHIVE,
    PREVIEW_KIND_PACKAGE,
    PREVIEW_KIND_HEX
} PreviewKind;

/*
 * Decide what the card does with a row. The name gives the candidate through
 * the icon map; the probe confirms or overrules it. A file whose name promises
 * an image or an archive but whose bytes do not match falls to hex. An empty
 * probe is a text file with zero bytes. `probe` may be NULL only when
 * `probe_len` is zero.
 */
PreviewKind preview_classify(const char *name, const unsigned char *probe,
                             size_t probe_len);

#endif
