/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "core/previewfmt.h"

#include <string.h>

#include "core/fileicon.h"

/*
 * The name gives the candidate through the icon map (D93), then the probe
 * confirms or overrules it. The probe is the only content evidence the
 * classifier gets; it never reads a codec header, because the decode layer
 * owns those.
 */

static int starts_with(const unsigned char *probe, size_t len,
                       const unsigned char *sig, size_t sig_len)
{
    return len >= sig_len && memcmp(probe, sig, sig_len) == 0;
}

static int image_signature(const unsigned char *probe, size_t len)
{
    if (len >= 3 && probe[0] == 0xFF && probe[1] == 0xD8 && probe[2] == 0xFF)
        return 1; /* JPEG */
    if (starts_with(probe, len, (const unsigned char *)"\x89PNG\r\n\x1A\n", 8))
        return 1; /* PNG */
    if (len >= 2 && probe[0] == 'B' && probe[1] == 'M')
        return 1; /* BMP */
    if (len >= 12 && memcmp(probe, "RIFF", 4) == 0 &&
        memcmp(probe + 8, "WEBP", 4) == 0)
        return 1; /* WebP */
    return 0;
}

static int extension_is(const char *name, const char *ext);

static int zip_signature(const unsigned char *probe, size_t len)
{
    return len >= 4 && probe[0] == 'P' && probe[1] == 'K' &&
           ((probe[2] == 0x03 && probe[3] == 0x04) ||
            (probe[2] == 0x05 && probe[3] == 0x06) ||
            (probe[2] == 0x07 && probe[3] == 0x08));
}

/* ISO 9660 keeps its disc icon; the primary volume descriptor is the only
 * content proof, and it sits one byte into the sector-16 probe (R32). */
static int iso_signature(const PreviewBytes *bytes)
{
    return bytes->sector != NULL && bytes->sector_len >= 6 &&
           memcmp(bytes->sector + 1, "CD001", 5) == 0;
}

/*
 * The probe confirms the format the name promised, not merely "some archive".
 * A `.7z` holding ZIP bytes is a mislabeled file and falls to hex.
 */
static int archive_signature_for(const char *name, const PreviewBytes *bytes)
{
    const unsigned char *probe = bytes->head;
    size_t len = bytes->head != NULL ? bytes->head_len : 0;

    if (extension_is(name, "zip") || extension_is(name, "vpk") ||
        extension_is(name, "jar") || extension_is(name, "cbz") ||
        extension_is(name, "epub") || extension_is(name, "zipx"))
        return zip_signature(probe, len);
    if (extension_is(name, "rar"))
        return starts_with(probe, len, (const unsigned char *)"Rar!\x1A\x07",
                           6);
    if (extension_is(name, "7z"))
        return starts_with(probe, len,
                           (const unsigned char *)"7z\xBC\xAF\x27\x1C", 6);
    if (extension_is(name, "tar"))
        return len >= 262 && memcmp(probe + 257, "ustar", 5) == 0;
    if (extension_is(name, "gz") || extension_is(name, "tgz"))
        return len >= 2 && probe[0] == 0x1F && probe[1] == 0x8B;
    if (extension_is(name, "bz2"))
        return starts_with(probe, len, (const unsigned char *)"BZh", 3);
    if (extension_is(name, "xz"))
        return starts_with(probe, len, (const unsigned char *)"\xFD" "7zXZ\x00",
                           6);
    if (extension_is(name, "zst"))
        return len >= 4 && probe[0] == 0x28 && probe[1] == 0xB5 &&
               probe[2] == 0x2F && probe[3] == 0xFD;
    if (extension_is(name, "lz"))
        return starts_with(probe, len, (const unsigned char *)"LZIP", 4);
    if (extension_is(name, "cab"))
        return starts_with(probe, len, (const unsigned char *)"MSCF", 4);
    if (extension_is(name, "lha"))
        return len >= 5 && memcmp(probe + 2, "-lh", 3) == 0;
    return 0;
}

/*
 * Strict UTF-8. A NUL byte is binary. When the probe fills its cap, a
 * multibyte sequence cut at the boundary is not the file's fault, so the
 * incomplete tail is tolerated there and nowhere else.
 */
