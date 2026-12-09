/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/editplan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EDITPLAN_STREAM_BUF (64u * 1024u)
#define EDITPLAN_NAME_BUDGET 64u
#define EDITPLAN_SWEEP_BATCH 16


int editplan_backup_required(const char *path)
{
    Path canonical;
    Volume volume;

    if (path == NULL || path_canonicalize(path, &canonical) != PATH_OK)
        return 0;
    if (path_is_sidecar(canonical.text))
        return 0;
    if (path_is_ancestor(PATH_EDITOR_DIR, canonical.text))
        return 0;
    if (!path_volume(canonical.text, &volume) || path_volume_is_read_only(volume))
        return 0;
    if (volume == VOLUME_UR0)
        return 1;
    return path_is_ancestor("ur0:tai", canonical.text) ||
           path_is_ancestor("ux0:tai", canonical.text);
}

EditPlanResult editplan_backup_name(char *out, size_t cap, const char *path)
{
    Path canonical;
    const char *leaf;
    size_t leaf_len;

    if (out == NULL || cap == 0 || path == NULL)
        return EDITPLAN_ERR_INVALID;
    if (path_canonicalize(path, &canonical) != PATH_OK)
        return EDITPLAN_ERR_INVALID;

    leaf = path_leaf(canonical.text);
    leaf_len = strlen(leaf);
    if (leaf_len == 0)
        return EDITPLAN_ERR_INVALID;
    if (leaf_len + strlen(PATH_SUFFIX_BKP) >= PATH_NAME_MAX)
        return EDITPLAN_ERR_NAME_TOO_LONG;
    if (!path_sidecar_path(out, cap, canonical.text, PATH_SUFFIX_BKP))
        return EDITPLAN_ERR_NAME_TOO_LONG;
    return EDITPLAN_OK;
}

static int component_char_ok(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_';
}

static int append_component(char *out, size_t *len, size_t cap,
                            unsigned char c)
{
    static const char hex[] = "0123456789ABCDEF";
    if (component_char_ok(c)) {
        if (*len + 1 >= cap)
            return 0;
        out[(*len)++] = (char)c;
        return 1;
    }
    if (*len + 3 >= cap)
        return 0;
    out[(*len)++] = '%';
    out[(*len)++] = hex[c >> 4];
    out[(*len)++] = hex[c & 0x0Fu];
    return 1;
}

