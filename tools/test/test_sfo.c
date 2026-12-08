/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void test_full(void)
{
    unsigned char buf[1024];
    size_t len = 0;
    SfoInfo info;
    const char *missing = NULL;

    CHECK(load_fixture("full.sfo", buf, sizeof(buf), &len));
    CHECK(sfo_parse(buf, len, &info, &missing) == SFO_OK);
    CHECK(missing == NULL);
    CHECK(strcmp(info.title, "Vita FTP Shell") == 0);
    CHECK(strcmp(info.title_id, "HOMEBREW1") == 0);
    CHECK(strcmp(info.app_ver, "01.00") == 0);
    CHECK(strcmp(info.category, "gd") == 0);
    CHECK(strcmp(info.content_id,
                 "HB0001-HOMEBREW1_00-0000000000000000") == 0);
}

static void test_minimal(void)
{
    unsigned char buf[1024];
    size_t len = 0;
    SfoInfo info;
    const char *missing = NULL;

    CHECK(load_fixture("minimal.sfo", buf, sizeof(buf), &len));
    CHECK(sfo_parse(buf, len, &info, &missing) == SFO_OK);
    CHECK(strcmp(info.title, "Vita FTP Shell") == 0);
    CHECK(info.content_id[0] == '\0');
}

static void test_missing_key(void)
{
    unsigned char buf[1024];
    size_t len = 0;
    SfoInfo info;
    const char *missing = NULL;

    CHECK(load_fixture("missing-title.sfo", buf, sizeof(buf), &len));
    CHECK(sfo_parse(buf, len, &info, &missing) == SFO_ERR_KEY_MISSING);
    CHECK(missing != NULL && strcmp(missing, "TITLE") == 0);
}

static void test_malformed(void)
{
    unsigned char buf[1024];
    size_t len = 0;
    SfoInfo info;
    const char *missing = NULL;

    CHECK(load_fixture("truncated.sfo", buf, sizeof(buf), &len));
    CHECK(sfo_parse(buf, len, &info, &missing) == SFO_ERR_TRUNCATED);

    CHECK(load_fixture("bad-offset.sfo", buf, sizeof(buf), &len));
    CHECK(sfo_parse(buf, len, &info, &missing) == SFO_ERR_OFFSET);

    /* A header shorter than the fixed 20 bytes is truncated, not magic. */
    memset(buf, 0, sizeof(buf));
    buf[0] = 0x00;
    buf[1] = 'P';
    buf[2] = 'S';
    buf[3] = 'F';
    CHECK(sfo_parse(buf, 4, &info, &missing) == SFO_ERR_TRUNCATED);

    /* The right length but the wrong magic is the magic error. */
    memcpy(buf, "\x00PSX", 4);
    CHECK(sfo_parse(buf, SFO_HEADER_SIZE, &info, &missing) ==
          SFO_ERR_MAGIC);

    CHECK(sfo_parse(NULL, 0, &info, &missing) == SFO_ERR_TRUNCATED);
}

static void test_read_string(void)
{
    unsigned char buf[1024];
    size_t len = 0;
    char value[16];

    CHECK(load_fixture("installed.sfo", buf, sizeof(buf), &len));
    CHECK(sfo_read_string(buf, len, "APP_VER", value, sizeof(value)) == 1);
    CHECK(strcmp(value, "01.00") == 0);
    CHECK(sfo_read_string(buf, len, "CONTENT_ID", value, sizeof(value)) == 0);
    CHECK(value[0] == '\0');
    CHECK(sfo_read_string(buf, len, "APP_VER", value, 4) == 1);
    CHECK(strcmp(value, "01.") == 0);
}

int main(void)
{
    test_full();
    test_minimal();
    test_missing_key();
    test_malformed();
    test_read_string();

    if (s_failures != 0) {
        fprintf(stderr, "test_sfo: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_sfo: OK\n");
    return 0;
}
