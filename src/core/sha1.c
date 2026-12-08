/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/sha1.h"

#include <string.h>

static uint32_t rol(uint32_t value, int bits)
{
    return (value << bits) | (value >> (32 - bits));
}

static uint32_t be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void sha1_block(Sha1 *ctx, const unsigned char block[64])
{
    uint32_t w[80];
    for (int i = 0; i < 16; ++i)
        w[i] = be32(block + i * 4);
    for (int i = 16; i < 80; ++i)
        w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    uint32_t a = ctx->state[0];
    uint32_t b = ctx->state[1];
    uint32_t c = ctx->state[2];
    uint32_t d = ctx->state[3];
    uint32_t e = ctx->state[4];

    for (int i = 0; i < 80; ++i) {
        uint32_t f;
        uint32_t k;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        uint32_t temp = rol(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rol(b, 30);
        b = a;
        a = temp;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
}

void sha1_init(Sha1 *ctx)
{
    ctx->state[0] = 0x67452301u;
    ctx->state[1] = 0xEFCDAB89u;
    ctx->state[2] = 0x98BADCFEu;
    ctx->state[3] = 0x10325476u;
    ctx->state[4] = 0xC3D2E1F0u;
    ctx->bitlen = 0;
    ctx->datalen = 0;
}

void sha1_update(Sha1 *ctx, const void *data, size_t len)
{
    const unsigned char *bytes = data;
    for (size_t i = 0; i < len; ++i) {
        ctx->data[ctx->datalen++] = bytes[i];
        if (ctx->datalen == sizeof(ctx->data)) {
            sha1_block(ctx, ctx->data);
            ctx->bitlen += 512;
            ctx->datalen = 0;
        }
    }
}

void sha1_final(Sha1 *ctx, unsigned char out[20])
{
    size_t i = ctx->datalen;

    ctx->data[i++] = 0x80;
    if (i > 56) {
        while (i < 64)
            ctx->data[i++] = 0;
        sha1_block(ctx, ctx->data);
        i = 0;
    }
    while (i < 56)
        ctx->data[i++] = 0;

    ctx->bitlen += (uint64_t)ctx->datalen * 8;
    for (int b = 0; b < 8; ++b)
        ctx->data[56 + b] = (unsigned char)(ctx->bitlen >> (56 - b * 8));
    sha1_block(ctx, ctx->data);

    for (int word = 0; word < 5; ++word) {
        out[word * 4] = (unsigned char)(ctx->state[word] >> 24);
        out[word * 4 + 1] = (unsigned char)(ctx->state[word] >> 16);
        out[word * 4 + 2] = (unsigned char)(ctx->state[word] >> 8);
        out[word * 4 + 3] = (unsigned char)ctx->state[word];
    }
}
