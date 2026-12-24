#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../source/highlight.h"

static int color_at(const ApHighlightSpan *spans, size_t count, size_t offset)
{
    size_t i;
    for (i = 0U; i < count; ++i) {
        if (offset >= spans[i].offset && offset < spans[i].offset + spans[i].length) {
            return spans[i].color;
        }
    }
    return -1;
}

static void test_keywords_numbers_strings_and_line_comments(void)
{
    const char *line = "BeGiN Writeln($ff, 'it''s'); // note";
    ApLexState state = AP_LEX_TEXT;
    ApHighlightSpan spans[32];
    size_t count = ap_lex_line(line, strlen(line), &state, spans, 32);

    assert(count > 3U);
    assert(spans[0].offset == 0U && spans[0].length == 5U);
    assert(spans[0].color == AP_COLOR_KEYWORD);
    assert(color_at(spans, count, (size_t)(strstr(line, "$ff") - line)) == AP_COLOR_NUMBER);
    assert(color_at(spans, count, (size_t)(strstr(line, "'it''s'") - line)) == AP_COLOR_STRING);
    assert(color_at(spans, count, (size_t)(strstr(line, "//") - line)) == AP_COLOR_COMMENT);
    assert(state == AP_LEX_TEXT);
}

static void test_multiline_comments_and_directives(void)
{
    ApLexState state = AP_LEX_TEXT;
    ApHighlightSpan spans[16];
    size_t count;

    count = ap_lex_line("{ $mode objfpc", strlen("{ $mode objfpc"), &state, spans, 16);
    assert(count == 1U && spans[0].color == AP_COLOR_COMMENT);
    assert(state == AP_LEX_BRACE_COMMENT);
    count = ap_lex_line(" continued } end.", strlen(" continued } end."), &state, spans, 16);
    assert(state == AP_LEX_TEXT);
    assert(color_at(spans, count, 13U) == AP_COLOR_KEYWORD);

    state = AP_LEX_TEXT;
    count = ap_lex_line("{$mode objfpc} begin", strlen("{$mode objfpc} begin"),
                        &state, spans, 16);
    assert(spans[0].color == AP_COLOR_DIRECTIVE && spans[0].length == 14U);
    assert(color_at(spans, count, 15U) == AP_COLOR_KEYWORD);
    assert(state == AP_LEX_TEXT);

    count = ap_lex_line("(*$ifdef amiga*) end", strlen("(*$ifdef amiga*) end"),
                        &state, spans, 16);
    assert(spans[0].color == AP_COLOR_DIRECTIVE);
    assert(color_at(spans, count, 18U) == AP_COLOR_KEYWORD);

    state = AP_LEX_TEXT;
    ap_lex_line("(* begin (* not nested", strlen("(* begin (* not nested"),
                &state, spans, 16);
    assert(state == AP_LEX_PAREN_COMMENT);
    count = ap_lex_line(" still comment *) end.", strlen(" still comment *) end."),
                        &state, spans, 16);
    assert(state == AP_LEX_TEXT);
    assert(spans[0].color == AP_COLOR_COMMENT);
    assert(color_at(spans, count, 18U) == AP_COLOR_KEYWORD);
}

static void test_identifiers_unterminated_strings_and_boundaries(void)
{
    ApLexState state = AP_LEX_TEXT;
    ApHighlightSpan spans[8];
    ApHighlightSpan bounded[3];
    size_t count;
    size_t i;

    count = ap_lex_line("beginner begin1 end begin", strlen("beginner begin1 end begin"),
                        &state, spans, 8);
    assert(color_at(spans, count, 0U) == AP_COLOR_TEXT);
    assert(color_at(spans, count, 9U) == AP_COLOR_TEXT);
    assert(color_at(spans, count, 16U) == AP_COLOR_KEYWORD);
    assert(color_at(spans, count, 20U) == AP_COLOR_KEYWORD);

    count = ap_lex_line("'unfinished", strlen("'unfinished"), &state, spans, 8);
    assert(count == 1U && spans[0].color == AP_COLOR_STRING);
    assert(state == AP_LEX_TEXT);
    count = ap_lex_line("begin", 5U, &state, spans, 8);
    assert(count == 1U && spans[0].color == AP_COLOR_KEYWORD);

    count = ap_lex_line("  +", 3U, &state, spans, 8);
    assert(count == 1U && spans[0].length == 3U && spans[0].color == AP_COLOR_TEXT);

    memset(bounded, 0, sizeof(bounded));
    bounded[2].offset = 77U;
    bounded[2].length = 88U;
    bounded[2].color = 99;
    count = ap_lex_line("begin { comment", strlen("begin { comment"), &state, bounded, 2);
    assert(count == 2U);
    assert(bounded[2].offset == 77U && bounded[2].length == 88U && bounded[2].color == 99);
    assert(state == AP_LEX_BRACE_COMMENT);
    for (i = 0U; i < count; ++i) {
        assert(bounded[i].length != 0U);
    }
}

int main(void)
{
    test_keywords_numbers_strings_and_line_comments();
    test_multiline_comments_and_directives();
    test_identifiers_unterminated_strings_and_boundaries();
    puts("highlight tests passed");
    return 0;
}
