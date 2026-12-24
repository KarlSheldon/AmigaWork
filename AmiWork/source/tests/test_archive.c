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

    {
        ArchiveJob job;
        ArchiveSlice slice;
        unsigned long guard = 0;
        assert(archive_open(&job, "TEST:good.zip", "TEST:sliced-out", error, sizeof(error)));
        while ((slice = archive_extract_slice(&job, 1, 3)) == ARCHIVE_SLICE_MORE) {
            assert(job.entries_done <= job.entries_total);
            assert(job.bytes_this_slice <= 3);
            assert(++guard < 100000);
        }
        assert(slice == ARCHIVE_SLICE_DONE);
        assert(job.result.files == 2 && job.entries_done == job.entries_total);
        assert(file_exists("TEST:sliced-out/repo-main/README.md"));
        assert(file_exists("TEST:sliced-out/repo-main/src/hello.c"));
        archive_cancel(&job);
        archive_free(&job);
    }

    memset(&result, 0, sizeof(result));
    assert(!archive_extract("TEST:evil.zip", "TEST:evil-out", &result, error, sizeof(error)));
    assert(error[0] != '\0');
    assert(!file_exists("TEST:escaped.txt"));
    assert(!file_exists("TEST:evil-out/escaped.txt"));

    puts("All AmiWork archive tests passed.");
    return 0;
}
