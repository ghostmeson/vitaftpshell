/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/archive_plan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/fsop_plan.h"

static char lower(char c)
{
    if (c >= 'A' && c <= 'Z')
        return (char)(c - 'A' + 'a');
    return c;
}

static int ci_equal_n(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        if (lower(a[i]) != lower(b[i]))
            return 0;
    }
    return 1;
}

static int ends_with_ci(const char *text, const char *suffix)
{
    size_t tn = strlen(text);
    size_t sn = strlen(suffix);
    if (sn >= tn)
        return 0;
    return text[tn - sn - 1] == '.' && ci_equal_n(text + tn - sn, suffix, sn);
}

static const char *last_segment(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == ':')
            name = p + 1;
    }
    return name;
}

static int copy_last_segment(const char *path, char *out, size_t cap)
{
    const char *name = last_segment(path);
    size_t len = strlen(name);
    if (len == 0 || len >= cap)
        return 0;
    memcpy(out, name, len);
    out[len] = '\0';
    return 1;
}

/* --- stored-path screen ------------------------------------------------- */

const char *archive_path_reason(ArchivePathResult result)
{
    switch (result) {
    case ARCHIVE_PATH_OK:
        return "OK";
    case ARCHIVE_PATH_EMPTY:
        return "EMPTY PATH";
    case ARCHIVE_PATH_ABSOLUTE:
        return "ABSOLUTE PATH";
    case ARCHIVE_PATH_DRIVE:
        return "DRIVE PREFIX";
    case ARCHIVE_PATH_BACKSLASH:
        return "BACKSLASH";
    case ARCHIVE_PATH_NUL:
        return "NUL BYTE";
    case ARCHIVE_PATH_DOT:
        return "DOT SEGMENT";
    case ARCHIVE_PATH_DOTDOT:
        return "TRAVERSAL";
    case ARCHIVE_PATH_EMPTY_SEGMENT:
        return "EMPTY SEGMENT";
    case ARCHIVE_PATH_COMPONENT_TOO_LONG:
        return "COMPONENT TOO LONG";
    case ARCHIVE_PATH_TOO_LONG:
        return "PATH TOO LONG";
    case ARCHIVE_PATH_SIDECAR:
        return "RESERVED NAME";
    case ARCHIVE_PATH_DENIED:
        return "DENIED PATH";
    case ARCHIVE_PATH_ESCAPE:
        return "PATH ESCAPE";
    }
    return "INVALID PATH";
}

static ArchivePathResult from_component(PathComponentResult result)
{
    switch (result) {
    case PATH_COMPONENT_OK:
        return ARCHIVE_PATH_OK;
    case PATH_COMPONENT_EMPTY:
    case PATH_COMPONENT_SEPARATOR:
        return ARCHIVE_PATH_EMPTY_SEGMENT;
    case PATH_COMPONENT_DOT:
        return ARCHIVE_PATH_DOT;
    case PATH_COMPONENT_DOTDOT:
        return ARCHIVE_PATH_DOTDOT;
    case PATH_COMPONENT_BACKSLASH:
        return ARCHIVE_PATH_BACKSLASH;
    case PATH_COMPONENT_DRIVE:
        return ARCHIVE_PATH_DRIVE;
    case PATH_COMPONENT_SIDECAR:
        return ARCHIVE_PATH_SIDECAR;
    case PATH_COMPONENT_TOO_LONG:
        return ARCHIVE_PATH_COMPONENT_TOO_LONG;
    case PATH_COMPONENT_NUL:
        return ARCHIVE_PATH_NUL;
    }
    return ARCHIVE_PATH_EMPTY;
}

ArchivePathResult archive_path_screen(const char *stored, size_t len)
{
    if (stored == NULL || len == 0)
        return ARCHIVE_PATH_EMPTY;
    if (len >= PATH_MAX_LEN)
        return ARCHIVE_PATH_TOO_LONG;
    if (stored[0] == '/')
        return ARCHIVE_PATH_ABSOLUTE;

    /* One trailing slash is a directory marker in every archive format the
     * job reads. Any other empty component is a malformed path (R7). */
    size_t end = len;
    if (stored[end - 1] == '/')
        end--;
    if (end == 0)
        return ARCHIVE_PATH_ABSOLUTE;

    size_t pos = 0;
    while (pos < end) {
        size_t start = pos;
        while (pos < end && stored[pos] != '/')
            pos++;
        size_t segment = pos - start;
        if (segment == 0)
            return ARCHIVE_PATH_EMPTY_SEGMENT;
        ArchivePathResult component =
            from_component(path_component_check(stored + start, segment));
        if (component != ARCHIVE_PATH_OK)
            return component;
        if (pos < end)
            pos++; /* the separator belongs to the path, not the component */
    }
    return ARCHIVE_PATH_OK;
}

