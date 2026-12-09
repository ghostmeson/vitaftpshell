/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/pkg_header.h"
#include "core/sha1.h"
#include "core/sfo.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static int load_fixture(const char *name, unsigned char *buf, size_t cap,
                        size_t *len)
{
    static const char *const DIRS[] = {
        "tools/test/fixtures/install", "./fixtures/install",
        "../tools/test/fixtures/install", "../../tools/test/fixtures/install"};

    for (size_t i = 0; i < sizeof(DIRS) / sizeof(DIRS[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", DIRS[i], name);
        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;
        size_t got = fread(buf, 1, cap, file);
        fclose(file);
        *len = got;
        return 1;
    }
    return 0;
}

static void hex(const unsigned char *bytes, size_t len, char *out)
{
    static const char DIGITS[] = "0123456789abcdef";
    for (size_t i = 0; i < len; ++i) {
        out[i * 2] = DIGITS[bytes[i] >> 4];
        out[i * 2 + 1] = DIGITS[bytes[i] & 0xF];
    }
    out[len * 2] = '\0';
}

static void test_sha1(void)
{
    unsigned char digest[20];
    char text[41];

    Sha1 ctx;
    sha1_init(&ctx);
    sha1_update(&ctx, "abc", 3);
    sha1_final(&ctx, digest);
    hex(digest, sizeof(digest), text);
    CHECK(strcmp(text, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);

    sha1_init(&ctx);
    sha1_final(&ctx, digest);
    hex(digest, sizeof(digest), text);
    CHECK(strcmp(text, "da39a3ee5e6b4b0d3255bfef95601890afd80709") == 0);

    /* A one-shot update of the same bytes gives the same digest as the
     * streaming form across the 64-byte block boundary. */
    unsigned char block[130];
    memset(block, 'a', sizeof(block));
    unsigned char one[20];
    unsigned char many[20];
    sha1_init(&ctx);
    sha1_update(&ctx, block, sizeof(block));
    sha1_final(&ctx, one);
    sha1_init(&ctx);
    for (size_t i = 0; i < sizeof(block); ++i)
        sha1_update(&ctx, block + i, 1);
    sha1_final(&ctx, many);
    CHECK(memcmp(one, many, sizeof(one)) == 0);
}

static void test_hmac_vector(void)
{
    unsigned char expected[PKG_HEADER_HMAC_SIZE];
    size_t len = 0;
    unsigned char got[PKG_HEADER_HMAC_SIZE];

    CHECK(load_fixture("pkg_hmac_abc.bin", expected, sizeof(expected), &len));
    CHECK(len == PKG_HEADER_HMAC_SIZE);
    pkg_header_hmac((const unsigned char *)"abc", 3, got);
    CHECK(memcmp(got, expected, sizeof(got)) == 0);
}

static void test_template_size(void)
{
    CHECK(PKG_HEADER_SIZE == 1072u);
    CHECK(sizeof(pkg_head_template) == PKG_HEADER_SIZE);
}

static void test_header_build(void)
{
    unsigned char sfo_bytes[1024];
    size_t sfo_len = 0;
    unsigned char expected[PKG_HEADER_SIZE];
    size_t expected_len = 0;
    unsigned char header[PKG_HEADER_SIZE];
    SfoInfo sfo;
    const char *missing = NULL;

    CHECK(load_fixture("full.sfo", sfo_bytes, sizeof(sfo_bytes), &sfo_len));
    CHECK(load_fixture("head_bin.expected", expected, sizeof(expected),
                       &expected_len));
    CHECK(expected_len == PKG_HEADER_SIZE);
    CHECK(sfo_parse(sfo_bytes, sfo_len, &sfo, &missing) == SFO_OK);

    CHECK(pkg_header_build(&sfo, header) == 1);
    CHECK(memcmp(header, expected, sizeof(header)) == 0);
    CHECK(memcmp(header + PKG_HEADER_CONTENT_ID_OFFSET, sfo.content_id,
                 strlen(sfo.content_id)) == 0);

    /* A missing CONTENT_ID is synthesized from the title ID. */
    unsigned char minimal_bytes[1024];
    size_t minimal_len = 0;
    CHECK(load_fixture("minimal.sfo", minimal_bytes, sizeof(minimal_bytes),
                       &minimal_len));
    CHECK(sfo_parse(minimal_bytes, minimal_len, &sfo, &missing) == SFO_OK);
    CHECK(sfo.content_id[0] == '\0');
    CHECK(pkg_header_build(&sfo, header) == 1);
    CHECK(strncmp((const char *)header + PKG_HEADER_CONTENT_ID_OFFSET,
                  "EP9000-VFTPSHELL_00-0000000000000000", 36) == 0);
}

static void test_template_change_changes_hmac(void)
{
    unsigned char header[PKG_HEADER_SIZE];
    unsigned char changed[PKG_HEADER_SIZE];
    unsigned char a[PKG_HEADER_HMAC_SIZE];
    unsigned char b[PKG_HEADER_HMAC_SIZE];

    memcpy(header, pkg_head_template, sizeof(header));
    memcpy(changed, pkg_head_template, sizeof(changed));
    changed[0] ^= 0x01;

    pkg_header_hmac(header, sizeof(header), a);
    pkg_header_hmac(changed, sizeof(changed), b);
    CHECK(memcmp(a, b, sizeof(a)) != 0);
}

int main(void)
{
    test_sha1();
    test_hmac_vector();
    test_template_size();
    test_header_build();
    test_template_change_changes_hmac();

    if (s_failures != 0) {
        fprintf(stderr, "test_pkg_header: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_pkg_header: OK\n");
    return 0;
}
