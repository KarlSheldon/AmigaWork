#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../source/project.h"

static void write_bytes(const char *path, const void *data, size_t length)
{
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    assert(fwrite(data, 1, length, file) == length);
    assert(fclose(file) == 0);
}

static void write_text(const char *path, const char *text)
{
    write_bytes(path, text, strlen(text));
}

static void test_defaults_round_trip_and_validation(void)
{
    ApProject project;
    ApProject loaded;
    char oversized[AP_PATH_MAX + 1U];

    assert(ap_project_init(&project));
    assert(ap_project_init(&loaded));
    assert(strcmp(project.compiler, "FPC:fpc") == 0);
    assert(project.mode == AP_MODE_TP && project.profile == AP_PROFILE_DEBUG);
    assert(ap_project_set_source(&project, "PROGDIR:hello.pas"));
    assert(ap_project_set_output(&project, "PROGDIR:hello.exe"));
    assert(ap_project_add_path(&project, AP_PATH_UNIT, "PROGDIR:units"));
    assert(ap_project_add_path(&project, AP_PATH_INCLUDE, "Work:Pascal/include"));
    assert(ap_project_add_define(&project, "AMIGA"));
    assert(!ap_project_add_path(&project, AP_PATH_UNIT, "PROGDIR:units"));
    assert(!ap_project_add_define(&project, "AMIGA"));
    assert(!ap_project_add_path(&project, AP_PATH_UNIT, "RAM:bad;dir"));
    assert(!ap_project_add_define(&project, "1BAD"));
    assert(!ap_project_add_define(&project, "BAD-NAME"));
    assert(ap_project_set_source(&project, "Work:Programming/FPC/hello.pas"));
    memset(oversized, 'a', AP_PATH_MAX);
    oversized[AP_PATH_MAX] = '\0';
    assert(!ap_project_set_source(&project, oversized));
    assert(ap_project_save(&project, "TEST:hello.apj"));
    assert(ap_project_load(&loaded, "TEST:hello.apj"));
    assert(loaded.mode == AP_MODE_TP && loaded.profile == AP_PROFILE_DEBUG);
    assert(loaded.unit_count == 1U && loaded.include_count == 1U && loaded.define_count == 1U);
    assert(strcmp(loaded.source, "Work:Programming/FPC/hello.pas") == 0);
    assert(strcmp(loaded.unit_paths[0], "PROGDIR:units") == 0);
    assert(strcmp(loaded.include_paths[0], "Work:Pascal/include") == 0);
    assert(strcmp(loaded.defines[0], "AMIGA") == 0);

    loaded.mode = AP_MODE_OBJFPC;
    loaded.profile = AP_PROFILE_RELEASE;
    assert(ap_project_save(&loaded, "TEST:release.apj"));
    assert(ap_project_load(&project, "TEST:release.apj"));
    assert(project.mode == AP_MODE_OBJFPC && project.profile == AP_PROFILE_RELEASE);
    ap_project_free(&loaded);
    ap_project_free(&project);
}

static void test_maximum_counts(void)
{
    ApProject project;
    ApProject loaded;
    char value[64];
    unsigned int i;

    assert(ap_project_init(&project));
    assert(ap_project_init(&loaded));
    for (i = 0U; i < AP_PROJECT_MAX_PATHS; ++i) {
        sprintf(value, "PROGDIR:unit%u", i);
        assert(ap_project_add_path(&project, AP_PATH_UNIT, value));
        sprintf(value, "PROGDIR:include%u", i);
        assert(ap_project_add_path(&project, AP_PATH_INCLUDE, value));
    }
    for (i = 0U; i < AP_PROJECT_MAX_DEFINES; ++i) {
        sprintf(value, "DEFINE_%u", i);
        assert(ap_project_add_define(&project, value));
    }
    assert(!ap_project_add_path(&project, AP_PATH_UNIT, "PROGDIR:overflow"));
    assert(!ap_project_add_path(&project, AP_PATH_INCLUDE, "PROGDIR:overflow"));
    assert(!ap_project_add_define(&project, "OVERFLOW"));
    assert(ap_project_save(&project, "TEST:maximum.apj"));
    assert(ap_project_load(&loaded, "TEST:maximum.apj"));
    assert(loaded.unit_count == AP_PROJECT_MAX_PATHS);
    assert(loaded.include_count == AP_PROJECT_MAX_PATHS);
    assert(loaded.define_count == AP_PROJECT_MAX_DEFINES);
    ap_project_free(&loaded);
    ap_project_free(&project);
}

static void test_malformed_and_oversized_files(void)
{
    static const char *const invalid[] = {
        "mode=tp\n",
        "version=1\nversion=1\n",
        "version=1\nunknown=value\n",
        "version=1\nmode=delphi\n",
        "version=1\nprofile=profile\n",
        "version=1\ndefine=1BAD\n",
        "version=1\nsource=RAM:bad;name\n",
        "version=1\nsource=a\nsource=b\n",
        "version=1\nmalformed\n",
        "version=2\n",
        "version=1\n\n"
    };
    ApProject loaded;
    unsigned int i;
    unsigned char control[] = { 'v','e','r','s','i','o','n','=','1','\n', 1U, '\n' };
    unsigned char non_ascii[] = { 'v','e','r','s','i','o','n','=','1','\n', 0x80U, '\n' };
    char *oversized;

    assert(ap_project_init(&loaded));
    for (i = 0U; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        write_text("TEST:invalid.apj", invalid[i]);
        assert(!ap_project_load(&loaded, "TEST:invalid.apj"));
        assert(strcmp(loaded.compiler, "FPC:fpc") == 0 && loaded.mode == AP_MODE_TP);
    }
    write_bytes("TEST:invalid.apj", control, sizeof(control));
    assert(!ap_project_load(&loaded, "TEST:invalid.apj"));
    write_bytes("TEST:invalid.apj", non_ascii, sizeof(non_ascii));
    assert(!ap_project_load(&loaded, "TEST:invalid.apj"));
    oversized = (char *)malloc(AP_PROJECT_FILE_LIMIT + 1U);
    assert(oversized != NULL);
    memset(oversized, 'x', AP_PROJECT_FILE_LIMIT + 1U);
    write_bytes("TEST:oversized.apj", oversized, AP_PROJECT_FILE_LIMIT + 1U);
    assert(!ap_project_load(&loaded, "TEST:oversized.apj"));
    free(oversized);
    ap_project_free(&loaded);
}

int main(void)
{
    test_defaults_round_trip_and_validation();
    test_maximum_counts();
    test_malformed_and_oversized_files();
    puts("project tests passed");
    return 0;
}
