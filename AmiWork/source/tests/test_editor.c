#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../editor.h"

static void write_file(const char *path, const void *data, size_t length)
{
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    assert(fwrite(data, 1, length, file) == length);
    assert(fclose(file) == 0);
}

int main(void)
{
    Editor editor;
    size_t line, column;
    char error[160];
    char *oversized;

    ed_init(&editor);
    assert(editor.length == 0);
    assert(ed_set_text(&editor, "one\ntwo\n", 8));
    editor.cursor = 4;
    assert(ed_insert(&editor, 'X'));
    assert(editor.length == 9);
    assert(memcmp(editor.data, "one\nXtwo\n", 9) == 0);
    assert(editor.modified);
    assert(ed_delete(&editor, 4, 1));
    assert(editor.length == 8);
    assert(memcmp(editor.data, "one\ntwo\n", 8) == 0);
    assert(ed_offset(&editor, 1, 0) == 4);
    assert(ed_offset(&editor, 1, 3) == 7);
    assert(ed_offset(&editor, 99, 99) == editor.length);
    ed_position(&editor, 5, &line, &column);
    assert(line == 1 && column == 1);
    editor.cursor = editor.length;
    assert(ed_delete(&editor, editor.length - 1, 1));
    assert(editor.length == 7);
    assert(!ed_delete(&editor, 99, 1));
    ed_free(&editor);

    write_file("TEST:input.txt", "a\r\nb\rc\n", 7);
    ed_init(&editor);
    assert(ed_load(&editor, "TEST:input.txt", error, sizeof(error)));
    assert(editor.length == 6);
    assert(memcmp(editor.data, "a\nb\nc\n", 6) == 0);
    assert(!editor.modified);
    assert(ed_save(&editor, "TEST:saved.txt", error, sizeof(error)));
    assert(!editor.modified);
    ed_free(&editor);

    ed_init(&editor);
    assert(ed_load(&editor, "TEST:saved.txt", error, sizeof(error)));
    assert(editor.length == 6);
    assert(memcmp(editor.data, "a\nb\nc\n", 6) == 0);
    ed_free(&editor);

    write_file("TEST:nul.txt", "a\0b", 3);
    ed_init(&editor);
    assert(!ed_load(&editor, "TEST:nul.txt", error, sizeof(error)));
    ed_free(&editor);

    oversized = (char *)malloc(EDITOR_LIMIT + 1);
    assert(oversized != NULL);
    memset(oversized, 'x', EDITOR_LIMIT + 1);
    ed_init(&editor);
    assert(!ed_set_text(&editor, oversized, EDITOR_LIMIT + 1));
    assert(ed_set_text(&editor, oversized, EDITOR_LIMIT));
    assert(editor.length == EDITOR_LIMIT);
    editor.cursor = editor.length;
    assert(!ed_insert(&editor, 'x'));
    ed_free(&editor);
    free(oversized);

    puts("All AmiWork editor tests passed.");
    return 0;
}
