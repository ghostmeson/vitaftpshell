/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "core/previewfmt.h"
#include "decode/decode.h"

#include <png.h>
#include <jpeglib.h>
#include <turbojpeg.h>
#include <webp/decode.h>

/*
 * The only file that owns the image codecs (KTD4). A header is read first; a
 * frame is allocated only after the pixel and texture caps pass, and every
 * failure frees what it took. JPEG orientation is applied to the frame here,
 * so the renderer never rotates pixels.
 */

static uint16_t read_be16(const unsigned char *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t read_be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t read_le32(const unsigned char *p)
{
    return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[1] << 8) | p[0];
}

static int32_t read_le32s(const unsigned char *p)
{
    uint32_t value = read_le32(p);

    if (value <= 0x7FFFFFFFu)
        return (int32_t)value;
    return (int32_t)(value - 0x80000000u) - 2147483647 - 1;
}

static uint16_t read_le16(const unsigned char *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static DecodeResult fail(const char **reason, DecodeResult result,
                         const char *text)
{
    if (reason != NULL)
        *reason = text;
    return result;
}

static int pixel_count_ok(int width, int height)
{
    return width > 0 && height > 0 && width <= DECODE_MAX_DIM &&
           height <= DECODE_MAX_DIM &&
           (uint64_t)width * (uint64_t)height <= PREVIEW_PIXEL_MAX;
}

/* --- JPEG EXIF orientation ------------------------------------------------- */

static int exif_orientation(const unsigned char *tiff, size_t len)
{
    const unsigned char *entry;
    int little;
    uint32_t ifd;
    uint16_t count;
    uint16_t i;

    if (len < 8)
        return 0;
    if (memcmp(tiff, "II", 2) == 0)
        little = 1;
    else if (memcmp(tiff, "MM", 2) == 0)
        little = 0;
    else
        return 0;

    if (little) {
        if (read_le16(tiff + 2) != 42)
            return 0;
        ifd = read_le32(tiff + 4);
    } else {
        if (read_be16(tiff + 2) != 42)
            return 0;
        ifd = read_be32(tiff + 4);
    }
    if (ifd > len - 2)
        return 0;
    count = little ? read_le16(tiff + ifd) : read_be16(tiff + ifd);
    entry = tiff + ifd + 2;

    for (i = 0; i < count; ++i, entry += 12) {
        uint16_t tag;
        uint16_t type;
        uint32_t n;
        uint16_t value;

        if ((size_t)(entry - tiff) + 12 > len)
            break;
        tag = little ? read_le16(entry) : read_be16(entry);
        type = little ? read_le16(entry + 2) : read_be16(entry + 2);
        n = little ? read_le32(entry + 4) : read_be32(entry + 4);
        if (tag != 0x0112 || type != 3 || n < 1)
            continue;
        value = little ? read_le16(entry + 8) : read_be16(entry + 8);
        if (value >= 1 && value <= 8)
            return value;
        return 0;
    }
    return 0;
}

static int jpeg_orientation(const unsigned char *bytes, size_t len)
{
    size_t pos = 2;

    while (pos + 4 <= len) {
        unsigned int marker;

        if (bytes[pos] != 0xFF)
            break;
        while (pos < len && bytes[pos] == 0xFF)
            pos++;
        if (pos >= len)
            break;
        marker = bytes[pos++];
        if (marker == 0x00 || marker == 0x01 || (marker >= 0xD0 &&
                                                 marker <= 0xD9))
            continue;
        if (marker == 0xDA)
            break;
        if (pos + 2 > len)
            break;
        {
            size_t size = read_be16(bytes + pos);

            if (size < 2 || pos + size > len)
                break;
            if (marker == 0xE1 && size >= 8 &&
                memcmp(bytes + pos + 2, "Exif\0\0", 6) == 0) {
                int orientation = exif_orientation(bytes + pos + 8,
                                                   size - 8);

                if (orientation != 0)
                    return orientation;
            }
            pos += size;
        }
    }
    return 1;
}

/* --- Pixel transforms ------------------------------------------------------ */

/* Mirrors or rotates the decoded frame so the reported geometry is upright. */
static unsigned char *apply_orientation(unsigned char *src, int width,
                                        int height, int orientation,
                                        int *out_width, int *out_height)
{
    int swapped = orientation >= 5;
    int dst_w;
    int dst_h;
    unsigned char *dst;
    int x;
    int y;

    *out_width = width;
    *out_height = height;
    if (orientation < 2 || orientation > 8)
        return src;

    dst_w = swapped ? height : width;
    dst_h = swapped ? width : height;
    dst = malloc((size_t)dst_w * (size_t)dst_h * 4u);
    if (dst == NULL)
        return NULL;

    for (y = 0; y < dst_h; ++y) {
        for (x = 0; x < dst_w; ++x) {
            int sx = x;
            int sy = y;
            unsigned char *to;

            switch (orientation) {
            case 2:
                sx = width - 1 - x;
                break;
            case 3:
                sx = width - 1 - x;
                sy = height - 1 - y;
                break;
            case 4:
                sy = height - 1 - y;
                break;
            case 5:
                sx = y;
                sy = x;
                break;
            case 6:
                sx = y;
                sy = height - 1 - x;
                break;
            case 7:
                sx = width - 1 - y;
                sy = height - 1 - x;
                break;
            case 8:
                sx = width - 1 - y;
                sy = x;
                break;
            default:
                break;
            }
            to = dst + ((size_t)y * (size_t)dst_w + (size_t)x) * 4u;
            memcpy(to, src + ((size_t)sy * (size_t)width + (size_t)sx) * 4u,
                   4u);
        }
    }
    free(src);
    *out_width = dst_w;
    *out_height = dst_h;
    return dst;
}

/* Box-samples the frame into the card body. Returns the buffer to keep. */
static unsigned char *fit_frame(unsigned char *rgba, int width, int height,
                                int max_width, int max_height, int *out_width,
                                int *out_height)
{
    unsigned char *dst;
    int dst_w = width;
    int dst_h = height;
    int x;
    int y;

    if (max_width < 1)
        max_width = 1;
    if (max_height < 1)
        max_height = 1;
    if (width <= max_width && height <= max_height) {
        *out_width = width;
        *out_height = height;
        return rgba;
    }

    if (dst_w > max_width) {
        dst_h = (int)((int64_t)height * max_width / width);
        dst_w = max_width;
    }
    if (dst_h > max_height) {
        dst_w = (int)((int64_t)dst_w * max_height / dst_h);
        dst_h = max_height;
    }
    if (dst_w < 1)
        dst_w = 1;
    if (dst_h < 1)
        dst_h = 1;

    dst = malloc((size_t)dst_w * (size_t)dst_h * 4u);
    if (dst == NULL)
        return NULL;

    /* Both dimensions are capped at 4096, so these products fit int; 64-bit
     * division is a libgcc call on the Vita and does not belong per pixel. */
    for (y = 0; y < dst_h; ++y) {
        int sy0 = y * height / dst_h;
        int sy1 = (y + 1) * height / dst_h;
        int sy;

        if (sy1 <= sy0)
            sy1 = sy0 + 1;
        for (x = 0; x < dst_w; ++x) {
            int sx0 = x * width / dst_w;
            int sx1 = (x + 1) * width / dst_w;
            uint32_t sum[4] = {0, 0, 0, 0};
            uint32_t count;
            int sx;
            unsigned char *to =
                dst + ((size_t)y * (size_t)dst_w + (size_t)x) * 4u;

            if (sx1 <= sx0)
                sx1 = sx0 + 1;
            for (sy = sy0; sy < sy1; ++sy) {
                const unsigned char *row =
                    rgba + (size_t)sy * (size_t)width * 4u;
                for (sx = sx0; sx < sx1; ++sx) {
                    const unsigned char *from = row + (size_t)sx * 4u;

                    sum[0] += from[0];
                    sum[1] += from[1];
                    sum[2] += from[2];
                    sum[3] += from[3];
                }
            }
            count = (uint32_t)(sx1 - sx0) * (uint32_t)(sy1 - sy0);
            to[0] = (unsigned char)((sum[0] + count / 2u) / count);
            to[1] = (unsigned char)((sum[1] + count / 2u) / count);
            to[2] = (unsigned char)((sum[2] + count / 2u) / count);
            to[3] = (unsigned char)((sum[3] + count / 2u) / count);
        }
    }
    free(rgba);
    *out_width = dst_w;
    *out_height = dst_h;
    return dst;
}

static DecodeResult finish(unsigned char *rgba, int width, int height,
                           int orientation, int max_width, int max_height,
                           DecodeImage *out, const char **reason,
                           const char *failed)
{
    int oriented_w;
    int oriented_h;
    int fitted_w;
    int fitted_h;
    unsigned char *frame;

    frame = apply_orientation(rgba, width, height, orientation, &oriented_w,
                              &oriented_h);
    if (frame == NULL) {
        free(rgba);
        return fail(reason, DECODE_FAILED, failed);
    }
    {
        unsigned char *source = frame;

        frame = fit_frame(source, oriented_w, oriented_h, max_width,
                          max_height, &fitted_w, &fitted_h);
        if (frame == NULL) {
            free(source);
            return fail(reason, DECODE_FAILED, failed);
        }
    }

    out->rgba = frame;
    out->width = fitted_w;
    out->height = fitted_h;
    return DECODE_OK;
}

/* --- JPEG ------------------------------------------------------------------ */

static int jpeg_scaled_dim(int dimension, const tjscalingfactor *factor)
{
    /* Dimensions are capped at 4096, so the product stays inside int. */
    return (dimension * factor->num + factor->denom - 1) / factor->denom;
}

static DecodeResult decode_jpeg(const unsigned char *bytes, size_t len,
                                int max_width, int max_height, DecodeImage *out,
                                const char **reason)
{
    tjhandle handle = NULL;
    const tjscalingfactor *factors;
    int factor_count = 0;
    int chosen;
    int width;
    int height;
    int subsamp;
    int colorspace;
    int raw_max_w;
    int raw_max_h;
    int scaled_w;
    int scaled_h;
    int orientation;
    unsigned char *rgba;
    int i;

    handle = tjInitDecompress();
    if (handle == NULL)
        return fail(reason, DECODE_FAILED, "JPEG DECODE FAILED");
    if (tjDecompressHeader3(handle, bytes, (unsigned long)len, &width, &height,
                            &subsamp, &colorspace) != 0) {
        tjDestroy(handle);
        return fail(reason, DECODE_FAILED, "JPEG DECODE FAILED");
    }
    if (!pixel_count_ok(width, height)) {
        tjDestroy(handle);
        return fail(reason, DECODE_TOO_LARGE, "JPEG TOO LARGE");
    }

    orientation = jpeg_orientation(bytes, len);
    raw_max_w = orientation >= 5 ? max_height : max_width;
    raw_max_h = orientation >= 5 ? max_width : max_height;
    if (raw_max_w < 1)
        raw_max_w = 1;
    if (raw_max_h < 1)
        raw_max_h = 1;

    factors = tjGetScalingFactors(&factor_count);
    if (factors == NULL || factor_count < 1) {
        tjDestroy(handle);
        return fail(reason, DECODE_FAILED, "JPEG DECODE FAILED");
    }
    chosen = factor_count - 1;
    for (i = 0; i < factor_count; ++i) {
        int sw;
        int sh;

        /* TurboJPEG lists upscale factors first; a preview never enlarges. */
        if (factors[i].num > factors[i].denom)
            continue;
        sw = jpeg_scaled_dim(width, &factors[i]);
        sh = jpeg_scaled_dim(height, &factors[i]);
        if (sw <= raw_max_w && sh <= raw_max_h) {
            chosen = i;
            break;
        }
    }
    scaled_w = jpeg_scaled_dim(width, &factors[chosen]);
    scaled_h = jpeg_scaled_dim(height, &factors[chosen]);
    if (scaled_w < 1 || scaled_h < 1) {
        tjDestroy(handle);
        return fail(reason, DECODE_FAILED, "JPEG DECODE FAILED");
    }

    rgba = malloc((size_t)scaled_w * (size_t)scaled_h * 4u);
    if (rgba == NULL) {
        tjDestroy(handle);
        return fail(reason, DECODE_FAILED, "JPEG DECODE FAILED");
    }
    if (tjDecompress2(handle, bytes, (unsigned long)len, rgba, scaled_w,
                      scaled_w * 4, scaled_h, TJPF_RGBA, 0) != 0) {
        free(rgba);
        tjDestroy(handle);
        return fail(reason, DECODE_FAILED, "JPEG DECODE FAILED");
    }
    tjDestroy(handle);

    return finish(rgba, scaled_w, scaled_h, orientation, max_width, max_height,
                  out, reason, "JPEG DECODE FAILED");
}

/* --- PNG ------------------------------------------------------------------- */

static DecodeResult decode_png(const unsigned char *bytes, size_t len,
                               int max_width, int max_height, DecodeImage *out,
                               const char **reason)
{
    png_image image;
    unsigned char *rgba;
    size_t size;
    int width;
    int height;

    memset(&image, 0, sizeof(image));
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&image, bytes, len)) {
        png_image_free(&image);
        return fail(reason, DECODE_FAILED, "PNG DECODE FAILED");
    }
    width = (int)image.width;
    height = (int)image.height;
    if (!pixel_count_ok(width, height)) {
        png_image_free(&image);
        return fail(reason, DECODE_TOO_LARGE, "PNG TOO LARGE");
    }

    image.format = PNG_FORMAT_RGBA;
    size = PNG_IMAGE_SIZE(image);
    if (size == 0) {
        png_image_free(&image);
        return fail(reason, DECODE_FAILED, "PNG DECODE FAILED");
    }
    rgba = malloc(size);
    if (rgba == NULL) {
        png_image_free(&image);
        return fail(reason, DECODE_FAILED, "PNG DECODE FAILED");
    }
    if (!png_image_finish_read(&image, NULL, rgba, 0, NULL)) {
        free(rgba);
        png_image_free(&image);
        return fail(reason, DECODE_FAILED, "PNG DECODE FAILED");
    }
    png_image_free(&image);

    return finish(rgba, width, height, 1, max_width, max_height, out, reason,
                  "PNG DECODE FAILED");
}

