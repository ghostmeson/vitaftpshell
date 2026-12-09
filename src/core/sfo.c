/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/sfo.h"

#include <string.h>

#define SFO_PSF_TYPE_STRING 0x0204u
#define SFO_PSF_TYPE_UTF8 0x0404u

static uint32_t sfo_le32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint16_t sfo_le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/*
 * Copy a string value from the value table. A PSF string carries its NUL for
 * type 0x0204; the "UTF-8 special" type 0x0404 is not required to. Both are
 * bounded by the entry's data length, so a missing NUL cannot walk the file.
 */
static SfoResult sfo_copy_value(const unsigned char *value, uint32_t data_len,
                                uint16_t type, char *out, size_t cap)
{
    if (out == NULL || cap == 0)
        return SFO_ERR_VALUE;
    out[0] = '\0';
    if (type != SFO_PSF_TYPE_STRING && type != SFO_PSF_TYPE_UTF8)
        return SFO_ERR_VALUE;
    if (data_len == 0)
        return SFO_OK;

    size_t n = data_len;
    if (n > cap - 1)
        n = cap - 1;
    memcpy(out, value, n);
    out[n] = '\0';

    if (type == SFO_PSF_TYPE_STRING) {
        const unsigned char *nul = memchr(value, '\0', data_len);
        if (nul == NULL)
            return SFO_ERR_VALUE;
    }
    return SFO_OK;
}

static int sfo_key_is(const unsigned char *data, size_t len, uint32_t keyofs,
                      uint32_t valofs, uint16_t nameofs, const char *key)
{
    size_t start = (size_t)keyofs + nameofs;
    if (start >= len || start >= valofs)
        return 0;
    const unsigned char *name = data + start;
    size_t cap = (size_t)valofs - start;
    const unsigned char *nul = memchr(name, '\0', cap);
    if (nul == NULL)
        return 0;
    size_t key_len = strlen(key);
    return (size_t)(nul - name) == key_len && memcmp(name, key, key_len) == 0;
}

typedef struct {
    const unsigned char *data;
    size_t len;
    uint32_t keyofs;
    uint32_t valofs;
    uint16_t count;
} SfoTable;

static SfoResult sfo_read_table(const unsigned char *data, size_t len,
                                SfoTable *table)
{
    if (data == NULL || len < SFO_HEADER_SIZE)
        return SFO_ERR_TRUNCATED;
    if (sfo_le32(data) != SFO_MAGIC)
        return SFO_ERR_MAGIC;

    uint32_t keyofs = sfo_le32(data + 8);
    uint32_t valofs = sfo_le32(data + 12);
    uint32_t count = sfo_le32(data + 16);

    if (keyofs < SFO_HEADER_SIZE || valofs <= keyofs || valofs > len)
        return SFO_ERR_OFFSET;
    if (count > (len - SFO_HEADER_SIZE) / SFO_ENTRY_SIZE)
        return SFO_ERR_TRUNCATED;
    if (SFO_HEADER_SIZE + (size_t)count * SFO_ENTRY_SIZE > keyofs)
        return SFO_ERR_OFFSET;

    table->data = data;
    table->len = len;
    table->keyofs = keyofs;
    table->valofs = valofs;
    table->count = (uint16_t)count;
    return SFO_OK;
}

static SfoResult sfo_find(const SfoTable *table, const char *key,
                          const unsigned char **value, uint32_t *value_len,
                          uint16_t *type)
{
    for (uint16_t i = 0; i < table->count; ++i) {
        const unsigned char *entry =
            table->data + SFO_HEADER_SIZE + (size_t)i * SFO_ENTRY_SIZE;
        uint16_t nameofs = sfo_le16(entry);
        uint16_t entry_type = sfo_le16(entry + 2);
        uint32_t data_len = sfo_le32(entry + 4);
        uint32_t dataofs = sfo_le32(entry + 12);

        if (!sfo_key_is(table->data, table->len, table->keyofs,
                        table->valofs, nameofs, key))
            continue;

        uint64_t start = (uint64_t)table->valofs + dataofs;
        if (start > table->len || data_len > table->len - (size_t)start)
            return SFO_ERR_TRUNCATED;
        *value = table->data + start;
        *value_len = data_len;
        *type = entry_type;
        return SFO_OK;
    }
    return SFO_ERR_KEY_MISSING;
}

