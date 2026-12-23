#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../build.h"

int main(void)
{
    char command[2048];
    char output[1024];
    char error[256];

    assert(build_output_path("RAM:My Project/main.cpp", output, sizeof(output)));
    assert(strcmp(output, "RAM:My Project/main.exe") == 0);
    assert(build_output_path("Work:src.dir/noextension", output, sizeof(output)));
    assert(strcmp(output, "Work:src.dir/noextension.exe") == 0);
    assert(build_output_path("Work:source.c", output, sizeof(output)));
    assert(strcmp(output, "Work:source.exe") == 0);

    assert(build_command("RAM:My Project/main.cpp", 1, command, sizeof(command),
                         error, sizeof(error)));
    assert(strstr(command, "GCC:bin/g++") != NULL);
    assert(strstr(command, "-m68040 -m68881 -noixemul") != NULL);
    assert(strstr(command, "\"RAM:My Project/main.cpp\"") != NULL);
    assert(strstr(command, "\"RAM:My Project/main.exe\"") != NULL);

    assert(build_command("Work:hello.c", 0, command, sizeof(command),
                         error, sizeof(error)));
    assert(strstr(command, "GCC:bin/gcc") != NULL);
    assert(strstr(command, "\"Work:hello.c\"") != NULL);

    {
        static const struct {
            const char *name;
            BuildLanguage language;
            const char *driver;
        } languages[] = {
            { "objc", BUILD_LANG_OBJC, "GCC:bin/gcc" },
            { "objc++", BUILD_LANG_OBJCPP, "GCC:bin/g++" },
            { "fortran", BUILD_LANG_FORTRAN, "GCC:bin/gfortran" },
            { "ada", BUILD_LANG_ADA, "GCC:bin/gnatmake" },
            { "go", BUILD_LANG_GO, "GCC:bin/gccgo" },
            { "d", BUILD_LANG_D, "GCC:bin/gdc" },
            { "modula2", BUILD_LANG_MODULA2, "GCC:bin/gm2" },
            { "cobol", BUILD_LANG_COBOL, "GCC:bin/gcobol" },
            { "rust", BUILD_LANG_RUST, "GCC:bin/gccrs" }
        };
        size_t i;
        for (i = 0; i < sizeof(languages) / sizeof(languages[0]); ++i) {
            assert(build_language_named(languages[i].name) == languages[i].language);
            assert(build_command_language("Work:source.input", languages[i].language,
                                          command, sizeof(command), error, sizeof(error)));
            assert(strstr(command, languages[i].driver) != NULL);
            assert(strstr(command, "-m68040 -m68881 -noixemul") != NULL);
            assert(strstr(command, "\"Work:source.input\"") != NULL);
            assert(strstr(command, "\"Work:source.exe\"") != NULL);
        }
    }
    assert(build_command_language("Work:test.m", BUILD_LANG_OBJC, command,
                                  sizeof(command), error, sizeof(error)));
    assert(strstr(command, "-x objective-c") != NULL);
    assert(strstr(command, "-lobjc") != NULL);
    assert(build_language_named("not-a-language") == BUILD_LANG_INVALID);

    assert(!build_command("RAM:bad\"name.c", 0, command, sizeof(command),
                          error, sizeof(error)));
    assert(error[0] != '\0');
    assert(!build_command("RAM:bad\nname.c", 0, command, sizeof(command),
                          error, sizeof(error)));
    assert(!build_command("RAM:bad;name.c", 0, command, sizeof(command),
                          error, sizeof(error)));
    assert(!build_command("RAM:bad>name.c", 0, command, sizeof(command),
                          error, sizeof(error)));
    assert(!build_command("RAM:*.c", 0, command, sizeof(command),
                          error, sizeof(error)));
    assert(!build_command(NULL, 0, command, sizeof(command), error, sizeof(error)));
    assert(!build_output_path("RAM:bad\"name.c", output, sizeof(output)));
    assert(!build_command("Work:tiny.c", 0, command, 8, error, sizeof(error)));

    puts("All AmiWork build frontend tests passed.");
    return 0;
}