/* --- BMP ------------------------------------------------------------------- */

static DecodeResult decode_bmp(const unsigned char *bytes, size_t len,
                               int max_width, int max_height, DecodeImage *out,
                               const char **reason)
{
    uint32_t data_offset;
    uint32_t dib_size;
    int32_t width;
    int32_t raw_height;
    uint16_t planes;
    uint16_t bpp;
    uint32_t compression;
    int height;
    int top_down;
    uint64_t row_bytes;
    uint64_t needed;
    unsigned char *rgba;
    int y;

    if (len < 54)
        return fail(reason, DECODE_FAILED, "BMP DECODE FAILED");
    data_offset = read_le32(bytes + 10);
    dib_size = read_le32(bytes + 14);
    if (dib_size < 40)
        return fail(reason, DECODE_UNSUPPORTED, "BMP UNSUPPORTED");
    width = read_le32s(bytes + 18);
    raw_height = read_le32s(bytes + 22);
    planes = read_le16(bytes + 26);
    bpp = read_le16(bytes + 28);
    compression = read_le32(bytes + 30);
    if (planes != 1 || compression != 0 || (bpp != 24 && bpp != 32))
        return fail(reason, DECODE_UNSUPPORTED, "BMP UNSUPPORTED");
    if (width <= 0 || raw_height == 0 ||
        raw_height == (-2147483647 - 1))
        return fail(reason, DECODE_FAILED, "BMP DECODE FAILED");
    top_down = raw_height < 0;
    height = top_down ? -raw_height : raw_height;
    if (!pixel_count_ok(width, height))
        return fail(reason, DECODE_TOO_LARGE, "BMP TOO LARGE");

    row_bytes = (((uint64_t)width * bpp + 31u) / 32u) * 4u;
    needed = (uint64_t)data_offset + row_bytes * (uint64_t)height;
    if (needed > len)
        return fail(reason, DECODE_FAILED, "BMP DECODE FAILED");

    rgba = malloc((size_t)width * (size_t)height * 4u);
    if (rgba == NULL)
        return fail(reason, DECODE_FAILED, "BMP DECODE FAILED");

    for (y = 0; y < height; ++y) {
        int source_y = top_down ? y : height - 1 - y;
        const unsigned char *row =
            bytes + data_offset + (size_t)source_y * (size_t)row_bytes;
        int x;

        for (x = 0; x < width; ++x) {
            unsigned char *to =
                rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;

            if (bpp == 24) {
                to[0] = row[x * 3 + 2];
                to[1] = row[x * 3 + 1];
                to[2] = row[x * 3];
                to[3] = 255;
            } else {
                to[0] = row[x * 4 + 2];
                to[1] = row[x * 4 + 1];
                to[2] = row[x * 4];
                /* BI_RGB's high byte is reserved, not an alpha channel. */
                to[3] = 255;
            }
        }
    }

    return finish(rgba, width, height, 1, max_width, max_height, out, reason,
                  "BMP DECODE FAILED");
}

