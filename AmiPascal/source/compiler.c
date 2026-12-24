#include "compiler.h"

#include <proto/dos.h>
#include <proto/exec.h>
#include <dos/dostags.h>
#include <dos/dosextens.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int append(char *command, size_t capacity, const char *text)
{
    size_t used = strlen(command);
    size_t length = strlen(text);
    if (length >= capacity - used) {
        return 0;
    }
    memcpy(command + used, text, length + 1U);
    return 1;
}

static int append_quoted(char *command, size_t capacity, const char *path)
{
    return append(command, capacity, "\"") && append(command, capacity, path) &&
           append(command, capacity, "\"");
}

static int define_valid(const char *name)
{
    size_t i;
    unsigned char c = (unsigned char)name[0];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) {
        return 0;
    }
    for (i = 1U; name[i] != '\0'; ++i) {
        c = (unsigned char)name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) {
            return 0;
        }
    }
    return 1;
}

static int project_valid(const ApProject *project)
{
    size_t i;
    if (project == NULL || !ap_path_valid(project->compiler) || !ap_path_valid(project->source) ||
        (project->output[0] != '\0' && !ap_path_valid(project->output)) ||
        (project->mode != AP_MODE_TP && project->mode != AP_MODE_OBJFPC) ||
        (project->profile != AP_PROFILE_DEBUG && project->profile != AP_PROFILE_RELEASE) ||
        project->unit_count > AP_PROJECT_MAX_PATHS ||
        project->include_count > AP_PROJECT_MAX_PATHS ||
        project->define_count > AP_PROJECT_MAX_DEFINES) {
        return 0;
    }
    for (i = 0U; i < project->unit_count; ++i) {
        if (!ap_path_valid(project->unit_paths[i])) {
            return 0;
        }
    }
    for (i = 0U; i < project->include_count; ++i) {
        if (!ap_path_valid(project->include_paths[i])) {
            return 0;
        }
    }
    for (i = 0U; i < project->define_count; ++i) {
        if (!define_valid(project->defines[i])) {
            return 0;
        }
    }
    return 1;
}

int ap_compiler_command(const ApProject *project, int rebuild, char *command, size_t capacity)
{
    size_t i;

    if (command == NULL || capacity == 0U || !project_valid(project)) {
        return 0;
    }
    command[0] = '\0';
    if (!append_quoted(command, capacity, project->compiler) ||
        !append(command, capacity, project->mode == AP_MODE_TP ? " -Mtp" : " -Mobjfpc") ||
        (rebuild && !append(command, capacity, " -B")) ||
        !append(command, capacity, project->profile == AP_PROFILE_DEBUG
                                      ? " -gl -Cr -Co -Sa" : " -O2")) {
        return 0;
    }
    for (i = 0U; i < project->unit_count; ++i) {
        if (!append(command, capacity, " -Fu") ||
            !append_quoted(command, capacity, project->unit_paths[i])) {
            return 0;
        }
    }
    for (i = 0U; i < project->include_count; ++i) {
        if (!append(command, capacity, " -Fi") ||
            !append_quoted(command, capacity, project->include_paths[i])) {
            return 0;
        }
    }
    for (i = 0U; i < project->define_count; ++i) {
        if (!append(command, capacity, " -d") || !append(command, capacity, project->defines[i])) {
            return 0;
        }
    }
    if (project->output[0] != '\0' &&
        (!append(command, capacity, " -o") || !append_quoted(command, capacity, project->output))) {
        return 0;
    }
    return append(command, capacity, " ") && append_quoted(command, capacity, project->source);
}

static int read_log(const char *path, char *log, size_t capacity, size_t *length)
{
    FILE *file;
    size_t used = 0U;
    int success = 1;

    if (length != NULL) {
        *length = 0U;
    }
    if (log == NULL || capacity == 0U) {
        return 1;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        log[0] = '\0';
        return 0;
    }
    used = fread(log, 1U, capacity - 1U, file);
    if (ferror(file)) {
        success = 0;
    }
    if (fclose(file) != 0) {
        success = 0;
    }
    log[used] = '\0';
    if (length != NULL) {
        *length = used;
    }
    return success;
}

static int execute_command(const char *command, const char *log_path, char *log,
                           size_t log_size, long *status)
{
    BPTR input;
    BPTR output;
    LONG code;

    if (command == NULL || status == NULL) {
        return 0;
    }
    output = Open(log_path, MODE_NEWFILE);
    if (output == (BPTR)0) {
        return 0;
    }
    input = Open("NIL:", MODE_OLDFILE);
    if (input == (BPTR)0) {
        Close(output);
        return 0;
    }
    code = SystemTags((CONST_STRPTR)command,
                      SYS_Input, input,
                      SYS_Output, output,
                      SYS_Asynch, FALSE,
                      SYS_UserShell, TRUE,
                      TAG_END);
    Close(input);
    Close(output);
    *status = (long)code;
    return read_log(log_path, log, log_size, NULL);
}

