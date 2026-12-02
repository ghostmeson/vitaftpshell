/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/previewfmt.h"
#include "decode/archive.h"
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

static unsigned char *read_fixture(const char *name, size_t *out_len)
{
    const char *path = fixture_path(name);
    FILE *file = fopen(path, "rb");
    unsigned char *bytes;
    long size;

    *out_len = 0;
    if (file == NULL) {
        fprintf(stderr, "cannot open fixture %s\n", path);
        s_failures++;
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        s_failures++;
        return NULL;
    }
    bytes = malloc((size_t)size);
    if (bytes == NULL || fread(bytes, 1, (size_t)size, file) != (size_t)size) {
        free(bytes);
        fclose(file);
        s_failures++;
        return NULL;
    }
    fclose(file);
    *out_len = (size_t)size;
    return bytes;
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

    if (s_failures != 0) {
        fprintf(stderr, "test_decode: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_decode: OK\n");
    return 0;
}
