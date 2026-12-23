#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <exec/execbase.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <dos/dostags.h>

static int append_text(char **cursor, size_t *remaining, const char *text)
{
    size_t length = strlen(text);
    if (length >= *remaining) return 0;
    memcpy(*cursor, text, length + 1);
    *cursor += length;
    *remaining -= length;
    return 1;
}

static int append_quoted(char **cursor, size_t *remaining, const char *text)
{
    if (!append_text(cursor, remaining, "\"")) return 0;
    if (!append_text(cursor, remaining, text)) return 0;
    return append_text(cursor, remaining, "\"");
}

int main(int argc, char **argv)
{
    static const char soft_program[] = "PROGDIR:AmiJS.soft.exe";
    static const char fpu_program[] = "PROGDIR:AmiJS.fpu.exe";
    const char *program;
    struct TagItem tags[4];
    char *command;
    char *cursor;
    size_t size;
    size_t remaining;
    LONG result;
    int i;

    program = (SysBase->AttnFlags & (AFF_68881 | AFF_68882 | AFF_FPU40))
              ? fpu_program : soft_program;
    size = strlen(program) + 3;
    for (i = 1; i < argc; ++i) {
        if (strchr(argv[i], '\"') || strchr(argv[i], '\n') || strchr(argv[i], '\r')) {
            fprintf(stderr, "AmiJS: quotes and newlines in arguments are not supported.\n");
            return RETURN_ERROR;
        }
        if (strlen(argv[i]) > (size_t)-1 - size - 4) {
            fprintf(stderr, "AmiJS: command line is too long.\n");
            return RETURN_ERROR;
        }
        size += strlen(argv[i]) + 4;
    }

    command = (char *)malloc(size);
    if (!command) {
        fprintf(stderr, "AmiJS: out of memory.\n");
        return RETURN_FAIL;
    }
    cursor = command;
    remaining = size;
    if (!append_quoted(&cursor, &remaining, program)) {
        free(command);
        return RETURN_FAIL;
    }
    for (i = 1; i < argc; ++i) {
        if (!append_text(&cursor, &remaining, " ") ||
            !append_quoted(&cursor, &remaining, argv[i])) {
            free(command);
            return RETURN_FAIL;
        }
    }

    tags[0].ti_Tag = SYS_Input;
    tags[0].ti_Data = (ULONG)Input();
    tags[1].ti_Tag = SYS_Output;
    tags[1].ti_Data = (ULONG)Output();
    tags[2].ti_Tag = SYS_Asynch;
    tags[2].ti_Data = FALSE;
    tags[3].ti_Tag = TAG_DONE;
    tags[3].ti_Data = 0;

    result = SystemTagList((CONST_STRPTR)command, tags);
    if (result < 0) {
        fprintf(stderr, "AmiJS: could not start %s (DOS error %ld).\n",
                program, (long)IoErr());
        free(command);
        return RETURN_FAIL;
    }
    free(command);
    return (int)result;
}
