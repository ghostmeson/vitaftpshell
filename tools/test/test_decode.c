/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/previewfmt.h"
#include "decode/archive.h"
#include "decode/archive_write.h"
#include "decode/decode.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static const char *fixture_path(const char *name)
{
    static char path[1024];
    const char *file = __FILE__;
    const char *slash = strrchr(file, '/');
    size_t dir = slash ? (size_t)(slash - file) : 1;

    if (slash)
        snprintf(path, sizeof(path), "%.*s/fixtures/%s", (int)dir, file, name);
    else
        snprintf(path, sizeof(path), "./fixtures/%s", name);
    return path;
}

static unsigned char *read_file(const char *path, size_t *out_len)
{
    FILE *file = fopen(path, "rb");
    unsigned char *bytes;
    long size;

    *out_len = 0;
    if (file == NULL)
        return NULL;
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    bytes = malloc((size_t)size);
    if (bytes == NULL || fread(bytes, 1, (size_t)size, file) != (size_t)size) {
        free(bytes);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *out_len = (size_t)size;
    return bytes;
}

static unsigned char *read_fixture(const char *name, size_t *out_len)
{
    unsigned char *bytes = read_file(fixture_path(name), out_len);

    if (bytes == NULL) {
        fprintf(stderr, "cannot open fixture %s\n", fixture_path(name));
        s_failures++;
    }
    return bytes;
}

/* A fixture whose writer is optional on the host: absent means "skip", not
 * "fail the suite". */
static unsigned char *read_optional_fixture(const char *name, size_t *out_len)
{
    return read_file(fixture_path(name), out_len);
}

static int measure_one(void *ctx, uint32_t codepoint)
{
    (void)ctx;
    (void)codepoint;
    return 1;
}

static int measure_five(void *ctx, uint32_t codepoint)
{
    (void)ctx;
    (void)codepoint;
    return 5;
}

static void test_jpeg_fits(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("small.jpg", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    CHECK(decode_image(bytes, len, 900, 340, &image, &reason) == DECODE_OK);
    CHECK(image.width <= 900 && image.height <= 340);
    CHECK(image.rgba != NULL);
    decode_image_free(&image);

    /* No EXIF: the source geometry is untouched. */
    CHECK(decode_image(bytes, len, 1000, 1000, &image, &reason) == DECODE_OK);
    CHECK(image.width == 100 && image.height == 60);
    decode_image_free(&image);

    /* A body smaller than the source forces a decode-time downscale. */
    CHECK(decode_image(bytes, len, 40, 30, &image, &reason) == DECODE_OK);
    CHECK(image.width <= 40 && image.height <= 30);
    CHECK(image.rgba != NULL);
    decode_image_free(&image);

    free(bytes);
}

static void test_png_alpha(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("alpha.png", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    CHECK(decode_image(bytes, len, 100, 100, &image, &reason) == DECODE_OK);
    CHECK(image.width == 8 && image.height == 8);
    CHECK(image.rgba != NULL);
    if (image.rgba != NULL) {
        CHECK(image.rgba[3] == 0x40);              /* top-left */
        CHECK(image.rgba[(4 * 4) + 3] == 0x80);    /* top-right block */
        CHECK(image.rgba[(7 * 8 + 7) * 4 + 3] == 0xFF);
    }
    decode_image_free(&image);
    free(bytes);
}

static void test_bmp(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("small.bmp", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    CHECK(decode_image(bytes, len, 100, 100, &image, &reason) == DECODE_OK);
    CHECK(image.width == 8 && image.height == 6);
    CHECK(image.rgba != NULL);
    if (image.rgba != NULL) {
        /* The fixture's bottom row is the display's top row. */
        CHECK(image.rgba[0] == 200 && image.rgba[1] == 200 &&
              image.rgba[2] == 0 && image.rgba[3] == 255);
    }
    decode_image_free(&image);
    free(bytes);
}

static void test_webp(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("small.webp", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    CHECK(decode_image(bytes, len, 100, 100, &image, &reason) == DECODE_OK);
    CHECK(image.width == 8 && image.height == 8);
    CHECK(image.rgba != NULL);
    if (image.rgba != NULL)
        CHECK(image.rgba[3] == 0x40);
    decode_image_free(&image);
    free(bytes);
}

static void test_exif_orientation(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("exif6.jpg", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    /* Orientation 6 rotates the 100x60 source a quarter turn: 60x100. */
    CHECK(decode_image(bytes, len, 1000, 1000, &image, &reason) == DECODE_OK);
    CHECK(image.width == 60 && image.height == 100);
    CHECK(image.rgba != NULL);
    decode_image_free(&image);
    free(bytes);
}

static void test_pixel_cap(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("huge-header.png", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    memset(&image, 0x5A, sizeof(image));
    CHECK(decode_image(bytes, len, 900, 340, &image, &reason) ==
          DECODE_TOO_LARGE);
    CHECK(image.rgba == NULL && image.width == 0 && image.height == 0);
    CHECK(reason != NULL && strstr(reason, "TOO LARGE") != NULL);
    free(bytes);
}

static void test_truncated_jpeg(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("truncated.jpg", &len);
    DecodeImage image;
    const char *reason = NULL;

    if (bytes == NULL)
        return;

    CHECK(decode_image(bytes, len, 900, 340, &image, &reason) ==
          DECODE_FAILED);
    CHECK(image.rgba == NULL && image.width == 0 && image.height == 0);
    CHECK(reason != NULL);
    free(bytes);
}

static void test_unsupported_image(void)
{
    static const unsigned char gif[] = {'G', 'I', 'F', '8', '9', 'a',
                                        1,   0,   1,   0,   0,   0};
    DecodeImage image;
    const char *reason = NULL;

    CHECK(decode_image(gif, sizeof(gif), 100, 100, &image, &reason) ==
          DECODE_UNSUPPORTED);
    CHECK(image.rgba == NULL && image.width == 0 && image.height == 0);
    CHECK(reason != NULL && strcmp(reason, "UNSUPPORTED IMAGE") == 0);
}

static void test_text_cap(void)
{
    enum { LINE = 79, COUNT = 1200 };
    unsigned char *input = malloc((size_t)COUNT * (LINE + 1));
    DecodeText text;
    const char *reason = NULL;
    size_t expected_lines;
    size_t expected_len;
    int i;

    CHECK(input != NULL);
    if (input == NULL)
        return;
    for (i = 0; i < COUNT; ++i) {
        memset(input + (size_t)i * (LINE + 1), 'a', LINE);
        input[(size_t)i * (LINE + 1) + LINE] = '\n';
    }

    CHECK(decode_text(input, (size_t)COUNT * (LINE + 1), measure_one, NULL,
                      10000, &text, &reason) == DECODE_OK);
    CHECK(text.truncated == 1);
    CHECK(text.len <= PREVIEW_TEXT_MAX);
    CHECK(text.text != NULL && text.text[text.len] == '\0');

    /* 80*n - 1 bytes fit for n complete lines; the next line does not. */
    expected_lines = (PREVIEW_TEXT_MAX + 1) / 80;
    expected_len = expected_lines * 80 - 1;
    CHECK(text.lines == (int)expected_lines);
    CHECK(text.len == expected_len);
    if (text.len == expected_len) {
        CHECK(text.text[text.len - 1] == 'a');
        for (i = 0; i < LINE; ++i)
            CHECK(text.text[text.len - LINE + (size_t)i] == 'a');
    }
    decode_text_free(&text);
    CHECK(text.text == NULL && text.len == 0 && text.lines == 0);
    free(input);
}

static void test_text_combining(void)
{
    static const char input[] = "e\xCC\x81 e\xCC\x81 e\xCC\x81";
    DecodeText text;
    const char *reason = NULL;

    CHECK(decode_text((const unsigned char *)input, sizeof(input) - 1,
                      measure_five, NULL, 10, &text, &reason) == DECODE_OK);
    CHECK(text.lines == 3);
    CHECK(text.truncated == 0);
    CHECK(text.len == 11);
    CHECK(text.text != NULL &&
          strcmp(text.text, "e\xCC\x81\ne\xCC\x81\ne\xCC\x81") == 0);
    decode_text_free(&text);
}

static void test_text_spaces(void)
{
    static const char input[] = "hello world";
    DecodeText text;
    const char *reason = NULL;

    CHECK(decode_text((const unsigned char *)input, sizeof(input) - 1,
                      measure_one, NULL, 5, &text, &reason) == DECODE_OK);
    CHECK(text.lines == 2);
    CHECK(text.text != NULL && strcmp(text.text, "hello\nworld") == 0);
    decode_text_free(&text);
}

static void test_text_hard_break(void)
{
    static const char input[] = "abcdefghij";
    DecodeText text;
    const char *reason = NULL;

    CHECK(decode_text((const unsigned char *)input, sizeof(input) - 1,
                      measure_one, NULL, 4, &text, &reason) == DECODE_OK);
    CHECK(text.lines == 3);
    CHECK(text.text != NULL && strcmp(text.text, "abcd\nefgh\nij") == 0);
    decode_text_free(&text);
}

static void test_text_invalid(void)
{
    static const unsigned char bad[] = {'a', 0xC3, 0x28, '\n'};
    static const unsigned char nul[] = {'a', 0x00, 'b'};
    DecodeText text;
    const char *reason = NULL;

    memset(&text, 0x5A, sizeof(text));
    CHECK(decode_text(bad, sizeof(bad), measure_one, NULL, 100, &text,
                      &reason) == DECODE_UNSUPPORTED);
    CHECK(text.text == NULL && text.len == 0);
    CHECK(reason != NULL && strcmp(reason, "NOT UTF-8") == 0);

    reason = NULL;
    CHECK(decode_text(nul, sizeof(nul), measure_one, NULL, 100, &text,
                      &reason) == DECODE_UNSUPPORTED);
    CHECK(text.text == NULL);
    CHECK(reason != NULL && strcmp(reason, "NOT UTF-8") == 0);
}

static void test_text_empty(void)
{
    DecodeText text;
    const char *reason = NULL;

    CHECK(decode_text(NULL, 0, measure_one, NULL, 100, &text, &reason) ==
          DECODE_OK);
    CHECK(text.text != NULL && text.text[0] == '\0');
    CHECK(text.len == 0 && text.lines == 0 && text.truncated == 0);
    decode_text_free(&text);
}

/* --- Archive reader ------------------------------------------------------- */

typedef struct {
    const unsigned char *bytes;
    size_t len;
} FixtureSource;

static int fixture_read_at(void *ctx, uint64_t offset, void *buf, size_t cap,
                           size_t *got)
{
    FixtureSource *source = ctx;
    size_t at;
    size_t n;

    *got = 0;
    if (offset >= source->len)
        return 0;

    at = (size_t)offset;
    n = source->len - at;
    if (n > cap)
        n = cap;
    memcpy(buf, source->bytes + at, n);
    *got = n;
    return 0;
}

static ArchiveIo fixture_io(FixtureSource *source, const unsigned char *bytes,
                            size_t len)
{
    ArchiveIo io;

    source->bytes = bytes;
    source->len = len;
    io.ctx = source;
    io.read_at = fixture_read_at;
    io.size = (uint64_t)len;
    return io;
}

static void test_archive_zip_listing(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("preview.zip", &len);
    FixtureSource source;
    ArchiveIo io;
    ArchiveReader *reader = NULL;
    ArchiveEntry rows[8];
    unsigned char out[64];
    const char *reason = NULL;
    size_t got = 99;
    int count = -1;
    int total = -1;
    int too_large = -1;

    if (bytes == NULL)
        return;

    io = fixture_io(&source, bytes, len);
    CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);
    CHECK(reader != NULL);
    CHECK(reason == NULL);

    /* Flat listing in archive order, with sizes read from the headers. */
    CHECK(archive_list(reader, rows, 8, &count, &total, &reason) == ARCHIVE_OK);
    CHECK(count == 4 && total == 4);
    CHECK(strcmp(rows[0].name, "docs/") == 0);
    CHECK(rows[0].is_dir == 1);
    CHECK(rows[0].size_known == 0); /* a folder has no size to show */
    CHECK(strcmp(rows[1].name, "docs/readme.txt") == 0);
    CHECK(rows[1].is_dir == 0);
    CHECK(rows[1].size == 23 && rows[1].size_known == 1);
    CHECK(strcmp(rows[2].name, "notes.txt") == 0 && rows[2].size == 13);
    CHECK(strcmp(rows[3].name, "empty.bin") == 0);
    CHECK(rows[3].size == 0 && rows[3].size_known == 1);

    /* A cap below the entry count fills the first rows and still totals all. */
    count = -1;
    total = -1;
    CHECK(archive_list(reader, rows, 2, &count, &total, &reason) == ARCHIVE_OK);
    CHECK(count == 2 && total == 4);

    /* A zero cap counts without copying a row. */
    count = -1;
    total = -1;
    CHECK(archive_list(reader, NULL, 0, &count, &total, &reason) == ARCHIVE_OK);
    CHECK(count == 0 && total == 4);

    /* Reading decompresses only the chosen entry. */
    memset(out, 0, sizeof(out));
    CHECK(archive_read_entry(reader, 1, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_OK);
    CHECK(got == 23);
    CHECK(memcmp(out, "preview archive readme\n", 23) == 0);
    CHECK(too_large == 0);
    CHECK(reason == NULL);

    /* A read cap below the declared size refuses before writing. */
    memset(out, 0xAA, sizeof(out));
    got = 99;
    too_large = 0;
    CHECK(archive_read_entry(reader, 1, out, 8, &got, &too_large, &reason) ==
          ARCHIVE_TOO_LARGE);
    CHECK(got == 0 && too_large == 1);
    CHECK(out[0] == 0xAA && out[7] == 0xAA);

    /* An index past the last entry is a stated failure, not a crash. */
    got = 99;
    too_large = 0;
    CHECK(archive_read_entry(reader, 99, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_FAILED);
    CHECK(got == 0 && too_large == 0);

    archive_close(reader);
    free(bytes);
}

static void test_archive_corrupt_entry(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("broken.zip", &len);
    FixtureSource source;
    ArchiveIo io;
    ArchiveReader *reader = NULL;
    ArchiveEntry rows[4];
    unsigned char out[64];
    const char *reason = NULL;
    size_t got = 99;
    int count = -1;
    int total = -1;
    int too_large = 0;

    if (bytes == NULL)
        return;

    io = fixture_io(&source, bytes, len);
    CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);

    /* The central directory is intact, so the listing is complete. */
    CHECK(archive_list(reader, rows, 4, &count, &total, &reason) == ARCHIVE_OK);
    CHECK(count == 3 && total == 3);
    CHECK(strcmp(rows[0].name, "good.txt") == 0 && rows[0].size == 11);
    CHECK(strcmp(rows[1].name, "broken.txt") == 0 && rows[1].size == 18);
    CHECK(strcmp(rows[2].name, "later.txt") == 0 && rows[2].size == 13);

    memset(out, 0, sizeof(out));
    CHECK(archive_read_entry(reader, 0, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_OK);
    CHECK(got == 11 && memcmp(out, "good entry\n", 11) == 0);

    /* The corrupt stream fails alone, with a reason and no partial length. */
    memset(out, 0xAA, sizeof(out));
    got = 99;
    CHECK(archive_read_entry(reader, 1, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_FAILED);
    CHECK(got == 0);
    CHECK(reason != NULL && strcmp(reason, "ENTRY UNREADABLE") == 0);

    /* A failed entry read does not invalidate the listing or its siblings. */
    count = -1;
    total = -1;
    reason = NULL;
    CHECK(archive_list(reader, rows, 4, &count, &total, &reason) == ARCHIVE_OK);
    CHECK(count == 3 && total == 3);
    memset(out, 0, sizeof(out));
    CHECK(archive_read_entry(reader, 2, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_OK);
    CHECK(got == 13 && memcmp(out, "still listed\n", 13) == 0);

    archive_close(reader);
    free(bytes);
}

static void test_archive_over_cap(void)
{
    size_t len = 0;
    unsigned char *bytes = read_fixture("over-cap.zip", &len);
    FixtureSource source;
    ArchiveIo io;
    ArchiveReader *reader = NULL;
    ArchiveEntry rows[4];
    unsigned char out[64];
    const char *reason = NULL;
    size_t got = 99;
    int count = -1;
    int total = -1;
    int too_large = 0;

    if (bytes == NULL)
        return;

    io = fixture_io(&source, bytes, len);
    CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);
    CHECK(archive_list(reader, rows, 4, &count, &total, &reason) == ARCHIVE_OK);
    CHECK(count == 2 && total == 2);
    CHECK(strcmp(rows[0].name, "over.bin") == 0);
    CHECK(rows[0].size == (uint64_t)PREVIEW_ENTRY_MAX + 1);
    CHECK(rows[0].size_known == 1);
    CHECK(strcmp(rows[1].name, "small.txt") == 0 && rows[1].size == 9);

    /* One byte over the memory cap refuses and writes nothing. */
    memset(out, 0xAA, sizeof(out));
    CHECK(archive_read_entry(reader, 0, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_TOO_LARGE);
    CHECK(got == 0 && too_large == 1);
    CHECK(reason != NULL && strcmp(reason, "ENTRY TOO LARGE") == 0);
    for (size_t i = 0; i < sizeof(out); ++i)
        CHECK(out[i] == 0xAA);

    /* The reader is still usable after a refusal. */
    memset(out, 0, sizeof(out));
    CHECK(archive_read_entry(reader, 1, out, sizeof(out), &got, &too_large,
                             &reason) == ARCHIVE_OK);
    CHECK(got == 9 && memcmp(out, "readable\n", 9) == 0);

    archive_close(reader);
    free(bytes);
}

static void test_archive_unsupported(void)
{
    static const char *const names[] = {"not-an-archive.bin", "sample.pkg"};
    FixtureSource source;
    ArchiveReader *reader = NULL;
    const char *reason = NULL;

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        size_t len = 0;
        unsigned char *bytes = read_fixture(names[i], &len);
        ArchiveIo io;

        if (bytes == NULL)
            continue;

        io = fixture_io(&source, bytes, len);
        reader = (ArchiveReader *)(uintptr_t)1; /* requires a cleared out */
        reason = NULL;
        CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_UNSUPPORTED);
        CHECK(reader == NULL);
        CHECK(reason != NULL && strcmp(reason, "UNSUPPORTED ARCHIVE") == 0);
        free(bytes);
    }

    /* A zero-length source is not an archive, and a missing callback is
     * refused rather than dereferenced. */
    {
        FixtureSource empty = {NULL, 0};
        ArchiveIo zero = {&empty, fixture_read_at, 0};
        ArchiveIo missing = {&empty, NULL, 32};

        reader = NULL;
        reason = NULL;
        CHECK(archive_open(&zero, &reader, &reason) == ARCHIVE_UNSUPPORTED);
        CHECK(reader == NULL);
        CHECK(archive_open(&missing, &reader, &reason) == ARCHIVE_UNSUPPORTED);
        CHECK(reader == NULL);
    }
}

static void test_archive_compression_and_formats(void)
{
    size_t len = 0;
    unsigned char *bytes;
    FixtureSource source;
    ArchiveIo io;
    ArchiveReader *reader = NULL;
    ArchiveEntry rows[6];
    unsigned char out[64];
    const char *reason = NULL;
    size_t got = 99;
    int count = -1;
    int total = -1;
    int too_large = 0;

    /* A valid empty archive lists zero entries, not the unsupported path. */
    bytes = read_fixture("empty.zip", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);
        CHECK(archive_list(reader, rows, 6, &count, &total, &reason) ==
              ARCHIVE_OK);
        CHECK(count == 0 && total == 0);
        archive_close(reader);
        free(bytes);
    }

    /* Method 99 exists in the directory but no reader can inflate it: the
     * listing survives and only that entry reports unsupported. */
    bytes = read_fixture("unknown-method.zip", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        reader = NULL;
        CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);
        CHECK(archive_list(reader, rows, 6, &count, &total, &reason) ==
              ARCHIVE_OK);
        CHECK(count == 2 && total == 2);
        CHECK(strcmp(rows[0].name, "plain.txt") == 0);
        CHECK(strcmp(rows[1].name, "method99.bin") == 0);
        got = 99;
        reason = NULL;
        CHECK(archive_read_entry(reader, 1, out, sizeof(out), &got, &too_large,
                                 &reason) == ARCHIVE_UNSUPPORTED);
        CHECK(got == 0);
        CHECK(reason != NULL &&
              strcmp(reason, "UNSUPPORTED COMPRESSION") == 0);
        memset(out, 0, sizeof(out));
        CHECK(archive_read_entry(reader, 0, out, sizeof(out), &got, &too_large,
                                 &reason) == ARCHIVE_OK);
        CHECK(got == 12 && memcmp(out, "plain entry\n", 12) == 0);
        archive_close(reader);
        free(bytes);
    }

    /* A 7z this libarchive build can read lists and reads like a ZIP. The
     * VitaSDK build has no LZMA backend, so that row is a console probe. */
    bytes = read_fixture("sample.7z", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        reader = NULL;
        CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);
        CHECK(archive_list(reader, rows, 6, &count, &total, &reason) ==
              ARCHIVE_OK);
        CHECK(count == 3 && total == 3);
        CHECK(strcmp(rows[0].name, "readme.txt") == 0 && rows[0].size == 18);
        CHECK(strcmp(rows[1].name, "folder/inner.txt") == 0 &&
              rows[1].size == 6);
        CHECK(strcmp(rows[2].name, "folder/") == 0 && rows[2].is_dir == 1);
        memset(out, 0, sizeof(out));
        CHECK(archive_read_entry(reader, 0, out, sizeof(out), &got, &too_large,
                                 &reason) == ARCHIVE_OK);
        CHECK(got == 18 && memcmp(out, "seven zip fixture\n", 18) == 0);
        archive_close(reader);
        free(bytes);
    }

    /* A recognized 7z with a damaged header is corrupt, not unsupported. */
    bytes = read_fixture("malformed.7z", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        reader = NULL;
        reason = NULL;
        CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_FAILED);
        CHECK(reader == NULL);
        CHECK(reason != NULL && strcmp(reason, "ARCHIVE CORRUPT") == 0);
        free(bytes);
    }
}

/* --- Streaming scan ------------------------------------------------------ */

static ArchiveResult open_scan_fixture(const char *name,
                                       unsigned char **bytes, size_t *len,
                                       FixtureSource *source, ArchiveIo *io,
                                       int (*cancelled)(void *), void *ctx,
                                       ArchiveScan **scan, const char **reason)
{
    *scan = NULL;
    *bytes = read_fixture(name, len);
    if (*bytes == NULL)
        return ARCHIVE_FAILED;
    *io = fixture_io(source, *bytes, *len);
    return archive_scan_open(io, cancelled, ctx, scan, reason);
}

/* Read one entry to its end. A caller buffer that fills first is reported as
 * success with *len == cap; the tests only use this for known small entries. */
static ArchiveResult scan_read_all(ArchiveScan *scan, unsigned char *buf,
                                   size_t cap, size_t *len,
                                   const char **reason)
{
    size_t total = 0;

    *len = 0;
    for (;;) {
        size_t got = 0;
        ArchiveResult result = archive_scan_read(scan, buf + total,
                                                 cap - total, &got, reason);

        if (result != ARCHIVE_OK) {
            *len = total;
            return result;
        }
        if (got == 0) {
            *len = total;
            return ARCHIVE_OK;
        }
        total += got;
        if (total == cap) {
            *len = total;
            return ARCHIVE_OK;
        }
    }
}

typedef struct {
    int cancelled;
    int calls;
} CancelProbe;

static int cancel_probe(void *ctx)
{
    CancelProbe *probe = ctx;

    probe->calls++;
    return probe->cancelled;
}

static void test_archive_scan_paths(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    const char *reason = NULL;

    CHECK(open_scan_fixture("flat.zip", &bytes, &len, &source, &io, NULL, NULL,
                            &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        free(bytes);
        return;
    }

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "readme.txt") == 0);
    CHECK(entry.path_len == strlen("readme.txt"));
    CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 12 &&
          entry.size_known == 1);

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "notes.txt") == 0 && entry.size == 11);

    /* The card's FS_NAME_MAX row cuts this at 255 bytes; the scan must keep
     * the whole 300-byte component and the full path. */
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(entry.path_len == 300 + 1 + strlen("deep.txt"));
    CHECK(strlen(entry.path) == entry.path_len);
    CHECK(entry.path_len > 255);
    CHECK(entry.path[299] == 'a' && entry.path[300] == '/');
    CHECK(strcmp(entry.path + 301, "deep.txt") == 0);
    CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 5 &&
          entry.size_known == 1);

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 3);
    CHECK(totals.declared_size == 28);
    CHECK(totals.single_root == 0);
    CHECK(totals.encrypted == 0);

    archive_scan_close(scan);
    free(bytes);
}