static uint64_t fnv1a64(const char *data, size_t len)
{
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < len; i++) {
        hash ^= (uint64_t)(unsigned char)data[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

EditPlanResult editplan_remote_component(char *out, size_t cap,
                                         const char *host, const char *path,
                                         unsigned counter)
{
    char base[PATH_NAME_MAX];
    size_t base_len = 0;
    size_t limit;
    size_t base_cap;
    size_t host_len;
    size_t path_len;
    uint64_t hash;
    int n;

    if (out == NULL || cap == 0 || host == NULL || path == NULL)
        return EDITPLAN_ERR_INVALID;

    limit = cap < PATH_NAME_MAX ? cap : PATH_NAME_MAX;
    if (limit <= EDITPLAN_NAME_BUDGET)
        return EDITPLAN_ERR_NAME_TOO_LONG;
    base_cap = limit - EDITPLAN_NAME_BUDGET;

    host_len = strlen(host);
    path_len = strlen(path);

    for (size_t i = 0; i < host_len; i++) {
        if (!append_component(base, &base_len, base_cap,
                              (unsigned char)host[i]))
            break;
    }
    if (base_len > 0 && base_len < base_cap)
        base[base_len++] = '_';
    for (size_t i = 0; i < path_len; i++) {
        if (!append_component(base, &base_len, base_cap,
                              (unsigned char)path[i]))
            break;
    }
    if (base_len == 0) {
        memcpy(base, "file", 4);
        base_len = 4;
    }
    base[base_len] = '\0';

    hash = fnv1a64(host, host_len);
    hash ^= 0xFFu;
    hash *= 1099511628211ull;
    for (size_t i = 0; i < path_len; i++) {
        hash ^= (uint64_t)(unsigned char)path[i];
        hash *= 1099511628211ull;
    }

    if (counter == 0)
        n = snprintf(out, limit, "%.*s-%016llx-%zu", (int)base_len, base,
                     (unsigned long long)hash, host_len + 1u + path_len);
    else
        n = snprintf(out, limit, "%.*s-%016llx-%zu-%u", (int)base_len, base,
                     (unsigned long long)hash, host_len + 1u + path_len,
                     counter);
    if (n <= 0 || (size_t)n >= limit)
        return EDITPLAN_ERR_NAME_TOO_LONG;
    return EDITPLAN_OK;
}

EditPlanResult editplan_remote_backup_path(FsPort *fs, const char *host,
                                           const char *path, Path *out)
{
    if (fs == NULL || out == NULL || host == NULL || path == NULL)
        return EDITPLAN_ERR_INVALID;

    for (unsigned counter = 0; counter < EDITPLAN_REMOTE_NAME_TRIES;
         counter++) {
        char component[PATH_NAME_MAX];
        Path candidate;
        FsEntry entry;
        EditPlanResult r = editplan_remote_component(
            component, sizeof(component), host, path, counter);
        int n;

        if (r != EDITPLAN_OK)
            return r;
        n = snprintf(candidate.text, sizeof(candidate.text), "%s/%s",
                     PATH_EDITOR_BACKUP_DIR, component);
        if (n <= 0 || (size_t)n >= sizeof(candidate.text))
            return EDITPLAN_ERR_NAME_TOO_LONG;
        {
            FsResult stat = fs->stat(fs->ctx, candidate.text, &entry);
            if (stat == FS_NOT_FOUND) {
                *out = candidate;
                return EDITPLAN_OK;
            }
            if (stat != FS_OK)
                return EDITPLAN_ERR_IO;
        }
    }
    return EDITPLAN_ERR_COLLISION;
}

EditPlanResult editplan_remote_temp_name(char *out, size_t cap,
                                         const char *remote_path,
                                         unsigned counter)
{
    const char *leaf;
    char suffix[32];
    int n;

    if (out == NULL || cap == 0 || remote_path == NULL)
        return EDITPLAN_ERR_INVALID;
    leaf = path_leaf(remote_path);
    if (leaf[0] == '\0')
        return EDITPLAN_ERR_INVALID;

    if (counter == 0)
        n = snprintf(suffix, sizeof(suffix), "%s", EDITPLAN_REMOTE_PART);
    else
        n = snprintf(suffix, sizeof(suffix), "%s-%u", EDITPLAN_REMOTE_PART,
                     counter);
    if (n <= 0 || (size_t)n >= sizeof(suffix))
        return EDITPLAN_ERR_INVALID;
    if (strlen(leaf) + (size_t)n >= PATH_NAME_MAX)
        return EDITPLAN_ERR_NAME_TOO_LONG;
    if (strlen(leaf) + (size_t)n >= cap)
        return EDITPLAN_ERR_NAME_TOO_LONG;

    snprintf(out, cap, "%s%s", leaf, suffix);
    return EDITPLAN_OK;
}

int editplan_remote_temp_is(const char *name)
{
    size_t len;
    size_t part = strlen(EDITPLAN_REMOTE_PART);
    const char *p;

    if (name == NULL)
        return 0;
    len = strlen(name);
    if (len < part)
        return 0;
    if (strcmp(name + len - part, EDITPLAN_REMOTE_PART) == 0)
        return 1;
    p = strstr(name, EDITPLAN_REMOTE_PART "-");
    if (p == NULL)
        return 0;
    p += part + 1;
    if (*p == '\0')
        return 0;
    for (; *p != '\0'; p++) {
        if (*p < '0' || *p > '9')
            return 0;
    }
    return 1;
}

FsResult editplan_ensure_dirs(FsPort *fs)
{
    static const char *const dirs[] = {
        PATH_EDITOR_DIR,
        PATH_EDITOR_BACKUP_DIR,
        PATH_EDITOR_SPOOL_DIR,
    };

    if (fs == NULL)
        return FS_INVALID;
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        FsResult r = fs->mkdir(fs->ctx, dirs[i]);
        if (r != FS_OK && r != FS_EXISTS)
            return r;
    }
    return FS_OK;
}

FsResult editplan_save_local(FsPort *fs, const char *target,
                             EditPlanNextFn next, void *ctx,
                             FtpCommitStep *step)
{
    char *buffer;
    FtpTempWrite temp;
    FsResult r;

    if (fs == NULL || target == NULL || next == NULL)
        return FS_INVALID;

    buffer = malloc(EDITPLAN_STREAM_BUF);
    if (buffer == NULL)
        return FS_NO_SPACE;

    r = ftp_temp_open(fs, target, &temp);
    if (r != FS_OK) {
        free(buffer);
        return r;
    }

    for (;;) {
        size_t len = 0;
        int more = next(ctx, buffer, EDITPLAN_STREAM_BUF, &len);
        if (more < 0) {
            r = FS_IO;
            break;
        }
        if (more == 0 || len == 0)
            break;

        size_t offset = 0;
        while (offset < len) {
            size_t written = 0;
            r = fs->write(fs->ctx, temp.file, buffer + offset, len - offset,
                          &written);
            if (r != FS_OK || written == 0) {
                if (r == FS_OK)
                    r = FS_IO;
                goto abort;
            }
            offset += written;
        }
    }

    if (r == FS_OK)
        r = ftp_temp_finish(fs, &temp, step);
    else
abort:
        ftp_temp_abort(fs, &temp);

    free(buffer);
    return r;
}

typedef struct {
    const unsigned char *data;
    size_t len;
    size_t offset;
} BackupCtx;

static int backup_next(void *ctx, char *out, size_t cap, size_t *len)
{
    BackupCtx *b = ctx;
    size_t take;

    if (b->offset >= b->len) {
        *len = 0;
        return 0;
    }
    take = b->len - b->offset;
    if (take > cap)
        take = cap;
    memcpy(out, b->data + b->offset, take);
    b->offset += take;
    *len = take;
    return 1;
}

typedef struct {
    FsPort *fs;
    FsFile *file;
} CopyCtx;

static int copy_next(void *ctx, char *out, size_t cap, size_t *len)
{
    CopyCtx *c = ctx;
    FsResult r = c->fs->read(c->fs->ctx, c->file, out, cap, len);
    if (r == FS_END) {
        *len = 0;
        return 0;
    }
    if (r != FS_OK) {
        *len = 0;
        return -1;
    }
    return 1;
}

FsResult editplan_write_file(FsPort *fs, const char *target, const void *data,
                             size_t len)
{
    BackupCtx ctx;
    if (fs == NULL || target == NULL || (len > 0 && data == NULL))
        return FS_INVALID;
    ctx.data = data;
    ctx.len = len;
    ctx.offset = 0;
    return editplan_save_local(fs, target, backup_next, &ctx, NULL);
}

FsResult editplan_write_backup(FsPort *fs, const char *target,
                               const void *data, size_t len, int *skipped)
{
    char backup[PATH_MAX_LEN];
    FsEntry entry;
    FsResult r;
    EditPlanResult name;

    if (skipped != NULL)
        *skipped = 0;
    if (fs == NULL || target == NULL || (len > 0 && data == NULL))
        return FS_INVALID;

    if (!editplan_backup_required(target)) {
        if (skipped != NULL)
            *skipped = 1;
        return FS_OK;
    }

    r = fs->stat(fs->ctx, target, &entry);
    if (r == FS_NOT_FOUND) {
        if (skipped != NULL)
            *skipped = 1;
        return FS_OK;
    }
    if (r != FS_OK)
        return r;

    name = editplan_backup_name(backup, sizeof(backup), target);
    if (name != EDITPLAN_OK)
        return FS_INVALID;

    /* The stream writes the already-serialized checkpoint; the small
     * callback keeps the one FtpTempWrite path for backups and saves. */
    BackupCtx ctx;
    ctx.data = data;
    ctx.len = len;
    ctx.offset = 0;

    return editplan_save_local(fs, backup, backup_next, &ctx, NULL);
}

FsResult editplan_copy_file(FsPort *fs, const char *source,
                            const char *target)
{
    CopyCtx ctx;
    FsResult r;
    FsResult close_result;

    if (fs == NULL || source == NULL || target == NULL)
        return FS_INVALID;

    memset(&ctx, 0, sizeof(ctx));
    ctx.fs = fs;
    r = fs->open(fs->ctx, source, FS_OPEN_READ, &ctx.file);
    if (r != FS_OK)
        return r;

    r = editplan_save_local(fs, target, copy_next, &ctx, NULL);

    close_result = fs->close(fs->ctx, ctx.file);
    if (r == FS_OK)
        r = close_result;
    return r;
}

static int spool_name_is(const char *name, const char *keep)
{
    if (keep == NULL)
        return 0;
    char full[PATH_MAX_LEN];
    int n = snprintf(full, sizeof(full), "%s/%s", PATH_EDITOR_SPOOL_DIR, name);
    return n > 0 && (size_t)n < sizeof(full) && path_ci_equal(full, keep);
}

FsResult editplan_sweep_spool(FsPort *fs, const char *keep)
{
    FsDir *dir = NULL;
    FsResult r;

    if (fs == NULL)
        return FS_INVALID;
    r = fs->list_open(fs->ctx, PATH_EDITOR_SPOOL_DIR, &dir);
    if (r == FS_NOT_FOUND)
        return FS_OK;
    if (r != FS_OK)
        return r;

    char names[EDITPLAN_SWEEP_BATCH][PATH_NAME_MAX];
    int count = 0;
    for (;;) {
        FsEntry entry;
        r = fs->list_next(fs->ctx, dir, &entry);
        if (r == FS_END)
            break;
        if (r != FS_OK) {
            fs->list_close(fs->ctx, dir);
            return r;
        }
        if (entry.type != FS_ENTRY_FILE || spool_name_is(entry.name, keep))
            continue;
        if (count < EDITPLAN_SWEEP_BATCH)
            snprintf(names[count++], sizeof(names[0]), "%s", entry.name);
    }
    fs->list_close(fs->ctx, dir);

    for (int i = 0; i < count; ++i) {
        char full[PATH_MAX_LEN];
        int n = snprintf(full, sizeof(full), "%s/%s", PATH_EDITOR_SPOOL_DIR,
                         names[i]);
        if (n <= 0 || (size_t)n >= sizeof(full))
            continue;
        FsResult removed = fs->remove(fs->ctx, full);
        if (removed != FS_OK && removed != FS_NOT_FOUND)
            return removed;
    }
    return FS_OK;
}

typedef struct {
    char name[FS_NAME_MAX];
    uint64_t size;
    uint32_t mtime;
    int mtime_known;
} BackupEntry;

static int backup_before(const BackupEntry *a, const BackupEntry *b)
{
    if (a->mtime_known != b->mtime_known)
        return !a->mtime_known;
    if (a->mtime_known && a->mtime != b->mtime)
        return a->mtime < b->mtime;
    return strcmp(a->name, b->name) < 0;
}

FsResult editplan_sweep_backups(FsPort *fs, const char *keep)
{
    BackupEntry entries[EDITPLAN_BACKUP_SCAN_MAX];
    int count = 0;
    uint64_t total = 0;
    FsDir *dir = NULL;
    FsResult r;

    if (fs == NULL)
        return FS_INVALID;
    r = fs->list_open(fs->ctx, PATH_EDITOR_BACKUP_DIR, &dir);
    if (r == FS_NOT_FOUND)
        return FS_OK;
    if (r != FS_OK)
        return r;

    for (;;) {
        FsEntry entry;
        r = fs->list_next(fs->ctx, dir, &entry);
        if (r == FS_END)
            break;
        if (r != FS_OK) {
            fs->list_close(fs->ctx, dir);
            return r;
        }
        if (entry.type != FS_ENTRY_FILE)
            continue;
        total += entry.size_known ? entry.size : 0;
        if (count < EDITPLAN_BACKUP_SCAN_MAX) {
            snprintf(entries[count].name, sizeof(entries[count].name), "%s",
                     entry.name);
            entries[count].size = entry.size_known ? entry.size : 0;
            entries[count].mtime = entry.mtime;
            entries[count].mtime_known = entry.mtime_known;
            count++;
        }
    }
    fs->list_close(fs->ctx, dir);

    for (int i = 1; i < count; i++) {
        BackupEntry key = entries[i];
        int j = i - 1;
        while (j >= 0 && backup_before(&key, &entries[j])) {
            entries[j + 1] = entries[j];
            j--;
        }
        entries[j + 1] = key;
    }

    for (int i = 0; i < count && total > EDITPLAN_BACKUP_TOTAL_MAX; i++) {
        char full[PATH_MAX_LEN];
        int n = snprintf(full, sizeof(full), "%s/%s", PATH_EDITOR_BACKUP_DIR,
                         entries[i].name);
        if (n <= 0 || (size_t)n >= sizeof(full))
            continue;
        if (keep != NULL && path_ci_equal(full, keep))
            continue;
        r = fs->remove(fs->ctx, full);
        if (r != FS_OK && r != FS_NOT_FOUND)
            return r;
        if (total >= entries[i].size)
            total -= entries[i].size;
        else
            total = 0;
    }
    return FS_OK;
}

EditPlanStale editplan_stale(const EditPlanFacts *captured,
                             const EditPlanFacts *current)
{
    int compare_size;
    int compare_mtime;

    if (captured == NULL || current == NULL)
        return EDITPLAN_STALE_UNKNOWN;

    compare_size = captured->size_known && current->size_known;
    compare_mtime = captured->mtime_known && current->mtime_known;
    if (!compare_size && !compare_mtime)
        return EDITPLAN_STALE_UNKNOWN;

    if (compare_size && captured->size != current->size)
        return EDITPLAN_STALE_CHANGED;
    if (compare_mtime && captured->mtime != current->mtime)
        return EDITPLAN_STALE_CHANGED;
    return EDITPLAN_STALE_SAME;
}

void editplan_claims_init(EditPlanClaims *claims)
{
    if (claims != NULL)
        memset(claims, 0, sizeof(*claims));
}

static int claim_matches(const EditPlanClaim *claim, const Site *site,
                         const char *path)
{
    if (!claim->used || site == NULL || path == NULL)
        return 0;
    return path_ci_equal(claim->host, site->host) && claim->port == site->port &&
           strcmp(claim->username, site->username) == 0 &&
           strcmp(claim->path, path) == 0;
}

int editplan_remote_claim(EditPlanClaims *claims, const Site *site,
                          const char *path)
{
    if (claims == NULL || site == NULL || path == NULL)
        return 0;
    for (int i = 0; i < EDITPLAN_REMOTE_CLAIMS; i++) {
        if (claim_matches(&claims->items[i], site, path))
            return 1;
    }
    for (int i = 0; i < EDITPLAN_REMOTE_CLAIMS; i++) {
        if (claims->items[i].used)
            continue;
        snprintf(claims->items[i].host, sizeof(claims->items[i].host), "%s",
                 site->host);
        claims->items[i].port = site->port;
        snprintf(claims->items[i].username, sizeof(claims->items[i].username),
                 "%s", site->username);
        snprintf(claims->items[i].path, sizeof(claims->items[i].path), "%s",
                 path);
        claims->items[i].used = 1;
        return 1;
    }
    return 0;
}

void editplan_remote_release(EditPlanClaims *claims, const Site *site,
                             const char *path)
{
    if (claims == NULL)
        return;
    for (int i = 0; i < EDITPLAN_REMOTE_CLAIMS; i++) {
        if (claim_matches(&claims->items[i], site, path))
            memset(&claims->items[i], 0, sizeof(claims->items[i]));
    }
}

int editplan_remote_held(const EditPlanClaims *claims, const Site *site,
                         const char *path)
{
    if (claims == NULL)
        return 0;
    for (int i = 0; i < EDITPLAN_REMOTE_CLAIMS; i++) {
        if (claim_matches(&claims->items[i], site, path))
            return 1;
    }
    return 0;
}

const char *editplan_result_reason(EditPlanResult result)
{
    switch (result) {
    case EDITPLAN_OK:
        return "";
    case EDITPLAN_ERR_NAME_TOO_LONG:
        return "NAME TOO LONG";
    case EDITPLAN_ERR_COLLISION:
        return "NAME UNAVAILABLE";
    case EDITPLAN_ERR_NO_MEMORY:
        return "NO MEMORY";
    case EDITPLAN_ERR_IO:
        return "I/O ERROR";
    case EDITPLAN_ERR_INVALID:
    default:
        return "INVALID PATH";
    }
}
