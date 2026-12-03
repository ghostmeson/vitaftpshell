/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/previewfmt.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

/* The smallest byte strings that carry each signature. */
static const unsigned char JPEG[] = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10};
static const unsigned char PNG[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A,
                                    0x1A, 0x0A, 0x00, 0x00};
static const unsigned char BMP[] = {'B', 'M', 0x36, 0x00, 0x00, 0x00};
static const unsigned char WEBP[] = {'R', 'I', 'F', 'F', 0x24, 0x00, 0x00,
                                     0x00, 'W', 'E', 'B', 'P', 'V', 'P',
                                     '8', ' '};
static const unsigned char ZIP[] = {'P', 'K', 0x03, 0x04, 0x14, 0x00};
static const unsigned char RAR[] = {'R', 'a', 'r', '!', 0x1A, 0x07, 0x00};
static const unsigned char SEVENZ[] = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C};
static const unsigned char GZIP[] = {0x1F, 0x8B, 0x08, 0x00};
static const unsigned char GIF[] = {'G', 'I', 'F', '8', '9', 'a', 0x01};
static const unsigned char TEXT[] = "hello, world\n";
static const unsigned char MARKDOWN[] = "# heading\n\nbody\n";
/* "あい" in Shift-JIS: a valid text file, but not UTF-8. */
static const unsigned char SHIFT_JIS[] = {0x82, 0xA0, 0x82, 0xA2};
/* One invalid continuation byte. */
static const unsigned char BAD_UTF8[] = {'a', 0xC3, 0x28, '\n'};
/* NUL bytes are binary even when every sequence is valid UTF-8. */
static const unsigned char NUL_BYTES[] = {'a', 0x00, 0x00, 'b'};

static void expect(const char *name, const unsigned char *probe,
                   size_t probe_len, PreviewKind want)
{
    PreviewKind got = preview_classify(name, probe, probe_len);

    if (got != want) {
        fprintf(stderr, "preview_classify(\"%s\", %zu bytes) = %d, want %d\n",
                name, probe_len, (int)got, (int)want);
        s_failures++;
    }
}

static void expect_bytes(const char *name, const unsigned char *head,
                         size_t head_len, const unsigned char *sector,
                         size_t sector_len, PreviewKind want)
{
    PreviewBytes bytes;
    bytes.head = head;
    bytes.head_len = head_len;
    bytes.sector = sector;
    bytes.sector_len = sector_len;

    PreviewKind got = preview_classify_bytes(name, &bytes);

    if (got != want) {
        fprintf(stderr,
                "preview_classify_bytes(\"%s\", %zu+%zu bytes) = %d, want %d\n",
                name, head_len, sector_len, (int)got, (int)want);
        s_failures++;
    }
}

/* A whole sector-16 read with the ISO signature at its byte 1. */
static size_t make_iso(unsigned char *sector, size_t cap)
{
    memset(sector, 0, cap);
    memcpy(sector + 1, "CD001", 5);
    return cap;
}

static void test_caps(void)
{
    CHECK(PREVIEW_PROBE_BYTES == 4096u);
    CHECK(PREVIEW_TEXT_MAX == 64u * 1024u);
    CHECK(PREVIEW_MIRROR_BYTES == 128u * 1024u);
    CHECK(PREVIEW_ENTRY_MAX == 4u * 1024u * 1024u);
    CHECK(PREVIEW_PIXEL_MAX == 24u * 1000u * 1000u);
}

static void test_images(void)
{
    expect("photo.jpg", JPEG, sizeof(JPEG), PREVIEW_KIND_IMAGE);
    expect("PHOTO.JPG", JPEG, sizeof(JPEG), PREVIEW_KIND_IMAGE);
    expect("art.png", PNG, sizeof(PNG), PREVIEW_KIND_IMAGE);
    expect("art.bmp", BMP, sizeof(BMP), PREVIEW_KIND_IMAGE);
    expect("art.webp", WEBP, sizeof(WEBP), PREVIEW_KIND_IMAGE);

    /* A name that promises an image the bytes do not deliver falls to hex. */
    expect("photo.jpg", TEXT, sizeof(TEXT), PREVIEW_KIND_HEX);
    expect("art.png", ZIP, sizeof(ZIP), PREVIEW_KIND_HEX);
    /* GIF is deferred; its bytes are not one of the four renderers. */
    expect("anim.gif", GIF, sizeof(GIF), PREVIEW_KIND_HEX);
}