static void test_archive_scan_long_path(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    const char *reason = NULL;

    /* A path at PATH_MAX_LEN does not fit the field. The true length survives
     * in path_len so the core can refuse it as too long instead of treating a
     * truncated 1023-byte prefix as safe. */
    CHECK(open_scan_fixture("long-path.zip", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        free(bytes);
        return;
    }

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(entry.path_len == PATH_MAX_LEN);
    CHECK(strlen(entry.path) == PATH_MAX_LEN - 1);
    CHECK(entry.path[PATH_MAX_LEN - 2] == 'p');
    CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 1 &&
          entry.size_known == 1);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 1);
    CHECK(totals.declared_size == 1);
    CHECK(totals.single_root == 0);

    archive_scan_close(scan);
    free(bytes);
}

static void test_archive_scan_summary(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    const char *reason = NULL;

    CHECK(open_scan_fixture("single-root.zip", &bytes, &len, &source, &io,
                            NULL, NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "game/") == 0);
        CHECK(entry.kind == ARCHIVE_STREAM_DIR && entry.size_known == 0);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "game/readme.txt") == 0 && entry.size == 19);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "game/empty.bin") == 0 && entry.size == 0 &&
              entry.size_known == 1);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_totals(scan, &totals);
        CHECK(totals.entries == 3);
        CHECK(totals.declared_size == 19);
        CHECK(totals.single_root == 1);
        CHECK(totals.encrypted == 0);
        archive_scan_close(scan);
        free(bytes);
    }

    /* A directory-only archive still shares one root and declares no bytes. */
    CHECK(open_scan_fixture("dirs-only.zip", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "docs/") == 0 &&
              entry.kind == ARCHIVE_STREAM_DIR);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "docs/sub/") == 0 &&
              entry.kind == ARCHIVE_STREAM_DIR);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_totals(scan, &totals);
        CHECK(totals.entries == 2);
        CHECK(totals.declared_size == 0);
        CHECK(totals.single_root == 1);
        archive_scan_close(scan);
        free(bytes);
    }

    CHECK(open_scan_fixture("empty.zip", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_totals(scan, &totals);
        CHECK(totals.entries == 0);
        CHECK(totals.declared_size == 0);
        CHECK(totals.single_root == 0);
        archive_scan_close(scan);
        free(bytes);
    }
}

