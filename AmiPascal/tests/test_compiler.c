#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../source/compiler.h"
#include "../source/project.h"
#include <proto/dos.h>

static void configure(ApProject *project)
{
    assert(ap_project_init(project));
    assert(ap_project_set_compiler(project, "FPC:fpc"));
    assert(ap_project_set_source(project, "PROGDIR:hello.pas"));
    assert(ap_project_add_path(project, AP_PATH_UNIT, "PROGDIR:units"));
    assert(ap_project_add_path(project, AP_PATH_INCLUDE, "PROGDIR:include"));
    assert(ap_project_add_define(project, "AMIGA"));
}

static void test_command_builder(void)
{
    ApProject project;
    char command[AP_COMMAND_MAX];
    char tiny[16];
    char *output;
    char *source;

    configure(&project);
    assert(ap_compiler_command(&project, 1, command, sizeof(command)));
    assert(strstr(command, "\"FPC:fpc\" -Mtp -B -gl -Cr -Co -Sa") != NULL);
    assert(strstr(command, "-Fu\"PROGDIR:units\"") != NULL);
    assert(strstr(command, "-Fi\"PROGDIR:include\"") != NULL);
    assert(strstr(command, "-dAMIGA") != NULL);
    assert(strstr(command, "\"PROGDIR:hello.pas\"") != NULL);
    assert(!ap_compiler_command(&project, 1, tiny, sizeof(tiny)));

    project.mode = AP_MODE_OBJFPC;
    project.profile = AP_PROFILE_RELEASE;
    assert(ap_project_set_output(&project, "PROGDIR:hello.exe"));
    assert(ap_compiler_command(&project, 0, command, sizeof(command)));
    assert(strstr(command, "-Mobjfpc -O2") != NULL);
    assert(strstr(command, "-B") == NULL);
    assert(strstr(command, "-gl") == NULL);
    output = strstr(command, "-o\"PROGDIR:hello.exe\"");
    source = strstr(command, "\"PROGDIR:hello.pas\"");
    assert(output != NULL && source != NULL && output < source);

    strcpy(project.source, "RAM:bad;source");
    assert(!ap_compiler_command(&project, 0, command, sizeof(command)));
    ap_project_free(&project);
}

static void test_missing_program_status(void)
{
    ApProject project;
    ApBuild build;
    char log[4096];
    long status = 0L;
    int result = AP_BUILD_RUNNING;
    unsigned int polls = 0U;

    configure(&project);
    assert(ap_project_set_compiler(&project, "PROGDIR:missing-fpc"));
    assert(ap_compiler_execute(&project, 0, log, sizeof(log), &status));
    assert(status != 0L);
    assert(ap_run_executable("PROGDIR:missing-program", log, sizeof(log), &status));
    assert(status != 0L);

    memset(&build, 0, sizeof(build));
    assert(ap_compiler_start(&build, &project, 0));
    while (result == AP_BUILD_RUNNING && polls < 2000U) {
        Delay(2);
        result = ap_compiler_poll(&build);
        ++polls;
    }
    assert(result == AP_BUILD_FAILED);
    ap_compiler_finish(&build);
    assert(build.log == NULL && build.process == NULL);
    ap_project_free(&project);
}

int main(void)
{
    test_command_builder();
    test_missing_program_status();
    puts("compiler tests passed");
    return 0;
}