static void test_text(void)
{
    expect("notes.txt", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_TEXT);
    expect("README.md", MARKDOWN, sizeof(MARKDOWN) - 1, PREVIEW_KIND_TEXT);
    expect("main.c", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_TEXT);
    expect("data.json", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_TEXT);
    /* An extensionless UTF-8 file is text. */
    expect("README", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_TEXT);
    /* UTF-8 with a combining mark wraps without splitting. */
    expect("accent.txt", (const unsigned char *)"e\xCC\x81\n", 4,
           PREVIEW_KIND_TEXT);

    /* Shift-JIS is not UTF-8. */
    expect("japanese.txt", SHIFT_JIS, sizeof(SHIFT_JIS), PREVIEW_KIND_HEX);
    /* One invalid byte abandons text for hex. */
    expect("notes.txt", BAD_UTF8, sizeof(BAD_UTF8), PREVIEW_KIND_HEX);
    /* A NUL byte is binary even under a text name. */
    expect("notes.txt", NUL_BYTES, sizeof(NUL_BYTES), PREVIEW_KIND_HEX);
}

static void test_archives(void)
{
    expect("bundle.zip", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    expect("BUNDLE.ZIP", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    expect("bundle.rar", RAR, sizeof(RAR), PREVIEW_KIND_ARCHIVE);
    expect("bundle.7z", SEVENZ, sizeof(SEVENZ), PREVIEW_KIND_ARCHIVE);
    expect("bundle.tar.gz", GZIP, sizeof(GZIP), PREVIEW_KIND_ARCHIVE);
    /* A ZIP name with non-ZIP bytes is hex. */
    expect("bundle.zip", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_HEX);
    expect("bundle.7z", ZIP, sizeof(ZIP), PREVIEW_KIND_HEX);
    /* "a.b.c" resolves on the last extension. */
    expect("a.b.zip", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
}

static void test_widened_archives(void)
{
    /* The ZIP family shares the ZIP signature and the archive kind. */
    expect("bundle.jar", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    expect("comic.cbz", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    expect("book.epub", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    expect("bundle.zipx", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    expect("bundle.jar", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_HEX);

    /* ISO 9660 keeps its disc icon, but the second sector decides the read. */
    unsigned char sector[PREVIEW_PROBE_BYTES];
    size_t sector_len = make_iso(sector, sizeof(sector));
    static const unsigned char ZEROS[16] = {0};
    expect_bytes("game.iso", ZEROS, sizeof(ZEROS), sector, sector_len,
                 PREVIEW_KIND_ARCHIVE);
    expect_bytes("GAME.ISO", TEXT, sizeof(TEXT) - 1, sector, sector_len,
                 PREVIEW_KIND_ARCHIVE);
    expect_bytes("game.iso", TEXT, sizeof(TEXT) - 1, NULL, 0,
                 PREVIEW_KIND_TEXT);
    sector[1] = 'X';
    expect_bytes("game.iso", ZEROS, sizeof(ZEROS), sector, sector_len,
                 PREVIEW_KIND_HEX);

    /* LHA carries `-lh` at offset 2. */
    static const unsigned char LHA[] = {0x1A, 0x00, '-', 'l', 'h', '5', '-'};
    expect("bundle.lha", LHA, sizeof(LHA), PREVIEW_KIND_ARCHIVE);
    expect("bundle.lha", ZIP, sizeof(ZIP), PREVIEW_KIND_HEX);
}

static void test_packages(void)
{
    /* A VPK is a ZIP, so it lists as an archive. */
    expect("app.vpk", ZIP, sizeof(ZIP), PREVIEW_KIND_ARCHIVE);
    /* A PKG is not a ZIP; its contents cannot be listed. */
    expect("app.pkg", ZIP, sizeof(ZIP), PREVIEW_KIND_PACKAGE);
    expect("APP.PKG", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_PACKAGE);
}

static void test_empty_and_fallback(void)
{
    expect("empty.txt", NULL, 0, PREVIEW_KIND_TEXT);
    expect("empty", NULL, 0, PREVIEW_KIND_TEXT);
    expect("blob.bin", NUL_BYTES, sizeof(NUL_BYTES), PREVIEW_KIND_HEX);
    expect("blob.bin", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_TEXT);
    /* An unknown extension whose bytes are valid UTF-8 is text. */
    expect("data.xyz", TEXT, sizeof(TEXT) - 1, PREVIEW_KIND_TEXT);
    expect("data.xyz", SHIFT_JIS, sizeof(SHIFT_JIS), PREVIEW_KIND_HEX);
}

int main(void)
{
    test_caps();
    test_images();
    test_text();
    test_archives();
    test_widened_archives();
    test_packages();
    test_empty_and_fallback();

    if (s_failures != 0) {
        fprintf(stderr, "test_previewfmt: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_previewfmt: OK\n");
    return 0;
}