static void test_archive_scan_traversal(void)
{
    static const char *const paths[] = {
        "../evil.txt", "/abs.txt", "ux0:evil.txt", "a/b.txt", "safe.txt"
    };
    static const uint64_t sizes[] = {5, 4, 7, 10, 5};
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    const char *reason = NULL;

    CHECK(open_scan_fixture("trav.zip", &bytes, &len, &source, &io, NULL, NULL,
                            &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        free(bytes);
        return;
    }

    /* The scan hands the core the stored path; it does not sanitise it. The
     * ZIP reader normalises a DOS backslash to '/', so the backslash fixture
     * reaches this layer as a/b.txt; formats that preserve it are screened by
     * the core's component rule. */
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, paths[i]) == 0);
        CHECK(entry.kind == ARCHIVE_STREAM_FILE);
        CHECK(entry.size == sizes[i] && entry.size_known == 1);
    }
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 5);
    CHECK(totals.declared_size == 31);
    CHECK(totals.single_root == 0);

    archive_scan_close(scan);
    free(bytes);
}

static void check_encrypted_zip(const char *name)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;

    CHECK(open_scan_fixture(name, &bytes, &len, &source, &io, NULL, NULL,
                            &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        free(bytes);
        return;
    }

    /* A ZIP lists its encrypted names without a password (R25). */
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "secret.txt") == 0);
    CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 19);
    CHECK(entry.encrypted == 1);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 1);
    CHECK(totals.declared_size == 19);
    CHECK(totals.encrypted == 1);

    CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
          ARCHIVE_PASSWORD_REQUIRED);
    CHECK(got == 0);
    CHECK(reason != NULL && strcmp(reason, "PASSWORD REQUIRED") == 0);

    CHECK(archive_scan_set_passphrase(scan, "vitaftpshell", &reason) ==
          ARCHIVE_OK);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "secret.txt") == 0);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == 19 && memcmp(out, "aes secret payload\n", 19) == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);

    CHECK(archive_scan_set_passphrase(scan, "wrong", &reason) == ARCHIVE_OK);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
          ARCHIVE_PASSWORD_WRONG);
    CHECK(got == 0);
    CHECK(reason != NULL && strcmp(reason, "WRONG PASSWORD") == 0);

    /* An empty passphrase is no passphrase; it must never reach libarchive. */
    CHECK(archive_scan_set_passphrase(scan, "", &reason) == ARCHIVE_OK);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
          ARCHIVE_PASSWORD_REQUIRED);
    CHECK(reason != NULL && strcmp(reason, "PASSWORD REQUIRED") == 0);

    CHECK(archive_scan_set_passphrase(scan, NULL, &reason) == ARCHIVE_OK);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
          ARCHIVE_PASSWORD_REQUIRED);

    archive_scan_close(scan);
    free(bytes);
}