ArchivePathResult archive_path_target(const char *wrapper, const char *stored,
                                      size_t len, Path *out)
{
    if (wrapper == NULL || out == NULL)
        return ARCHIVE_PATH_EMPTY;

    ArchivePathResult screen = archive_path_screen(stored, len);
    if (screen != ARCHIVE_PATH_OK)
        return screen;

    Path base;
    if (path_canonicalize(wrapper, &base) != PATH_OK)
        return ARCHIVE_PATH_DENIED;

    /* The screen guarantees no NUL and no absolute name, so a bounded join is
     * safe. path_canonicalize then makes the result comparable for the
     * containment proof below. */
    char joined[PATH_MAX_LEN];
    int written = snprintf(joined, sizeof(joined), "%s/%.*s", base.text,
                           (int)len, stored);
    if (written <= 0 || (size_t)written >= sizeof(joined))
        return ARCHIVE_PATH_TOO_LONG;

    Path target;
    if (path_canonicalize(joined, &target) != PATH_OK)
        return ARCHIVE_PATH_TOO_LONG;
    if (!path_is_ancestor(base.text, target.text))
        return ARCHIVE_PATH_ESCAPE;
    if (path_check_write(target.text, 0, NULL) != PATH_OK)
        return ARCHIVE_PATH_DENIED;

    *out = target;
    return ARCHIVE_PATH_OK;
}

/* --- wrapper and stream names ------------------------------------------- */

const char *archive_stem_reason(ArchiveStemResult result)
{
    switch (result) {
    case ARCHIVE_STEM_OK:
        return "OK";
    case ARCHIVE_STEM_NO_NAME:
        return "NO ARCHIVE NAME";
    case ARCHIVE_STEM_UNSAFE:
        return "UNSAFE ARCHIVE NAME";
    case ARCHIVE_STEM_TOO_LONG:
        return "NAME TOO LONG";
    case ARCHIVE_STEM_DENIED:
        return "DENIED PATH";
    }
    return "INVALID NAME";
}

static int name_ends_with(const char *name, const char *suffix)
{
    size_t n = strlen(name);
    size_t s = strlen(suffix);
    /* `len <= suffix_len` keeps a file literally named `.zip` out of the ZIP
     * family: the dot is part of the suffix, not the whole name. */
    if (n <= s)
        return 0;
    return ci_equal_n(name + n - s, suffix, s);
}

ArchiveNameKind archive_name_classify(const char *path)
{
    if (path == NULL)
        return ARCHIVE_NAME_OTHER;
    const char *name = last_segment(path);

    static const char *const tars[] = {".tar.gz", ".tgz", ".tar.bz2",
                                       ".tar.zst"};
    static const char *const undecryptable[] = {".7z", ".rar"};
    static const char *const zips[] = {".zip",  ".zipx", ".vpk",
                                       ".jar",  ".cbz",  ".epub"};
    static const char *const streams[] = {".gz", ".bz2", ".zst"};

    /* The compound suffixes come first: `.tar.gz` also ends in `.gz`, and a
     * compressed tar is the family that cannot resynchronise after a
     * failure. */
    for (size_t i = 0; i < sizeof(tars) / sizeof(tars[0]); ++i) {
        if (name_ends_with(name, tars[i]))
            return ARCHIVE_NAME_COMPRESSED_TAR;
    }
    for (size_t i = 0;
         i < sizeof(undecryptable) / sizeof(undecryptable[0]); ++i) {
        if (name_ends_with(name, undecryptable[i]))
            return ARCHIVE_NAME_UNDECRYPTABLE;
    }
    for (size_t i = 0; i < sizeof(zips) / sizeof(zips[0]); ++i) {
        if (name_ends_with(name, zips[i]))
            return ARCHIVE_NAME_ZIP;
    }
    for (size_t i = 0; i < sizeof(streams) / sizeof(streams[0]); ++i) {
        if (name_ends_with(name, streams[i]))
            return ARCHIVE_NAME_STREAM;
    }
    return ARCHIVE_NAME_OTHER;
}

static int strip_last_extension(char *name)
{
    char *dot = strrchr(name, '.');
    if (dot == NULL || dot == name || dot[1] == '\0')
        return 0;
    *dot = '\0';
    return 1;
}

