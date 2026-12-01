/*
 * SPDX-License-Identifier: GPL-3.0-only
 */

#include "core/fileicon.h"

#include <ctype.h>
#include <string.h>

#include "core/path.h"

/*
 * The extension table (R23). Lookup is case-insensitive on the last extension.
 * Order matters where a name appears twice: `.md` is Markdown first, so the
 * game entry is unreachable, and `.bin` is binary first, so the game entry is
 * unreachable. Both collisions are deliberate and pinned by the host test.
 */
typedef struct {
    const char *ext;
    FileIcon icon;
} ExtEntry;

static const ExtEntry EXTENSIONS[] = {
    {"txt", FILE_ICON_TEXT},     {"md", FILE_ICON_TEXT},
    {"log", FILE_ICON_TEXT},     {"pdf", FILE_ICON_TEXT},
    {"doc", FILE_ICON_TEXT},     {"docx", FILE_ICON_TEXT},
    {"rtf", FILE_ICON_TEXT},     {"csv", FILE_ICON_TEXT},
    {"nfo", FILE_ICON_TEXT},

    {"png", FILE_ICON_IMAGE},    {"jpg", FILE_ICON_IMAGE},
    {"jpeg", FILE_ICON_IMAGE},   {"gif", FILE_ICON_IMAGE},
    {"bmp", FILE_ICON_IMAGE},    {"webp", FILE_ICON_IMAGE},
    {"tif", FILE_ICON_IMAGE},    {"tiff", FILE_ICON_IMAGE},
    {"heic", FILE_ICON_IMAGE},   {"avif", FILE_ICON_IMAGE},

    {"mp3", FILE_ICON_AUDIO},    {"wav", FILE_ICON_AUDIO},
    {"ogg", FILE_ICON_AUDIO},    {"flac", FILE_ICON_AUDIO},
    {"m4a", FILE_ICON_AUDIO},    {"aac", FILE_ICON_AUDIO},
    {"at3", FILE_ICON_AUDIO},    {"opus", FILE_ICON_AUDIO},
    {"mid", FILE_ICON_AUDIO},    {"at9", FILE_ICON_AUDIO},
    {"vag", FILE_ICON_AUDIO},    {"oma", FILE_ICON_AUDIO},

    {"mp4", FILE_ICON_VIDEO},    {"mkv", FILE_ICON_VIDEO},
    {"avi", FILE_ICON_VIDEO},    {"mov", FILE_ICON_VIDEO},
    {"webm", FILE_ICON_VIDEO},   {"m2ts", FILE_ICON_VIDEO},
    {"mpg", FILE_ICON_VIDEO},    {"wmv", FILE_ICON_VIDEO},
    {"pmf", FILE_ICON_VIDEO},

    {"zip", FILE_ICON_ARCHIVE},  {"7z", FILE_ICON_ARCHIVE},
    {"rar", FILE_ICON_ARCHIVE},  {"tar", FILE_ICON_ARCHIVE},
    {"gz", FILE_ICON_ARCHIVE},   {"tgz", FILE_ICON_ARCHIVE},
    {"bz2", FILE_ICON_ARCHIVE},  {"xz", FILE_ICON_ARCHIVE},
    {"zst", FILE_ICON_ARCHIVE},  {"lz", FILE_ICON_ARCHIVE},
    {"cab", FILE_ICON_ARCHIVE},

    {"c", FILE_ICON_CODE},       {"h", FILE_ICON_CODE},
    {"cpp", FILE_ICON_CODE},     {"py", FILE_ICON_CODE},
    {"js", FILE_ICON_CODE},      {"ts", FILE_ICON_CODE},
    {"json", FILE_ICON_CODE},    {"xml", FILE_ICON_CODE},
    {"html", FILE_ICON_CODE},    {"css", FILE_ICON_CODE},
    {"sh", FILE_ICON_CODE},      {"lua", FILE_ICON_CODE},

    {"bin", FILE_ICON_BINARY},   {"elf", FILE_ICON_BINARY},
    {"self", FILE_ICON_BINARY},  {"velf", FILE_ICON_BINARY},
    {"sfo", FILE_ICON_BINARY},

    {"skprx", FILE_ICON_PLUGIN}, {"suprx", FILE_ICON_PLUGIN},
    {"prx", FILE_ICON_PLUGIN},

    {"vpk", FILE_ICON_PACKAGE},  {"pkg", FILE_ICON_PACKAGE},

    {"gba", FILE_ICON_GAME},     {"gb", FILE_ICON_GAME},
    {"gbc", FILE_ICON_GAME},     {"nes", FILE_ICON_GAME},
    {"sfc", FILE_ICON_GAME},     {"smc", FILE_ICON_GAME},
    {"nds", FILE_ICON_GAME},     {"n64", FILE_ICON_GAME},
    {"z64", FILE_ICON_GAME},     {"md", FILE_ICON_GAME},
    {"gen", FILE_ICON_GAME},     {"sms", FILE_ICON_GAME},
    {"gg", FILE_ICON_GAME},      {"pce", FILE_ICON_GAME},
    {"ws", FILE_ICON_GAME},      {"ngp", FILE_ICON_GAME},
    {"3ds", FILE_ICON_GAME},     {"cia", FILE_ICON_GAME},
    {"pbp", FILE_ICON_GAME},     {"wbfs", FILE_ICON_GAME},
    {"wad", FILE_ICON_GAME},     {"gcm", FILE_ICON_GAME},

    {"iso", FILE_ICON_DISC},     {"cso", FILE_ICON_DISC},
    {"img", FILE_ICON_DISC},     {"mdf", FILE_ICON_DISC},
    {"nrg", FILE_ICON_DISC},     {"dmg", FILE_ICON_DISC},
    {"cue", FILE_ICON_DISC},     {"chd", FILE_ICON_DISC},
    {"gdi", FILE_ICON_DISC},     {"cdi", FILE_ICON_DISC},

    {"exe", FILE_ICON_EXE},      {"msi", FILE_ICON_EXE},
    {"bat", FILE_ICON_EXE},      {"cmd", FILE_ICON_EXE},
    {"com", FILE_ICON_EXE},
};