static void test_archive_scan_encrypted_zip(void)
{
    check_encrypted_zip("aes256.zip");
    check_encrypted_zip("zipcrypto.zip");
}

static void test_archive_scan_encrypted_unsupported(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;
    ArchiveResult result;

    /* A data-encrypted 7z lists its name but cannot decrypt it (R27). */
    CHECK(open_scan_fixture("encrypted.7z", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "secret.txt") == 0 && entry.encrypted == 1);
        CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_ENCRYPTION_UNSUPPORTED);
        CHECK(got == 0);
        CHECK(reason != NULL &&
              strcmp(reason, "ENCRYPTED - UNSUPPORTED") == 0);
        archive_scan_close(scan);
        free(bytes);
    }

    /* Header encryption is refused at the first header read. */
    bytes = read_fixture("encrypted-header.7z", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        scan = NULL;
        reason = NULL;
        CHECK(archive_scan_open(&io, NULL, NULL, &scan, &reason) ==
              ARCHIVE_ENCRYPTION_UNSUPPORTED);
        CHECK(scan == NULL);
        CHECK(reason != NULL &&
              strcmp(reason, "ENCRYPTED - UNSUPPORTED") == 0);
        free(bytes);
    }

    /* No RAR writer is assumed on the host; an absent fixture is a skip. */
    bytes = read_optional_fixture("encrypted.rar", &len);
    if (bytes == NULL) {
        printf("test_decode: skip encrypted.rar (rar unavailable)\n");
        return;
    }
    io = fixture_io(&source, bytes, len);
    scan = NULL;
    reason = NULL;
    result = archive_scan_open(&io, NULL, NULL, &scan, &reason);
    if (result == ARCHIVE_OK) {
        result = archive_scan_next(scan, &entry, &reason);
        if (result == ARCHIVE_OK)
            result = archive_scan_read(scan, out, sizeof(out), &got, &reason);
    }
    CHECK(result == ARCHIVE_ENCRYPTION_UNSUPPORTED);
    archive_scan_close(scan);
    free(bytes);
}

