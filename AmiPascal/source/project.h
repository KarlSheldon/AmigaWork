#ifndef AMIPASCAL_PROJECT_H
#define AMIPASCAL_PROJECT_H

#include <stddef.h>

#define AP_PATH_MAX 1024U
#define AP_DEFINE_MAX 128U
#define AP_PROJECT_MAX_PATHS 16U
#define AP_PROJECT_MAX_DEFINES 32U
#define AP_PROJECT_FILE_LIMIT (64U * 1024U)

typedef enum {
    AP_MODE_TP = 0,
    AP_MODE_OBJFPC
} ApMode;

typedef enum {
    AP_PROFILE_DEBUG = 0,
    AP_PROFILE_RELEASE
} ApProfile;

typedef enum {
    AP_PATH_UNIT = 0,
    AP_PATH_INCLUDE
} ApPathKind;

typedef struct {
    unsigned long ownership;
    char source[AP_PATH_MAX];
    char compiler[AP_PATH_MAX];
    char output[AP_PATH_MAX];
    ApMode mode;
    ApProfile profile;
    char (*unit_paths)[AP_PATH_MAX];
    char (*include_paths)[AP_PATH_MAX];
    char (*defines)[AP_DEFINE_MAX];
    size_t unit_count;
    size_t include_count;
    size_t define_count;
} ApProject;

int ap_project_init(ApProject *project);
void ap_project_free(ApProject *project);
int ap_project_set_source(ApProject *project, const char *path);
int ap_project_set_compiler(ApProject *project, const char *path);
int ap_project_set_output(ApProject *project, const char *path);
int ap_project_add_path(ApProject *project, ApPathKind kind, const char *path);
int ap_project_add_define(ApProject *project, const char *name);
int ap_project_load(ApProject *project, const char *path);
int ap_project_save(const ApProject *project, const char *path);
int ap_path_valid(const char *path);

#endif
