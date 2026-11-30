/* WD.EXE [class]: dumps a top-level window (default ExploreWClass, NewShell's
   Explorer) and all its descendants to C:\WD.TXT: handle, parent, class,
   text, style, extended style, window rectangle, visible. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HANDLE f;

static void out(const char *s)
{
    DWORD n;
    WriteFile(f, s, lstrlenA(s), &n, NULL);
}

static void one(HWND h)
{
    char c[64], t[64], s[300];
    RECT r;
    GetClassNameA(h, c, sizeof c);
    t[0] = 0;
    GetWindowTextA(h, t, sizeof t);
    GetWindowRect(h, &r);
    wsprintfA(s, "%04lX p=%04lX %-20s s=%08lX x=%08lX (%ld,%ld)-(%ld,%ld) %s \"%s\"\r\n",
              (DWORD)h, (DWORD)GetParent(h), c, GetWindowLongA(h, GWL_STYLE), GetWindowLongA(h, GWL_EXSTYLE),
              r.left, r.top, r.right, r.bottom, IsWindowVisible(h) ? "VIS" : "hid", t);
    out(s);
    {   /* its font, and for list and tree views the first item */
        HFONT fo = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0);
        LOGFONTA lf;
        if (fo && GetObjectA(fo, sizeof lf, &lf)) {
            wsprintfA(s, "     font h=%ld w=%ld wt=%ld cs=%d \"%s\"\r\n", lf.lfHeight, lf.lfWidth, lf.lfWeight,
                      lf.lfCharSet, lf.lfFaceName);
            out(s);
        }
        if (!lstrcmpiA(c, "SysListView32")) {
            static WCHAR wt[64];
            static struct { UINT mask; int item, sub; UINT state, smask; LPWSTR text; int cch, image; LPARAM l; } it;
            RECT ir;
            int i, n = (int)SendMessageA(h, 0x1004, 0, 0), k;
            wsprintfA(s, "     items %d\r\n", n);
            out(s);
            for (i = 0; i < n && i < 3; i++) {
                ir.left = 0;        /* LVIR_BOUNDS */
                SendMessageA(h, 0x100E, i, (LPARAM)&ir);
                it.sub = 0; it.text = wt; it.cch = 64; wt[0] = 0;
                k = (int)SendMessageA(h, 0x1073, i, (LPARAM)&it);     /* LVM_GETITEMTEXTW */
                wsprintfA(s, "     %d (%ld,%ld)-(%ld,%ld) text %d [%04X %04X %04X]\r\n", i, ir.left, ir.top, ir.right,
                          ir.bottom, k, wt[0], wt[1], wt[2]);
                out(s);
            }
        }
        if (!lstrcmpiA(c, "SysTreeView32")) {
            DWORD root = (DWORD)SendMessageA(h, 0x110A, 0, 0);       /* TVM_GETNEXTITEM, TVGN_ROOT */
            RECT ir;
            LRESULT ok;
            *(DWORD *)&ir = root;
            ok = SendMessageA(h, 0x1104, 1, (LPARAM)&ir);             /* TVM_GETITEMRECT */
            wsprintfA(s, "     count %ld root %08lX ok %ld rect (%ld,%ld)-(%ld,%ld)\r\n", SendMessageA(h, 0x1105, 0, 0),
                      root, ok, ir.left, ir.top, ir.right, ir.bottom);
            out(s);
        }
    }
}

static BOOL CALLBACK each(HWND h, LPARAM l)
{
    (void)l;
    one(h);
    return TRUE;
}

void __stdcall start(void)
{
    char *cmd = GetCommandLineA(), *cls = "ExploreWClass";
    HWND h;
    while (*cmd && *cmd != ' ') cmd++;
    while (*cmd == ' ') cmd++;
    if (*cmd >= '0' && *cmd <= '9') {      /* WD.EXE seconds [class]: waits first */
        DWORD t = 0;
        while (*cmd >= '0' && *cmd <= '9') t = t * 10 + (DWORD)(*cmd++ - '0');
        while (*cmd == ' ') cmd++;
        t = GetTickCount() + t * 1000;
        while ((long)(GetTickCount() - t) < 0) {
            MSG m;
            while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
            Sleep(200);
        }
    }
    if (*cmd) cls = cmd;
    f = CreateFileA("C:\\WD.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    h = FindWindowA(cls, NULL);
    if (!h) out("not found\r\n");
    else { one(h); EnumChildWindows(h, each, 0); }
    CloseHandle(f);
    ExitProcess(0);
}