static void test_archive_scan_corrupt(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    unsigned char out[64];
    unsigned char chunk[4096];
    size_t got = 0;
    const char *reason = NULL;
    ArchiveResult result;

    CHECK(open_scan_fixture("broken.zip", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "good.txt") == 0);
        CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_OK);
        CHECK(got == 11 && memcmp(out, "good entry\n", 11) == 0);

        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "broken.txt") == 0 && entry.size == 18);
        CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_FAILED);
        CHECK(got == 0);
        CHECK(reason != NULL && strcmp(reason, "ENTRY UNREADABLE") == 0);

        /* The ZIP central directory resynchronises; the sibling still reads. */
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "later.txt") == 0 && entry.size == 13);
        CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_OK);
        CHECK(got == 13 && memcmp(out, "still listed\n", 13) == 0);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_totals(scan, &totals);
        CHECK(totals.entries == 3);
        CHECK(totals.declared_size == 42);
        archive_scan_close(scan);
        free(bytes);
    }

    /* A stream-compressed TAR cannot resynchronise: the failure is terminal
     * after the entries that completed. */
    CHECK(open_scan_fixture("corrupt.tar.gz", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        free(bytes);
        return;
    }

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "good.txt") == 0 && entry.size == 18);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == 18 && memcmp(out, "good stream entry\n", 18) == 0);

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "big.bin") == 0 && entry.size == 100000);
    for (;;) {
        size_t part = 0;
        result = archive_scan_read(scan, chunk, sizeof(chunk), &part, &reason);
        if (result != ARCHIVE_OK || part == 0)
            break;
    }
    CHECK(result == ARCHIVE_FAILED);
    CHECK(reason != NULL && strcmp(reason, "ENTRY UNREADABLE") == 0);

    reason = NULL;
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_FAILED);
    CHECK(reason != NULL && strcmp(reason, "ENTRY UNREADABLE") == 0);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 2);

    archive_scan_close(scan);
    free(bytes);
}

static void test_archive_scan_formats(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;
    ArchiveResult result;
    int seen_dot = 0;
    int seen_folder = 0;
    int seen_readme = 0;
    int seen_inner = 0;

    CHECK(open_scan_fixture("zip64.zip", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "zip64.txt") == 0);
        CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 14 &&
              entry.size_known == 1);
        CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_OK);
        CHECK(got == 14 && memcmp(out, "zip64 payload\n", 14) == 0);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_close(scan);
        free(bytes);
    }

    CHECK(open_scan_fixture("sample.iso", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        for (;;) {
            result = archive_scan_next(scan, &entry, &reason);
            if (result == ARCHIVE_END)
                break;
            CHECK(result == ARCHIVE_OK);
            if (result != ARCHIVE_OK)
                break;
            if (strcmp(entry.path, ".") == 0) {
                seen_dot++;
                CHECK(entry.kind == ARCHIVE_STREAM_DIR);
            } else if (strcmp(entry.path, "folder") == 0) {
                seen_folder++;
                CHECK(entry.kind == ARCHIVE_STREAM_DIR);
            } else if (strcmp(entry.path, "readme.txt") == 0) {
                seen_readme++;
                CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 19);
                CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
                      ARCHIVE_OK);
                CHECK(got == 19 &&
                      memcmp(out, "iso readme payload\n", 19) == 0);
            } else if (strcmp(entry.path, "folder/inner.txt") == 0) {
                seen_inner++;
                CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 6);
                CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
                      ARCHIVE_OK);
                CHECK(got == 6 && memcmp(out, "inner\n", 6) == 0);
            } else {
                CHECK(0);
            }
        }
        CHECK(seen_dot == 1 && seen_folder == 1);
        CHECK(seen_readme == 1 && seen_inner == 1);
        archive_scan_totals(scan, &totals);
        CHECK(totals.entries == 4);
        CHECK(totals.declared_size == 25);
        CHECK(totals.single_root == 0);
        archive_scan_close(scan);
        free(bytes);
    }

    CHECK(open_scan_fixture("sample.lha", &bytes, &len, &source, &io, NULL,
                            NULL, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "readme.txt") == 0);
        CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 12 &&
              entry.size_known == 1);
        CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_OK);
        CHECK(got == 12 && memcmp(out, "lha fixture\n", 12) == 0);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_totals(scan, &totals);
        CHECK(totals.entries == 1);
        CHECK(totals.declared_size == 12);
        archive_scan_close(scan);
        free(bytes);
    }
}

static void check_raw_stream(const char *name)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;

    CHECK(open_scan_fixture(name, &bytes, &len, &source, &io, NULL, NULL,
                            &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        free(bytes);
        return;
    }

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    /* libarchive's raw format names the lone stream "data" and declares no
     * size; U8's stream branch uses the archive stem, never this name. */
    CHECK(strcmp(entry.path, "data") == 0);
    CHECK(entry.path_len == strlen("data"));
    CHECK(entry.kind == ARCHIVE_STREAM_FILE);
    CHECK(entry.size_known == 0);
    CHECK(entry.encrypted == 0);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == 15 && memcmp(out, "stream payload\n", 15) == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 1);
    CHECK(totals.declared_size == 0);
    CHECK(totals.single_root == 0);
    CHECK(totals.encrypted == 0);

    archive_scan_close(scan);
    free(bytes);
}

static void test_archive_scan_raw_stream(void)
{
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveReader *reader = NULL;
    const char *reason = NULL;

    check_raw_stream("notes.txt.gz");
    check_raw_stream("notes.txt.bz2");

    /* The card keeps raw off: the same .gz is still the unsupported preview
     * path, not a one-entry archive. */
    bytes = read_fixture("notes.txt.gz", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        reason = NULL;
        CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_UNSUPPORTED);
        CHECK(reader == NULL);
        CHECK(reason != NULL && strcmp(reason, "UNSUPPORTED ARCHIVE") == 0);
        free(bytes);
    }
}

static void test_archive_scan_cancel(void)
{
    CancelProbe probe;
    size_t len = 0;
    unsigned char *bytes = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    unsigned char out[64];
    unsigned char chunk[4096];
    size_t got = 0;
    const char *reason = NULL;
    ArchiveResult result;
    int calls_before;

    memset(&probe, 0, sizeof(probe));
    CHECK(open_scan_fixture("flat.zip", &bytes, &len, &source, &io,
                            cancel_probe, &probe, &scan, &reason) ==
          ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(probe.calls > 0);
        probe.cancelled = 1;
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_FAILED);
        CHECK(reason != NULL && strcmp(reason, "CANCELLED") == 0);
        archive_scan_close(scan);
        free(bytes);
    }

    /* The read callback is consulted inside a long entry, not only between
     * headers. */
    memset(&probe, 0, sizeof(probe));
    CHECK(open_scan_fixture("corrupt.tar.gz", &bytes, &len, &source, &io,
                            cancel_probe, &probe, &scan, &reason) ==
          ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "good.txt") == 0);
        CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_OK);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "big.bin") == 0);
        calls_before = probe.calls;
        probe.cancelled = 1;
        for (;;) {
            size_t part = 0;
            result = archive_scan_read(scan, chunk, sizeof(chunk), &part,
                                       &reason);
            if (result != ARCHIVE_OK || part == 0)
                break;
        }
        CHECK(result == ARCHIVE_FAILED);
        CHECK(reason != NULL && strcmp(reason, "CANCELLED") == 0);
        CHECK(probe.calls > calls_before);
        archive_scan_close(scan);
        free(bytes);
    }

    /* A predicate that is already set refuses before the scan is built. */
    probe.cancelled = 1;
    probe.calls = 0;
    bytes = read_fixture("flat.zip", &len);
    if (bytes != NULL) {
        io = fixture_io(&source, bytes, len);
        scan = (ArchiveScan *)(uintptr_t)1;
        reason = NULL;
        CHECK(archive_scan_open(&io, cancel_probe, &probe, &scan, &reason) ==
              ARCHIVE_FAILED);
        CHECK(scan == NULL);
        CHECK(reason != NULL && strcmp(reason, "CANCELLED") == 0);
        free(bytes);
    }
}

