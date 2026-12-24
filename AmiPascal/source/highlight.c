#include "highlight.h"

#include <string.h>

static int ascii_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static int ascii_digit(char c)
{
    return c >= '0' && c <= '9';
}

static int ascii_hex(char c)
{
    return ascii_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static char ascii_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}

static int keyword(const char *text, size_t length)
{
    static const char *const words[] = {
        "and", "array", "asm", "begin", "case", "class", "const", "constructor",
        "destructor", "div", "do", "downto", "else", "end", "except", "exports",
        "file", "finalization", "finally", "for", "function", "goto", "if",
        "implementation", "in", "inherited", "initialization", "interface", "is",
        "label", "library", "mod", "nil", "not", "object", "of", "or", "packed",
        "procedure", "program", "property", "raise", "record", "repeat", "set",
        "shl", "shr", "string", "then", "to", "try", "type", "unit", "until", "uses",
        "var", "while", "with", "xor"
    };
    size_t word;
    size_t i;

    for (word = 0U; word < sizeof(words) / sizeof(words[0]); ++word) {
        if (strlen(words[word]) != length) {
            continue;
        }
        for (i = 0U; i < length; ++i) {
            if (ascii_lower(text[i]) != words[word][i]) {
                break;
            }
        }
        if (i == length) {
            return 1;
        }
    }
    return 0;
}

static void emit(ApHighlightSpan *spans, size_t capacity, size_t *count,
                 size_t offset, size_t length, int color)
{
    ApHighlightSpan *last;

    if (length == 0U || *count == capacity) {
        return;
    }
    if (*count != 0U) {
        last = &spans[*count - 1U];
        if (last->color == color && last->offset + last->length == offset) {
            last->length += length;
            return;
        }
    }
    spans[*count].offset = offset;
    spans[*count].length = length;
    spans[*count].color = color;
    ++*count;
}

size_t ap_lex_line(const char *line, size_t length, ApLexState *state,
                   ApHighlightSpan *spans, size_t capacity)
{
    size_t count = 0U;
    size_t i = 0U;

    if (state == NULL || (line == NULL && length != 0U) ||
        (spans == NULL && capacity != 0U)) {
        return 0U;
    }
    while (i < length) {
        size_t start;

        if (*state == AP_LEX_BRACE_COMMENT) {
            start = i;
            while (i < length && line[i] != '}') {
                ++i;
            }
            if (i < length) {
                ++i;
                *state = AP_LEX_TEXT;
            }
            emit(spans, capacity, &count, start, i - start, AP_COLOR_COMMENT);
            continue;
        }
        if (*state == AP_LEX_PAREN_COMMENT) {
            start = i;
            while (i < length && !(line[i] == '*' && i + 1U < length && line[i + 1U] == ')')) {
                ++i;
            }
            if (i < length) {
                i += 2U;
                *state = AP_LEX_TEXT;
            }
            emit(spans, capacity, &count, start, i - start, AP_COLOR_COMMENT);
            continue;
        }
        if (line[i] == '/' && i + 1U < length && line[i + 1U] == '/') {
            emit(spans, capacity, &count, i, length - i, AP_COLOR_COMMENT);
            break;
        }
        if (line[i] == '{') {
            int directive = i + 1U < length && line[i + 1U] == '$';
            start = i;
            i += directive ? 2U : 1U;
            while (i < length && line[i] != '}') {
                ++i;
            }
            if (i < length) {
                ++i;
            } else {
                *state = AP_LEX_BRACE_COMMENT;
            }
            emit(spans, capacity, &count, start, i - start,
                 directive ? AP_COLOR_DIRECTIVE : AP_COLOR_COMMENT);
            continue;
        }
        if (line[i] == '(' && i + 1U < length && line[i + 1U] == '*') {
            int directive = i + 2U < length && line[i + 2U] == '$';
            start = i;
            i += directive ? 3U : 2U;
            while (i < length && !(line[i] == '*' && i + 1U < length && line[i + 1U] == ')')) {
                ++i;
            }
            if (i < length) {
                i += 2U;
            } else {
                *state = AP_LEX_PAREN_COMMENT;
            }
            emit(spans, capacity, &count, start, i - start,
                 directive ? AP_COLOR_DIRECTIVE : AP_COLOR_COMMENT);
            continue;
        }
        if (line[i] == '\'') {
            start = i++;
            while (i < length) {
                if (line[i] == '\'') {
                    if (i + 1U < length && line[i + 1U] == '\'') {
                        i += 2U;
                        continue;
                    }
                    ++i;
                    break;
                }
                ++i;
            }
            emit(spans, capacity, &count, start, i - start, AP_COLOR_STRING);
            continue;
        }
        if ((line[i] == '$' && i + 1U < length && ascii_hex(line[i + 1U])) ||
            (line[i] == '%' && i + 1U < length &&
             (line[i + 1U] == '0' || line[i + 1U] == '1')) ||
            (line[i] == '&' && i + 1U < length && line[i + 1U] >= '0' && line[i + 1U] <= '7')) {
            start = i++;
            if (line[start] == '$') {
                while (i < length && ascii_hex(line[i])) {
                    ++i;
                }
            } else if (line[start] == '%') {
                while (i < length && (line[i] == '0' || line[i] == '1')) {
                    ++i;
                }
            } else {
                while (i < length && line[i] >= '0' && line[i] <= '7') {
                    ++i;
                }
            }
            emit(spans, capacity, &count, start, i - start, AP_COLOR_NUMBER);
            continue;
        }
        if (ascii_digit(line[i])) {
            start = i;
            while (i < length && ascii_digit(line[i])) {
                ++i;
            }
            if (i + 1U < length && line[i] == '.' && line[i + 1U] != '.' &&
                ascii_digit(line[i + 1U])) {
                ++i;
                while (i < length && ascii_digit(line[i])) {
                    ++i;
                }
            }
            if (i < length && (line[i] == 'e' || line[i] == 'E')) {
                size_t exponent = i + 1U;
                if (exponent < length && (line[exponent] == '+' || line[exponent] == '-')) {
                    ++exponent;
                }
                if (exponent < length && ascii_digit(line[exponent])) {
                    i = exponent + 1U;
                    while (i < length && ascii_digit(line[i])) {
                        ++i;
                    }
                }
            }
            emit(spans, capacity, &count, start, i - start, AP_COLOR_NUMBER);
            continue;
        }
        if (ascii_letter(line[i]) || line[i] == '_') {
            start = i++;
            while (i < length && (ascii_letter(line[i]) || ascii_digit(line[i]) || line[i] == '_')) {
                ++i;
            }
            emit(spans, capacity, &count, start, i - start,
                 keyword(line + start, i - start) ? AP_COLOR_KEYWORD : AP_COLOR_TEXT);
            continue;
        }
        emit(spans, capacity, &count, i, 1U, AP_COLOR_TEXT);
        ++i;
    }
    return count;
}