SfoResult sfo_parse(const unsigned char *data, size_t len, SfoInfo *out,
                    const char **missing_key)
{
    static const char *const REQUIRED[] = {"TITLE", "TITLE_ID", "APP_VER",
                                           "CATEGORY"};

    if (missing_key != NULL)
        *missing_key = NULL;
    if (out == NULL)
        return SFO_ERR_VALUE;
    memset(out, 0, sizeof(*out));

    SfoTable table;
    SfoResult result = sfo_read_table(data, len, &table);
    if (result != SFO_OK)
        return result;

    /* Validate every entry, including the keys this reader ignores, so a
     * damaged table cannot hide a bad offset behind an unknown name. */
    for (uint16_t i = 0; i < table.count; ++i) {
        const unsigned char *entry =
            data + SFO_HEADER_SIZE + (size_t)i * SFO_ENTRY_SIZE;
        uint16_t nameofs = sfo_le16(entry);
        uint32_t data_len = sfo_le32(entry + 4);
        uint32_t dataofs = sfo_le32(entry + 12);
        size_t name_start = (size_t)table.keyofs + nameofs;
        if (name_start >= table.valofs ||
            memchr(data + name_start, '\0',
                   (size_t)table.valofs - name_start) == NULL)
            return SFO_ERR_OFFSET;
        uint64_t start = (uint64_t)table.valofs + dataofs;
        if (start > table.len || data_len > table.len - (size_t)start)
            return SFO_ERR_TRUNCATED;
    }

    size_t caps[] = {sizeof(out->title), sizeof(out->title_id),
                     sizeof(out->app_ver), sizeof(out->category)};
    char *targets[] = {out->title, out->title_id, out->app_ver,
                       out->category};

    for (size_t f = 0; f < 4; ++f) {
        const unsigned char *value = NULL;
        uint32_t value_len = 0;
        uint16_t type = 0;
        result = sfo_find(&table, REQUIRED[f], &value, &value_len, &type);
        if (result == SFO_ERR_KEY_MISSING) {
            if (missing_key != NULL)
                *missing_key = REQUIRED[f];
            return SFO_ERR_KEY_MISSING;
        }
        if (result != SFO_OK)
            return result;
        result = sfo_copy_value(value, value_len, type, targets[f],
                                caps[f]);
        if (result != SFO_OK)
            return result;
    }

    const unsigned char *value = NULL;
    uint32_t value_len = 0;
    uint16_t type = 0;
    result = sfo_find(&table, "CONTENT_ID", &value, &value_len, &type);
    if (result == SFO_OK)
        return sfo_copy_value(value, value_len, type, out->content_id,
                              sizeof(out->content_id));
    if (result == SFO_ERR_KEY_MISSING)
        return SFO_OK;
    return result;
}

int sfo_read_string(const unsigned char *data, size_t len, const char *key,
                    char *out, size_t cap)
{
    if (out == NULL || cap == 0)
        return 0;
    out[0] = '\0';
    if (key == NULL)
        return 0;

    SfoTable table;
    if (sfo_read_table(data, len, &table) != SFO_OK)
        return 0;

    const unsigned char *value = NULL;
    uint32_t value_len = 0;
    uint16_t type = 0;
    if (sfo_find(&table, key, &value, &value_len, &type) != SFO_OK)
        return 0;
    if (sfo_copy_value(value, value_len, type, out, cap) != SFO_OK) {
        out[0] = '\0';
        return 0;
    }
    return 1;
}
