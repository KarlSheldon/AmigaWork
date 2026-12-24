#include <stdio.h>
#include <string.h>

#include <proto/exec.h>
#include <dos/dos.h>

#include "ui.h"
#include "checkout.h"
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
    Checkout job;
    CheckoutState state;
    int ok = 0;

    if (!checkout_start(&job, repository, destination)) {
        fprintf(stderr, "AmiWork: %s\n", job.error);
        checkout_free(&job);
        return 0;
    }
    while ((state = checkout_poll(&job)) == CHECKOUT_DOWNLOAD || state == CHECKOUT_EXTRACT) {
        if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) {
            checkout_cancel(&job);
            break;
        }
    }
    if (state == CHECKOUT_DONE) {
        printf("Checked out %lu files into %s/%s\n",
               job.result.files, destination, job.result.root);
        ok = 1;
    } else {
        fprintf(stderr, "AmiWork: %s\n", job.error);
    }
    checkout_free(&job);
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