static ArchiveStemResult stem_from_name(const char *name, ArchiveStem *out)
{
    char work[PATH_NAME_MAX];
    size_t len = strlen(name);
    if (len == 0)
        return ARCHIVE_STEM_NO_NAME;
    if (len >= sizeof(work))
        return ARCHIVE_STEM_TOO_LONG;
    memcpy(work, name, len + 1);

    ArchiveContainerKind kind = ARCHIVE_CONTAINER_WRAPPER;

    if (ends_with_ci(work, "gz") || ends_with_ci(work, "bz2") ||
        ends_with_ci(work, "zst")) {
        /* A lone compression suffix is a single-file stream. The unit's
         * naming rule drops the stream suffix and the file's own extension,
         * so `notes.txt.gz` becomes `notes` and `game.tar.gz` becomes
         * `game`; the inner `.tar` is what makes it a wrapper. */
        if (!strip_last_extension(work))
            return ARCHIVE_STEM_NO_NAME;
        if (ends_with_ci(work, "tar")) {
            if (!strip_last_extension(work))
                return ARCHIVE_STEM_NO_NAME;
            kind = ARCHIVE_CONTAINER_WRAPPER;
        } else {
            (void)strip_last_extension(work);
            kind = ARCHIVE_CONTAINER_STREAM;
        }
    } else if (ends_with_ci(work, "tgz")) {
        if (!strip_last_extension(work))
            return ARCHIVE_STEM_NO_NAME;
        kind = ARCHIVE_CONTAINER_WRAPPER;
    } else {
        if (!strip_last_extension(work))
            return ARCHIVE_STEM_NO_NAME;
        kind = ARCHIVE_CONTAINER_WRAPPER;
    }

    if (work[0] == '\0')
        return ARCHIVE_STEM_NO_NAME;

    /* The stem is a whole component and must survive the same screen as an
     * archive entry: `..zip` leaves `.` and `...zip` leaves `..`, both of
     * which would otherwise climb out of the archive's folder (KTD4). */
    ArchivePathResult screen = archive_path_screen(work, strlen(work));
    if (screen == ARCHIVE_PATH_COMPONENT_TOO_LONG ||
        screen == ARCHIVE_PATH_TOO_LONG)
        return ARCHIVE_STEM_TOO_LONG;
    if (screen != ARCHIVE_PATH_OK)
        return ARCHIVE_STEM_UNSAFE;

    memcpy(out->stem, work, strlen(work) + 1);
    out->stem_len = strlen(work);
    out->kind = kind;
    return ARCHIVE_STEM_OK;
}

ArchiveStemResult archive_stem(const char *archive_path, ArchiveStem *out)
{
    if (archive_path == NULL || out == NULL)
        return ARCHIVE_STEM_NO_NAME;

    const char *name = last_segment(archive_path);
    if (name[0] == '\0')
        return ARCHIVE_STEM_NO_NAME;

    ArchiveStem stem;
    ArchiveStemResult result = stem_from_name(name, &stem);
    if (result != ARCHIVE_STEM_OK)
        return result;

    *out = stem;
    return ARCHIVE_STEM_OK;
}

ArchiveStemResult archive_destination(const char *archive_path, Path *out,
                                      ArchiveContainerKind *kind)
{
    if (archive_path == NULL || out == NULL)
        return ARCHIVE_STEM_NO_NAME;

    ArchiveStem stem;
    ArchiveStemResult result = archive_stem(archive_path, &stem);
    if (result != ARCHIVE_STEM_OK)
        return result;

    Path parent;
    if (path_parent(archive_path, &parent) != PATH_OK)
        return ARCHIVE_STEM_NO_NAME;

    Path target;
    if (path_join(parent.text, stem.stem, &target) != PATH_OK)
        return ARCHIVE_STEM_TOO_LONG;
    if (!path_is_ancestor(parent.text, target.text))
        return ARCHIVE_STEM_UNSAFE;
    if (path_check_write(target.text, 0, NULL) != PATH_OK)
        return ARCHIVE_STEM_DENIED;

    *out = target;
    if (kind != NULL)
        *kind = stem.kind;
    return ARCHIVE_STEM_OK;
}

/* --- creation names ----------------------------------------------------- */

