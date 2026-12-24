#include "document.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int valid_buffer(const char *text, size_t length)
{
    if (length > AP_DOC_LIMIT || (text == NULL && length != 0U)) {
        return 0;
    }
    return length == 0U || memchr(text, '\0', length) == NULL;
}

static int reserve(ApDocument *doc, size_t needed)
{
    size_t capacity;
    char *text;

    if (needed <= doc->capacity) {
        return 1;
    }
    capacity = doc->capacity < 64U ? 64U : doc->capacity;
    while (capacity < needed) {
        if (capacity > (AP_DOC_LIMIT + 1U) / 2U) {
            capacity = AP_DOC_LIMIT + 1U;
            break;
        }
        capacity *= 2U;
    }
    if (capacity < needed) {
        return 0;
    }
    text = (char *)realloc(doc->text, capacity);
    if (text == NULL) {
        return 0;
    }
    doc->text = text;
    doc->capacity = capacity;
    return 1;
}

int ap_doc_init(ApDocument *doc)
{
    if (doc == NULL) {
        return 0;
    }
    doc->text = (char *)malloc(1U);
    if (doc->text == NULL) {
        doc->length = 0U;
        doc->capacity = 0U;
        doc->cursor = 0U;
        doc->scroll = 0U;
        doc->modified = 0;
        return 0;
    }
    doc->text[0] = '\0';
    doc->length = 0U;
    doc->capacity = 1U;
    doc->cursor = 0U;
    doc->scroll = 0U;
    doc->modified = 0;
    return 1;
}

void ap_doc_free(ApDocument *doc)
{
    if (doc == NULL) {
        return;
    }
    free(doc->text);
    doc->text = NULL;
    doc->length = 0U;
    doc->capacity = 0U;
    doc->cursor = 0U;
    doc->scroll = 0U;
    doc->modified = 0;
}

int ap_doc_set(ApDocument *doc, const char *text, size_t length)
{
    char *copy;

    if (doc == NULL || doc->text == NULL || !valid_buffer(text, length)) {
        return 0;
    }
    copy = (char *)malloc(length + 1U);
    if (copy == NULL) {
        return 0;
    }
    if (length != 0U) {
        memcpy(copy, text, length);
    }
    copy[length] = '\0';
    free(doc->text);
    doc->text = copy;
    doc->length = length;
    doc->capacity = length + 1U;
    doc->cursor = 0U;
    doc->scroll = 0U;
    doc->modified = 1;
    return 1;
}

int ap_doc_insert(ApDocument *doc, size_t offset, const char *text, size_t length)
{
    if (doc == NULL || doc->text == NULL || offset > doc->length ||
        !valid_buffer(text, length) || length > AP_DOC_LIMIT - doc->length) {
        return 0;
    }
    if (length == 0U) {
        return 1;
    }
    if (!reserve(doc, doc->length + length + 1U)) {
        return 0;
    }
    memmove(doc->text + offset + length, doc->text + offset,
            doc->length - offset + 1U);
    memcpy(doc->text + offset, text, length);
    doc->length += length;
    doc->cursor = offset + length;
    doc->modified = 1;
    return 1;
}

int ap_doc_delete(ApDocument *doc, size_t offset, size_t length)
{
    if (doc == NULL || doc->text == NULL || offset > doc->length ||
        length > doc->length - offset) {
        return 0;
    }
    if (length == 0U) {
        return 1;
    }
    memmove(doc->text + offset, doc->text + offset + length,
            doc->length - offset - length + 1U);
    doc->length -= length;
    doc->cursor = offset;
    doc->modified = 1;
    return 1;
}

void ap_doc_position(const ApDocument *doc, size_t offset, size_t *line, size_t *column)
{
    size_t i;
    size_t current_line = 0U;
    size_t current_column = 0U;

    if (doc == NULL || line == NULL || column == NULL) {
        return;
    }
    if (offset > doc->length) {
        offset = doc->length;
    }
    for (i = 0U; i < offset; ++i) {
        if (doc->text[i] == '\n') {
            ++current_line;
            current_column = 0U;
        } else {
            ++current_column;
        }
    }
    *line = current_line;
    *column = current_column;
}

size_t ap_doc_offset(const ApDocument *doc, size_t line, size_t column)
{
    size_t offset = 0U;
    size_t current_line = 0U;

    if (doc == NULL || doc->text == NULL) {
        return 0U;
    }
    while (current_line < line && offset < doc->length) {
        if (doc->text[offset] == '\n') {
            ++current_line;
        }
        ++offset;
    }
    if (current_line != line) {
        return doc->length;
    }
    while (column != 0U && offset < doc->length && doc->text[offset] != '\n') {
        ++offset;
        --column;
    }
    return offset;
}

static unsigned char ascii_lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? (unsigned char)(c + ('a' - 'A')) : c;
}

static int character_equal(char left, char right, int ignore_case)
{
    if (ignore_case) {
        return ascii_lower((unsigned char)left) == ascii_lower((unsigned char)right);
    }
    return left == right;
}

