/* GT.EXE - moveable global memory keeps its handle through GlobalReAlloc, as
   on NT (W32SX galias): growing past 64 KB, growing big blocks, shrinking,
   locked blocks. Results in C:\GT.TXT, "ok"/"BAD" per check. */
#include <windows.h>

static int bad;
static void lg(const char *fmt, DWORD a, DWORD b, DWORD c)
{
    char s[300]; DWORD n;
    HANDLE f;
    wsprintfA(s, fmt, a, b, c); lstrcatA(s, "\r\n");
    f = CreateFileA("C:\\GT.TXT", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, s, lstrlenA(s), &n, NULL);
    CloseHandle(f);
}
static void ck(int ok, const char *what, DWORD a, DWORD b)
{
    char s[200];
    wsprintfA(s, "%s %s", (LPSTR)(ok ? "ok " : "BAD"), (LPSTR)what);
    lg(s, a, b, 0);
    if (!ok) bad++;
}
/* fills n bytes with a pattern from seed, or checks them */
static void fill(BYTE *p, DWORD n, DWORD seed) { DWORD i; for (i = 0; i < n; i++) p[i] = (BYTE)(i * 7 + seed + (i >> 9)); }
static DWORD same(BYTE *p, DWORD n, DWORD seed) { DWORD i; for (i = 0; i < n && p[i] == (BYTE)(i * 7 + seed + (i >> 9)); i++) ; return i; }

static void grow(HGLOBAL h, DWORD from, DWORD to, const char *what)
{
    HGLOBAL r = GlobalReAlloc(h, to, GMEM_MOVEABLE);
    BYTE *p = GlobalLock(h);
    DWORD k = p ? same(p, from < to ? from : to, 3) : 0;
    char s[100];
    wsprintfA(s, "%s %%lu -> %%lu", (LPSTR)what);
    ck(r == h && p && k == (from < to ? from : to) && GlobalSize(h) >= to, s, from, to);
    if (p) { fill(p, to, 3); GlobalUnlock(h); }
}

void __stdcall start(void)
{
    HGLOBAL h, h2;
    BYTE *p;
    DeleteFileA("C:\\GT.TXT");
    h = GlobalAlloc(GMEM_MOVEABLE, 100);
    p = GlobalLock(h); fill(p, 100, 3); GlobalUnlock(h);
    grow(h, 100, 1000, "small");
    grow(h, 1000, 70000, "past 64K");
    grow(h, 70000, 140000, "big");
    grow(h, 140000, 300000, "big again");
    grow(h, 300000, 5000, "shrunk");
    grow(h, 5000, 80000, "past 64K again");
    p = GlobalLock(h);
    ck(GlobalHandle(p) == h, "GlobalHandle of its address", 0, 0);
    grow(h, 80000, 160000, "while locked");
    GlobalUnlock(h);
    h2 = GlobalAlloc(GMEM_MOVEABLE, 200);
    ck(h2 != h, "new block, other handle %lx", (DWORD)h2, 0);
    ck(GlobalFree(h) == NULL, "freed", 0, 0);
    GlobalFree(h2);
    /* the NT 4.0 Program Manager pattern: lock, grow, lock again */
    h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 0x88);
    p = GlobalLock(h); fill(p, 0x88, 3);
    {
        DWORD n;
        for (n = 0x88; n < 120000; n += 0x2E8) {
            if (GlobalReAlloc(h, n + 0x2E8, GMEM_MOVEABLE) != h) break;
            p = GlobalLock(h);
            if (!p || same(p, n, 3) != n) break;
            fill(p, n + 0x2E8, 3);
            GlobalUnlock(h);
        }
        ck(n >= 120000, "grown in steps to %lu", n, 0);
    }
    GlobalFree(h);
    lg("%d BAD", bad, 0, 0);
    ExitProcess(0);
}
