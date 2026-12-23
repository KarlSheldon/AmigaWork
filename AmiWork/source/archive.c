#include "archive.h"

#include <stdio.h>
#include <string.h>

#include <proto/dos.h>
#include <dos/dos.h>
#include "vendor/minizip/unzip.h"

static int archive_error(char *error, size_t size, const char *message, const char *name)
{
    if (error && size)
        snprintf(error, size, "%s%s%s", message, name ? " " : "", name ? name : "");
    return 0;
}

int archive_safe_name(const char *name)
{
    const char *component;
    size_t length;
    size_t i;

    if (!name || !*name || *name == '/' || *name == '\\')
        return 0;
    length = strlen(name);
    for (i = 0; i < length; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (ch < 32 || ch == 127 || ch == ':')
            return 0;
    }
    if (name[length - 1U] == '/' || name[length - 1U] == '\\') {
        if (length < 2U || name[length - 2U] == '/' || name[length - 2U] == '\\')
            return 0;
        --length;
    }
    component = name;
    for (i = 0; i <= length; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (i == length || ch == '/' || ch == '\\') {
            size_t component_length = (size_t)(name + i - component);
            if (!component_length)
                return 0;
            if ((component_length == 1 && component[0] == '.') ||
                (component_length == 2 && component[0] == '.' && component[1] == '.'))
                return 0;
            component = name + i + 1U;
        }
    }
    return 1;
}

static int make_directory(const char *path)
{
    if (CreateDir((CONST_STRPTR)path))
        return 1;
    return IoErr() == ERROR_OBJECT_EXISTS;
}

static int parent_directories(const char *destination, const char *name, int directory)
{
    char path[2048];
    size_t i;

    if (snprintf(path, sizeof(path), "%s", destination) >= (int)sizeof(path))
        return 0;
    if (!make_directory(path))
        return 0;
    for (i = 0; name[i]; ++i) {
        if (name[i] == '/') {
            size_t length = strlen(path);
            if (length + i + 1U >= sizeof(path))
                return 0;
            path[length] = '/';
            memcpy(path + length + 1U, name, i);
            path[length + i + 1U] = '\0';
            if (!make_directory(path))
                return 0;
            path[length] = '\0';
        }
    }
    if (directory) {
        if (snprintf(path, sizeof(path), "%s/%s", destination, name) >= (int)sizeof(path))
            return 0;
        while (*path && path[strlen(path) - 1U] == '/')
            path[strlen(path) - 1U] = '\0';
        return make_directory(path);
    }
    return 1;
}

int archive_extract(const char *zip_path, const char *destination,
                    ArchiveResult *result, char *error, size_t error_size)
{
    unzFile zip;
    unz_global_info64 global;
    unsigned long long expanded = 0;
    int status;
    int ok = 0;

    if (result)
        memset(result, 0, sizeof(*result));
    if (!zip_path || !destination || !*destination)
        return archive_error(error, error_size, "Invalid archive destination", NULL);
    zip = unzOpen(zip_path);
    if (!zip)
        return archive_error(error, error_size, "Cannot open ZIP", zip_path);
    if (unzGetGlobalInfo64(zip, &global) != UNZ_OK) {
        archive_error(error, error_size, "Invalid ZIP directory", zip_path);
        goto done;
    }
    if (global.number_entry > ARCHIVE_MAX_ENTRIES) {
        archive_error(error, error_size, "ZIP contains too many entries", NULL);
        goto done;
    }

    status = unzGoToFirstFile(zip);
    while (status == UNZ_OK) {
        unz_file_info64 info;
        char raw_name[1024];
        char name[1024];
        char output[2048];
        size_t i;
        size_t length;
        int directory;
        FILE *file = NULL;
        int current_open = 0;
        int entry_ok = 0;

        if (unzGetCurrentFileInfo64(zip, &info, raw_name, sizeof(raw_name),
                                    NULL, 0, NULL, 0) != UNZ_OK ||
            info.size_filename >= sizeof(raw_name)) {
            archive_error(error, error_size, "Cannot read ZIP entry", NULL);
            goto done;
        }
        if (!archive_safe_name(raw_name)) {
            archive_error(error, error_size, "Unsafe ZIP entry:", raw_name);
            goto done;
        }
        length = strlen(raw_name);
        for (i = 0; i <= length; ++i)
            name[i] = raw_name[i] == '\\' ? '/' : raw_name[i];
        directory = length > 0 && name[length - 1U] == '/';
        if (!parent_directories(destination, name, directory)) {
            archive_error(error, error_size, "Cannot create directory for", name);
            goto done;
        }
        if (result && !result->root[0]) {
            const char *slash = strchr(name, '/');
            size_t root_length = slash ? (size_t)(slash - name) : strlen(name);
            if (root_length >= sizeof(result->root)) {
                archive_error(error, error_size, "ZIP root name is too long", NULL);
                goto done;
            }
            memcpy(result->root, name, root_length);
            result->root[root_length] = '\0';
        }
        expanded += info.uncompressed_size;
        if (expanded > ARCHIVE_MAX_EXPANDED) {
            archive_error(error, error_size, "ZIP expands beyond 512 MiB", NULL);
            goto done;
        }
        if (!directory) {
            unsigned char buffer[16384];
            int count;
            unsigned long long written = 0;

            if (snprintf(output, sizeof(output), "%s/%s", destination, name) >=
                (int)sizeof(output)) {
                archive_error(error, error_size, "Output path is too long", NULL);
                goto done;
            }
            if (unzOpenCurrentFile(zip) != UNZ_OK) {
                archive_error(error, error_size, "Cannot open compressed entry", name);
                goto done;
            }
            current_open = 1;
            file = fopen(output, "wb");
            if (!file) {
                archive_error(error, error_size, "Cannot create", output);
                goto entry_done;
            }
            while ((count = unzReadCurrentFile(zip, buffer, sizeof(buffer))) > 0) {
                if (fwrite(buffer, 1, (size_t)count, file) != (size_t)count) {
                    archive_error(error, error_size, "Cannot write", output);
                    goto entry_done;
                }
                written += (unsigned long)count;
                if (written > ARCHIVE_MAX_EXPANDED) {
                    archive_error(error, error_size, "Expanded entry is too large", name);
                    goto entry_done;
                }
            }
            if (count < 0) {
                archive_error(error, error_size, "Damaged compressed entry", name);
                goto entry_done;
            }
            if (fclose(file) != 0) {
                file = NULL;
                archive_error(error, error_size, "Cannot finish", output);
                goto entry_done;
            }
            file = NULL;
            if (unzCloseCurrentFile(zip) != UNZ_OK) {
                current_open = 0;
                archive_error(error, error_size, "CRC check failed for", name);
                goto done;
            }
            current_open = 0;
            if (result)
                result->files++;
            entry_ok = 1;

entry_done:
            if (file)
                fclose(file);
            if (current_open)
                unzCloseCurrentFile(zip);
            if (!entry_ok)
                goto done;
        }
        status = unzGoToNextFile(zip);
    }
    if (status != UNZ_END_OF_LIST_OF_FILE) {
        archive_error(error, error_size, "Cannot enumerate ZIP", NULL);
        goto done;
    }
    ok = 1;

done:
    unzClose(zip);
    if (ok && error && error_size)
        error[0] = '\0';
    return ok;
}
