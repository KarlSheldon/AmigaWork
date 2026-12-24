#include "project.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AP_PROJECT_OWNED 0x41504a31UL

static int owned(const ApProject *project)
{
    return project != NULL && project->ownership == AP_PROJECT_OWNED;
}

int ap_path_valid(const char *path)
{
    static const char special[] = { '"', '>', '<', '|', ';', '&', '`', '*', '?', '#', '[', ']', '\0' };
    size_t i;
    size_t length;

    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    length = strlen(path);
    if (length >= AP_PATH_MAX) {
        return 0;
    }
    for (i = 0U; i < length; ++i) {
        unsigned char c = (unsigned char)path[i];
        if (c < 0x20U || c > 0x7eU || strchr(special, c) != NULL) {
            return 0;
        }
    }
    return 1;
}

static int set_path(char *destination, const char *path, int allow_empty)
{
    size_t length;

    if (allow_empty && path != NULL && path[0] == '\0') {
        destination[0] = '\0';
        return 1;
    }
    if (!ap_path_valid(path)) {
        return 0;
    }
    length = strlen(path);
    memcpy(destination, path, length + 1U);
    return 1;
}

int ap_project_init(ApProject *project)
{
    if (project == NULL) {
        return 0;
    }
    memset(project, 0, sizeof(*project));
    project->unit_paths = (char (*)[AP_PATH_MAX])calloc(AP_PROJECT_MAX_PATHS,
                                                        sizeof(*project->unit_paths));
    project->include_paths = (char (*)[AP_PATH_MAX])calloc(AP_PROJECT_MAX_PATHS,
                                                           sizeof(*project->include_paths));
    project->defines = (char (*)[AP_DEFINE_MAX])calloc(AP_PROJECT_MAX_DEFINES,
                                                       sizeof(*project->defines));
    if (project->unit_paths == NULL || project->include_paths == NULL || project->defines == NULL) {
        free(project->unit_paths);
        free(project->include_paths);
        free(project->defines);
        memset(project, 0, sizeof(*project));
        return 0;
    }
    memcpy(project->compiler, "FPC:fpc", sizeof("FPC:fpc"));
    project->mode = AP_MODE_TP;
    project->profile = AP_PROFILE_DEBUG;
    project->ownership = AP_PROJECT_OWNED;
    return 1;
}

void ap_project_free(ApProject *project)
{
    if (!owned(project)) {
        return;
    }
    free(project->unit_paths);
    free(project->include_paths);
    free(project->defines);
    memset(project, 0, sizeof(*project));
}

int ap_project_set_source(ApProject *project, const char *path)
{
    return owned(project) && set_path(project->source, path, 0);
}

int ap_project_set_compiler(ApProject *project, const char *path)
{
    return owned(project) && set_path(project->compiler, path, 0);
}

int ap_project_set_output(ApProject *project, const char *path)
{
    return owned(project) && set_path(project->output, path, 0);
}

static int duplicate_path(char (*paths)[AP_PATH_MAX], size_t count, const char *path)
{
    size_t i;
    for (i = 0U; i < count; ++i) {
        if (strcmp(paths[i], path) == 0) {
            return 1;
        }
    }
    return 0;
}

int ap_project_add_path(ApProject *project, ApPathKind kind, const char *path)
{
    char (*paths)[AP_PATH_MAX];
    size_t *count;
    size_t length;

    if (!owned(project) || !ap_path_valid(path)) {
        return 0;
    }
    if (kind == AP_PATH_UNIT) {
        paths = project->unit_paths;
        count = &project->unit_count;
    } else if (kind == AP_PATH_INCLUDE) {
        paths = project->include_paths;
        count = &project->include_count;
    } else {
        return 0;
    }
    if (*count == AP_PROJECT_MAX_PATHS || duplicate_path(paths, *count, path)) {
        return 0;
    }
    length = strlen(path);
    memcpy(paths[*count], path, length + 1U);
    ++*count;
    return 1;
}

static int define_valid(const char *name)
{
    size_t i;
    size_t length;
    unsigned char c;

    if (name == NULL) {
        return 0;
    }
    length = strlen(name);
    if (length == 0U || length >= AP_DEFINE_MAX) {
        return 0;
    }
    c = (unsigned char)name[0];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) {
        return 0;
    }
    for (i = 1U; i < length; ++i) {
        c = (unsigned char)name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) {
            return 0;
        }
    }
    return 1;
}

