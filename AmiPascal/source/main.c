#include "compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

__attribute__((noinline, noclone)) double ap_fpu_probe(double left, double right)
{
    return left * right;
}

typedef double (*ApFpuProbe)(double left, double right);
static ApFpuProbe volatile probe_function = ap_fpu_probe;

static void usage(FILE *stream)
{
    fputs("AmiPascal IDE and Free Pascal command-line frontend\n"
          "Usage: AmiPascal [options] [source.pas]\n"
          "  --compile          Compile the source (default with a source)\n"
          "  --rebuild          Rebuild all units with FPC -B\n"
          "  --run              Run the output, compiling first with a source\n"
          "  --compiler PATH    FPC executable (default FPC:fpc)\n"
          "  --mode tp|objfpc   Borland Pascal 7 or Object Pascal dialect\n"
          "  --output PATH      Executable output path\n"
          "  --unit PATH        Add an FPC unit search path\n"
          "  --include PATH     Add an FPC include search path\n"
          "  --define NAME      Define a Pascal symbol\n"
          "  --debug            Debug, range, overflow and stack checks\n"
          "  --release          Optimized release profile\n"
          "  --help             Show this help\n"
          "  --version          Show target and version information\n", stream);
}

static int derive_output(ApProject *project)
{
    const char *source = project->source;
    size_t length = strlen(source);
    size_t end = length;
    size_t i;
    char output[AP_PATH_MAX];

    for (i = 0U; i < length; ++i) {
        if (source[i] == '/' || source[i] == ':') {
            end = length;
        } else if (source[i] == '.') {
            end = i;
        }
    }
    if (end == length && length + 4U >= sizeof(output)) {
        return 0;
    }
    if (end > length || end + 4U >= sizeof(output)) {
        return 0;
    }
    memcpy(output, source, end);
    memcpy(output + end, ".exe", 5U);
    return ap_project_set_output(project, output);
}

static int finish_project(ApProject *project, char *log, int result)
{
    free(log);
    ap_project_free(project);
    return result;
}

int main(int argc, char **argv)
{
    ApProject project;
    char *log;
    long status = 0L;
    int compile = 0;
    int rebuild = 0;
    int run = 0;
    int i;
    volatile double left = 1.25;
    volatile double right = 2.0;
    double probe = probe_function(left, right);

    if (argc <= 1) {
        usage(stderr);
        return 10;
    }
    if (!ap_project_init(&project)) {
        fputs("AmiPascal: cannot initialize project\n", stderr);
        return 10;
    }
    log = (char *)malloc(AP_BUILD_LOG_LIMIT);
    if (log == NULL) {
        ap_project_free(&project);
        return 10;
    }
    log[0] = '\0';
    for (i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (strcmp(arg, "--help") == 0) {
            usage(stdout);
            return finish_project(&project, log, 0);
        }
        if (strcmp(arg, "--version") == 0) {
            printf("AmiPascal 0.1 - AmigaOS 3.1, 68040/68060, FPU, MMU, AGA/RTG (FPU probe %s)\n",
                   probe == 2.5 ? "OK" : "failed");
            return finish_project(&project, log, 0);
        }
        if (strcmp(arg, "--compile") == 0) {
            compile = 1;
        } else if (strcmp(arg, "--rebuild") == 0) {
            compile = 1;
            rebuild = 1;
        } else if (strcmp(arg, "--run") == 0) {
            run = 1;
        } else if (strcmp(arg, "--debug") == 0) {
            project.profile = AP_PROFILE_DEBUG;
        } else if (strcmp(arg, "--release") == 0) {
            project.profile = AP_PROFILE_RELEASE;
        } else if (strcmp(arg, "--compiler") == 0 || strcmp(arg, "--mode") == 0 ||
                   strcmp(arg, "--output") == 0 || strcmp(arg, "--unit") == 0 ||
                   strcmp(arg, "--include") == 0 || strcmp(arg, "--define") == 0) {
            const char *value;
            if (++i >= argc) {
                fputs("AmiPascal: missing option value\n", stderr);
                return finish_project(&project, log, 10);
            }
            value = argv[i];
            if (strcmp(arg, "--compiler") == 0) {
                if (!ap_project_set_compiler(&project, value)) {
                    return finish_project(&project, log, 10);
                }
            } else if (strcmp(arg, "--mode") == 0) {
                if (strcmp(value, "tp") == 0) {
                    project.mode = AP_MODE_TP;
                } else if (strcmp(value, "objfpc") == 0) {
                    project.mode = AP_MODE_OBJFPC;
                } else {
                    fputs("AmiPascal: mode must be tp or objfpc\n", stderr);
                    return finish_project(&project, log, 10);
                }
            } else if (strcmp(arg, "--output") == 0) {
                if (!ap_project_set_output(&project, value)) {
                    return finish_project(&project, log, 10);
                }
            } else if (strcmp(arg, "--unit") == 0) {
                if (!ap_project_add_path(&project, AP_PATH_UNIT, value)) {
                    return finish_project(&project, log, 10);
                }
            } else if (strcmp(arg, "--include") == 0) {
                if (!ap_project_add_path(&project, AP_PATH_INCLUDE, value)) {
                    return finish_project(&project, log, 10);
                }
            } else if (!ap_project_add_define(&project, value)) {
                return finish_project(&project, log, 10);
            }
        } else if (arg[0] == '-' || project.source[0] != '\0' ||
                   !ap_project_set_source(&project, arg)) {
            fputs("AmiPascal: invalid option or source path\n", stderr);
            return finish_project(&project, log, 10);
        }
    }
    if (!compile && !run) {
        compile = 1;
    }
    if (run && !compile && project.source[0] != '\0') {
        compile = 1;
    }
    if ((compile && project.source[0] == '\0') || (run && project.source[0] == '\0' &&
                                                   project.output[0] == '\0')) {
        fputs("AmiPascal: a source or explicit run output is required\n", stderr);
        return finish_project(&project, log, 10);
    }
    if (run && project.output[0] == '\0' && !derive_output(&project)) {
        return finish_project(&project, log, 10);
    }
    if (compile) {
        if (!ap_compiler_execute(&project, rebuild, log, AP_BUILD_LOG_LIMIT, &status) || status != 0L) {
            fputs(log, stdout);
            return finish_project(&project, log, 20);
        }
        fputs(log, stdout);
    }
    if (run) {
        if (!ap_run_executable(project.output, log, AP_BUILD_LOG_LIMIT, &status) || status != 0L) {
            fputs(log, stdout);
            return finish_project(&project, log, 20);
        }
        fputs(log, stdout);
    }
    return finish_project(&project, log, 0);
}
