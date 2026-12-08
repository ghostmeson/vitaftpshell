/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_PKG_HEADER_H
#define VFTP_CORE_PKG_HEADER_H

#include <stddef.h>

#include "core/sfo.h"

/*
 * The Vita package header, `sce_sys/package/head.bin` (U2, KTD2). The
 * promoter expects the 1,072-byte template with the content ID patched and
 * three HMAC fields recomputed, exactly as VitaShell's `makeHeadBin` does.
 *
 * The template is vendored from VitaShell (GPLv3) with its notice in
 * docs/THIRD_PARTY.md; `head_bin.c` is generated from the binary input so the
 * bytes and their provenance cannot drift.
 */

#define PKG_HEADER_SIZE 1072u
#define PKG_HEADER_HMAC_SIZE 16u
#define PKG_HEADER_CONTENT_ID_OFFSET 0x30u
#define PKG_HEADER_CONTENT_ID_MAX 48u
/* The template's big-endian length and HMAC fields. */
#define PKG_HEADER_INFO_BLOCK_OFFSET 0x8u
#define PKG_HEADER_INFO_BLOCK_LEN_OFFSET 0x10u
#define PKG_HEADER_BODY_LEN_OFFSET 0xD0u
#define PKG_HEADER_INFO_HMAC_OFFSET 0xD4u
#define PKG_HEADER_TOTAL_LEN_OFFSET 0xE8u

extern const unsigned char pkg_head_template[PKG_HEADER_SIZE];

/*
 * The package HMAC: SHA-1 over the data, then the fixed 64-byte expansion
 * VitaShell's `fpkg_hmac` builds, then SHA-1 again, keeping the first 16
 * bytes. Exposed so the test can pin the known vector.
 */
void pkg_header_hmac(const unsigned char *data, size_t len,
                     unsigned char out[PKG_HEADER_HMAC_SIZE]);

/*
 * Build a complete header from the package's SFO. A missing CONTENT_ID
 * synthesizes `EP9000-<TITLE_ID>_00-0000000000000000`, as VitaShell does.
 * Returns 0 when the template's own offsets are out of bounds, so a corrupted
 * table can never make the builder write outside `out`.
 */
int pkg_header_build(const SfoInfo *sfo,
                     unsigned char out[PKG_HEADER_SIZE]);

#endif