int ap_project_add_define(ApProject *project, const char *name)
{
    size_t i;
    size_t length;

    if (!owned(project) || !define_valid(name) || project->define_count == AP_PROJECT_MAX_DEFINES) {
        return 0;
    }
    for (i = 0U; i < project->define_count; ++i) {
        if (strcmp(project->defines[i], name) == 0) {
            return 0;
        }
    }
    length = strlen(name);
    memcpy(project->defines[project->define_count], name, length + 1U);
    ++project->define_count;
    return 1;
}

static int read_project_file(const char *path, char **contents, size_t *length)
{
    FILE *file;
    char *buffer;
    long size;

    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0L, SEEK_END) != 0 || (size = ftell(file)) < 0L ||
        (unsigned long)size > AP_PROJECT_FILE_LIMIT || fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    buffer = (char *)malloc((size_t)size + 1U);
    if (buffer == NULL) {
        fclose(file);
        return 0;
    }
    if (size != 0L && fread(buffer, 1U, (size_t)size, file) != (size_t)size) {
        free(buffer);
        fclose(file);
        return 0;
    }
    if (fclose(file) != 0) {
        free(buffer);
        return 0;
    }
    buffer[size] = '\0';
    *contents = buffer;
    *length = (size_t)size;
    return 1;
}

static int key_equals(const char *key, size_t length, const char *expected)
{
    return strlen(expected) == length && memcmp(key, expected, length) == 0;
}

static int parse_project(ApProject *project, char *contents, size_t length)
{
    enum {
        SEEN_VERSION = 1U << 0,
        SEEN_SOURCE = 1U << 1,
        SEEN_COMPILER = 1U << 2,
        SEEN_MODE = 1U << 3,
        SEEN_PROFILE = 1U << 4,
        SEEN_OUTPUT = 1U << 5
    };
    size_t offset = 0U;
    unsigned int seen = 0U;

    while (offset < length) {
        size_t start = offset;
        size_t end;
        size_t line_end;
        size_t equals;
        size_t i;
        unsigned int singleton = 0U;
        char *key;
        char *value;

        while (offset < length && contents[offset] != '\n') {
            ++offset;
        }
        end = offset;
        line_end = end;
        if (line_end > start && contents[line_end - 1U] == '\r') {
            --line_end;
        }
        if (line_end == start) {
            return 0;
        }
        for (i = start; i < line_end; ++i) {
            unsigned char c = (unsigned char)contents[i];
            if (c < 0x20U || c > 0x7eU) {
                return 0;
            }
        }
        contents[line_end] = '\0';
        key = contents + start;
        equals = start;
        while (equals < line_end && contents[equals] != '=') {
            ++equals;
        }
        if (equals == start || equals == line_end) {
            return 0;
        }
        contents[equals] = '\0';
        value = contents + equals + 1U;
        if (key_equals(key, equals - start, "version")) {
            singleton = SEEN_VERSION;
            if (strcmp(value, "1") != 0) {
                return 0;
            }
        } else if (key_equals(key, equals - start, "source")) {
            singleton = SEEN_SOURCE;
            if (!set_path(project->source, value, 1)) {
                return 0;
            }
        } else if (key_equals(key, equals - start, "compiler")) {
            singleton = SEEN_COMPILER;
            if (!set_path(project->compiler, value, 0)) {
                return 0;
            }
        } else if (key_equals(key, equals - start, "mode")) {
            singleton = SEEN_MODE;
            if (strcmp(value, "tp") == 0) {
                project->mode = AP_MODE_TP;
            } else if (strcmp(value, "objfpc") == 0) {
                project->mode = AP_MODE_OBJFPC;
            } else {
                return 0;
            }
        } else if (key_equals(key, equals - start, "profile")) {
            singleton = SEEN_PROFILE;
            if (strcmp(value, "debug") == 0) {
                project->profile = AP_PROFILE_DEBUG;
            } else if (strcmp(value, "release") == 0) {
                project->profile = AP_PROFILE_RELEASE;
            } else {
                return 0;
            }
        } else if (key_equals(key, equals - start, "output")) {
            singleton = SEEN_OUTPUT;
            if (!set_path(project->output, value, 1)) {
                return 0;
            }
        } else if (key_equals(key, equals - start, "unit")) {
            if (!ap_project_add_path(project, AP_PATH_UNIT, value)) {
                return 0;
            }
        } else if (key_equals(key, equals - start, "include")) {
            if (!ap_project_add_path(project, AP_PATH_INCLUDE, value)) {
                return 0;
            }
        } else if (key_equals(key, equals - start, "define")) {
            if (!ap_project_add_define(project, value)) {
                return 0;
            }
        } else {
            return 0;
        }
        if (singleton != 0U) {
            if ((seen & singleton) != 0U) {
                return 0;
            }
            seen |= singleton;
        }
        if (offset < length) {
            ++offset;
        }
    }
    return (seen & SEEN_VERSION) != 0U;
}

