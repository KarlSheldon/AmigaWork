#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../archive.h"

static int file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    fclose(file);
    return 1;
}

int main(void)
{
    ArchiveResult result;
    char error[256];

    assert(archive_safe_name("repo/src/main.c"));
    assert(archive_safe_name("repo\\main.c"));
    assert(archive_safe_name("repo-main/"));
    assert(!archive_safe_name("../x"));
    assert(!archive_safe_name("/x"));
    assert(!archive_safe_name("RAM:x"));
    assert(!archive_safe_name("a/../../x"));
    assert(!archive_safe_name("a//x"));
    assert(!archive_safe_name("./x"));
    assert(!archive_safe_name("a/\r/x"));

    memset(&result, 0, sizeof(result));
    assert(archive_extract("TEST:good.zip", "TEST:out", &result, error, sizeof(error)));
    assert(result.files == 2);
    assert(strcmp(result.root, "repo-main") == 0);
    assert(file_exists("TEST:out/repo-main/README.md"));
    assert(file_exists("TEST:out/repo-main/src/hello.c"));

    memset(&result, 0, sizeof(result));
    assert(!archive_extract("TEST:evil.zip", "TEST:evil-out", &result, error, sizeof(error)));
    assert(error[0] != '\0');
    assert(!file_exists("TEST:escaped.txt"));
    assert(!file_exists("TEST:evil-out/escaped.txt"));

    puts("All AmiWork archive tests passed.");
    return 0;
}