static const struct {
    const char *name;
    FileIcon icon;
} MOUNTS[] = {
    {"ux0:", FILE_ICON_CARD},   {"imc0:", FILE_ICON_CARD},
    {"ur0:", FILE_ICON_DRIVE},  {"uma0:", FILE_ICON_DRIVE},
    {"app0:", FILE_ICON_DRIVE}, {"gro0:", FILE_ICON_GAME_CARD},
    {"grw0:", FILE_ICON_GAME_CARD},
};

static int ci_equal(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static int ends_with_ci(const char *s, const char *suffix)
{
    size_t len = strlen(s);
    size_t tail = strlen(suffix);

    if (tail > len)
        return 0;

    for (size_t i = 0; i < tail; ++i) {
        if (tolower((unsigned char)s[len - tail + i]) !=
            tolower((unsigned char)suffix[i]))
            return 0;
    }
    return 1;
}

static FileIcon mount_icon(const char *name)
{
    for (size_t i = 0; i < sizeof(MOUNTS) / sizeof(MOUNTS[0]); ++i) {
        if (ci_equal(name, MOUNTS[i].name))
            return MOUNTS[i].icon;
    }
    /* R23: any other mount is a drive. */
    return FILE_ICON_DRIVE;
}

/*
 * The last extension, lowercased. A dotfile with no other dot, a trailing dot,
 * and a name with no dot all have no extension (R23).
 */
static int extension_of(const char *name, char *out, size_t cap)
{
    const char *dot = strrchr(name, '.');

    if (dot == NULL || dot == name || dot[1] == '\0')
        return 0;

    const char *ext = dot + 1;
    size_t len = strlen(ext);
    if (len >= cap)
        return 0;

    for (size_t i = 0; i < len; ++i)
        out[i] = (char)tolower((unsigned char)ext[i]);
    out[len] = '\0';
    return 1;
}

FileIcon file_icon_for(const char *name, UiRowType type, int debris)
{
    if (name == NULL)
        return FILE_ICON_UNKNOWN;

    switch (type) {
    case UI_ROW_UP:
        return FILE_ICON_UP;
    case UI_ROW_DIR:
        return FILE_ICON_FOLDER;
    case UI_ROW_VOLUME:
        return mount_icon(name);
    case UI_ROW_FILE:
        break;
    }

    if (debris) {
        static const char SUFFIX[] = ".vftp.old";
        size_t suffix = sizeof(SUFFIX) - 1;
        size_t len = strlen(name);

        if (len > suffix && ends_with_ci(name, SUFFIX)) {
            char base[PATH_NAME_MAX];

            if (len - suffix >= sizeof(base))
                return FILE_ICON_UNKNOWN;
            memcpy(base, name, len - suffix);
            base[len - suffix] = '\0';
            return file_icon_for(base, type, 0);
        }
    }

    char ext[8];
    if (!extension_of(name, ext, sizeof(ext)))
        return FILE_ICON_GENERIC;

    for (size_t i = 0; i < sizeof(EXTENSIONS) / sizeof(EXTENSIONS[0]); ++i) {
        if (strcmp(EXTENSIONS[i].ext, ext) == 0)
            return EXTENSIONS[i].icon;
    }

    return FILE_ICON_UNKNOWN;
}
