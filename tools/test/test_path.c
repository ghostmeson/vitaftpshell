/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/path.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static void check_canonical(const char *input, const char *expected)
{
    Path p;
    CHECK(path_canonicalize(input, &p) == PATH_OK);
    if (strcmp(p.text, expected) != 0) {
        fprintf(stderr, "canonical %s -> %s, expected %s\n", input, p.text,
                expected);
        s_failures++;
    }
}

static void test_canonical(void)
{
    check_canonical("ux0:data", "ux0:data");
    check_canonical("UX0:/DATA", "ux0:DATA");
    check_canonical("ux0:data/../tai", "ux0:tai");
    check_canonical("ux0:data/../../tai", "ux0:tai");
    check_canonical("ux0:..", "ux0:");
    check_canonical("ux0:data/..", "ux0:");
    check_canonical("ux0:a/b/../../c", "ux0:c");
    check_canonical("//UR0://TAI//CONFIG.TXT", "ur0:TAI/CONFIG.TXT");
    check_canonical("ux0:data/", "ux0:data");

    Path p;
    CHECK(path_canonicalize("data/x", &p) == PATH_INVALID);
    CHECK(path_canonicalize("", &p) == PATH_INVALID);
    CHECK(path_canonicalize("ux1:data", &p) == PATH_INVALID);
    CHECK(path_canonicalize("ur0:tai\\boot_config.txt", &p) == PATH_INVALID);
}

static void test_parent_join(void)
{
    Path p;
    CHECK(path_parent("ux0:data/file", &p) == PATH_OK);
    CHECK(strcmp(p.text, "ux0:data") == 0);
    CHECK(path_parent("ux0:data", &p) == PATH_OK);
    CHECK(strcmp(p.text, "ux0:") == 0);
    CHECK(path_parent("ux0:", &p) == PATH_OK);
    CHECK(strcmp(p.text, "ux0:") == 0);

    CHECK(path_join("ux0:data", "file", &p) == PATH_OK);
    CHECK(strcmp(p.text, "ux0:data/file") == 0);
    CHECK(path_join("ux0:data", "dir/../file", &p) == PATH_OK);
    CHECK(strcmp(p.text, "ux0:data/file") == 0);
}

static void test_volume(void)
{
    CHECK(path_is_volume_root("ux0:"));
    CHECK(path_is_volume_root("UR0:/"));
    CHECK(path_is_volume_root("uma0:"));
    CHECK(path_is_volume_root("imc0:"));
    CHECK(path_is_volume_root("gro0:"));
    CHECK(path_is_volume_root("grw0:"));
    CHECK(path_is_volume_root("app0:"));
    CHECK(!path_is_volume_root("ux0:data"));

    Volume v;
    CHECK(path_volume("ux0:data", &v) && v == VOLUME_UX0);
    CHECK(path_volume("UR0:data", &v) && v == VOLUME_UR0);
    CHECK(path_volume("uma0:data", &v) && v == VOLUME_UMA0);
    CHECK(path_volume("imc0:data", &v) && v == VOLUME_IMC0);
    CHECK(path_volume("gro0:save", &v) && v == VOLUME_GRO0);
    CHECK(path_volume("grw0:patch", &v) && v == VOLUME_GRW0);
    CHECK(path_volume("app0:eboot.bin", &v) && v == VOLUME_APP0);
    CHECK(path_volume("os0:", &v) && v == VOLUME_OS0);
    CHECK(path_volume("vs0:", &v) && v == VOLUME_VS0);
    CHECK(path_volume("sa0:data", &v) && v == VOLUME_SA0);
    CHECK(path_volume("pd0:", &v) && v == VOLUME_PD0);
    CHECK(path_volume("vd0:", &v) && v == VOLUME_VD0);
    CHECK(path_volume("tm0:", &v) && v == VOLUME_TM0);
    CHECK(path_volume("ud0:", &v) && v == VOLUME_UD0);
    CHECK(path_volume("sd0:", &v) && v == VOLUME_SD0);
    CHECK(path_volume("xmc0:data", &v) && v == VOLUME_XMC0);
    CHECK(path_volume("host0:", &v) && v == VOLUME_HOST0);
    CHECK(!path_volume("savedata0:", &v));
    CHECK(!path_volume("nope:data", &v));
    CHECK(!path_volume("savedata0:x", &v));

    CHECK(path_volume_is_server_exposed(VOLUME_UX0));
    CHECK(path_volume_is_server_exposed(VOLUME_UR0));
    CHECK(path_volume_is_server_exposed(VOLUME_UMA0));
    CHECK(!path_volume_is_server_exposed(VOLUME_IMC0));
    CHECK(!path_volume_is_server_exposed(VOLUME_APP0));
    CHECK(!path_volume_is_server_exposed(VOLUME_OS0));
    CHECK(!path_volume_is_server_exposed(VOLUME_VS0));
    CHECK(!path_volume_is_server_exposed(VOLUME_SA0));
    CHECK(!path_volume_is_server_exposed(VOLUME_SD0));
    CHECK(!path_volume_is_server_exposed(VOLUME_XMC0));
    CHECK(!path_volume_is_server_exposed(VOLUME_HOST0));
    CHECK(path_volume_is_read_only(VOLUME_APP0));
    CHECK(path_volume_is_read_only(VOLUME_GRO0));
    CHECK(!path_volume_is_read_only(VOLUME_IMC0));
    CHECK(path_volume_is_read_only(VOLUME_OS0));
    CHECK(path_volume_is_read_only(VOLUME_VS0));
    CHECK(path_volume_is_read_only(VOLUME_SA0));
    CHECK(path_volume_is_read_only(VOLUME_PD0));
    CHECK(path_volume_is_read_only(VOLUME_VD0));
    CHECK(path_volume_is_read_only(VOLUME_TM0));
    CHECK(path_volume_is_read_only(VOLUME_UD0));
    CHECK(path_volume_is_read_only(VOLUME_SD0));
    CHECK(path_volume_is_read_only(VOLUME_HOST0));
    CHECK(!path_volume_is_read_only(VOLUME_XMC0));
    CHECK(!path_volume_is_read_only(VOLUME_UX0));
    CHECK(!path_volume_is_read_only(VOLUME_UR0));
    CHECK(!path_volume_is_read_only(VOLUME_UMA0));
    CHECK(!path_volume_is_read_only(VOLUME_GRW0));
}