static void test_archive_scan_guards(void)
{
    FixtureSource source = {NULL, 0};
    ArchiveIo zero = {&source, fixture_read_at, 0};
    ArchiveScan *scan = (ArchiveScan *)(uintptr_t)1;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    const char *reason = NULL;
    size_t got = 99;
    size_t len = 0;
    unsigned char *bytes;

    CHECK(archive_scan_open(NULL, NULL, NULL, &scan, &reason) ==
          ARCHIVE_UNSUPPORTED);
    CHECK(scan == NULL);
    scan = (ArchiveScan *)(uintptr_t)1;
    CHECK(archive_scan_open(&zero, NULL, NULL, &scan, &reason) ==
          ARCHIVE_UNSUPPORTED);
    CHECK(scan == NULL);
    CHECK(archive_scan_open(NULL, NULL, NULL, NULL, &reason) ==
          ARCHIVE_FAILED);

    /* Raw format is enabled for the scan, so even this byte stream is one
     * entry. The job's recognition gate, not this layer, keeps a plain file
     * out; the card's archive_open still refuses it because it keeps raw
     * off. */
    bytes = read_fixture("not-an-archive.bin", &len);
    if (bytes != NULL) {
        ArchiveIo io = fixture_io(&source, bytes, len);
        scan = NULL;
        reason = NULL;
        CHECK(archive_scan_open(&io, NULL, NULL, &scan, &reason) ==
              ARCHIVE_OK);
        if (scan != NULL) {
            CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
            CHECK(strcmp(entry.path, "data") == 0);
            CHECK(entry.kind == ARCHIVE_STREAM_FILE);
            CHECK(entry.size_known == 0);
            CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
            archive_scan_close(scan);
        }
        free(bytes);
    }

    CHECK(archive_scan_next(NULL, &entry, &reason) == ARCHIVE_FAILED);
    CHECK(archive_scan_next(NULL, NULL, &reason) == ARCHIVE_FAILED);
    CHECK(archive_scan_read(NULL, &entry, 1, &got, &reason) ==
          ARCHIVE_FAILED);
    CHECK(archive_scan_read(NULL, &entry, 1, NULL, &reason) ==
          ARCHIVE_FAILED);
    CHECK(archive_scan_set_passphrase(NULL, "x", &reason) == ARCHIVE_FAILED);

    memset(&totals, 0x5A, sizeof(totals));
    archive_scan_totals(NULL, &totals);
    CHECK(totals.entries == 0 && totals.declared_size == 0);
    archive_scan_totals(NULL, NULL);
    archive_scan_close(NULL);
}

/* --- Archive writer ------------------------------------------------------ */

typedef struct {
    unsigned char *bytes;
    size_t len;
    size_t cap;
    int fail_after; /* fail when this many sink writes have succeeded */
    int writes;
    int fail_close;
    int close_calls;
} MemorySink;

static void memory_sink_init(MemorySink *sink)
{
    memset(sink, 0, sizeof(*sink));
    sink->fail_after = -1;
}

static void memory_sink_free(MemorySink *sink)
{
    free(sink->bytes);
    memset(sink, 0, sizeof(*sink));
}

static int memory_sink_write(void *ctx, const void *data, size_t len)
{
    MemorySink *sink = ctx;
    unsigned char *grown;
    size_t cap;

    if (sink->fail_after >= 0 && sink->writes >= sink->fail_after)
        return -1;
    if (sink->len + len > sink->cap) {
        cap = sink->cap != 0 ? sink->cap : 4096;
        while (cap < sink->len + len) {
            if (cap > SIZE_MAX / 2) {
                cap = sink->len + len;
                break;
            }
            cap *= 2;
        }
        grown = realloc(sink->bytes, cap);
        if (grown == NULL)
            return -1;
        sink->bytes = grown;
        sink->cap = cap;
    }
    memcpy(sink->bytes + sink->len, data, len);
    sink->len += len;
    sink->writes++;
    return 0;
}

static int memory_sink_close(void *ctx)
{
    MemorySink *sink = ctx;

    sink->close_calls++;
    return sink->fail_close ? -1 : 0;
}

static ArchiveSink memory_port(MemorySink *sink)
{
    ArchiveSink port;

    port.ctx = sink;
    port.write = memory_sink_write;
    port.close = memory_sink_close;
    return port;
}

static ArchiveResult open_memory_scan(MemorySink *sink, FixtureSource *source,
                                      ArchiveIo *io, ArchiveScan **scan,
                                      const char **reason)
{
    *scan = NULL;
    *io = fixture_io(source, sink->bytes, sink->len);
    return archive_scan_open(io, NULL, NULL, scan, reason);
}

static ArchiveWriteResult write_memory_file(ArchiveWriter *writer,
                                            const char *path, const void *data,
                                            size_t len, int size_known,
                                            const char **reason)
{
    ArchiveWriteResult result;

    result = archive_writer_entry_begin(writer, path, 0, len, size_known,
                                        reason);
    if (result != ARCHIVE_WRITE_OK)
        return result;
    if (len != 0) {
        result = archive_writer_data(writer, data, len, reason);
        if (result != ARCHIVE_WRITE_OK)
            return result;
    }
    return archive_writer_entry_end(writer, reason);
}

static unsigned zip_le16(const unsigned char *bytes, size_t len, size_t at)
{
    if (bytes == NULL || at + 2 > len)
        return 0;
    return (unsigned)bytes[at] | ((unsigned)bytes[at + 1] << 8);
}

/* Walk the first local header's extra fields for one id. This reads the ZIP
 * bytes directly: the point is to prove what the writer emitted, not to trust
 * a reader's interpretation of it. */
static int zip_local_extra_has(const unsigned char *bytes, size_t len,
                               unsigned id)
{
    size_t at;
    size_t end;

    if (bytes == NULL || len < 30 ||
        memcmp(bytes, "PK\x03\x04", 4) != 0)
        return 0;
    at = 30 + zip_le16(bytes, len, 26);
    end = at + zip_le16(bytes, len, 28);
    if (end > len)
        return 0;
    while (at + 4 <= end) {
        unsigned field = zip_le16(bytes, len, at);
        unsigned size = zip_le16(bytes, len, at + 2);

        if (field == id)
            return 1;
        at += 4 + size;
    }
    return 0;
}

