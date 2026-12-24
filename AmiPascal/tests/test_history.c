#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../source/document.h"
#include "../source/history.h"

static void test_undo_redo_and_clipboard(void)
{
    ApDocument doc;
    ApHistory history;
    char *oversized;

    assert(ap_doc_init(&doc));
    assert(ap_history_init(&history));
    assert(ap_history_begin(&history, &doc));
    assert(ap_doc_insert(&doc, 0, "begin\nend.\n", 11));
    assert(ap_history_record(&history, &doc));
    assert(ap_history_end(&history));
    assert(history.count == 1U && history.position == 1U);
    assert(ap_undo(&history, &doc));
    assert(doc.length == 0U && doc.cursor == 0U && !doc.modified);
    assert(ap_redo(&history, &doc));
    assert(doc.length == 11U && doc.cursor == 11U && doc.modified);
    assert(ap_clipboard_set(&history, "WriteLn;", 8));
    assert(ap_clipboard_get(&history) != NULL);
    assert(strcmp(ap_clipboard_get(&history), "WriteLn;") == 0);
    oversized = (char *)malloc(AP_DOC_LIMIT + 1U);
    assert(oversized != NULL);
    memset(oversized, 'x', AP_DOC_LIMIT + 1U);
    assert(!ap_clipboard_set(&history, oversized, AP_DOC_LIMIT + 1U));
    assert(strcmp(ap_clipboard_get(&history), "WriteLn;") == 0);
    free(oversized);
    ap_history_free(&history);
    ap_doc_free(&doc);
}

static void test_replace_empty_and_redo_invalidation(void)
{
    ApDocument doc;
    ApHistory history;

    assert(ap_doc_init(&doc));
    assert(ap_history_init(&history));
    assert(ap_doc_set(&doc, "cat Cat", 7));
    doc.modified = 0;
    assert(ap_history_begin(&history, &doc));
    assert(ap_history_record(&history, &doc));
    assert(ap_history_end(&history));
    assert(history.count == 0U);
    assert(ap_history_begin(&history, &doc));
    assert(ap_doc_replace(&doc, "cat", "dog", 1, 1));
    assert(ap_history_record(&history, &doc));
    assert(ap_history_end(&history));
    assert(strcmp(doc.text, "dog dog") == 0);
    assert(ap_undo(&history, &doc));
    assert(strcmp(doc.text, "cat Cat") == 0 && !doc.modified);
    assert(ap_redo(&history, &doc));
    assert(strcmp(doc.text, "dog dog") == 0 && doc.modified);
    assert(ap_undo(&history, &doc));
    assert(ap_history_begin(&history, &doc));
    assert(ap_doc_insert(&doc, 0, "// ", 3));
    assert(ap_history_record(&history, &doc));
    assert(ap_history_end(&history));
    assert(!ap_redo(&history, &doc));
    assert(history.count == 1U && history.position == 1U);
    ap_history_free(&history);
    ap_doc_free(&doc);
}

static void test_action_and_byte_eviction(void)
{
    ApDocument doc;
    ApHistory history;
    char *large;
    unsigned int i;

    assert(ap_doc_init(&doc));
    assert(ap_history_init(&history));
    for (i = 0U; i < 300U; ++i) {
        assert(ap_history_begin(&history, &doc));
        assert(ap_doc_insert(&doc, doc.length, "x", 1));
        assert(ap_history_record(&history, &doc));
        assert(ap_history_end(&history));
    }
    assert(history.count == AP_HISTORY_ACTIONS);
    assert(history.position == AP_HISTORY_ACTIONS);
    assert(history.bytes <= AP_HISTORY_BYTES);
    for (i = 0U; i < AP_HISTORY_ACTIONS; ++i) {
        assert(ap_undo(&history, &doc));
    }
    assert(doc.length == 44U);
    assert(!ap_undo(&history, &doc));
    ap_history_free(&history);
    ap_doc_free(&doc);

    large = (char *)malloc(256U * 1024U + 1U);
    assert(large != NULL);
    memset(large, 'p', 256U * 1024U);
    large[256U * 1024U] = '\0';
    assert(ap_doc_init(&doc));
    assert(ap_history_init(&history));
    for (i = 0U; i < 20U; ++i) {
        assert(ap_history_begin(&history, &doc));
        if ((i & 1U) == 0U) {
            assert(ap_doc_set(&doc, large, 256U * 1024U));
        } else {
            assert(ap_doc_set(&doc, "", 0));
        }
        assert(ap_history_record(&history, &doc));
        assert(ap_history_end(&history));
        assert(history.bytes <= AP_HISTORY_BYTES);
    }
    assert(history.count < 20U && history.count > 0U);
    assert(history.position == history.count);
    ap_history_free(&history);
    ap_doc_free(&doc);
    free(large);
}

int main(void)
{
    test_undo_redo_and_clipboard();
    test_replace_empty_and_redo_invalidation();
    test_action_and_byte_eviction();
    puts("history tests passed");
    return 0;
}
