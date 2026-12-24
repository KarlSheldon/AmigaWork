#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../source/document.h"

static void write_bytes(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    assert(fwrite(data, 1, size, file) == size);
    assert(fclose(file) == 0);
}

static void test_edit_search_and_files(void)
{
    ApDocument doc;
    size_t line = 0;
    size_t column = 0;
    const char *initial = "begin\n  WriteLn('Hello');\nend.\n";
    assert(ap_doc_init(&doc));
    assert(ap_doc_set(&doc, initial, strlen(initial)));
    assert(ap_doc_insert(&doc, 0, "program Hello;\n", 15));
    assert(ap_doc_find(&doc, "writeln", 0, 1) == 23);
    assert(ap_doc_find(&doc, "missing", 0, 1) == AP_DOC_NPOS);
    ap_doc_position(&doc, doc.cursor, &line, &column);
    assert(line == 1 && column == 0);
    assert(ap_doc_offset(&doc, line, column) == doc.cursor);
    assert(ap_doc_delete(&doc, 0, 15));
    assert(strcmp(doc.text, initial) == 0);
    assert(ap_doc_save(&doc, "TEST:hello.pas"));
    assert(!doc.modified);
    assert(ap_doc_set(&doc, "", 0));
    assert(ap_doc_load(&doc, "TEST:hello.pas"));
    assert(strcmp(doc.text, initial) == 0 && !doc.modified);
    assert(ap_doc_replace(&doc, "hello", "Amiga", 1, 0));
    assert(strstr(doc.text, "WriteLn('Amiga');") != NULL);
    assert(ap_doc_replace(&doc, "cat", "catnip", 1, 1));
    assert(ap_doc_replace(&doc, "cat", "dog", 1, 1));
    ap_doc_free(&doc);
}

static void test_replace_all_and_boundaries(void)
{
    ApDocument doc;
    char embedded[3] = { 'a', 0, 'b' };
    char *oversized;
    assert(ap_doc_init(&doc));
    assert(ap_doc_set(&doc, "cat Cat cAt", 11));
    assert(ap_doc_replace(&doc, "cat", "catnip", 1, 1));
    assert(strcmp(doc.text, "catnip catnip catnip") == 0);
    assert(ap_doc_replace(&doc, "CATNIP", "dog", 1, 1));
    assert(strcmp(doc.text, "dog dog dog") == 0);
    assert(ap_doc_find(&doc, "dog", 5, 0) == 8);
    assert(!ap_doc_insert(&doc, doc.length + 1, "x", 1));
    assert(!ap_doc_delete(&doc, doc.length, 1));
    assert(!ap_doc_insert(&doc, 0, embedded, sizeof(embedded)));
    assert(ap_doc_offset(&doc, 999, 999) == doc.length);
    oversized = (char *)malloc(AP_DOC_LIMIT + 1U);
    assert(oversized != NULL);
    memset(oversized, 'x', AP_DOC_LIMIT + 1U);
    assert(!ap_doc_set(&doc, oversized, AP_DOC_LIMIT + 1U));
    oversized[AP_DOC_LIMIT] = '\0';
    assert(!ap_doc_replace(&doc, "dog", oversized, 1, 1));
    assert(strcmp(doc.text, "dog dog dog") == 0);
    free(oversized);
    ap_doc_free(&doc);
    assert(doc.text == NULL && doc.length == 0 && doc.capacity == 0);
}

static void test_crlf_and_missing_file(void)
{
    ApDocument doc;
    const char bytes[] = "begin\r\nend.\r";
    write_bytes("TEST:crlf.pas", bytes, sizeof(bytes) - 1U);
    assert(ap_doc_init(&doc));
    assert(ap_doc_load(&doc, "TEST:crlf.pas"));
    assert(strcmp(doc.text, "begin\nend.\n") == 0);
    assert(ap_doc_save(&doc, "TEST:normalized.pas"));
    assert(ap_doc_set(&doc, "", 0));
    assert(ap_doc_load(&doc, "TEST:normalized.pas"));
    assert(strcmp(doc.text, "begin\nend.\n") == 0);
    assert(!ap_doc_load(&doc, "TEST:does-not-exist.pas"));
    ap_doc_free(&doc);
}

int main(void)
{
    test_edit_search_and_files();
    test_replace_all_and_boundaries();
    test_crlf_and_missing_file();
    puts("document tests passed");
    return 0;
}