static void test_archive_writer_roundtrip(void)
{
    static const char readme[] = "archive readme\n";
    static const char notes[] = "archive note\n";
    MemorySink sink;
    ArchiveSink port;
    ArchiveWriter *writer = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    ArchiveScanTotals totals;
    ArchiveReader *reader = NULL;
    ArchiveEntry rows[4];
    unsigned char out[64];
    size_t got = 0;
    int count = 0;
    int total = 0;
    const char *reason = NULL;

    memory_sink_init(&sink);
    port = memory_port(&sink);
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(writer != NULL && reason == NULL);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }

    CHECK(archive_writer_entry_begin(writer, "docs", 1, 0, 0, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_entry_end(writer, &reason) == ARCHIVE_WRITE_OK);
    CHECK(write_memory_file(writer, "docs/readme.txt", readme,
                            sizeof(readme) - 1, 1, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(write_memory_file(writer, "notes.txt", notes, sizeof(notes) - 1, 1,
                            &reason) == ARCHIVE_WRITE_OK);
    CHECK(write_memory_file(writer, "empty.bin", NULL, 0, 1, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_OK);
    CHECK(reason == NULL);
    CHECK(sink.close_calls == 1);

    CHECK(open_memory_scan(&sink, &source, &io, &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        memory_sink_free(&sink);
        return;
    }

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "docs/") == 0);
    CHECK(entry.kind == ARCHIVE_STREAM_DIR && entry.size_known == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "docs/readme.txt") == 0);
    CHECK(entry.kind == ARCHIVE_STREAM_FILE &&
          entry.size == sizeof(readme) - 1 && entry.size_known == 1);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == sizeof(readme) - 1 && memcmp(out, readme, got) == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "notes.txt") == 0 &&
          entry.size == sizeof(notes) - 1);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == sizeof(notes) - 1 && memcmp(out, notes, got) == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "empty.bin") == 0);
    CHECK(entry.kind == ARCHIVE_STREAM_FILE && entry.size == 0 &&
          entry.size_known == 1);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
    archive_scan_totals(scan, &totals);
    CHECK(totals.entries == 4);
    CHECK(totals.declared_size == (sizeof(readme) - 1) + (sizeof(notes) - 1));
    CHECK(totals.single_root == 0);
    CHECK(totals.encrypted == 0);

    archive_scan_close(scan);

    /* The same bytes must list through the card's random-access reader, not
     * only through the job scan. */
    io = fixture_io(&source, sink.bytes, sink.len);
    CHECK(archive_open(&io, &reader, &reason) == ARCHIVE_OK);
    if (reader != NULL) {
        CHECK(archive_list(reader, rows, 4, &count, &total, &reason) ==
              ARCHIVE_OK);
        CHECK(count == 4 && total == 4);
        CHECK(strcmp(rows[0].name, "docs/") == 0 && rows[0].is_dir == 1);
        CHECK(strcmp(rows[1].name, "docs/readme.txt") == 0);
        CHECK(strcmp(rows[2].name, "notes.txt") == 0);
        CHECK(strcmp(rows[3].name, "empty.bin") == 0 && rows[3].size == 0 &&
              rows[3].size_known == 1);
        archive_close(reader);
    }

    memory_sink_free(&sink);
}

static void test_archive_writer_aes(void)
{
    static const char secret[] = "aes secret payload\n";
    MemorySink sink;
    ArchiveSink port;
    ArchiveWriter *writer = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;

    memory_sink_init(&sink);
    port = memory_port(&sink);
    CHECK(archive_writer_open(&port, "vitaftpshell", strlen("vitaftpshell"),
                              &writer, &reason) == ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(write_memory_file(writer, "secret.txt", secret, sizeof(secret) - 1,
                            1, &reason) == ARCHIVE_WRITE_OK);
    CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_OK);
    CHECK(sink.close_calls == 1);

    /* WinZip AES: method 99 and the 0x9901 extra field, never ZipCrypto. */
    CHECK(zip_le16(sink.bytes, sink.len, 8) == 99);
    CHECK(zip_local_extra_has(sink.bytes, sink.len, 0x9901) == 1);

    CHECK(open_memory_scan(&sink, &source, &io, &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        memory_sink_free(&sink);
        return;
    }

    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "secret.txt") == 0 && entry.encrypted == 1);
    CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
          ARCHIVE_PASSWORD_REQUIRED);
    CHECK(got == 0 && reason != NULL &&
          strcmp(reason, "PASSWORD REQUIRED") == 0);

    CHECK(archive_scan_set_passphrase(scan, "vitaftpshell", &reason) ==
          ARCHIVE_OK);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == sizeof(secret) - 1 && memcmp(out, secret, got) == 0);

    CHECK(archive_scan_set_passphrase(scan, "wrong", &reason) == ARCHIVE_OK);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(archive_scan_read(scan, out, sizeof(out), &got, &reason) ==
          ARCHIVE_PASSWORD_WRONG);
    CHECK(got == 0 && reason != NULL && strcmp(reason, "WRONG PASSWORD") == 0);

    archive_scan_close(scan);
    memory_sink_free(&sink);
}

static void test_archive_writer_no_password(void)
{
    static const char payload[] = "plain payload\n";
    MemorySink sink;
    ArchiveSink port;
    ArchiveWriter *writer = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;

    memory_sink_init(&sink);
    port = memory_port(&sink);
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(write_memory_file(writer, "plain.txt", payload, sizeof(payload) - 1,
                            1, &reason) == ARCHIVE_WRITE_OK);
    CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_OK);

    /* There is no hook into the library's setter, so the output is the proof:
     * a deflated entry with no AES field that opens without a passphrase. */
    CHECK(zip_le16(sink.bytes, sink.len, 8) == 8);
    CHECK(zip_local_extra_has(sink.bytes, sink.len, 0x9901) == 0);

    CHECK(open_memory_scan(&sink, &source, &io, &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "plain.txt") == 0 && entry.encrypted == 0);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == sizeof(payload) - 1 && memcmp(out, payload, got) == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);

    archive_scan_close(scan);
    memory_sink_free(&sink);
}

static void test_archive_writer_sizes(void)
{
    static const char small[] = "known size\n";
    static const char unknown[] = "unknown size payload\n";
    MemorySink sink;
    ArchiveSink port;
    ArchiveWriter *writer = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;

    /* A small known size stays in the classic 32-bit fields. */
    memory_sink_init(&sink);
    port = memory_port(&sink);
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(write_memory_file(writer, "small.txt", small, sizeof(small) - 1, 1,
                            &reason) == ARCHIVE_WRITE_OK);
    CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_OK);
    CHECK(zip_le16(sink.bytes, sink.len, 4) < 45);
    CHECK(zip_local_extra_has(sink.bytes, sink.len, 0x0001) == 0);
    memory_sink_free(&sink);

    /* An unknown size still round-trips; the central directory supplies it. */
    memory_sink_init(&sink);
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(write_memory_file(writer, "unknown.txt", unknown,
                            sizeof(unknown) - 1, 0, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_OK);
    CHECK(open_memory_scan(&sink, &source, &io, &scan, &reason) == ARCHIVE_OK);
    if (scan != NULL) {
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
        CHECK(strcmp(entry.path, "unknown.txt") == 0);
        CHECK(entry.size == sizeof(unknown) - 1 && entry.size_known == 1);
        CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) ==
              ARCHIVE_OK);
        CHECK(got == sizeof(unknown) - 1 &&
              memcmp(out, unknown, got) == 0);
        CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
        archive_scan_close(scan);
    }
    memory_sink_free(&sink);

    /* A declared size over 4 GiB makes the local header a Zip64 one without
     * writing 4 GiB of bytes; the short entry is then refused. */
    memory_sink_init(&sink);
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(archive_writer_entry_begin(writer, "huge.bin", 0,
                                     (uint64_t)0x100000000ULL, 1, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_entry_end(writer, &reason) == ARCHIVE_WRITE_SIZE);
    archive_writer_abort(writer);
    CHECK(sink.close_calls == 1);
    /* The abort still flushes the buffered local header to the sink. */
    CHECK(zip_le16(sink.bytes, sink.len, 4) == 45);
    CHECK(zip_local_extra_has(sink.bytes, sink.len, 0x0001) == 1);
    memory_sink_free(&sink);

    /* A file that shrinks or grows past its declaration is refused before the
     * library can pad or truncate it silently. */
    memory_sink_init(&sink);
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(archive_writer_entry_begin(writer, "short.txt", 0, 5, 1, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_data(writer, "abc", 3, &reason) == ARCHIVE_WRITE_OK);
    CHECK(archive_writer_entry_end(writer, &reason) == ARCHIVE_WRITE_SIZE);
    CHECK(reason != NULL && strcmp(reason, "SIZE CHANGED") == 0);
    archive_writer_abort(writer);
    memory_sink_free(&sink);

    memory_sink_init(&sink);
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(archive_writer_entry_begin(writer, "long.txt", 0, 5, 1, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_data(writer, "abcdef", 6, &reason) ==
          ARCHIVE_WRITE_SIZE);
    archive_writer_abort(writer);
    memory_sink_free(&sink);
}

static void test_archive_writer_utf8(void)
{
    static const char folder[] = "caf\xc3\xa9";
    static const char name[] = "caf\xc3\xa9/\xe6\x97\xa5.txt";
    static const char body[] = "utf8 body\n";
    MemorySink sink;
    ArchiveSink port;
    ArchiveWriter *writer = NULL;
    FixtureSource source;
    ArchiveIo io;
    ArchiveScan *scan = NULL;
    ArchiveStreamEntry entry;
    unsigned char out[64];
    size_t got = 0;
    const char *reason = NULL;

    memory_sink_init(&sink);
    port = memory_port(&sink);
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(archive_writer_entry_begin(writer, folder, 1, 0, 0, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_entry_end(writer, &reason) == ARCHIVE_WRITE_OK);
    CHECK(write_memory_file(writer, name, body, sizeof(body) - 1, 1, &reason) ==
          ARCHIVE_WRITE_OK);
    CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_OK);

    CHECK(open_memory_scan(&sink, &source, &io, &scan, &reason) == ARCHIVE_OK);
    if (scan == NULL) {
        memory_sink_free(&sink);
        return;
    }
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, "caf\xc3\xa9/") == 0 &&
          entry.kind == ARCHIVE_STREAM_DIR);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_OK);
    CHECK(strcmp(entry.path, name) == 0);
    CHECK(entry.kind == ARCHIVE_STREAM_FILE &&
          entry.size == sizeof(body) - 1);
    CHECK(scan_read_all(scan, out, sizeof(out), &got, &reason) == ARCHIVE_OK);
    CHECK(got == sizeof(body) - 1 && memcmp(out, body, got) == 0);
    CHECK(archive_scan_next(scan, &entry, &reason) == ARCHIVE_END);
    archive_scan_close(scan);
    memory_sink_free(&sink);
}

