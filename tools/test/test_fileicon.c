/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>

#include "core/fileicon.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static void expect(const char *name, UiRowType type, int debris, FileIcon want)
{
    FileIcon got = file_icon_for(name, type, debris);

    if (got != want) {
        fprintf(stderr, "file_icon_for(\"%s\", %d, %d) = %d, want %d\n", name,
                (int)type, debris, (int)got, (int)want);
        s_failures++;
    }
}

static void test_categories(void)
{
    expect("notes.txt", UI_ROW_FILE, 0, FILE_ICON_TEXT);
    expect("README.md", UI_ROW_FILE, 0, FILE_ICON_TEXT);
    expect("GAME.MD", UI_ROW_FILE, 0, FILE_ICON_TEXT);
    expect("book.pdf", UI_ROW_FILE, 0, FILE_ICON_TEXT);
    expect("photo.jpg", UI_ROW_FILE, 0, FILE_ICON_IMAGE);
    expect("song.mp3", UI_ROW_FILE, 0, FILE_ICON_AUDIO);
    expect("movie.mp4", UI_ROW_FILE, 0, FILE_ICON_VIDEO);
    expect("bundle.tar.gz", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
    /* R32: the ZIP family shares the archive mark; ISO keeps its disc. */
    expect("bundle.jar", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
    expect("comic.cbz", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
    expect("book.epub", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
    expect("bundle.zipx", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
    expect("bundle.lha", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
    expect("main.c", UI_ROW_FILE, 0, FILE_ICON_CODE);
    expect("app.self", UI_ROW_FILE, 0, FILE_ICON_BINARY);
    expect("plugin.skprx", UI_ROW_FILE, 0, FILE_ICON_PLUGIN);
    expect("app.vpk", UI_ROW_FILE, 0, FILE_ICON_PACKAGE);
    expect("rom.gba", UI_ROW_FILE, 0, FILE_ICON_GAME);
    expect("game.iso", UI_ROW_FILE, 0, FILE_ICON_DISC);
    expect("app.pkg", UI_ROW_FILE, 0, FILE_ICON_PACKAGE);
    expect("setup.exe", UI_ROW_FILE, 0, FILE_ICON_EXE);
    expect("README", UI_ROW_FILE, 0, FILE_ICON_GENERIC);
    expect("README.xyz", UI_ROW_FILE, 0, FILE_ICON_UNKNOWN);
    expect("file.properties", UI_ROW_FILE, 0, FILE_ICON_UNKNOWN);
    expect("GAME.BIN", UI_ROW_FILE, 0, FILE_ICON_BINARY);
}

static void test_case_and_dots(void)
{
    expect("PHOTO.JPG", UI_ROW_FILE, 0, FILE_ICON_IMAGE);
    expect("Song.Mp3", UI_ROW_FILE, 0, FILE_ICON_AUDIO);
    expect(".bashrc", UI_ROW_FILE, 0, FILE_ICON_GENERIC);
    expect(".bashrc.txt", UI_ROW_FILE, 0, FILE_ICON_TEXT);
    expect("README.", UI_ROW_FILE, 0, FILE_ICON_GENERIC);
    expect("a.b.c", UI_ROW_FILE, 0, FILE_ICON_CODE);
    expect("a.tar.gz", UI_ROW_FILE, 0, FILE_ICON_ARCHIVE);
}

static void test_mounts(void)
{
    expect("ux0:", UI_ROW_VOLUME, 0, FILE_ICON_CARD);
    expect("imc0:", UI_ROW_VOLUME, 0, FILE_ICON_CARD);
    expect("ur0:", UI_ROW_VOLUME, 0, FILE_ICON_DRIVE);
    expect("uma0:", UI_ROW_VOLUME, 0, FILE_ICON_DRIVE);
    expect("app0:", UI_ROW_VOLUME, 0, FILE_ICON_DRIVE);
    expect("gro0:", UI_ROW_VOLUME, 0, FILE_ICON_GAME_CARD);
    expect("grw0:", UI_ROW_VOLUME, 0, FILE_ICON_GAME_CARD);
    expect("sdc0:", UI_ROW_VOLUME, 0, FILE_ICON_DRIVE);
    expect("UX0:", UI_ROW_VOLUME, 0, FILE_ICON_CARD);
}

static void test_type_precedence(void)
{
    expect("..", UI_ROW_UP, 0, FILE_ICON_UP);
    expect("folder.txt", UI_ROW_DIR, 0, FILE_ICON_FOLDER);
    expect("up.txt", UI_ROW_UP, 0, FILE_ICON_UP);
    expect("ux0:", UI_ROW_FILE, 0, FILE_ICON_GENERIC);
    expect("photo.jpg", UI_ROW_DIR, 0, FILE_ICON_FOLDER);
}

static void test_debris(void)
{
    expect("K.BIN.VFTP.OLD", UI_ROW_FILE, 1, FILE_ICON_BINARY);
    expect("K.BIN.VFTP.OLD", UI_ROW_FILE, 0, FILE_ICON_UNKNOWN);
    expect("notes.txt.vftp.old", UI_ROW_FILE, 1, FILE_ICON_TEXT);
    expect("notes.txt.vtps.old", UI_ROW_FILE, 1, FILE_ICON_TEXT);
    expect("K.BIN.VTPS.OLD", UI_ROW_FILE, 1, FILE_ICON_BINARY);
    expect("README.VFTP.OLD", UI_ROW_FILE, 1, FILE_ICON_GENERIC);
    expect("x.unk.vftp.old", UI_ROW_FILE, 1, FILE_ICON_UNKNOWN);
    expect("x.vftp.old", UI_ROW_FILE, 1, FILE_ICON_GENERIC);
    expect("a.old", UI_ROW_FILE, 1, FILE_ICON_UNKNOWN);
}

int main(void)
{
    test_categories();
    test_case_and_dots();
    test_mounts();
    test_type_precedence();
    test_debris();

    CHECK(file_icon_for(NULL, UI_ROW_FILE, 0) == FILE_ICON_UNKNOWN);

    if (s_failures != 0) {
        fprintf(stderr, "test_fileicon: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_fileicon: OK\n");
    return 0;
}
