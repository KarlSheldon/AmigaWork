#include "history.h"

#include <stdlib.h>
#include <string.h>

static char *copy_text(const char *text, size_t length)
{
    char *copy = (char *)malloc(length + 1U);
    if (copy == NULL) {
        return NULL;
    }
    if (length != 0U) {
        memcpy(copy, text, length);
    }
    copy[length] = '\0';
    return copy;
}

static void free_entry(ApHistoryEntry *entry)
{
    free(entry->before);
    free(entry->after);
    memset(entry, 0, sizeof(*entry));
}

static size_t entry_bytes(const ApHistoryEntry *entry)
{
    return entry->before_length + entry->after_length + 2U;
}

static void discard_pending(ApHistory *history)
{
    free(history->before);
    free(history->after);
    history->before = NULL;
    history->after = NULL;
    history->before_length = 0U;
    history->after_length = 0U;
    history->before_cursor = 0U;
    history->after_cursor = 0U;
    history->before_modified = 0;
    history->after_modified = 0;
    history->active = 0;
    history->after_valid = 0;
}

int ap_history_init(ApHistory *history)
{
    if (history == NULL) {
        return 0;
    }
    memset(history, 0, sizeof(*history));
    history->entries = (ApHistoryEntry *)calloc(AP_HISTORY_ACTIONS,
                                                 sizeof(ApHistoryEntry));
    history->clipboard = (char *)malloc(1U);
    if (history->entries == NULL || history->clipboard == NULL) {
        free(history->entries);
        free(history->clipboard);
        memset(history, 0, sizeof(*history));
        return 0;
    }
    history->clipboard[0] = '\0';
    return 1;
}

void ap_history_free(ApHistory *history)
{
    size_t i;

    if (history == NULL) {
        return;
    }
    for (i = 0U; i < history->count; ++i) {
        free_entry(&history->entries[i]);
    }
    free(history->entries);
    free(history->clipboard);
    discard_pending(history);
    history->entries = NULL;
    history->clipboard = NULL;
    history->count = 0U;
    history->position = 0U;
    history->bytes = 0U;
    history->clipboard_length = 0U;
}

int ap_history_begin(ApHistory *history, const ApDocument *doc)
{
    if (history == NULL || history->entries == NULL || doc == NULL || doc->text == NULL) {
        return 0;
    }
    discard_pending(history);
    history->before = copy_text(doc->text, doc->length);
    if (history->before == NULL) {
        return 0;
    }
    history->before_length = doc->length;
    history->before_cursor = doc->cursor;
    history->before_modified = doc->modified;
    history->active = 1;
    return 1;
}

int ap_history_record(ApHistory *history, const ApDocument *doc)
{
    char *after;

    if (history == NULL || !history->active || doc == NULL || doc->text == NULL) {
        return 0;
    }
    after = copy_text(doc->text, doc->length);
    if (after == NULL) {
        return 0;
    }
    free(history->after);
    history->after = after;
    history->after_length = doc->length;
    history->after_cursor = doc->cursor;
    history->after_modified = doc->modified;
    history->after_valid = 1;
    return 1;
}

int ap_history_end(ApHistory *history)
{
    ApHistoryEntry transaction;
    ApHistoryEntry *destination;
    size_t bytes;

    if (history == NULL || !history->active || !history->after_valid) {
        return 0;
    }
    if (history->before_length == history->after_length &&
        history->before_cursor == history->after_cursor &&
        (history->before_length == 0U ||
         memcmp(history->before, history->after, history->before_length) == 0)) {
        discard_pending(history);
        return 1;
    }
    while (history->count > history->position) {
        --history->count;
        history->bytes -= entry_bytes(&history->entries[history->count]);
        free_entry(&history->entries[history->count]);
    }
    memset(&transaction, 0, sizeof(transaction));
    transaction.before = history->before;
    transaction.after = history->after;
    transaction.before_length = history->before_length;
    transaction.after_length = history->after_length;
    transaction.before_cursor = history->before_cursor;
    transaction.after_cursor = history->after_cursor;
    transaction.before_modified = history->before_modified;
    transaction.after_modified = history->after_modified;
    bytes = entry_bytes(&transaction);
    while (history->count != 0U &&
           (history->count == AP_HISTORY_ACTIONS || history->bytes + bytes > AP_HISTORY_BYTES)) {
        history->bytes -= entry_bytes(&history->entries[0]);
        free_entry(&history->entries[0]);
        --history->count;
        if (history->count != 0U) {
            memmove(&history->entries[0], &history->entries[1],
                    history->count * sizeof(ApHistoryEntry));
        }
        memset(&history->entries[history->count], 0, sizeof(ApHistoryEntry));
        if (history->position != 0U) {
            --history->position;
        }
    }
    if (bytes > AP_HISTORY_BYTES) {
        discard_pending(history);
        return 0;
    }
    destination = &history->entries[history->count];
    *destination = transaction;
    ++history->count;
    history->position = history->count;
    history->bytes += bytes;
    history->before = NULL;
    history->after = NULL;
    discard_pending(history);
    return 1;
}

int ap_undo(ApHistory *history, ApDocument *doc)
{
    ApHistoryEntry *entry;

    if (history == NULL || doc == NULL || history->position == 0U) {
        return 0;
    }
    entry = &history->entries[history->position - 1U];
    if (!ap_doc_set(doc, entry->before, entry->before_length)) {
        return 0;
    }
    doc->cursor = entry->before_cursor;
    doc->modified = entry->before_modified;
    --history->position;
    return 1;
}

int ap_redo(ApHistory *history, ApDocument *doc)
{
    ApHistoryEntry *entry;

    if (history == NULL || doc == NULL || history->position >= history->count) {
        return 0;
    }
    entry = &history->entries[history->position];
    if (!ap_doc_set(doc, entry->after, entry->after_length)) {
        return 0;
    }
    doc->cursor = entry->after_cursor;
    doc->modified = entry->after_modified;
    ++history->position;
    return 1;
}

int ap_clipboard_set(ApHistory *history, const char *text, size_t length)
{
    char *copy;

    if (history == NULL || length > AP_DOC_LIMIT || (text == NULL && length != 0U) ||
        (length != 0U && memchr(text, '\0', length) != NULL)) {
        return 0;
    }
    copy = copy_text(text, length);
    if (copy == NULL) {
        return 0;
    }
    free(history->clipboard);
    history->clipboard = copy;
    history->clipboard_length = length;
    return 1;
}

const char *ap_clipboard_get(const ApHistory *history)
{
    return history == NULL ? NULL : history->clipboard;
}