const char *archive_create_reason(ArchiveCreateResult result)
{
    switch (result) {
    case ARCHIVE_CREATE_OK:
        return "OK";
    case ARCHIVE_CREATE_NOTHING:
        return "NOTHING SELECTED";
    case ARCHIVE_CREATE_UNSAFE:
        return "UNSAFE NAME";
    case ARCHIVE_CREATE_TOO_LONG:
        return "NAME TOO LONG";
    case ARCHIVE_CREATE_TARGET_INSIDE_SELECTION:
        return "TARGET INSIDE SELECTION";
    case ARCHIVE_CREATE_DENIED:
        return "DENIED PATH";
    }
    return "INVALID NAME";
}

/* fsop_copy_name's stem rule: the last dot after the first character. */
static void strip_file_extension(char *name)
{
    char *dot = NULL;
    for (char *p = name; *p != '\0'; ++p) {
        if (*p == '.' && p != name)
            dot = p;
    }
    if (dot != NULL)
        *dot = '\0';
}

static ArchiveCreateResult screen_creation_name(const char *name)
{
    ArchivePathResult screen = archive_path_screen(name, strlen(name));
    if (screen == ARCHIVE_PATH_COMPONENT_TOO_LONG ||
        screen == ARCHIVE_PATH_TOO_LONG)
        return ARCHIVE_CREATE_TOO_LONG;
    if (screen != ARCHIVE_PATH_OK)
        return ARCHIVE_CREATE_UNSAFE;
    return ARCHIVE_CREATE_OK;
}

static ArchiveCreateResult join_creation(const char *pane, const char *name,
                                         Path *out)
{
    if (path_join(pane, name, out) != PATH_OK)
        return ARCHIVE_CREATE_TOO_LONG;
    if (!path_is_ancestor(pane, out->text))
        return ARCHIVE_CREATE_UNSAFE;
    if (path_check_write(out->text, 0, NULL) != PATH_OK)
        return ARCHIVE_CREATE_DENIED;
    return ARCHIVE_CREATE_OK;
}

static int target_is_source(const Path *target,
                            const ArchiveSelectionItem *items, int count)
{
    for (int i = 0; i < count; ++i) {
        if (path_ci_equal(target->text, items[i].source))
            return 1;
    }
    return 0;
}

static int target_inside_selection(const Path *target,
                                   const ArchiveSelectionItem *items,
                                   int count)
{
    for (int i = 0; i < count; ++i) {
        if (items[i].is_dir && path_is_ancestor(items[i].source, target->text))
            return 1;
    }
    return 0;
}

static ArchiveCreateResult creation_build(const char *pane_folder,
                                          const ArchiveSelectionItem *items,
                                          int count, char *name, size_t cap,
                                          Path *target)
{
    if (pane_folder == NULL || items == NULL || count <= 0 || name == NULL ||
        cap == 0 || target == NULL)
        return ARCHIVE_CREATE_NOTHING;
    for (int i = 0; i < count; ++i) {
        if (items[i].source == NULL)
            return ARCHIVE_CREATE_NOTHING;
    }

    Path pane;
    if (path_canonicalize(pane_folder, &pane) != PATH_OK)
        return ARCHIVE_CREATE_UNSAFE;

    char candidate[PATH_NAME_MAX];
    if (count == 1 && path_is_volume_root(items[0].source)) {
        snprintf(candidate, sizeof(candidate), "ARCHIVE.zip");
    } else if (count == 1) {
        char base[PATH_NAME_MAX];
        if (!copy_last_segment(items[0].source, base, sizeof(base)))
            return ARCHIVE_CREATE_UNSAFE;
        if (!items[0].is_dir)
            strip_file_extension(base);
        ArchiveCreateResult base_result = screen_creation_name(base);
        if (base_result != ARCHIVE_CREATE_OK)
            return base_result;
        if (strlen(base) + 4 >= sizeof(candidate))
            return ARCHIVE_CREATE_TOO_LONG;
        snprintf(candidate, sizeof(candidate), "%s.zip", base);
    } else {
        if (path_is_volume_root(pane.text)) {
            snprintf(candidate, sizeof(candidate), "ARCHIVE.zip");
        } else {
            char base[PATH_NAME_MAX];
            if (!copy_last_segment(pane.text, base, sizeof(base)))
                return ARCHIVE_CREATE_UNSAFE;
            ArchiveCreateResult base_result = screen_creation_name(base);
            if (base_result != ARCHIVE_CREATE_OK)
                return base_result;
            if (strlen(base) + 4 >= sizeof(candidate))
                return ARCHIVE_CREATE_TOO_LONG;
            snprintf(candidate, sizeof(candidate), "%s.zip", base);
        }
    }

    ArchiveCreateResult result = screen_creation_name(candidate);
    if (result != ARCHIVE_CREATE_OK)
        return result;

    result = join_creation(pane.text, candidate, target);
    if (result != ARCHIVE_CREATE_OK)
        return result;

    if (target_is_source(target, items, count)) {
        /* The target may not overwrite a selected source. The existing
         * copy-name rule names the replacement, and the loop keeps stepping
         * when that name is itself another input (R15). */
        const ArchiveSelectionItem *collision = NULL;
        for (int i = 0; i < count; ++i) {
            if (path_ci_equal(target->text, items[i].source)) {
                collision = &items[i];
                break;
            }
        }

        int chosen = 0;
        for (int n = 0; n < 100 && collision != NULL; ++n) {
            if (!fsop_copy_name(collision->source, collision->is_dir, n,
                                candidate, sizeof(candidate)))
                return ARCHIVE_CREATE_TOO_LONG;
            result = join_creation(pane.text, candidate, target);
            if (result != ARCHIVE_CREATE_OK)
                return result;
            if (!target_is_source(target, items, count)) {
                chosen = 1;
                break;
            }
        }
        if (!chosen)
            return ARCHIVE_CREATE_TOO_LONG;
    }

    if (target_inside_selection(target, items, count))
        return ARCHIVE_CREATE_TARGET_INSIDE_SELECTION;

    size_t len = strlen(candidate);
    if (len >= cap)
        return ARCHIVE_CREATE_TOO_LONG;
    memcpy(name, candidate, len + 1);
    return ARCHIVE_CREATE_OK;
}