int ap_compiler_execute(const ApProject *project, int rebuild, char *log, size_t log_size,
                        long *status)
{
    char command[AP_COMMAND_MAX];
    if (!ap_compiler_command(project, rebuild, command, sizeof(command))) {
        return 0;
    }
    return execute_command(command, "T:amipascal-build.log", log, log_size, status);
}

int ap_run_executable(const char *path, char *log, size_t log_size, long *status)
{
    char command[AP_COMMAND_MAX];
    if (!ap_path_valid(path)) {
        return 0;
    }
    command[0] = '\0';
    if (!append_quoted(command, sizeof(command), path)) {
        return 0;
    }
    return execute_command(command, "T:amipascal-run.log", log, log_size, status);
}

static void build_entry(void)
{
    struct Process *self = (struct Process *)FindTask(NULL);
    ApBuild *build = (ApBuild *)self->pr_Task.tc_UserData;
    BPTR input;
    long status = -1L;

    if (build == NULL) {
        return;
    }
    input = Open("NIL:", MODE_OLDFILE);
    if (input != (BPTR)0) {
        status = (long)SystemTags((CONST_STRPTR)build->command,
                                  SYS_Input, input,
                                  SYS_Output, build->log_handle,
                                  SYS_Asynch, FALSE,
                                  SYS_UserShell, TRUE,
                                  TAG_END);
        Close(input);
    }
    Close(build->log_handle);
    build->log_handle = (BPTR)0;
    build->status = status;
    build->running = 0;
    Signal(build->parent, build->signal_mask);
}

int ap_compiler_start(ApBuild *build, const ApProject *project, int rebuild)
{
    if (build == NULL) {
        return 0;
    }
    memset(build, 0, sizeof(*build));
    build->signal_number = -1;
    build->status = -1L;
    if (!ap_compiler_command(project, rebuild, build->command, sizeof(build->command))) {
        return 0;
    }
    build->log = (char *)malloc(AP_BUILD_LOG_LIMIT);
    if (build->log == NULL) {
        return 0;
    }
    build->log[0] = '\0';
    build->signal_number = AllocSignal(-1L);
    if (build->signal_number < 0) {
        free(build->log);
        build->log = NULL;
        return 0;
    }
    build->signal_mask = 1UL << build->signal_number;
    build->parent = FindTask(NULL);
    build->log_handle = Open("T:amipascal-build.log", MODE_NEWFILE);
    if (build->log_handle == (BPTR)0) {
        FreeSignal(build->signal_number);
        free(build->log);
        build->log = NULL;
        build->signal_number = -1;
        return 0;
    }
    build->running = 1;
    Forbid();
    build->process = CreateNewProcTags(NP_Entry, (ULONG)build_entry,
                                       NP_Name, (ULONG)"AmiPascal compiler",
                                       NP_StackSize, 16384UL,
                                       TAG_END);
    if (build->process != NULL) {
        build->process->pr_Task.tc_UserData = build;
    }
    Permit();
    if (build->process == NULL) {
        Close(build->log_handle);
        build->log_handle = (BPTR)0;
        build->running = 0;
        FreeSignal(build->signal_number);
        free(build->log);
        build->log = NULL;
        build->signal_number = -1;
        return 0;
    }
    return 1;
}

int ap_compiler_poll(ApBuild *build)
{
    if (build == NULL) {
        return AP_BUILD_FAILED;
    }
    if (build->running) {
        ULONG signals = SetSignal(0UL, build->signal_mask);
        if ((signals & build->signal_mask) == 0UL) {
            return AP_BUILD_RUNNING;
        }
    }
    if (!build->log_read) {
        if (!read_log("T:amipascal-build.log", build->log, AP_BUILD_LOG_LIMIT,
                      &build->log_length)) {
            build->status = -1L;
        }
        build->log_read = 1;
    }
    if (build->cancelled) {
        return AP_BUILD_CANCELLED;
    }
    return build->status == 0L ? AP_BUILD_SUCCESS : AP_BUILD_FAILED;
}

void ap_compiler_cancel(ApBuild *build)
{
    if (build != NULL && build->running) {
        build->cancelled = 1;
        if (build->process != NULL) {
            Signal((struct Task *)build->process, SIGBREAKF_CTRL_C);
        }
    }
}

void ap_compiler_finish(ApBuild *build)
{
    if (build == NULL) {
        return;
    }
    if (build->running) {
        ap_compiler_cancel(build);
        Wait(build->signal_mask);
    }
    if (build->log_handle != (BPTR)0) {
        Close(build->log_handle);
    }
    if (build->signal_number >= 0) {
        FreeSignal(build->signal_number);
    }
    free(build->log);
    memset(build, 0, sizeof(*build));
    build->signal_number = -1;
}
