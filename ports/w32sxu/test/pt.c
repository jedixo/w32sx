/* PT.EXE - timings (ms for N calls) of the functions NT 4.0 Program Manager
   calls for each item at each key: global memory by handle and by address,
   GetWindowLongW. Results in C:\PT.TXT. */
#include <windows.h>

#define N 200

static void lg(const char *fmt, DWORD a, DWORD b)
{
    char s[200]; DWORD n;
    HANDLE f;
    n = wsprintfA(s, fmt, a, b);
    lstrcatA(s, "\r\n"); n += 2;
    f = CreateFileA("C:\\PT.TXT", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, s, n, &n, NULL);
    CloseHandle(f);
}

static HGLOBAL hb;
static BYTE *pb;
static HWND w;
static DWORD sink;

static void t_lock(void) { BYTE *p = GlobalLock(hb); GlobalUnlock(hb); sink += (DWORD)p; }
static void t_sizeh(void) { sink += GlobalSize(hb); }
static void t_sizep(void) { sink += GlobalSize((HGLOBAL)pb); }
static void t_handle(void) { sink += (DWORD)GlobalHandle(pb); }
static void t_gwlw(void) { sink += (DWORD)GetWindowLongW(w, GWL_STYLE); }
static void t_gwla(void) { sink += (DWORD)GetWindowLongA(w, GWL_STYLE); }
static void t_tick(void) { sink += GetTickCount(); }
static WCHAR ws[] = { 'a', 'b', 0 };
static void t_charnext(void) { sink += (DWORD)CharNextW(ws); }
static void t_gwtl(void) { sink += (DWORD)GetWindowTextLengthW(w); }
static void t_gcl(void) { sink += (DWORD)GetClassLongW(w, GCL_STYLE); }
static void t_keystate(void) { sink += (DWORD)GetKeyState(VK_SHIFT); }

static void run(const char *name, void (*f)(void))
{
    DWORD t = GetTickCount(), i;
    char s[80];
    for (i = 0; i < N; i++) f();
    t = GetTickCount() - t;
    wsprintfA(s, "%-24s %%5lu ms / %u", (LPSTR)name, N);
    lg(s, t, 0);
}

void __stdcall start(void)
{
    DeleteFileA("C:\\PT.TXT");
    w = CreateWindowA("STATIC", "pt", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, GetModuleHandleA(NULL), NULL);
    hb = GlobalAlloc(GMEM_MOVEABLE, 20000);
    pb = GlobalLock(hb);
    lg("block %08lX at %08lX", (DWORD)hb, (DWORD)pb);
    lg("GlobalSize(address) %lu, GlobalHandle(address) %08lX", GlobalSize((HGLOBAL)pb), (DWORD)GlobalHandle(pb));
    run("GetTickCount", t_tick);
    run("GlobalLock+Unlock", t_lock);
    run("GlobalSize(handle)", t_sizeh);
    run("GlobalSize(address)", t_sizep);
    run("GlobalHandle(address)", t_handle);
    run("GetWindowLongA", t_gwla);
    run("GetWindowLongW", t_gwlw);
    run("GetKeyState", t_keystate);
    run("CharNextW", t_charnext);
    run("GetWindowTextLengthW", t_gwtl);
    run("GetClassLongW", t_gcl);
    run("GetWindowLongW again", t_gwlw);
    lg("done %lu", sink & 1, 0);
    ExitProcess(0);
}
