#ifndef AMIPASCAL_DOCUMENT_H
#define AMIPASCAL_DOCUMENT_H

#include <stddef.h>

#define AP_DOC_LIMIT (1024U * 1024U)
#define AP_DOC_NPOS ((size_t)-1)

typedef struct {
    char *text;
    size_t length;
    size_t capacity;
    size_t cursor;
    size_t scroll;
    int modified;
} ApDocument;

int ap_doc_init(ApDocument *doc);
void ap_doc_free(ApDocument *doc);
int ap_doc_set(ApDocument *doc, const char *text, size_t length);
int ap_doc_insert(ApDocument *doc, size_t offset, const char *text, size_t length);
int ap_doc_delete(ApDocument *doc, size_t offset, size_t length);
void ap_doc_position(const ApDocument *doc, size_t offset, size_t *line, size_t *column);
size_t ap_doc_offset(const ApDocument *doc, size_t line, size_t column);
int ap_doc_load(ApDocument *doc, const char *path);
int ap_doc_save(ApDocument *doc, const char *path);
size_t ap_doc_find(const ApDocument *doc, const char *needle, size_t start, int ignore_case);
int ap_doc_replace(ApDocument *doc, const char *needle, const char *replacement,
                   int ignore_case, int replace_all);

#endif
