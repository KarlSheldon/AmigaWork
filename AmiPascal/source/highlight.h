#ifndef AMIPASCAL_HIGHLIGHT_H
#define AMIPASCAL_HIGHLIGHT_H

#include <stddef.h>

typedef enum {
    AP_LEX_TEXT = 0,
    AP_LEX_BRACE_COMMENT,
    AP_LEX_PAREN_COMMENT
} ApLexState;

typedef enum {
    AP_COLOR_TEXT = 0,
    AP_COLOR_KEYWORD,
    AP_COLOR_COMMENT,
    AP_COLOR_STRING,
    AP_COLOR_NUMBER,
    AP_COLOR_DIRECTIVE
} ApHighlightColor;

typedef struct {
    size_t offset;
    size_t length;
    int color;
} ApHighlightSpan;

size_t ap_lex_line(const char *line, size_t length, ApLexState *state,
                   ApHighlightSpan *spans, size_t capacity);

#endif