static void test_archive_writer_failures(void)
{
    static unsigned char big[262144];
    unsigned state = 0x12345678u;
    size_t i;
    MemorySink sink;
    ArchiveSink port;
    ArchiveWriter *writer = NULL;
    const char *reason = NULL;

    /* Deflate compresses zeros into one buffer, so make the payload
     * incompressible enough to leave the library during the data call. */
    for (i = 0; i < sizeof(big); ++i) {
        state = state * 1664525u + 1013904223u;
        big[i] = (unsigned char)(state >> 24);
    }

    /* The sink fails while close flushes a small buffered archive. */
    memory_sink_init(&sink);
    sink.fail_after = 0;
    port = memory_port(&sink);
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer != NULL) {
        CHECK(write_memory_file(writer, "small.txt", "data\n", 5, 1,
                                &reason) == ARCHIVE_WRITE_OK);
        CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_SINK);
        CHECK(reason != NULL && strcmp(reason, "WRITE FAILED") == 0);
        CHECK(sink.close_calls == 1);
    }
    memory_sink_free(&sink);

    /* A large chunk reaches the sink during the data call. */
    memory_sink_init(&sink);
    sink.fail_after = 0;
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer != NULL) {
        CHECK(archive_writer_entry_begin(writer, "big.bin", 0, sizeof(big), 1,
                                         &reason) == ARCHIVE_WRITE_OK);
        CHECK(archive_writer_data(writer, big, sizeof(big), &reason) ==
              ARCHIVE_WRITE_SINK);
        CHECK(reason != NULL && strcmp(reason, "WRITE FAILED") == 0);
        archive_writer_abort(writer);
        CHECK(sink.close_calls == 1);
    }
    memory_sink_free(&sink);

    /* A failing sink close invalidates the output. */
    memory_sink_init(&sink);
    sink.fail_close = 1;
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer != NULL) {
        CHECK(write_memory_file(writer, "close.txt", "data\n", 5, 1,
                                &reason) == ARCHIVE_WRITE_OK);
        CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_CLOSE);
        CHECK(reason != NULL && strcmp(reason, "CLOSE FAILED") == 0);
        CHECK(sink.close_calls == 1);
    }
    memory_sink_free(&sink);
}

static void test_archive_writer_guards(void)
{
    MemorySink sink;
    ArchiveSink port;
    ArchiveSink missing = {NULL, NULL, NULL};
    ArchiveWriter *writer = (ArchiveWriter *)(uintptr_t)1;
    const char *reason = NULL;

    CHECK(archive_writer_open(NULL, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_INVALID);
    CHECK(writer == NULL);
    writer = (ArchiveWriter *)(uintptr_t)1;
    CHECK(archive_writer_open(&missing, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_INVALID);
    CHECK(writer == NULL);
    CHECK(archive_writer_open(&missing, NULL, 0, NULL, &reason) ==
          ARCHIVE_WRITE_INVALID);
    CHECK(archive_writer_open(NULL, "x", 1, NULL, &reason) ==
          ARCHIVE_WRITE_INVALID);

    memory_sink_init(&sink);
    port = memory_port(&sink);
    writer = (ArchiveWriter *)(uintptr_t)1;
    CHECK(archive_writer_open(&port, "a\0b", 3, &writer, &reason) ==
          ARCHIVE_WRITE_INVALID);
    CHECK(writer == NULL);
    /* A valid sink is owned even by a refused open, so the temp cannot leak. */
    CHECK(sink.close_calls == 1);

    memory_sink_free(&sink);
    memory_sink_init(&sink);
    port = memory_port(&sink);
    writer = NULL;
    CHECK(archive_writer_open(&port, NULL, 0, &writer, &reason) ==
          ARCHIVE_WRITE_OK);
    if (writer != NULL) {
        CHECK(archive_writer_data(writer, "x", 1, &reason) ==
              ARCHIVE_WRITE_INVALID);
        CHECK(archive_writer_entry_end(writer, &reason) ==
              ARCHIVE_WRITE_INVALID);
        CHECK(archive_writer_entry_begin(writer, "", 0, 0, 0, &reason) ==
              ARCHIVE_WRITE_INVALID);
        CHECK(archive_writer_entry_begin(writer, "file/", 0, 0, 0, &reason) ==
              ARCHIVE_WRITE_INVALID);
        CHECK(archive_writer_entry_begin(writer, "dir", 1, 0, 0, &reason) ==
              ARCHIVE_WRITE_OK);
        CHECK(archive_writer_data(writer, "x", 1, &reason) ==
              ARCHIVE_WRITE_INVALID);
        CHECK(archive_writer_entry_begin(writer, "two", 0, 0, 0, &reason) ==
              ARCHIVE_WRITE_INVALID);
        /* Closing with an entry still open is misuse; it frees the writer. */
        CHECK(archive_writer_close(writer, &reason) == ARCHIVE_WRITE_INVALID);
        CHECK(sink.close_calls == 1);
    }
    memory_sink_free(&sink);

    CHECK(archive_writer_data(NULL, "x", 1, &reason) == ARCHIVE_WRITE_INVALID);
    CHECK(archive_writer_entry_end(NULL, &reason) == ARCHIVE_WRITE_INVALID);
    CHECK(archive_writer_close(NULL, &reason) == ARCHIVE_WRITE_INVALID);
    archive_writer_abort(NULL);
}

int main(void)
{
    test_jpeg_fits();
    test_png_alpha();
    test_bmp();
    test_webp();
    test_exif_orientation();
    test_pixel_cap();
    test_truncated_jpeg();
    test_unsupported_image();
    test_text_cap();
    test_text_combining();
    test_text_spaces();
    test_text_hard_break();
    test_text_invalid();
    test_text_empty();
    test_archive_zip_listing();
    test_archive_corrupt_entry();
    test_archive_over_cap();
    test_archive_unsupported();
    test_archive_compression_and_formats();
    test_archive_scan_paths();
    test_archive_scan_long_path();
    test_archive_scan_summary();
    test_archive_scan_traversal();
    test_archive_scan_encrypted_zip();
    test_archive_scan_encrypted_unsupported();
    test_archive_scan_corrupt();
    test_archive_scan_formats();
    test_archive_scan_raw_stream();
    test_archive_scan_cancel();
    test_archive_scan_guards();
    test_archive_writer_roundtrip();
    test_archive_writer_aes();
    test_archive_writer_no_password();
    test_archive_writer_sizes();
    test_archive_writer_utf8();
    test_archive_writer_failures();
    test_archive_writer_guards();

    if (s_failures != 0) {
        fprintf(stderr, "test_decode: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_decode: OK\n");
    return 0;
}