size_t ap_doc_find(const ApDocument *doc, const char *needle, size_t start, int ignore_case)
{
    size_t needle_length;
    size_t i;
    size_t j;

    if (doc == NULL || doc->text == NULL || needle == NULL || start > doc->length) {
        return AP_DOC_NPOS;
    }
    needle_length = strlen(needle);
    if (needle_length == 0U) {
        return start;
    }
    if (needle_length > doc->length - start) {
        return AP_DOC_NPOS;
    }
    for (i = start; i <= doc->length - needle_length; ++i) {
        for (j = 0U; j < needle_length; ++j) {
            if (!character_equal(doc->text[i + j], needle[j], ignore_case)) {
                break;
            }
        }
        if (j == needle_length) {
            return i;
        }
    }
    return AP_DOC_NPOS;
}

int ap_doc_replace(ApDocument *doc, const char *needle, const char *replacement,
                   int ignore_case, int replace_all)
{
    size_t needle_length;
    size_t replacement_length;
    size_t final_length;
    size_t match;
    size_t search;
    size_t source;
    size_t output = 0U;
    size_t last_end = 0U;
    int found = 0;
    char *result;

    if (doc == NULL || doc->text == NULL || needle == NULL || replacement == NULL) {
        return 0;
    }
    needle_length = strlen(needle);
    if (needle_length == 0U) {
        return 1;
    }
    replacement_length = strlen(replacement);
    final_length = doc->length;
    search = 0U;
    while ((match = ap_doc_find(doc, needle, search, ignore_case)) != AP_DOC_NPOS) {
        found = 1;
        if (replacement_length >= needle_length) {
            size_t growth = replacement_length - needle_length;
            if (growth > AP_DOC_LIMIT - final_length) {
                return 0;
            }
            final_length += growth;
        } else {
            final_length -= needle_length - replacement_length;
        }
        search = match + needle_length;
        if (!replace_all) {
            break;
        }
    }
    if (!found) {
        return 1;
    }
    result = (char *)malloc(final_length + 1U);
    if (result == NULL) {
        return 0;
    }
    source = 0U;
    search = 0U;
    while ((match = ap_doc_find(doc, needle, search, ignore_case)) != AP_DOC_NPOS) {
        size_t prefix = match - source;
        if (prefix != 0U) {
            memcpy(result + output, doc->text + source, prefix);
            output += prefix;
        }
        if (replacement_length != 0U) {
            memcpy(result + output, replacement, replacement_length);
            output += replacement_length;
        }
        last_end = output;
        source = match + needle_length;
        search = source;
        if (!replace_all) {
            break;
        }
    }
    if (source < doc->length) {
        memcpy(result + output, doc->text + source, doc->length - source);
    }
    result[final_length] = '\0';
    free(doc->text);
    doc->text = result;
    doc->length = final_length;
    doc->capacity = final_length + 1U;
    doc->cursor = last_end;
    doc->modified = 1;
    return 1;
}

int ap_doc_load(ApDocument *doc, const char *path)
{
    FILE *file;
    char *text;
    long file_length;
    size_t source_length;
    size_t input;
    size_t output = 0U;

    if (doc == NULL || doc->text == NULL || path == NULL) {
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0L, SEEK_END) != 0 || (file_length = ftell(file)) < 0L ||
        (unsigned long)file_length > AP_DOC_LIMIT || fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    source_length = (size_t)file_length;
    text = (char *)malloc(source_length + 1U);
    if (text == NULL) {
        fclose(file);
        return 0;
    }
    if (source_length != 0U && fread(text, 1U, source_length, file) != source_length) {
        free(text);
        fclose(file);
        return 0;
    }
    if (fclose(file) != 0) {
        free(text);
        return 0;
    }
    for (input = 0U; input < source_length; ++input) {
        if (text[input] == '\0') {
            free(text);
            return 0;
        }
        if (text[input] == '\r') {
            if (input + 1U < source_length && text[input + 1U] == '\n') {
                ++input;
            }
            text[output++] = '\n';
        } else {
            text[output++] = text[input];
        }
    }
    text[output] = '\0';
    free(doc->text);
    doc->text = text;
    doc->length = output;
    doc->capacity = source_length + 1U;
    doc->cursor = 0U;
    doc->scroll = 0U;
    doc->modified = 0;
    return 1;
}

int ap_doc_save(ApDocument *doc, const char *path)
{
    static const char temporary[] = "T:amipascal-save.tmp";
    FILE *file;
    int failed = 0;

    if (doc == NULL || doc->text == NULL || path == NULL) {
        return 0;
    }
    file = fopen(temporary, "wb");
    if (file == NULL) {
        return 0;
    }
    if (doc->length != 0U && fwrite(doc->text, 1U, doc->length, file) != doc->length) {
        failed = 1;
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
    doc->modified = 0;
    return 1;
}
