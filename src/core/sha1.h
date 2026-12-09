/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_SHA1_H
#define VFTP_CORE_SHA1_H

#include <stddef.h>
#include <stdint.h>

/*
 * SHA-1, used only by the Vita package-header HMAC (U2). The algorithm is
 * FIPS 180-1; this is a small streaming implementation with a fixed 20-byte
 * digest, not a general-purpose crypto module.
 */

typedef struct {
    uint32_t state[5];
    uint64_t bitlen;
    unsigned char data[64];
    size_t datalen;
} Sha1;

void sha1_init(Sha1 *ctx);
void sha1_update(Sha1 *ctx, const void *data, size_t len);
void sha1_final(Sha1 *ctx, unsigned char out[20]);

#endif