int ap_project_load(ApProject *project, const char *path)
{
    ApProject loaded;
    char *contents = NULL;
    size_t length = 0U;
    int had_owner;
    int success;

    if (project == NULL || path == NULL) {
        return 0;
    }
    had_owner = owned(project);
    if (!ap_project_init(&loaded)) {
        return 0;
    }
    success = read_project_file(path, &contents, &length) &&
              parse_project(&loaded, contents, length);
    free(contents);
    if (!success) {
        ap_project_free(&loaded);
        if (!had_owner) {
            ap_project_init(project);
        }
        return 0;
    }
    if (had_owner) {
        ap_project_free(project);
    }
    *project = loaded;
    return 1;
}

static int project_valid(const ApProject *project)
{
    size_t i;

    if (!owned(project) || !ap_path_valid(project->compiler) ||
        (project->source[0] != '\0' && !ap_path_valid(project->source)) ||
        (project->output[0] != '\0' && !ap_path_valid(project->output)) ||
        (project->mode != AP_MODE_TP && project->mode != AP_MODE_OBJFPC) ||
        (project->profile != AP_PROFILE_DEBUG && project->profile != AP_PROFILE_RELEASE) ||
        project->unit_count > AP_PROJECT_MAX_PATHS ||
        project->include_count > AP_PROJECT_MAX_PATHS ||
        project->define_count > AP_PROJECT_MAX_DEFINES) {
        return 0;
    }
    for (i = 0U; i < project->unit_count; ++i) {
        if (!ap_path_valid(project->unit_paths[i])) {
            return 0;
        }
    }
    for (i = 0U; i < project->include_count; ++i) {
        if (!ap_path_valid(project->include_paths[i])) {
            return 0;
        }
    }
    for (i = 0U; i < project->define_count; ++i) {
        if (!define_valid(project->defines[i])) {
            return 0;
        }
    }
    return 1;
}

int ap_project_save(const ApProject *project, const char *path)
{
    static const char temporary[] = "T:amipascal-project.tmp";
    FILE *file;
    const char *mode;
    const char *profile;
    size_t i;
    int failed = 0;

    if (!project_valid(project) || path == NULL) {
        return 0;
    }
    mode = project->mode == AP_MODE_TP ? "tp" : "objfpc";
    profile = project->profile == AP_PROFILE_DEBUG ? "debug" : "release";
    file = fopen(temporary, "wb");
    if (file == NULL) {
        return 0;
    }
    if (fprintf(file, "version=1\nsource=%s\ncompiler=%s\nmode=%s\nprofile=%s\noutput=%s\n",
                project->source, project->compiler, mode, profile, project->output) < 0) {
        failed = 1;
    }
    for (i = 0U; !failed && i < project->unit_count; ++i) {
        failed = fprintf(file, "unit=%s\n", project->unit_paths[i]) < 0;
    }
    for (i = 0U; !failed && i < project->include_count; ++i) {
        failed = fprintf(file, "include=%s\n", project->include_paths[i]) < 0;
    }
    for (i = 0U; !failed && i < project->define_count; ++i) {
        failed = fprintf(file, "define=%s\n", project->defines[i]) < 0;
    }
    if (fclose(file) != 0) {
        failed = 1;
    }
    if (failed) {
        remove(temporary);
        return 0;
    }
    remove(path);
    if (rename(temporary, path) != 0) {
        remove(temporary);
        return 0;
    }
    return 1;
}
