/* CT.EXE - what Win32s does with a console program's standard handles.
   Reports in a message box (and C:\CT.TXT). Built as a console program;
   CTG.EXE is the same with the subsystem set to Windows GUI. */
#include <windows.h>

void __stdcall start(void)
{
    char s[600];
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE),
           err = GetStdHandle(STD_ERROR_HANDLE), f;
    DWORD n = 12345, e1, e2, t, mode = 0;
    BOOL w, c, m;
    SetLastError(0);
    w = WriteFile(out, "hello\r\n", 7, &n, NULL);
    e1 = GetLastError();
    t = GetFileType(out);
    SetLastError(0);
    c = WriteConsoleA(out, "con\r\n", 5, &n, NULL);
    e2 = GetLastError();
    m = GetConsoleMode(out, &mode);
    wsprintfA(s, "in %08lX out %08lX err %08lX\r\nWriteFile %d err %lu n %lu\r\nGetFileType %lu\r\n"
                 "WriteConsoleA %d err %lu\r\nGetConsoleMode %d mode %lu\r\nAllocConsole %d err %lu\r\n",
              (DWORD)in, (DWORD)out, (DWORD)err, w, e1, n, t, c, e2, m, mode, AllocConsole(), GetLastError());
    f = CreateFileA("C:\\CT.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(f, s, lstrlenA(s), &n, NULL);
    CloseHandle(f);
    MessageBoxA(NULL, s, "CT", MB_OK);
    ExitProcess(0);
}
