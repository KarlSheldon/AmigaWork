#include <stdio.h>
#include <string.h>

#include <proto/dos.h>

#include "ui.h"
#include "github.h"
#include "http.h"
#include "archive.h"
#include "build.h"

#define AMIWORK_VERSION "1.0.0"

__attribute__((noinline, noclone)) double fpu_scale(double value)
{
    return value * 1.25;
}

static void usage(FILE *stream)
{
    fprintf(stream,
        "AmiWork " AMIWORK_VERSION " - GitHub snapshot client and source editor\n"
        "Usage:\n"
        "  AmiWork                         Open the AGA/RTG editor\n"
        "  AmiWork --checkout OWNER/REPO DEST\n"
        "  AmiWork --build FILE            Compile C\n"
        "  AmiWork --build-cpp FILE        Compile C++\n"
        "  AmiWork --build-lang LANG FILE  Compile another GNU language\n"
        "Languages: c, c++, objc, objc++, fortran, ada, go, d, modula2, cobol, rust\n"
        "The selected GCC frontend must be installed under GCC:bin.\n"
        "  AmiWork --version\n"
        "  AmiWork --help\n");
}

static int checkout(const char *repository, const char *destination)
{
    char url[1200];
    char error[512];
    ArchiveResult result;
    int ok = 0;

    if (!github_snapshot_url(repository, url, sizeof(url))) {
        fprintf(stderr, "AmiWork: repository must be OWNER/REPO.\n");
        return 0;
    }
    if (!https_download(url, "T:amiwork-repo.zip", error, sizeof(error))) {
        fprintf(stderr, "AmiWork: %s\n", error);
        goto done;
    }
    if (!archive_extract("T:amiwork-repo.zip", destination, &result,
                         error, sizeof(error))) {
        fprintf(stderr, "AmiWork: %s\n", error);
        goto done;
    }
    printf("Checked out %lu files into %s/%s\n", result.files, destination, result.root);
    ok = 1;

done:
    DeleteFile((CONST_STRPTR)"T:amiwork-repo.zip");
    return ok;
}

int main(int argc, char **argv)
{
    char error[512];
    volatile double fpu_check = 1.0;

    fpu_check = fpu_scale((double)argc);
    if (argc == 1) {
        if (!ui_run(error, sizeof(error))) {
            fprintf(stderr, "AmiWork: %s\n", error);
            return 20;
        }
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("AmiWork " AMIWORK_VERSION " (AmigaOS 3.1, 68040+/FPU/MMU, AGA/RTG; FPU check %.2f)\n",
               fpu_check);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        usage(stdout);
        return 0;
    }
    if (argc == 4 && strcmp(argv[1], "--checkout") == 0)
        return checkout(argv[2], argv[3]) ? 0 : 20;
    if (argc == 3 && strcmp(argv[1], "--build") == 0) {
        if (build_compile_language(argv[2], BUILD_LANG_C, error, sizeof(error)))
            return 0;
        fprintf(stderr, "AmiWork: %s\n", error);
        return 20;
    }
    if (argc == 3 && strcmp(argv[1], "--build-cpp") == 0) {
        if (build_compile_language(argv[2], BUILD_LANG_CPP, error, sizeof(error)))
            return 0;
        fprintf(stderr, "AmiWork: %s\n", error);
        return 20;
    }
    if (argc == 4 && strcmp(argv[1], "--build-lang") == 0) {
        BuildLanguage language = build_language_named(argv[2]);
        if (language != BUILD_LANG_INVALID &&
            build_compile_language(argv[3], language, error, sizeof(error)))
            return 0;
        if (language == BUILD_LANG_INVALID)
            fprintf(stderr, "AmiWork: unknown GNU language '%s'.\n", argv[2]);
        else
            fprintf(stderr, "AmiWork: %s\n", error);
        return 20;
    }
    usage(stderr);
    return 20;
}
