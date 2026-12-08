/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/install.h"

#include <stdio.h>
#include <string.h>

#include "core/sfo.h"

#define INSTALL_AUTHID_OFFSET 0x80u
#define INSTALL_EBOOT_MIN (INSTALL_AUTHID_OFFSET + 8u)
#define INSTALL_AUTHID_STANDARD 0x2F00000000000002ull
#define INSTALL_AUTHID_FULL 0x2F00000000000001ull
#define INSTALL_TITLE_ID_LEN 9

static int ends_with_ci(const char *text, const char *suffix)
{
    if (text == NULL || suffix == NULL)
        return 0;
    size_t tn = strlen(text);
    size_t sn = strlen(suffix);
    if (sn > tn)
        return 0;
    const char *at = text + tn - sn;
    for (size_t i = 0; i < sn; ++i) {
        char a = at[i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z')
            a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = (char)(b - 'A' + 'a');
        if (a != b)
            return 0;
    }
    return 1;
}

static uint64_t read_le64(const unsigned char *p)
{
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i)
        value |= (uint64_t)p[i] << (i * 8);
    return value;
}

static int valid_title_id(const char *title_id)
{
    if (title_id == NULL || strlen(title_id) != INSTALL_TITLE_ID_LEN)
        return 0;
    for (int i = 0; i < INSTALL_TITLE_ID_LEN; ++i) {
        char c = title_id[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            return 0;
    }
    return 1;
}

static int ci_equal(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = *a;
        char cb = *b;
        if (ca >= 'A' && ca <= 'Z')
            ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z')
            cb = (char)(cb - 'A' + 'a');
        if (ca != cb)
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static const ArchiveScanEntry *find_entry(const InstallView *view,
                                          const char *wanted)
{
    for (int i = 0; i < view->entry_count; ++i) {
        const ArchiveScanEntry *entry = &view->entries[i];
        if (entry->path == NULL)
            continue;
        char stored[PATH_MAX_LEN];
        size_t n = entry->path_len;
        if (n >= sizeof(stored))
            continue;
        memcpy(stored, entry->path, n);
        stored[n] = '\0';
        while (n > 0 && stored[n - 1] == '/')
            stored[--n] = '\0';
        if (ci_equal(stored, wanted))
            return entry;
    }
    return NULL;
}

static uint64_t unpacked_size(const InstallView *view, int *known)
{
    uint64_t total = 0;
    *known = 1;
    for (int i = 0; i < view->entry_count; ++i) {
        const ArchiveScanEntry *entry = &view->entries[i];
        if (entry->kind != ARCHIVE_ENTRY_FILE)
            continue;
        if (!entry->size_known) {
            *known = 0;
            continue;
        }
        if (total > UINT64_MAX - entry->size)
            total = UINT64_MAX;
        else
            total += entry->size;
    }
    return total;
}

InstallPermission install_permission_from_authid(uint64_t authid)
{
    if (authid == INSTALL_AUTHID_STANDARD)
        return INSTALL_PERM_STANDARD;
    if (authid == INSTALL_AUTHID_FULL)
        return INSTALL_PERM_FULL;
    return INSTALL_PERM_UNKNOWN;
}

const char *install_check_text(InstallCheck check)
{
    switch (check) {
    case INSTALL_OK:
        return "OK";
    case INSTALL_NOT_VPK:
        return "NOT A VPK";
    case INSTALL_NOT_ARCHIVE:
        return "NOT A READABLE VPK";
    case INSTALL_ENCRYPTED:
        return "ENCRYPTED VPK";
    case INSTALL_NO_SFO:
        return "MISSING PARAM.SFO";
    case INSTALL_NO_EBOOT:
        return "MISSING EBOOT.BIN";
    case INSTALL_BAD_SFO:
        return "BAD PARAM.SFO";
    case INSTALL_BAD_TITLE_ID:
        return "BAD TITLE ID";
    case INSTALL_EMPTY_TITLE:
        return "EMPTY TITLE";
    case INSTALL_BAD_EBOOT:
        return "BAD EBOOT.BIN";
    case INSTALL_NO_SPACE:
        return "NOT ENOUGH SPACE";
    }
    return "INSTALL REFUSED";
}

InstallCheck install_validate(const InstallView *view, InstallInfo *info)
{
    if (info == NULL)
        return INSTALL_NOT_VPK;
    memset(info, 0, sizeof(*info));
    if (view == NULL)
        return INSTALL_NOT_VPK;

    if (!ends_with_ci(view->source_path, ".vpk"))
        return INSTALL_NOT_VPK;
    if (!view->archive_readable)
        return INSTALL_NOT_ARCHIVE;

    for (int i = 0; i < view->entry_count; ++i) {
        if (view->entries[i].encrypted)
            return INSTALL_ENCRYPTED;
    }

    const ArchiveScanEntry *sfo_entry =
        find_entry(view, "sce_sys/param.sfo");
    if (sfo_entry == NULL || sfo_entry->kind == ARCHIVE_ENTRY_DIR)
        return INSTALL_NO_SFO;
    const ArchiveScanEntry *eboot_entry = find_entry(view, "eboot.bin");
    if (eboot_entry == NULL || eboot_entry->kind == ARCHIVE_ENTRY_DIR)
        return INSTALL_NO_EBOOT;

    SfoInfo sfo;
    const char *missing = NULL;
    if (sfo_parse(view->sfo, view->sfo_len, &sfo, &missing) != SFO_OK)
        return INSTALL_BAD_SFO;
    if (!valid_title_id(sfo.title_id))
        return INSTALL_BAD_TITLE_ID;
    if (sfo.title[0] == '\0')
        return INSTALL_EMPTY_TITLE;
    if (view->eboot == NULL || view->eboot_len < INSTALL_EBOOT_MIN)
        return INSTALL_BAD_EBOOT;

    uint64_t authid = read_le64(view->eboot + INSTALL_AUTHID_OFFSET);

    snprintf(info->title, sizeof(info->title), "%s", sfo.title);
    snprintf(info->title_id, sizeof(info->title_id), "%s", sfo.title_id);
    snprintf(info->version, sizeof(info->version), "%s", sfo.app_ver);
    snprintf(info->category, sizeof(info->category), "%s", sfo.category);
    snprintf(info->content_id, sizeof(info->content_id), "%s",
             sfo.content_id);
    if (view->source_path != NULL)
        snprintf(info->source, sizeof(info->source), "%s", view->source_path);
    info->source_size = view->source_size;
    info->source_size_known = view->source_size_known ? 1 : 0;
    info->source_mtime = view->source_mtime;
    info->source_mtime_known = view->source_mtime_known ? 1 : 0;
    if (view->sha1 != NULL) {
        memcpy(info->sha1, view->sha1, sizeof(info->sha1));
        info->sha1_known = 1;
    }
    info->unpacked_size = unpacked_size(view, &info->unpacked_known);
    info->permission = install_permission_from_authid(authid);
    info->restart_required = ci_equal(sfo.title_id, "VFTPSHELL") ? 1 : 0;

    info->state = INSTALL_STATE_NEW;
    if (view->installed_sfo != NULL && view->installed_sfo_len > 0) {
        info->state = INSTALL_STATE_UPDATE;
        char version[SFO_VERSION_MAX];
        if (sfo_read_string(view->installed_sfo, view->installed_sfo_len,
                            "APP_VER", version, sizeof(version)) &&
            version[0] != '\0') {
            snprintf(info->installed_version,
                     sizeof(info->installed_version), "%s", version);
            info->installed_version_known = 1;
        }
    }

    return INSTALL_OK;
}

int install_space_required(const InstallInfo *info, uint64_t *out)
{
    if (info == NULL || out == NULL || !info->unpacked_known)
        return 0;
    uint64_t required = info->unpacked_size;
    if (required > UINT64_MAX - INSTALL_SPACE_HEADROOM)
        required = UINT64_MAX;
    else
        required += INSTALL_SPACE_HEADROOM;
    *out = required;
    return 1;
}

int install_space_fits(const InstallInfo *info, uint64_t free_bytes,
                       int free_known, uint64_t *required)
{
    if (required != NULL)
        *required = 0;
    if (!free_known)
        return 1;
    uint64_t needed = 0;
    if (!install_space_required(info, &needed))
        return 1;
    if (required != NULL)
        *required = needed;
    return free_bytes >= needed;
}

int install_source_matches(const InstallInfo *confirmed, uint64_t size,
                           int size_known, uint64_t mtime, int mtime_known,
                           const unsigned char *sha1, int sha1_known)
{
    if (confirmed == NULL)
        return 0;
    if (confirmed->source_size_known && size_known &&
        confirmed->source_size != size)
        return 0;
    if (confirmed->source_mtime_known && mtime_known &&
        confirmed->source_mtime != mtime)
        return 0;
    if (confirmed->sha1_known && sha1_known && sha1 != NULL &&
        memcmp(confirmed->sha1, sha1, sizeof(confirmed->sha1)) != 0)
        return 0;
    return 1;
}
