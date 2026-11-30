/* VAT.EXE - VirtualAlloc on Win32s: reserve, query, touch a reserved page
   under an exception handler, commit, touch. Results in C:\VAT.TXT. */
#include <windows.h>

void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
static void lg(const char *fmt, DWORD a, DWORD b)
{
    char s[200]; DWORD n; HANDLE f;
    wsprintfA(s, fmt, a, b); lstrcatA(s, "\r\n");
    f = CreateFileA("C:\\VAT.TXT", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, s, lstrlenA(s), &n, NULL);
    CloseHandle(f);
}
static int faults;
static BYTE *base;
static int __cdecl h(EXCEPTION_RECORD *er, void *frame, CONTEXT *c, void *dc)
{
    (void)frame; (void)dc;
    faults++;
    lg("  fault %08lX at address %08lX", er->ExceptionCode, er->ExceptionInformation[1]);
    lg("  commit -> %08lX", (DWORD)VirtualAlloc(base, 4096, MEM_COMMIT, PAGE_READWRITE), 0);
    (void)c;
    return 0;                       /* retry the instruction */
}

void __stdcall start(void)
{
    MEMORY_BASIC_INFORMATION mi;
    DWORD rec[2];
    DeleteFileA("C:\\VAT.TXT");
    base = VirtualAlloc(NULL, 0x100000, MEM_RESERVE, PAGE_READWRITE);
    lg("reserve 1 MB -> %08lX", (DWORD)base, 0);
    VirtualQuery(base, &mi, sizeof mi);
    lg("query: state %08lX protect %08lX", mi.State, mi.Protect);
    lg("touching the reserved page under a handler", 0, 0);
    rec[1] = (DWORD)h;
    _asm {
        mov eax, fs:[0]
        mov rec, eax
        lea eax, rec
        mov fs:[0], eax
    }
    base[16] = 1;
    _asm {
        mov eax, rec
        mov fs:[0], eax
    }
    lg("after the touch: faults %d, value %d", faults, base[16]);
    lg("commit page 2 -> %08lX", (DWORD)VirtualAlloc(base + 8192, 4096, MEM_COMMIT, PAGE_READWRITE), 0);
    base[8192] = 2;
    lg("done", 0, 0);
    ExitProcess(0);
}
