/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/previewfmt.h"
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

    if (s_failures != 0) {
        fprintf(stderr, "test_decode: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_decode: OK\n");
    return 0;
}
