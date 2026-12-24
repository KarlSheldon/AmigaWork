#ifndef AMIWORK_ARCHIVE_H
#define AMIWORK_ARCHIVE_H

#include <stddef.h>

#define ARCHIVE_MAX_ENTRIES 10000UL
#define ARCHIVE_MAX_EXPANDED (512ULL * 1024ULL * 1024ULL)

typedef struct {
    unsigned long files;
    char root[256];
} ArchiveResult;

typedef enum ArchiveSlice {
    ARCHIVE_SLICE_ERROR = -1,
    ARCHIVE_SLICE_MORE = 0,
    ARCHIVE_SLICE_DONE = 1
} ArchiveSlice;

typedef struct ArchiveJob {
    void *zip;
    void *file;
    char destination[1024];
    char current_name[1024];
    char output[2048];
    char error[512];
    ArchiveResult result;
    unsigned long entries_done;
    unsigned long entries_total;
    unsigned long bytes_this_slice;
    unsigned long long expanded;
    int entry_open;
    int need_next;
    int at_end;
    int cancelled;
    int failed;
} ArchiveJob;

int archive_open(ArchiveJob *job, const char *zip_path, const char *destination,
                 char *error, size_t error_size);
ArchiveSlice archive_extract_slice(ArchiveJob *job, unsigned long max_entries,
                                   unsigned long max_bytes);
void archive_cancel(ArchiveJob *job);
void archive_free(ArchiveJob *job);

int archive_safe_name(const char *name);
int archive_extract(const char *zip_path, const char *destination,
                    ArchiveResult *result, char *error, size_t error_size);

#endif
