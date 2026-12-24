#ifndef AMIPASCAL_COMPILER_H
#define AMIPASCAL_COMPILER_H

#include "project.h"
#include <dos/dos.h>
#include <exec/tasks.h>

#define AP_COMMAND_MAX 8192U
#define AP_BUILD_LOG_LIMIT (1024U * 1024U)

typedef enum {
    AP_BUILD_FAILED = -1,
    AP_BUILD_RUNNING = 0,
    AP_BUILD_SUCCESS = 1,
    AP_BUILD_CANCELLED = -2
} ApBuildResult;

typedef struct {
    struct Process *process;
    struct Task *parent;
    BPTR log_handle;
    int signal_number;
    ULONG signal_mask;
    long status;
    int running;
    int cancelled;
    int log_read;
    char *log;
    size_t log_length;
    char command[AP_COMMAND_MAX];
} ApBuild;

int ap_compiler_command(const ApProject *project, int rebuild, char *command, size_t capacity);
int ap_compiler_execute(const ApProject *project, int rebuild, char *log, size_t log_size,
                        long *status);
int ap_compiler_start(ApBuild *build, const ApProject *project, int rebuild);
int ap_compiler_poll(ApBuild *build);
void ap_compiler_cancel(ApBuild *build);
void ap_compiler_finish(ApBuild *build);
int ap_run_executable(const char *path, char *log, size_t log_size, long *status);

#endif