static void test_safety(void)
{
    CHECK(path_name_is_safe("file.txt"));
    CHECK(path_name_is_safe("name with spaces"));
    CHECK(!path_name_is_safe(""));
    CHECK(!path_name_is_safe("."));
    CHECK(!path_name_is_safe(".."));
    CHECK(!path_name_is_safe("a/b"));
    CHECK(!path_name_is_safe("a\\b"));
    CHECK(!path_name_is_safe("a:b"));
}

static void test_component_check(void)
{
    CHECK(path_component_check("file.txt", strlen("file.txt")) ==
          PATH_COMPONENT_OK);
    CHECK(path_component_check(".hidden", strlen(".hidden")) ==
          PATH_COMPONENT_OK);
    CHECK(path_component_check("", 0) == PATH_COMPONENT_EMPTY);
    CHECK(path_component_check(NULL, 0) == PATH_COMPONENT_EMPTY);
    CHECK(path_component_check(".", 1) == PATH_COMPONENT_DOT);
    CHECK(path_component_check("..", 2) == PATH_COMPONENT_DOTDOT);
    CHECK(path_component_check("a/b", 3) == PATH_COMPONENT_SEPARATOR);
    CHECK(path_component_check("a\\b", 3) == PATH_COMPONENT_BACKSLASH);
    CHECK(path_component_check("a:b", 3) == PATH_COMPONENT_DRIVE);
    CHECK(path_component_check("a.vftp.part", strlen("a.vftp.part")) ==
          PATH_COMPONENT_SIDECAR);
    CHECK(path_component_check("a.VFTP.OLD", strlen("a.VFTP.OLD")) ==
          PATH_COMPONENT_SIDECAR);

    const char nul[] = {'a', '\0', 'b'};
    CHECK(path_component_check(nul, 3) == PATH_COMPONENT_NUL);

    char component[257];
    memset(component, 'a', 256);
    component[256] = '\0';
    CHECK(path_component_check(component, 255) == PATH_COMPONENT_OK);
    CHECK(path_component_check(component, 256) == PATH_COMPONENT_TOO_LONG);
}

