/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_IMECONV_H
#define VFTP_CORE_IMECONV_H

#include <stddef.h>
#include <stdint.h>

/*
 * UTF-8 <-> UTF-16 conversion for the system text-entry adapter (KTD5).
 * Plain C so the host suite can prove the 2,048-unit and 6 KiB boundaries
 * without a Vita header; the adapter only supplies the platform buffers.
 */

/* Returns the UTF-8 byte count, excluding the terminator. Sets *truncated
 * when any code point did not fit and the result was cut at a code-point
 * boundary. */
size_t imeconv_utf16_to_utf8(const uint16_t *src, char *dst, size_t cap,
                             int *truncated);

/* Bounded UTF-8 to UTF-16LE. Invalid input becomes U+FFFD; a value that does
 * not fit is cut at a code-point boundary. */
void imeconv_utf8_to_utf16(const char *src, uint16_t *dst, size_t cap);

#endif
