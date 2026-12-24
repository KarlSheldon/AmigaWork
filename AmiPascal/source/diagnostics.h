#ifndef AMIPASCAL_DIAGNOSTICS_H
#define AMIPASCAL_DIAGNOSTICS_H

#include <stddef.h>

#define AP_DIAGNOSTICS_LIMIT 512U
#define AP_DIAGNOSTIC_MESSAGE_MAX 1024U
#define AP_DIAGNOSTIC_PATH_MAX 1024U

typedef enum {
    AP_SEVERITY_INFO = 0,
    AP_SEVERITY_ERROR,
    AP_SEVERITY_WARNING,
    AP_SEVERITY_NOTE,
    AP_SEVERITY_HINT
} ApSeverity;

typedef struct {
    char path[AP_DIAGNOSTIC_PATH_MAX];
    unsigned long line;
    unsigned long column;
    ApSeverity severity;
    char message[AP_DIAGNOSTIC_MESSAGE_MAX];
} ApDiagnostic;

typedef struct {
    ApDiagnostic *items;
    size_t count;
} ApDiagnostics;

int ap_diagnostics_init(ApDiagnostics *list);
void ap_diagnostics_free(ApDiagnostics *list);
int ap_diagnostics_parse(ApDiagnostics *list, const char *text);
ApDiagnostic *ap_diagnostic_at(ApDiagnostics *list, size_t index);

#endif
