#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../source/diagnostics.h"

static void test_fpc_and_plain_lines(void)
{
    ApDiagnostics list;
    assert(ap_diagnostics_init(&list));
    assert(ap_diagnostics_parse(&list,
        "PROGDIR:hello.pas(12,7) Error: Identifier not found \"x\"\n"
        "unit.pas(3,1) Warning: unreachable code\n"
        "unit.pas(8,2) Note: note text\n"
        "unit.pas(9,2) Hint: hint text\n"
        "Free Pascal Compiler version 3.2.2\n"));
    assert(list.count == 5U);
    assert(list.items[0].line == 12UL && list.items[0].column == 7UL);
    assert(list.items[0].severity == AP_SEVERITY_ERROR);
    assert(strcmp(list.items[0].path, "PROGDIR:hello.pas") == 0);
    assert(strcmp(list.items[0].message, "Identifier not found \"x\"") == 0);
    assert(list.items[1].severity == AP_SEVERITY_WARNING);
    assert(list.items[2].severity == AP_SEVERITY_NOTE);
    assert(list.items[3].severity == AP_SEVERITY_HINT);
    assert(list.items[4].severity == AP_SEVERITY_INFO && list.items[4].line == 0UL);
    assert(strcmp(list.items[4].message, "Free Pascal Compiler version 3.2.2") == 0);
    ap_diagnostics_free(&list);
}

static void test_gcc_and_volume_colons(void)
{
    ApDiagnostics list;
    assert(ap_diagnostics_init(&list));
    assert(ap_diagnostics_parse(&list,
        "PROGDIR:src/main.c:9:4: error: bad \"thing\" ; & [x]\n"
        "C:work:unit.c:2:1: warning: watch\n"
        "C:work:unit.c:4:8: note: context\n"));
    assert(list.count == 3U);
    assert(strcmp(list.items[0].path, "PROGDIR:src/main.c") == 0);
    assert(list.items[0].line == 9UL && list.items[0].column == 4UL);
    assert(list.items[0].severity == AP_SEVERITY_ERROR);
    assert(strcmp(list.items[0].message, "bad \"thing\" ; & [x]") == 0);
    assert(strcmp(list.items[1].path, "C:work:unit.c") == 0);
    assert(list.items[1].severity == AP_SEVERITY_WARNING);
    assert(list.items[2].severity == AP_SEVERITY_NOTE);
    ap_diagnostics_free(&list);
}

static void test_invalid_locations_stay_informational(void)
{
    static const char *const lines[] = {
        "unit.pas(0,1) Error: zero line",
        "unit.pas(1,0) Error: zero column",
        "unit.pas(999999999999999999999,1) Error: overflow",
        "unit.pas(1,x) Error: malformed",
        "unit.pas:0:1: error: zero gcc line",
        "unit.pas:1:99999999999999999999: error: overflow gcc column"
    };
    ApDiagnostics list;
    unsigned int i;

    assert(ap_diagnostics_init(&list));
    for (i = 0U; i < sizeof(lines) / sizeof(lines[0]); ++i) {
        assert(ap_diagnostics_parse(&list, lines[i]));
        assert(list.count == 1U);
        assert(list.items[0].severity == AP_SEVERITY_INFO);
        assert(list.items[0].line == 0UL && list.items[0].column == 0UL);
        assert(list.items[0].path[0] == '\0');
        assert(strcmp(list.items[0].message, lines[i]) == 0);
    }
    ap_diagnostics_free(&list);
}

static void test_truncation_and_navigation(void)
{
    ApDiagnostics list;
    char *log = (char *)malloc(65536U);
    size_t i;

    assert(log != NULL);
    assert(ap_diagnostics_init(&list));
    log[0] = '\0';
    for (i = 0U; i < 600U; ++i) {
        strcat(log, "unit.pas(1,1) Note: bounded entry\n");
    }
    assert(ap_diagnostics_parse(&list, log));
    assert(list.count == AP_DIAGNOSTICS_LIMIT);
    assert(ap_diagnostic_at(&list, 0U) == &list.items[0]);
    assert(ap_diagnostic_at(&list, AP_DIAGNOSTICS_LIMIT) == NULL);

    strcpy(log, "unit.pas(1,1) Error: ");
    for (i = 0U; i < 2000U; ++i) {
        strcat(log, "x");
    }
    assert(ap_diagnostics_parse(&list, log));
    assert(list.count == 1U);
    assert(strlen(list.items[0].message) == AP_DIAGNOSTIC_MESSAGE_MAX - 1U);
    free(log);
    ap_diagnostics_free(&list);
}

int main(void)
{
    test_fpc_and_plain_lines();
    test_gcc_and_volume_colons();
    test_invalid_locations_stay_informational();
    test_truncation_and_navigation();
    puts("diagnostics tests passed");
    return 0;
}
