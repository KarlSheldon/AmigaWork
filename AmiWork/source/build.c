#include "build.h"

#include <stdio.h>
#include <string.h>

#include <proto/dos.h>
#include <dos/dos.h>
#include <dos/dostags.h>

static int build_error(char *error, size_t size, const char *message)
{
    if (error && size)
        snprintf(error, size, "%s", message);
    return 0;
}

static int build_path_valid(const char *path)
{
    size_t i;

    if (!path || !*path || strlen(path) >= 1024U)
        return 0;
    for (i = 0; path[i]; ++i) {
        unsigned char ch = (unsigned char)path[i];
        if (ch < 32 || ch > 126 || ch == '"' || ch == '>' || ch == '<' ||
            ch == '|' || ch == ';' || ch == '&' || ch == '`' || ch == '*' ||
            ch == '?' || ch == '#' || ch == '[' || ch == ']')
            return 0;
    }
    return 1;
}

int build_output_path(const char *source, char *output, size_t output_size)
{
    const char *dot;
    const char *separator;
    size_t stem;
    int result;

    if (!output || !output_size || !build_path_valid(source))
        return 0;
    dot = strrchr(source, '.');
    separator = strrchr(source, '/');
    if (!separator || (strrchr(source, ':') && strrchr(source, ':') > separator))
        separator = strrchr(source, ':');
    if (!dot || (separator && dot < separator))
        dot = source + strlen(source);
    stem = (size_t)(dot - source);
    if (stem + 5U > output_size)
        return 0;
    memcpy(output, source, stem);
    output[stem] = '\0';
    result = snprintf(output + stem, output_size - stem, ".exe");
    return result >= 0 && (size_t)result < output_size - stem;
}

BuildLanguage build_language_named(const char *name)
{
    static const char *const names[BUILD_LANG_COUNT] = {
        "c", "c++", "objc", "objc++", "fortran", "ada", "go", "d",
        "modula2", "cobol", "rust"
    };
    int i;

    if (!name)
        return BUILD_LANG_INVALID;
    for (i = 0; i < BUILD_LANG_COUNT; ++i) {
        if (strcmp(name, names[i]) == 0)
            return (BuildLanguage)i;
    }
    if (strcmp(name, "cpp") == 0)
        return BUILD_LANG_CPP;
    if (strcmp(name, "objective-c") == 0)
        return BUILD_LANG_OBJC;
    if (strcmp(name, "objective-c++") == 0)
        return BUILD_LANG_OBJCPP;
    if (strcmp(name, "m2") == 0)
        return BUILD_LANG_MODULA2;
    return BUILD_LANG_INVALID;
}

const char *build_language_name(BuildLanguage language)
{
    static const char *const names[BUILD_LANG_COUNT] = {
        "C", "C++", "ObjC", "ObjC++", "Fortran", "Ada", "Go", "D",
        "Modula-2", "COBOL", "Rust"
    };

    if (language < 0 || language >= BUILD_LANG_COUNT)
        return "Unknown";
    return names[language];
}

int build_command_language(const char *source, BuildLanguage language,
                           char *command, size_t command_size,
                           char *error, size_t error_size)
{
    static const char *const drivers[BUILD_LANG_COUNT] = {
        "GCC:bin/gcc", "GCC:bin/g++", "GCC:bin/gcc", "GCC:bin/g++",
        "GCC:bin/gfortran", "GCC:bin/gnatmake", "GCC:bin/gccgo",
        "GCC:bin/gdc", "GCC:bin/gm2", "GCC:bin/gcobol", "GCC:bin/gccrs"
    };
    char output[1024];
    const char *language_switch = "";
    const char *standard = "";
    const char *runtime = "";
    int length;

    if (!command || !command_size)
        return build_error(error, error_size, "Invalid build command buffer");
    if (language < 0 || language >= BUILD_LANG_COUNT)
        return build_error(error, error_size, "Unknown GNU compiler language");
    if (!build_path_valid(source))
        return build_error(error, error_size,
                           "Source path contains unsupported or shell-special characters");
    if (!build_output_path(source, output, sizeof(output)))
        return build_error(error, error_size, "Source or output path is too long");
    if (language == BUILD_LANG_OBJC) {
        language_switch = "-x objective-c ";
        standard = "-std=c99 ";
        runtime = " -lobjc";
    } else if (language == BUILD_LANG_OBJCPP) {
        language_switch = "-x objective-c++ ";
        standard = "-std=c++11 ";
        runtime = " -lobjc";
    } else if (language == BUILD_LANG_C) {
        standard = "-std=c99 ";
    } else if (language == BUILD_LANG_CPP) {
        standard = "-std=c++11 ";
    }
    if (language == BUILD_LANG_ADA) {
        length = snprintf(command, command_size,
                          "%s \"%s\" -o \"%s\" -cargs -m68040 -m68881 -noixemul "
                          "-O2 -Wall -Wextra -largs -m68040 -m68881 -noixemul",
                          drivers[language], source, output);
    } else {
        length = snprintf(command, command_size,
                          "%s -m68040 -m68881 -noixemul %s%s-O2 -Wall -Wextra "
                          "\"%s\" -o \"%s\"%s",
                          drivers[language], language_switch, standard, source, output,
                          runtime);
    }
    if (length < 0 || (size_t)length >= command_size)
        return build_error(error, error_size, "Build command is too long");
    if (error && error_size)
        error[0] = '\0';
    return 1;
}

int build_command(const char *source, int cpp, char *command, size_t command_size,
                  char *error, size_t error_size)
{
    return build_command_language(source, cpp ? BUILD_LANG_CPP : BUILD_LANG_C,
                                  command, command_size, error, error_size);
}

static int build_execute(const char *command, char *error, size_t error_size)
{
    BPTR log;
    LONG status;

    log = Open((CONST_STRPTR)BUILD_LOG_PATH, MODE_NEWFILE);
    if (!log)
        return build_error(error, error_size, "Cannot create " BUILD_LOG_PATH);
    status = SystemTags((CONST_STRPTR)command,
                        SYS_Input, 0,
                        SYS_Output, log,
                        SYS_Asynch, FALSE,
                        NP_StackSize, BUILD_STACK_SIZE,
                        TAG_DONE);
    (void)Close(log);
    if (status != 0) {
        if (error && error_size)
            snprintf(error, error_size,
                     "Build failed with status %ld; see " BUILD_LOG_PATH, (long)status);
        return 0;
    }
    if (error && error_size)
        error[0] = '\0';
    return 1;
}

int build_compile_language(const char *source, BuildLanguage language,
                           char *error, size_t error_size)
{
    char command[2048];

    if (!build_command_language(source, language, command, sizeof(command), error, error_size))
        return 0;
    return build_execute(command, error, error_size);
}

int build_compile(const char *source, int cpp, char *error, size_t error_size)
{
    return build_compile_language(source, cpp ? BUILD_LANG_CPP : BUILD_LANG_C,
                                  error, error_size);
}

int build_make(const char *directory, char *error, size_t error_size)
{
    BPTR directory_lock;
    BPTR previous;
    int ok;

    if (!build_path_valid(directory))
        return build_error(error, error_size, "Invalid project directory");
    directory_lock = Lock((CONST_STRPTR)directory, SHARED_LOCK);
    if (!directory_lock)
        return build_error(error, error_size, "Cannot open project directory");
    previous = CurrentDir(directory_lock);
    ok = build_execute("GCC:bin/make", error, error_size);
    (void)CurrentDir(previous);
    UnLock(directory_lock);
    return ok;
}
