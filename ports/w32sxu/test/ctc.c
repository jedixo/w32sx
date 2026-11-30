/* CTC.EXE - a C run-time console program: printf, colours, cursor, line input. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

int main(int argc, char **argv)
{
    char line[200];
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO ci;
    int i;
    printf("CTC: console test, %d argument(s)\n", argc - 1);
    for (i = 1; i < argc; i++) printf("  argv[%d] = %s\n", i, argv[i]);
    SetConsoleTextAttribute(out, FOREGROUND_GREEN | FOREGROUND_INTENSITY);
    printf("green text\n");
    SetConsoleTextAttribute(out, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    if (GetConsoleScreenBufferInfo(out, &ci))
        printf("buffer %dx%d, cursor %d,%d\n", ci.dwSize.X, ci.dwSize.Y, ci.dwCursorPosition.X, ci.dwCursorPosition.Y);
    for (i = 0; i < 30; i++) printf("line %d\n", i);
    for (;;) {
        printf("Type something (quit to end): ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) { printf("[end of input]\n"); break; }
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "quit")) break;
        printf("You typed \"%s\" (%u characters)\n", line, (unsigned)strlen(line));
    }
    return 3;
}