static int utf8_valid(const unsigned char *probe, size_t len, int full_probe)
{
    size_t i = 0;

    while (i < len) {
        unsigned char c = probe[i];

        if (c == 0x00)
            return 0;
        if (c < 0x80) {
            i++;
            continue;
        }
        if (c >= 0xC2 && c <= 0xDF) {
            if (i + 1 >= len)
                return full_probe;
            if ((probe[i + 1] & 0xC0) != 0x80)
                return 0;
            i += 2;
            continue;
        }
        if (c >= 0xE0 && c <= 0xEF) {
            if (i + 2 >= len)
                return full_probe;
            if ((probe[i + 1] & 0xC0) != 0x80 ||
                (probe[i + 2] & 0xC0) != 0x80)
                return 0;
            if (c == 0xE0 && probe[i + 1] < 0xA0)
                return 0; /* overlong */
            if (c == 0xED && probe[i + 1] >= 0xA0)
                return 0; /* surrogate */
            i += 3;
            continue;
        }
        if (c >= 0xF0 && c <= 0xF4) {
            if (i + 3 >= len)
                return full_probe;
            if ((probe[i + 1] & 0xC0) != 0x80 ||
                (probe[i + 2] & 0xC0) != 0x80 ||
                (probe[i + 3] & 0xC0) != 0x80)
                return 0;
            if (c == 0xF0 && probe[i + 1] < 0x90)
                return 0; /* overlong */
            if (c == 0xF4 && probe[i + 1] >= 0x90)
                return 0; /* above U+10FFFF */
            i += 4;
            continue;
        }
        return 0;
    }
    return 1;
}

/* Case-insensitive compare against the name's last extension. */
static int extension_is(const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');
    size_t i;
    size_t n;

    if (dot == NULL || dot == name)
        return 0;
    dot++;
    n = strlen(ext);
    if (strlen(dot) != n)
        return 0;
    for (i = 0; i < n; i++) {
        char a = dot[i];
        char b = ext[i];

        if (a >= 'A' && a <= 'Z')
            a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = (char)(b - 'A' + 'a');
        if (a != b)
            return 0;
    }
    return 1;
}

int preview_needs_iso_probe(const char *name)
{
    return name != NULL && extension_is(name, "iso");
}

PreviewKind preview_classify_bytes(const char *name, const PreviewBytes *bytes)
{
    FileIcon icon;
    int full_probe;
    PreviewBytes empty = {NULL, 0, NULL, 0};

    if (name == NULL)
        return PREVIEW_KIND_HEX;
    if (bytes == NULL)
        bytes = &empty;

    size_t probe_len = bytes->head != NULL ? bytes->head_len : 0;
    const unsigned char *probe = bytes->head;
    full_probe = probe_len == PREVIEW_PROBE_BYTES;

    icon = file_icon_for(name, UI_ROW_FILE, 0);

    /* The disc icon stays the row's mark; the sector-16 signature alone
     * decides whether the card can list the ISO (R32, KTD13). */
    if (preview_needs_iso_probe(name) && iso_signature(bytes))
        return PREVIEW_KIND_ARCHIVE;

    if (icon == FILE_ICON_PACKAGE) {
        /* A VPK is a ZIP; a PKG is the console's own container. */
        if (!extension_is(name, "vpk"))
            return PREVIEW_KIND_PACKAGE;
        return archive_signature_for(name, bytes) ? PREVIEW_KIND_ARCHIVE
                                                  : PREVIEW_KIND_HEX;
    }
    if (icon == FILE_ICON_IMAGE)
        return image_signature(probe, probe_len) ? PREVIEW_KIND_IMAGE
                                                 : PREVIEW_KIND_HEX;
    if (icon == FILE_ICON_ARCHIVE)
        return archive_signature_for(name, bytes) ? PREVIEW_KIND_ARCHIVE
                                                  : PREVIEW_KIND_HEX;
    if (icon == FILE_ICON_TEXT)
        return utf8_valid(probe, probe_len, full_probe) ? PREVIEW_KIND_TEXT
                                                        : PREVIEW_KIND_HEX;

    /* Every other class, and no candidate at all, is decided by the bytes. */
    return utf8_valid(probe, probe_len, full_probe) ? PREVIEW_KIND_TEXT
                                                    : PREVIEW_KIND_HEX;
}

PreviewKind preview_classify(const char *name, const unsigned char *probe,
                             size_t probe_len)
{
    PreviewBytes bytes;
    bytes.head = probe;
    bytes.head_len = probe_len;
    bytes.sector = NULL;
    bytes.sector_len = 0;
    return preview_classify_bytes(name, &bytes);
}
