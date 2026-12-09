/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/pkg_header.h"

#include <stdio.h>
#include <string.h>

#include "core/sha1.h"

static uint32_t be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

void pkg_header_hmac(const unsigned char *data, size_t len,
                     unsigned char out[PKG_HEADER_HMAC_SIZE])
{
    unsigned char digest[20];
    unsigned char block[64];

    Sha1 ctx;
    sha1_init(&ctx);
    sha1_update(&ctx, data, len);
    sha1_final(&ctx, digest);

    memset(block, 0, sizeof(block));
    memcpy(&block[0], &digest[4], 8);
    memcpy(&block[8], &digest[4], 8);
    memcpy(&block[16], &digest[12], 4);
    block[20] = digest[16];
    block[21] = digest[1];
    block[22] = digest[2];
    block[23] = digest[3];
    memcpy(&block[24], &block[16], 8);

    sha1_init(&ctx);
    sha1_update(&ctx, block, sizeof(block));
    sha1_final(&ctx, digest);
    memcpy(out, digest, PKG_HEADER_HMAC_SIZE);
}

static void patch_content_id(const SfoInfo *sfo, unsigned char *out)
{
    char content_id[PKG_HEADER_CONTENT_ID_MAX];
    if (sfo->content_id[0] != '\0') {
        snprintf(content_id, sizeof(content_id), "%s", sfo->content_id);
    } else {
        snprintf(content_id, sizeof(content_id),
                 "EP9000-%s_00-0000000000000000", sfo->title_id);
    }

    memset(out + PKG_HEADER_CONTENT_ID_OFFSET, 0, PKG_HEADER_CONTENT_ID_MAX);
    size_t len = strlen(content_id);
    if (len > PKG_HEADER_CONTENT_ID_MAX - 1)
        len = PKG_HEADER_CONTENT_ID_MAX - 1;
    memcpy(out + PKG_HEADER_CONTENT_ID_OFFSET, content_id, len);
}

int pkg_header_build(const SfoInfo *sfo,
                     unsigned char out[PKG_HEADER_SIZE])
{
    if (sfo == NULL || out == NULL)
        return 0;

    memcpy(out, pkg_head_template, PKG_HEADER_SIZE);
    patch_content_id(sfo, out);

    unsigned char hmac[PKG_HEADER_HMAC_SIZE];

    /* The package header's own length, then the digest at its end. */
    uint32_t len = be32(out + PKG_HEADER_BODY_LEN_OFFSET);
    if (len > PKG_HEADER_SIZE - PKG_HEADER_HMAC_SIZE)
        return 0;
    pkg_header_hmac(out, len, hmac);
    memcpy(out + len, hmac, PKG_HEADER_HMAC_SIZE);

    /* The package-info block. */
    uint32_t off = be32(out + PKG_HEADER_INFO_BLOCK_OFFSET);
    len = be32(out + PKG_HEADER_INFO_BLOCK_LEN_OFFSET);
    uint32_t hmac_at = be32(out + PKG_HEADER_INFO_HMAC_OFFSET);
    if (len < 64 || off > PKG_HEADER_SIZE || len - 64 > PKG_HEADER_SIZE - off ||
        hmac_at > PKG_HEADER_SIZE - PKG_HEADER_HMAC_SIZE)
        return 0;
    pkg_header_hmac(out + off, len - 64, hmac);
    memcpy(out + hmac_at, hmac, PKG_HEADER_HMAC_SIZE);

    /* The whole header. */
    len = be32(out + PKG_HEADER_TOTAL_LEN_OFFSET);
    if (len > PKG_HEADER_SIZE - PKG_HEADER_HMAC_SIZE)
        return 0;
    pkg_header_hmac(out, len, hmac);
    memcpy(out + len, hmac, PKG_HEADER_HMAC_SIZE);

    return 1;
}
