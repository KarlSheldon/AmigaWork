#ifndef AMIPASCAL_HISTORY_H
#define AMIPASCAL_HISTORY_H

#include "document.h"

#define AP_HISTORY_ACTIONS 256U
#define AP_HISTORY_BYTES (4U * 1024U * 1024U)

typedef struct {
    char *before;
    char *after;
    size_t before_length;
    size_t after_length;
    size_t before_cursor;
    size_t after_cursor;
    int before_modified;
    int after_modified;
} ApHistoryEntry;

typedef struct {
    ApHistoryEntry *entries;
    size_t count;
    size_t position;
    size_t bytes;
    char *before;
    size_t before_length;
    size_t before_cursor;
    int before_modified;
    int active;
    char *after;
    size_t after_length;
    size_t after_cursor;
    int after_modified;
    int after_valid;
    char *clipboard;
    size_t clipboard_length;
} ApHistory;

int ap_history_init(ApHistory *history);
void ap_history_free(ApHistory *history);
int ap_history_begin(ApHistory *history, const ApDocument *doc);
int ap_history_record(ApHistory *history, const ApDocument *doc);
int ap_history_end(ApHistory *history);
int ap_undo(ApHistory *history, ApDocument *doc);
int ap_redo(ApHistory *history, ApDocument *doc);
int ap_clipboard_set(ApHistory *history, const char *text, size_t length);
const char *ap_clipboard_get(const ApHistory *history);

#endif
