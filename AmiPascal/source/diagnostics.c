#include "diagnostics.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static void copy_text(char *destination, size_t capacity, const char *text, size_t length)
{
    if (length >= capacity) {
        length = capacity - 1U;
    }
    if (length != 0U) {
        memcpy(destination, text, length);
    }
    destination[length] = '\0';
}

static int decimal(const char *text, size_t length, unsigned long *value)
{
    size_t i;
    unsigned long result = 0UL;

    if (length == 0U) {
        return 0;
    }
    for (i = 0U; i < length; ++i) {
        unsigned long digit;
        if (text[i] < '0' || text[i] > '9') {
            return 0;
        }
        digit = (unsigned long)(text[i] - '0');
        if (result > (ULONG_MAX - digit) / 10UL) {
            return 0;
        }
        result = result * 10UL + digit;
    }
    if (result == 0UL) {
        return 0;
    }
    *value = result;
    return 1;
}

static int severity_token(const char *text, size_t length, int gcc,
                          ApSeverity *severity, size_t *token_length)
{
    static const char *const fpc_tokens[] = { " Error:", " Warning:", " Note:", " Hint:" };
    static const char *const gcc_tokens[] = { ": error:", ": warning:", ": note:" };
    static const ApSeverity fpc_values[] = {
        AP_SEVERITY_ERROR, AP_SEVERITY_WARNING, AP_SEVERITY_NOTE, AP_SEVERITY_HINT
    };
    static const ApSeverity gcc_values[] = {
        AP_SEVERITY_ERROR, AP_SEVERITY_WARNING, AP_SEVERITY_NOTE
    };
    size_t count = gcc ? sizeof(gcc_tokens) / sizeof(gcc_tokens[0])
                       : sizeof(fpc_tokens) / sizeof(fpc_tokens[0]);
    size_t i;

    for (i = 0U; i < count; ++i) {
        const char *token = gcc ? gcc_tokens[i] : fpc_tokens[i];
        size_t size = strlen(token);
        if (length >= size && memcmp(text, token, size) == 0) {
            *severity = gcc ? gcc_values[i] : fpc_values[i];
            *token_length = size;
            return 1;
        }
    }
    return 0;
}

static void store_diagnostic(ApDiagnostic *item, const char *path, size_t path_length,
                             unsigned long line, unsigned long column, ApSeverity severity,
                             const char *message, size_t message_length)
{
    memset(item, 0, sizeof(*item));
    if (path != NULL && path_length != 0U) {
        copy_text(item->path, sizeof(item->path), path, path_length);
    }
    item->line = line;
    item->column = column;
    item->severity = severity;
    copy_text(item->message, sizeof(item->message), message, message_length);
}

static int parse_fpc(const char *line, size_t length, ApDiagnostic *item)
{
    size_t close;

    for (close = 1U; close < length; ++close) {
        ApSeverity severity;
        size_t token_length;
        size_t open;
        size_t comma;
        size_t message;
        unsigned long line_number;
        unsigned long column_number;

        if (line[close] != ')' ||
            !severity_token(line + close + 1U, length - close - 1U, 0,
                            &severity, &token_length)) {
            continue;
        }
        open = close;
        while (open != 0U && line[open - 1U] != '(') {
            --open;
        }
        if (open == 0U) {
            return 0;
        }
        --open;
        if (open == 0U || open >= AP_DIAGNOSTIC_PATH_MAX) {
            return 0;
        }
        comma = open + 1U;
        while (comma < close && line[comma] != ',') {
            ++comma;
        }
        if (comma == close ||
            !decimal(line + open + 1U, comma - open - 1U, &line_number) ||
            !decimal(line + comma + 1U, close - comma - 1U, &column_number)) {
            return 0;
        }
        message = close + 1U + token_length;
        if (message < length && line[message] == ' ') {
            ++message;
        }
        store_diagnostic(item, line, open, line_number, column_number, severity,
                         line + message, length - message);
        return 1;
    }
    return 0;
}

static int parse_gcc(const char *line, size_t length, ApDiagnostic *item)
{
    size_t marker;

    for (marker = 1U; marker < length; ++marker) {
        ApSeverity severity;
        size_t token_length;
        size_t column_colon;
        size_t line_colon;
        size_t message;
        unsigned long line_number;
        unsigned long column_number;

        if (line[marker] != ':' ||
            !severity_token(line + marker, length - marker, 1, &severity, &token_length)) {
            continue;
        }
        column_colon = marker;
        while (column_colon != 0U && line[column_colon - 1U] != ':') {
            --column_colon;
        }
        if (column_colon == 0U) {
            return 0;
        }
        --column_colon;
        line_colon = column_colon;
        while (line_colon != 0U && line[line_colon - 1U] != ':') {
            --line_colon;
        }
        if (line_colon == 0U) {
            return 0;
        }
        --line_colon;
        if (line_colon == 0U || line_colon >= AP_DIAGNOSTIC_PATH_MAX ||
            !decimal(line + line_colon + 1U, column_colon - line_colon - 1U, &line_number) ||
            !decimal(line + column_colon + 1U, marker - column_colon - 1U, &column_number)) {
            return 0;
        }
        message = marker + token_length;
        if (message < length && line[message] == ' ') {
            ++message;
        }
        store_diagnostic(item, line, line_colon, line_number, column_number, severity,
                         line + message, length - message);
        return 1;
    }
    return 0;
}

int ap_diagnostics_init(ApDiagnostics *list)
{
    if (list == NULL) {
        return 0;
    }
    list->items = (ApDiagnostic *)calloc(AP_DIAGNOSTICS_LIMIT, sizeof(ApDiagnostic));
    list->count = 0U;
    return list->items != NULL;
}

void ap_diagnostics_free(ApDiagnostics *list)
{
    if (list == NULL) {
        return;
    }
    free(list->items);
    list->items = NULL;
    list->count = 0U;
}

int ap_diagnostics_parse(ApDiagnostics *list, const char *text)
{
    size_t offset = 0U;
    size_t length;

    if (list == NULL || list->items == NULL || text == NULL) {
        return 0;
    }
    list->count = 0U;
    length = strlen(text);
    while (offset < length && list->count < AP_DIAGNOSTICS_LIMIT) {
        size_t end = offset;
        size_t line_length;
        ApDiagnostic *item = &list->items[list->count];

        while (end < length && text[end] != '\n') {
            ++end;
        }
        line_length = end - offset;
        if (line_length != 0U && text[offset + line_length - 1U] == '\r') {
            --line_length;
        }
        if (line_length != 0U) {
            if (!parse_fpc(text + offset, line_length, item) &&
                !parse_gcc(text + offset, line_length, item)) {
                store_diagnostic(item, NULL, 0U, 0UL, 0UL, AP_SEVERITY_INFO,
                                 text + offset, line_length);
            }
            ++list->count;
        }
        offset = end < length ? end + 1U : end;
    }
    return 1;
}

ApDiagnostic *ap_diagnostic_at(ApDiagnostics *list, size_t index)
{
    if (list == NULL || index >= list->count) {
        return NULL;
    }
    return &list->items[index];
}