static void test_denials_and_risk(void)
{
    PathRisk risk = PATH_RISK_NORMAL;

    CHECK(path_check_write("ur0:tai/boot_config.txt", 0, &risk) == PATH_DENIED);
    CHECK(path_check_write("UR0:/TAI/./BOOT_CONFIG.TXT", 0, &risk) ==
          PATH_DENIED);
    CHECK(path_check_write("ux0:tai/boot_config.txt", 1, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_write("ur0:tai\\boot_config.txt", 0, &risk) ==
          PATH_INVALID);
    CHECK(path_check_write("ur0:tai\\boot_config.txt", 1, &risk) ==
          PATH_INVALID);

    CHECK(path_check_read("ux0:data/vitaFTPShell/sites.cfg", 1, &risk) ==
          PATH_OK);
    CHECK(path_check_read("ux0:data/vitaFTPShell/sites.cfg", 0, &risk) ==
          PATH_OK);
    CHECK(path_check_read("ur0:tai/config.txt", 1, &risk) == PATH_OK);
    CHECK(path_check_read("ur0:tai/boot_config.txt", 1, &risk) == PATH_DENIED);
    CHECK(path_check_read("ur0:tai/boot_config.txt", 0, &risk) == PATH_OK);

    CHECK(path_check_write("ur0:tai/config.txt", 0, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_write("ur0:tai/config.txt", 1, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);

    CHECK(path_check_write("UX0:/TAI/X.SUPRX", 1, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_write("UX0:/TAI/X.SUPRX", 0, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_write("//UR0://TAI//CONFIG.TXT", 1, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_write("//UR0://TAI//CONFIG.TXT", 0, &risk) == PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_is_high_risk("ux0:"));
    CHECK(path_is_high_risk("ux0:data/file.skprx"));
    CHECK(!path_is_high_risk("ux0:data/file.txt"));

    CHECK(path_check_write("app0:eboot.bin", 0, &risk) == PATH_READ_ONLY);
    CHECK(path_check_delete("app0:eboot.bin", 0, &risk) == PATH_READ_ONLY);
    CHECK(path_check_rename("ux0:data/A.TXT", "app0:A.TXT", 0, &risk) ==
          PATH_READ_ONLY);
    CHECK(path_check_read("app0:eboot.bin", 0, &risk) == PATH_OK);
    CHECK(path_check_write("gro0:save.bin", 0, &risk) == PATH_READ_ONLY);
    CHECK(path_check_write("grw0:patch.bin", 0, &risk) == PATH_OK);
    CHECK(path_is_protected("imc0:data"));
    CHECK(path_is_protected("app0:"));
    CHECK(path_is_protected("gro0:"));
    CHECK(!path_is_protected("uma0:data"));
    CHECK(path_check_write("ux0:data/vitaFTPShell/sites.cfg", 0, &risk) ==
          PATH_OK);
    CHECK(risk == PATH_RISK_NORMAL);
    CHECK(path_check_write("ux0:data/vitaFTPShell/sites.cfg", 1, &risk) ==
          PATH_OK);

    CHECK(path_check_delete("ux0:", 0, &risk) == PATH_PROTECTED);
    CHECK(path_check_delete("ux0:data", 0, &risk) == PATH_PROTECTED);
    CHECK(path_check_delete("ux0:tai", 1, &risk) == PATH_PROTECTED);
    CHECK(path_check_delete("ux0:tai", 0, &risk) == PATH_PROTECTED);

    CHECK(path_check_rename("ux0:data/a", "ux0:data/b", 0, &risk) == PATH_OK);
    CHECK(path_check_rename("ux0:data/a", "ux0:data", 0, &risk) ==
          PATH_PROTECTED);
    CHECK(path_check_rename("ur0:tai/config.txt", "ux0:data/x", 0, &risk) ==
          PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_rename("ur0:tai/config.txt", "ux0:data/x", 1, &risk) ==
          PATH_OK);
    CHECK(risk == PATH_RISK_HIGH);
    CHECK(path_check_rename("ux0:data/a", "ux0:data/a.vftp.part", 0, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/a", "ux0:data/a.VFTP.OLD", 0, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/a.vftp.part", "ux0:data/a", 0, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/a.vftp.old", "ux0:data/a", 0, &risk) ==
          PATH_OK);
}

static void test_sidecar_names(void)
{
    CHECK(path_sidecar_kind("ux0:data/A.BIN.vftp.part") == PATH_SIDECAR_PART);
    CHECK(path_sidecar_kind("ux0:data/A.BIN.VFTP.OLD") == PATH_SIDECAR_OLD);
    CHECK(path_sidecar_kind("ux0:data/A.BIN") == PATH_SIDECAR_NONE);
    CHECK(path_is_sidecar_of("ux0:data/A.BIN.vftp.old", "ux0:data/A.BIN"));
    CHECK(!path_is_sidecar_of("ux0:data/B.BIN.vftp.old", "ux0:data/A.BIN"));

    char out[PATH_MAX_LEN];
    CHECK(path_sidecar_path(out, sizeof(out), "ux0:data/A.BIN",
                            PATH_SIDECAR_TEMP));
    CHECK(strcmp(out, "ux0:data/A.BIN.vftp.part") == 0);

    /* The editor's pre-edit copy is a reserved sidecar with its own rules. */
    CHECK(path_sidecar_kind("ux0:data/A.TXT.VTPS.BKP") == PATH_SIDECAR_BKP);
    CHECK(path_is_sidecar_of("ux0:data/A.TXT.vtps.bkp", "ux0:data/A.TXT"));
    CHECK(!path_is_sidecar_of("ux0:data/B.TXT.vtps.bkp", "ux0:data/A.TXT"));
    CHECK(path_sidecar_path(out, sizeof(out), "ux0:data/A.TXT",
                            PATH_SUFFIX_BKP));
    CHECK(strcmp(out, "ux0:data/A.TXT.vtps.bkp") == 0);
    CHECK(path_check_write("ux0:data/A.TXT.vtps.bkp", 0, NULL) ==
          PATH_DENIED);
    CHECK(path_check_read("ux0:data/A.TXT.vtps.bkp", 0, NULL) == PATH_OK);
    CHECK(path_check_read("ux0:data/A.TXT.vtps.bkp", 1, NULL) == PATH_DENIED);
    CHECK(path_check_delete("ux0:data/A.TXT.vtps.bkp", 0, NULL) == PATH_OK);
    CHECK(path_check_delete("ux0:data/A.TXT.vtps.bkp", 1, NULL) ==
          PATH_DENIED);
    /* A local rename from the backup restores it; a rename to the backup is
     * refused, and the server may do neither. */
    CHECK(path_check_rename("ux0:data/A.TXT.vtps.bkp", "ux0:data/A.TXT", 0,
                            NULL) == PATH_OK);
    CHECK(path_check_rename("ux0:data/A.TXT", "ux0:data/A.TXT.vtps.bkp", 0,
                            NULL) == PATH_DENIED);
    CHECK(path_check_rename("ux0:data/A.TXT.vtps.bkp", "ux0:data/A.TXT", 1,
                            NULL) == PATH_DENIED);

    /* The app never creates a name its own recovery would claim. */
    CHECK(path_check_write("ux0:data/A.BIN.vftp.part", 0, NULL) ==
          PATH_DENIED);
    CHECK(path_check_write("ux0:data/A.BIN.vftp.old", 1, NULL) ==
          PATH_DENIED);
    CHECK(path_check_write("ux0:data/A.BIN", 0, NULL) == PATH_OK);
}

static void test_editor_private(void)
{
    PathRisk risk = PATH_RISK_NORMAL;

    path_clear_install_target();

    /* KTD4: the editor leaf is private to the server at every depth. */
    CHECK(path_check_read(PATH_EDITOR_DIR, 1, &risk) == PATH_DENIED);
    CHECK(path_check_read(PATH_EDITOR_DIR "/backups/x", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_write(PATH_EDITOR_DIR "/spool/x", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_delete(PATH_EDITOR_DIR, 1, &risk) == PATH_DENIED);
    CHECK(path_check_rename(PATH_EDITOR_DIR, "ux0:data/other", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/other", PATH_EDITOR_DIR "/x", 1,
                            &risk) == PATH_DENIED);

    /* The local manager owns the tree and can clean it up. */
    CHECK(path_check_read(PATH_EDITOR_DIR "/backups/x", 0, &risk) == PATH_OK);
    CHECK(path_check_write(PATH_EDITOR_DIR "/spool/x", 0, &risk) == PATH_OK);
    CHECK(path_check_delete(PATH_EDITOR_DIR "/backups/x", 0, &risk) ==
          PATH_OK);
}

/* The reservation module consumes these; one rule, one owner. */
static void test_shared_helpers(void)
{
    CHECK(path_ci_equal("ux0:data/A.TXT", "UX0:DATA/a.txt"));
    CHECK(!path_ci_equal("ux0:data/a", "ux0:data/b"));
    CHECK(path_is_ancestor("ux0:", "ux0:data"));
    CHECK(path_is_ancestor("ux0:data", "ux0:data/a.bin"));
    CHECK(!path_is_ancestor("ux0:data/a", "ux0:data/a"));
    CHECK(!path_is_ancestor("ux0:data/a", "ux0:data/ab"));
    CHECK(path_ci_equal("app0:A.TXT", "ux0:app/VFTPSHELL/A.TXT"));
    CHECK(path_ci_equal("app0:", "ux0:app/VFTPSHELL"));
    CHECK(path_is_ancestor("app0:folder", "ux0:app/VFTPSHELL/folder/file.txt"));
    CHECK(!path_is_ancestor("app0:folder",
                            "ux0:app/VFTPSHELL/other/file.txt"));
    /* Before composition supplies the adapter value, the alias fails closed
     * rather than comparing against a policy-owned guess. */
    path_set_install_alias(NULL);
    CHECK(!path_ci_equal("app0:A.TXT", "ux0:app/VFTPSHELL/A.TXT"));
    path_set_install_alias("ux0:app/VFTPSHELL");
}

static void test_card_alias(void)
{
    /* R62: the three card spellings resolve to one location for equality,
     * ancestry, and the protected X:data/X:tai checks. */
    CHECK(path_ci_equal("ux0:data/A.TXT", "xmc0:data/a.txt"));
    CHECK(path_ci_equal("ux0:data/A.TXT", "imc0:data/a.txt"));
    CHECK(path_ci_equal("imc0:data/a", "xmc0:data/a"));
    CHECK(!path_ci_equal("ux0:data/a", "xmc0:data/b"));
    CHECK(path_is_ancestor("xmc0:data", "ux0:data/a"));
    CHECK(path_is_ancestor("imc0:data", "xmc0:data/a"));
    CHECK(!path_is_ancestor("xmc0:data/a", "ux0:data/a"));

    CHECK(path_is_protected("imc0:data"));
    CHECK(path_is_protected("xmc0:data"));
    CHECK(path_is_protected("imc0:tai"));
    CHECK(path_is_protected("xmc0:tai"));
    CHECK(path_is_protected("xmc0:"));
    CHECK(!path_is_protected("xmc0:data/app"));
}

static void test_install_denial(void)
{
    PathRisk risk = PATH_RISK_NORMAL;

    path_clear_install_target();

    /* The staging leaf is private to the server at every depth and spelling. */
    CHECK(path_check_read(PATH_INSTALL_DIR, 1, &risk) == PATH_DENIED);
    CHECK(path_check_write("ux0:data/vitaFTPShell/install/sce_sys/x", 1,
                           &risk) == PATH_DENIED);
    CHECK(path_check_delete("ux0:data/vitaFTPShell/INSTALL", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/vitaFTPShell/install",
                            "ux0:data/other", 1, &risk) == PATH_DENIED);
    CHECK(path_check_rename("ux0:data/other",
                            "ux0:data/vitaFTPShell/install/x", 1,
                            &risk) == PATH_DENIED);
    /* The local manager keeps full access to its own tree. */
    CHECK(path_check_read(PATH_INSTALL_DIR, 0, &risk) == PATH_OK);
    CHECK(path_check_write(PATH_INSTALL_DIR, 0, &risk) == PATH_OK);
    CHECK(path_check_delete(PATH_INSTALL_DIR, 0, &risk) == PATH_OK);

    /* The target app folder is private only for the job's lifetime. */
    path_set_install_target("ux0:app/TESTTITLE");
    CHECK(path_check_read("ux0:app/TESTTITLE/eboot.bin", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_write("ux0:app/TESTTITLE/eboot.bin", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_read("ux0:app/OTHER/eboot.bin", 1, &risk) == PATH_OK);
    CHECK(path_check_read("ux0:app/TESTTITLE/eboot.bin", 0, &risk) == PATH_OK);

    /* While the job runs the server cannot rename or delete its data root. */
    CHECK(path_check_delete(PATH_APP_DATA_DIR, 1, &risk) == PATH_DENIED);
    CHECK(path_check_rename(PATH_APP_DATA_DIR, "ux0:data/other", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/other", PATH_APP_DATA_DIR, 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_delete(PATH_APP_DATA_DIR, 0, &risk) == PATH_OK);

    path_clear_install_target();
    CHECK(path_check_read("ux0:app/TESTTITLE/eboot.bin", 1, &risk) == PATH_OK);
    /* KTD4: the app data root stays private to the server in every state, not
     * only while a job runs. Moving it would expose the editor leaf. */
    CHECK(path_check_delete(PATH_APP_DATA_DIR, 1, &risk) == PATH_DENIED);
    CHECK(path_check_rename(PATH_APP_DATA_DIR, "ux0:data/other", 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_rename("ux0:data/other", PATH_APP_DATA_DIR, 1, &risk) ==
          PATH_DENIED);
    CHECK(path_check_delete(PATH_APP_DATA_DIR, 0, &risk) == PATH_OK);
}

int main(void)
{
    /* The adapter supplies this on hardware; the host suite pins the value
     * the fake platform uses (D99). */
    path_set_install_alias("ux0:app/VFTPSHELL");
    test_canonical();
    test_parent_join();
    test_volume();
    test_safety();
    test_component_check();
    test_denials_and_risk();
    test_sidecar_names();
    test_editor_private();
    test_shared_helpers();
    test_install_denial();
    test_card_alias();

    if (s_failures != 0) {
        fprintf(stderr, "test_path: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_path: OK\n");
    return 0;
}