/* --- WebP ------------------------------------------------------------------ */

static DecodeResult decode_webp(const unsigned char *bytes, size_t len,
                                int max_width, int max_height, DecodeImage *out,
                                const char **reason)
{
    int width;
    int height;
    size_t stride;
    unsigned char *rgba;

    if (!WebPGetInfo(bytes, len, &width, &height))
        return fail(reason, DECODE_FAILED, "WEBP DECODE FAILED");
    if (!pixel_count_ok(width, height))
        return fail(reason, DECODE_TOO_LARGE, "WEBP TOO LARGE");

    stride = (size_t)width * 4u;
    rgba = malloc(stride * (size_t)height);
    if (rgba == NULL)
        return fail(reason, DECODE_FAILED, "WEBP DECODE FAILED");
    if (WebPDecodeRGBAInto(bytes, len, rgba, stride * (size_t)height, stride) ==
        NULL) {
        free(rgba);
        return fail(reason, DECODE_FAILED, "WEBP DECODE FAILED");
    }

    return finish(rgba, width, height, 1, max_width, max_height, out, reason,
                  "WEBP DECODE FAILED");
}

/* --- Entry points ---------------------------------------------------------- */

DecodeResult decode_image(const unsigned char *bytes, size_t len,
                          int max_width, int max_height, DecodeImage *out,
                          const char **reason)
{
    DecodeResult result;

    if (reason != NULL)
        *reason = NULL;
    if (out == NULL)
        return fail(reason, DECODE_FAILED, "NO OUTPUT");
    out->rgba = NULL;
    out->width = 0;
    out->height = 0;
    if (bytes == NULL || len == 0)
        return fail(reason, DECODE_UNSUPPORTED, "UNSUPPORTED IMAGE");
    if (max_width < 1 || max_height < 1)
        return fail(reason, DECODE_FAILED, "IMAGE DECODE FAILED");

    if (len >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF)
        result = decode_jpeg(bytes, len, max_width, max_height, out, reason);
    else if (len >= 8 && memcmp(bytes, "\x89PNG\r\n\x1A\n", 8) == 0)
        result = decode_png(bytes, len, max_width, max_height, out, reason);
    else if (len >= 2 && bytes[0] == 'B' && bytes[1] == 'M')
        result = decode_bmp(bytes, len, max_width, max_height, out, reason);
    else if (len >= 12 && memcmp(bytes, "RIFF", 4) == 0 &&
             memcmp(bytes + 8, "WEBP", 4) == 0)
        result = decode_webp(bytes, len, max_width, max_height, out, reason);
    else
        return fail(reason, DECODE_UNSUPPORTED, "UNSUPPORTED IMAGE");

    if (result != DECODE_OK) {
        out->rgba = NULL;
        out->width = 0;
        out->height = 0;
    }
    return result;
}

void decode_image_free(DecodeImage *image)
{
    if (image == NULL)
        return;
    free(image->rgba);
    image->rgba = NULL;
    image->width = 0;
    image->height = 0;
}
