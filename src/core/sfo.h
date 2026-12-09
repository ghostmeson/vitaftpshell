/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_SFO_H
#define VFTP_CORE_SFO_H

#include <stddef.h>
#include <stdint.h>

/*
 * The Vita package metadata (PSF/SFO) reader (U1). Pure parsing: the caller
 * supplies the bytes read from `sce_sys/param.sfo`; nothing here opens a file
 * or trusts a size the table does not contain.
 *
 * The five keys the confirmation needs are copied into fixed fields. A key
 * outside that set is validated and ignored. The parser refuses a table whose
 * offsets leave the buffer, so a truncated or hostile package cannot make the
 * caller read past the supplied bytes.
 */

#define SFO_MAGIC 0x46535000u
#define SFO_HEADER_SIZE 20u
#define SFO_ENTRY_SIZE 16u

#define SFO_TITLE_MAX 128
#define SFO_TITLE_ID_MAX 16
#define SFO_VERSION_MAX 16
#define SFO_CATEGORY_MAX 8
#define SFO_CONTENT_ID_MAX 64

typedef enum {
    SFO_OK = 0,
    SFO_ERR_MAGIC,
    SFO_ERR_TRUNCATED,
    SFO_ERR_OFFSET,
    SFO_ERR_VALUE,
    SFO_ERR_KEY_MISSING
} SfoResult;

typedef struct {
    char title[SFO_TITLE_MAX];
    char title_id[SFO_TITLE_ID_MAX];
    char app_ver[SFO_VERSION_MAX];
    char category[SFO_CATEGORY_MAX];
    char content_id[SFO_CONTENT_ID_MAX];
} SfoInfo;

/*
 * Parse a complete `param.sfo`. `missing_key`, when non-NULL, receives the
 * static name of the first required key the table does not carry; it is set
 * to NULL on every other result. The required set is TITLE, TITLE_ID,
 * APP_VER, and CATEGORY; CONTENT_ID is optional because a homebrew package
 * may omit it and the package header can synthesize one.
 */
SfoResult sfo_parse(const unsigned char *data, size_t len, SfoInfo *out,
                    const char **missing_key);

/*
 * Read one string key without requiring the full five-key set. Returns 1 and
 * copies the value (always NUL-terminated, truncating to `cap - 1`) when the
 * key exists and is a string; returns 0 and empties `out` otherwise. Used for
 * the installed package's APP_VER, which is the single update signal.
 */
int sfo_read_string(const unsigned char *data, size_t len, const char *key,
                    char *out, size_t cap);

#endif
