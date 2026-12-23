#include <stdio.h>

#include <proto/dos.h>

int main(int argc, char **argv)
{
    char command[1024];
    LONG result;

    if (argc != 2) {
        fprintf(stderr, "usage: run_redirected \"command and arguments\"\n");
        return 20;
    }
    if (snprintf(command, sizeof(command),
                 "%s < TEST:amitelnet-input.txt > TEST:amitelnet-output.txt",
                 argv[1]) >= (int)sizeof(command)) {
        fprintf(stderr, "run_redirected: command is too long\n");
        return 20;
    }
    result = Execute((CONST_STRPTR)command, 0, 0);
    if (!result) {
        fprintf(stderr, "run_redirected: command launch failed (IoErr %ld)\n",
                (long)IoErr());
        return 20;
    }
    return 0;
}