ArchiveCreateResult archive_creation_name(const char *pane_folder,
                                          const ArchiveSelectionItem *items,
                                          int count, char *out, size_t cap)
{
    Path target;
    return creation_build(pane_folder, items, count, out, cap, &target);
}

ArchiveCreateResult archive_creation_target(const char *pane_folder,
                                            const ArchiveSelectionItem *items,
                                            int count, Path *out)
{
    char name[PATH_NAME_MAX];
    return creation_build(pane_folder, items, count, name, sizeof(name), out);
}

/* --- scan summary ------------------------------------------------------- */

void archive_scan_summary(const ArchiveScanEntry *entries, int count,
                          ArchiveScanSummary *out)
{
    if (out == NULL)
        return;

    memset(out, 0, sizeof(*out));
    out->layout = ARCHIVE_LAYOUT_EMPTY;
    if (entries == NULL || count <= 0)
        return;

    out->entry_count = count;

    int have_root = 0;
    int same_root = 1;
    int top_file = 0;

    for (int i = 0; i < count; ++i) {
        const ArchiveScanEntry *entry = &entries[i];
        if (entry->path == NULL)
            continue;
        if (archive_path_screen(entry->path, entry->path_len) !=
            ARCHIVE_PATH_OK)
            continue;

        out->safe_count++;

        size_t end = entry->path_len;
        if (end > 0 && entry->path[end - 1] == '/')
            end--;
        size_t slash = 0;
        while (slash < end && entry->path[slash] != '/')
            slash++;
        int under_top = slash < end;

        if (entry->kind == ARCHIVE_ENTRY_FILE && !under_top)
            top_file = 1;

        if (slash > 0) {
            if (!have_root) {
                memcpy(out->root, entry->path, slash);
                out->root[slash] = '\0';
                out->root_len = slash;
                have_root = 1;
            } else if (slash != out->root_len ||
                       !ci_equal_n(out->root, entry->path, slash)) {
                same_root = 0;
            }
        }

        if (entry->kind == ARCHIVE_ENTRY_FILE) {
            if (entry->size_known) {
                if (UINT64_MAX - out->declared_bytes < entry->size)
                    out->declared_bytes = UINT64_MAX;
                else
                    out->declared_bytes += entry->size;
            } else {
                out->any_unknown = 1;
            }
        }
        if (entry->encrypted)
            out->any_encrypted = 1;
    }

    if (out->safe_count > 0 && have_root && same_root && !top_file) {
        out->layout = ARCHIVE_LAYOUT_SINGLE_ROOT;
    } else {
        out->layout = ARCHIVE_LAYOUT_FLAT;
        out->root[0] = '\0';
        out->root_len = 0;
    }
}

/* --- skip rows and report tail ------------------------------------------ */

int archive_skip_list_init(ArchiveSkipList *list, int cap)
{
    if (list == NULL)
        return 0;
    memset(list, 0, sizeof(*list));
    if (cap <= 0 || cap > ARCHIVE_SKIP_ROWS)
        cap = ARCHIVE_SKIP_ROWS;

    list->rows = malloc((size_t)cap * sizeof(*list->rows));
    if (list->rows == NULL)
        return 0;

    list->cap = cap;
    return 1;
}

void archive_skip_list_free(ArchiveSkipList *list)
{
    if (list == NULL)
        return;
    free(list->rows);
    memset(list, 0, sizeof(*list));
}

void archive_skip_list_add(ArchiveSkipList *list, const char *path,
                           const char *reason)
{
    if (list == NULL)
        return;
    list->total++;
    if (list->rows == NULL || list->count >= list->cap)
        return;

    ArchiveSkipRow *row = &list->rows[list->count++];
    snprintf(row->path, sizeof(row->path), "%s", path != NULL ? path : "");
    snprintf(row->reason, sizeof(row->reason), "%s",
             reason != NULL ? reason : "SKIPPED");
}

int archive_skip_list_more(const ArchiveSkipList *list)
{
    if (list == NULL || list->total <= list->count)
        return 0;
    return list->total - list->count;
}

int archive_skip_tail(char *out, size_t cap, int more)
{
    if (out == NULL || cap == 0)
        return 0;
    if (more <= 0) {
        out[0] = '\0';
        return 0;
    }
    int written = snprintf(out, cap, "%d MORE SKIPPED", more);
    return written > 0 && (size_t)written < cap;
}

/* --- duplicate index key ------------------------------------------------ */

int archive_collision_key(const char *path, size_t len, char *out, size_t cap)
{
    if (path == NULL || out == NULL || cap == 0)
        return 0;
    while (len > 0 && path[len - 1] == '/')
        len--;
    if (len >= cap)
        return 0;

    for (size_t i = 0; i < len; ++i)
        out[i] = lower(path[i]);
    out[len] = '\0';
    return 1;
}

int archive_collision_same(const char *a, size_t a_len, const char *b,
                           size_t b_len)
{
    if (a == NULL || b == NULL)
        return 0;
    while (a_len > 0 && a[a_len - 1] == '/')
        a_len--;
    while (b_len > 0 && b[b_len - 1] == '/')
        b_len--;
    if (a_len != b_len)
        return 0;
    return ci_equal_n(a, b, a_len);
}

/* --- duplicate index ---------------------------------------------------- */

/* FNV-1a over the folded bytes; the trailing directory slash is ignored so a
 * `docs/` header and an implied `docs` sort under one key. */
static uint32_t duplicate_hash(const char *path, size_t len)
{
    uint32_t hash = 2166136261u;
    while (len > 0 && path[len - 1] == '/')
        len--;
    for (size_t i = 0; i < len; ++i) {
        hash ^= (uint32_t)(unsigned char)lower(path[i]);
        hash *= 16777619u;
    }
    return hash;
}

static size_t duplicate_capacity(int count)
{
    size_t cap = 16;
    while (cap < (size_t)count * 2) {
        if (cap > (size_t)1 << 24)
            break;
        cap <<= 1;
    }
    return cap;
}

int archive_scan_duplicate_marks(const ArchiveScanEntry *entries, int count,
                                 unsigned char *later)
{
    if (entries == NULL || count <= 0 || later == NULL)
        return 1;

    size_t cap = duplicate_capacity(count);
    int *buckets = malloc(cap * sizeof(*buckets));
    if (buckets == NULL)
        return 0;
    for (size_t i = 0; i < cap; ++i)
        buckets[i] = -1;

    size_t mask = cap - 1;
    for (int i = 0; i < count; ++i) {
        const ArchiveScanEntry *entry = &entries[i];
        if (entry->path == NULL)
            continue;
        if (archive_path_screen(entry->path, entry->path_len) !=
            ARCHIVE_PATH_OK)
            continue;

        size_t slot = duplicate_hash(entry->path, entry->path_len) & mask;
        int found = -1;
        while (buckets[slot] >= 0) {
            int earlier = buckets[slot];
            if (archive_collision_same(entries[earlier].path,
                                       entries[earlier].path_len, entry->path,
                                       entry->path_len)) {
                found = earlier;
                break;
            }
            slot = (slot + 1) & mask;
        }
        if (found >= 0) {
            later[i] = 1;
            continue;
        }
        buckets[slot] = i;
    }

    free(buckets);
    return 1;
}

