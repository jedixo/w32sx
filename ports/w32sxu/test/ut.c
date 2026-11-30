/* UT.EXE - exercises the wide-character functions W32SXU adds to Win32s and
   logs the results to C:\UT.TXT (each line: what was checked, the values,
   and OK or BAD). Ends by itself. */
#define WINVER 0x0400
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HANDLE logf;
static int nbad;
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }

static void lg(const char *fmt, DWORD a, DWORD b, DWORD c)
{
    char s[400]; DWORD n;
    wsprintfA(s, fmt, a, b, c);
    lstrcatA(s, "\r\n");
    WriteFile(logf, s, lstrlenA(s), &n, NULL);
}
static void ck(const char *what, int ok, DWORD a, DWORD b)
{
    char f[200];
    if (!ok) nbad++;
    lstrcpyA(f, what);
    lstrcatA(f, ok ? "  OK" : "  BAD");
    lg(f, a, b, 0);
}
/* wide string as hex, for the log */
static char hx[400];
static const char *wx(LPCWSTR s, int n)
{
    int i, k = 0;
    if (n < 0) n = lstrlenW(s);
    for (i = 0; i < n && k < 380; i++) { wsprintfA(hx + k, "%04X ", s[i]); k += 5; }
    hx[k] = 0;
    return hx;
}
static int weq(LPCWSTR a, LPCWSTR b) { return lstrcmpW(a, b) == 0; }

static WCHAR lastchar;
static int gotcreate, gotsettext;
static WCHAR createname[64];

static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_CREATE) { gotcreate = 1; lstrcpyW(createname, ((CREATESTRUCTW *)l)->lpszName); }
    if (m == WM_CHAR) lastchar = (WCHAR)w;
    if (m == WM_SETTEXT) gotsettext = 1;
    return DefWindowProcW(h, m, w, l);
}

static WNDPROC editold;
static WCHAR editchar;
static LRESULT CALLBACK editsub(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_CHAR) editchar = (WCHAR)w;
    return CallWindowProcW(editold, h, m, w, l);
}

static int dlginit;
static WCHAR dlgtext[64];
static BOOL CALLBACK dp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INITDIALOG) {
        dlginit = (int)l;
        GetDlgItemTextW(h, 100, dlgtext, 64);
        SetDlgItemTextW(h, 100, L"changed \x00e9");
        PostMessageW(h, WM_USER + 5, 0, 0);
        return TRUE;
    }
    if (m == WM_USER + 5) {
        WCHAR t[64];
        GetDlgItemTextW(h, 100, t, 64);
        EndDialog(h, weq(t, L"changed \x00e9") ? 42 : 13);
        return TRUE;
    }
    (void)w;
    return FALSE;
}

static int nfam;
static WCHAR fam1[LF_FACESIZE];
static int CALLBACK fcb(CONST LOGFONTW *lf, CONST TEXTMETRICW *tm, DWORD t, LPARAM lp)
{
    (void)tm; (void)t; (void)lp;
    if (!nfam++) lstrcpyW(fam1, lf->lfFaceName);
    return 1;
}

/* a dialog template in memory: one static text, id 100 */
static WORD dlgtpl[] = {
    0x00C0, 0x80C8, 0, 0, 1, 10, 10, 160, 60,        /* style DS_SETFONT|WS_POPUP|WS_CAPTION..., 1 item */
    0, 0, 'U', 'T', 0, 8, 'M', 'S', ' ', 'S', 'a', 'n', 's', ' ', 'S', 'e', 'r', 'i', 'f', 0,
    0,                                                 /* align */
    0x0000, 0x5000, 0, 0, 10, 10, 140, 12, 100,       /* WS_CHILD|WS_VISIBLE static */
    0xFFFF, 0x0082, 'h', 'e', 'l', 'l', 'o', 0, 0
};

void __stdcall start(void)
{
    WCHAR b[256], c[64];
    char a[256];
    int dx[32], fit, i, r;
    SIZE sz;
    HDC dc;
    HWND hw, ed, lb;
    WNDCLASSW wc;
    MSG msg;
    LOGFONTW lf;
    HFONT f;
    RECT rc;
    HINSTANCE hi = GetModuleHandleA(NULL);
    DWORD *tp;

    logf = CreateFileA("C:\\UT.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    lg("UT version %08lX", GetVersion(), 0, 0);

    /* Win32s's own functions the NT programs rely on */
    r = GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_STIME, b, 8);
    lg("GetLocaleInfoW(STIME) = %d: %s", r, (DWORD)wx(b, -1), 0);
    r = GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_ITIME, b, 8);
    lg("GetLocaleInfoW(ITIME) = %d: %s", r, (DWORD)wx(b, -1), 0);
    r = wsprintfW(b, L"88%c88", (int)L':');
    lg("wsprintfW(88%%c88) = %d: %s", r, (DWORD)wx(b, -1), 0);
    ck("wsprintfW %%c", weq(b, L"88:88"), 0, 0);
    r = wsprintfW(b, L"%s=%d", L"ab", 12);
    ck("wsprintfW %%s %%d", weq(b, L"ab=12"), r, 0);
    tp = (DWORD *)&dx[0]; tp[0] = (DWORD)L"xy"; tp[1] = 7;
    r = wvsprintfW(b, L"%s-%i", (va_list)tp);
    ck("wvsprintfW %%s %%i", weq(b, L"xy-7"), r, 0);

    dc = GetDC(NULL);
    for (i = 0; i < 32; i++) dx[i] = -1;
    fit = -1;
    r = GetTextExtentExPointW(dc, L"88:88:88", 8, 10000, &fit, dx, &sz);
    lg("GetTextExtentExPointW = %d fit %d cx %d", r, fit, sz.cx);
    lg("  dx %d %d %d", dx[0], dx[1], dx[2]);
    lg("  dx %d %d %d", dx[5], dx[6], dx[7]);
    ck("GetTextExtentExPointW", r && fit == 8 && dx[7] == sz.cx && dx[0] > 0, fit, sz.cx);
    r = GetTextExtentExPointW(dc, L"88:88:88", 8, dx[3], &fit, NULL, &sz);
    ck("GetTextExtentExPointW fit 4", r && fit == 4, fit, 0);
    SetRect(&rc, 0, 0, 1000, 1000);
    r = DrawTextW(dc, L"Hello\x00e9", -1, &rc, DT_CALCRECT | DT_SINGLELINE);
    ck("DrawTextW DT_CALCRECT", r > 0 && rc.right > 10, r, rc.right);

    memset(&lf, 0, sizeof lf);
    lf.lfHeight = -20;
    lstrcpyW(lf.lfFaceName, L"Arial");
    f = CreateFontIndirectW(&lf);
    memset(&lf, 0, sizeof lf);
    r = GetObjectW(f, sizeof lf, &lf);
    ck("CreateFontIndirectW/GetObjectW", f && r == sizeof lf && weq(lf.lfFaceName, L"Arial") && lf.lfHeight == -20, r, lf.lfHeight);
    DeleteObject(f);
    r = EnumFontFamiliesW(dc, NULL, (FONTENUMPROCW)fcb, 0);
    WideCharToMultiByte(CP_ACP, 0, fam1, -1, a, sizeof a, NULL, NULL);
    lg("EnumFontFamiliesW %d families, first %s", nfam, (DWORD)a, 0);
    ck("EnumFontFamiliesW", nfam > 3 && fam1[0], nfam, 0);
    ReleaseDC(NULL, dc);

    ck("LoadIconW/LoadCursorW", LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION) && LoadCursorW(NULL, (LPCWSTR)IDC_ARROW), 0, 0);
    r = RegisterWindowMessageW(L"UT_MESSAGE");
    ck("RegisterWindowMessageW", r == (int)RegisterWindowMessageA("UT_MESSAGE") && r >= 0xC000, r, 0);

    /* a window of a wide class */
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"UTWide";
    r = RegisterClassW(&wc);
    ck("RegisterClassW", r, r, 0);
    hw = CreateWindowExW(0, L"UTWide", L"Wide \x00e9t\x00e9", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 300, NULL, NULL, hi, NULL);
    ck("CreateWindowExW", hw != NULL, (DWORD)hw, 0);
    ck("WM_CREATE name", gotcreate && weq(createname, L"Wide \x00e9t\x00e9"), gotcreate, 0);
    r = GetWindowTextW(hw, b, 64);
    ck("GetWindowTextW", weq(b, L"Wide \x00e9t\x00e9"), r, 0);
    GetWindowTextA(hw, a, 64);
    ck("GetWindowTextA of a wide window", !lstrcmpA(a, "Wide \xe9t\xe9"), 0, 0);
    SetWindowTextW(hw, L"Second");
    r = (int)SendMessageW(hw, WM_GETTEXT, 64, (LPARAM)b);
    ck("SendMessageW WM_GETTEXT", r == 6 && weq(b, L"Second") && gotsettext, r, gotsettext);
    r = GetClassNameW(hw, b, 64);
    ck("GetClassNameW", weq(b, L"UTWide"), r, 0);
    ck("GetWindowLongW(GWL_WNDPROC) is the program's", GetWindowLongW(hw, GWL_WNDPROC) == (LONG)wp, GetWindowLongW(hw, GWL_WNDPROC), (DWORD)wp);
    ck("GetClassLongW(GCL_WNDPROC)", GetClassLongW(hw, GCL_WNDPROC) == (DWORD)wp, 0, 0);

    /* characters through the message queue */
    PostMessageW(hw, WM_CHAR, 0x00E9, 0);
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    ck("PostMessageW/PeekMessageW/DispatchMessageW WM_CHAR", lastchar == 0x00E9, lastchar, 0);
    lastchar = 0;
    SendMessageW(hw, WM_CHAR, 0x00FC, 0);
    ck("SendMessageW WM_CHAR", lastchar == 0x00FC, lastchar, 0);

    /* an ANSI control */
    ed = CreateWindowExW(0, L"EDIT", L"edit \x00e9", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 10, 10, 200, 24, hw, (HMENU)5, hi, NULL);
    r = GetWindowTextW(ed, b, 64);
    ck("EDIT created with a wide name", weq(b, L"edit \x00e9"), r, 0);
    SendMessageW(ed, EM_SETSEL, 0, -1);
    SendMessageW(ed, EM_REPLACESEL, 0, (LPARAM)L"repl \x00e0");
    *(WORD *)b = 60;
    r = (int)SendMessageW(ed, EM_GETLINE, 0, (LPARAM)b);
    b[r > 0 ? r : 0] = 0;
    ck("EM_REPLACESEL / EM_GETLINE", r == 6 && weq(b, L"repl \x00e0"), r, 0);
    {
        HLOCAL h1 = LocalAlloc(LMEM_MOVEABLE | LMEM_ZEROINIT, 2), h2;
        LPWSTR t;
        SetLastError(0);
        h2 = LocalReAlloc(h1, 20000, LMEM_MOVEABLE | LMEM_ZEROINIT);
        lg("LocalReAlloc(LocalAlloc(MOVEABLE|ZEROINIT, 2), 20000) = %08lX from %08lX, error %lu", (DWORD)h2, (DWORD)h1, GetLastError());
        ck("LocalReAlloc moveable", h2 != NULL, (DWORD)h2, 0);
        h1 = LocalAlloc(LMEM_MOVEABLE | LMEM_ZEROINIT, 2);
        SendMessageW(ed, EM_SETHANDLE, (WPARAM)h1, 0);
        SetLastError(0);
        h2 = LocalReAlloc(h1, 20000, LMEM_MOVEABLE | LMEM_ZEROINIT);
        lg("  after EM_SETHANDLE: %08lX from %08lX, error %lu", (DWORD)h2, (DWORD)h1, GetLastError());
        t = LocalLock(h2 ? h2 : h1);
        if (t) { lstrcpyW(t, L"from handle \x00e9"); LocalUnlock(h2 ? h2 : h1); }
        SendMessageW(ed, EM_SETHANDLE, (WPARAM)(h2 ? h2 : h1), 0);
        r = GetWindowTextW(ed, b, 64);
        ck("EM_SETHANDLE text", weq(b, L"from handle \x00e9"), r, 0);
        SetWindowTextW(ed, L"typed");
        h2 = (HLOCAL)SendMessageW(ed, EM_GETHANDLE, 0, 0);
        t = LocalLock(h2);
        ck("EM_GETHANDLE text", t && weq(t, L"typed"), (DWORD)h2, 0);
        if (t) LocalUnlock(h2);
    }
    r = (int)SendDlgItemMessageW(hw, 5, WM_GETTEXTLENGTH, 0, 0);
    ck("SendDlgItemMessageW WM_GETTEXTLENGTH", r == 5, r, 0);
    editold = (WNDPROC)SetWindowLongW(ed, GWL_WNDPROC, (LONG)editsub);
    ck("SetWindowLongW(GWL_WNDPROC) returns a procedure", editold != NULL, (DWORD)editold, 0);
    ck("GetWindowLongW(GWL_WNDPROC) is the subclass", GetWindowLongW(ed, GWL_WNDPROC) == (LONG)editsub, 0, 0);
    SendMessageW(ed, WM_SETTEXT, 0, (LPARAM)L"");
    SendMessageW(ed, WM_CHAR, 0x00E9, 1);
    r = GetWindowTextW(ed, b, 64);
    ck("subclassed EDIT: WM_CHAR seen wide and typed", editchar == 0x00E9 && weq(b, L"\x00e9"), editchar, b[0]);
    SetWindowLongW(ed, GWL_WNDPROC, (LONG)editold);

    lb = CreateWindowExW(0, L"LISTBOX", NULL, WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 40, 200, 100, hw, (HMENU)6, hi, NULL);
    SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)L"zeta");
    SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)L"\x00e0lpha");
    r = (int)SendMessageW(lb, LB_GETTEXT, 1, (LPARAM)b);
    ck("LISTBOX LB_ADDSTRING / LB_GETTEXT", r == 5 && weq(b, L"\x00e0lpha"), r, 0);
    r = (int)SendMessageW(lb, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)L"zeta");
    ck("LB_FINDSTRINGEXACT", r == 0, r, 0);

    r = GetClassInfoW(NULL, L"BUTTON", &wc);
    ck("GetClassInfoW(BUTTON)", r && wc.lpfnWndProc != NULL, r, (DWORD)wc.lpfnWndProc);
    r = (int)CallWindowProcW(wc.lpfnWndProc, ed, WM_GETTEXTLENGTH, 0, 0);
    lg("CallWindowProcW(BUTTON proc, edit, WM_GETTEXTLENGTH) = %d", r, 0, 0);

    /* menus */
    {
        HMENU m = CreatePopupMenu();
        AppendMenuW(m, MF_STRING, 10, L"&Open \x00e9");
        r = GetMenuStringW(m, 10, b, 64, MF_BYCOMMAND);
        ck("AppendMenuW / GetMenuStringW", weq(b, L"&Open \x00e9"), r, 0);
        DestroyMenu(m);
    }

    /* a dialog from a template, with a wide dialog procedure */
    r = DialogBoxIndirectParamW(hi, (LPCDLGTEMPLATEW)dlgtpl, hw, (DLGPROC)dp, 77);
    WideCharToMultiByte(CP_ACP, 0, dlgtext, -1, a, sizeof a, NULL, NULL);
    lg("DialogBoxIndirectParamW = %d, init %d, text %s", r, dlginit, (DWORD)a);
    ck("DialogBoxIndirectParamW", r == 42 && dlginit == 77 && weq(dlgtext, L"hello"), r, dlginit);

    /* KERNEL32 */
    {
        WIN32_FIND_DATAW fd;
        HANDLE fh;
        LPWSTR env, p;
        DWORD n;
        r = GetModuleFileNameW(NULL, b, 256);
        WideCharToMultiByte(CP_ACP, 0, b, -1, a, sizeof a, NULL, NULL);
        lg("GetModuleFileNameW = %d %s", r, (DWORD)a, 0);
        ck("GetModuleFileNameW", r > 4 && b[1] == ':', r, 0);
        WideCharToMultiByte(CP_ACP, 0, GetCommandLineW(), -1, a, sizeof a, NULL, NULL);
        ck("GetCommandLineW", !lstrcmpA(a, GetCommandLineA()), 0, 0);
        WritePrivateProfileStringW(L"UT", L"Key", L"Val\x00e9", L"UT.INI");
        r = GetPrivateProfileStringW(L"UT", L"Key", L"", b, 64, L"UT.INI");
        ck("Write/GetPrivateProfileStringW", r == 4 && weq(b, L"Val\x00e9"), r, 0);
        r = GetPrivateProfileStringW(L"UT", NULL, L"", b, 64, L"UT.INI");
        ck("GetPrivateProfileStringW key list", r == 4 && weq(b, L"Key") && b[4] == 0, r, b[4]);
        r = GetPrivateProfileIntW(L"windows", L"nope", 17, L"WIN.INI");
        ck("GetPrivateProfileIntW", r == 17, r, 0);
        r = GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_STIME, b, 8);
        ck("GetLocaleInfoW(STIME)", r == 2 && b[0] == ':', r, b[0]);
        r = GetTimeFormatW(LOCALE_USER_DEFAULT, 0, NULL, NULL, b, 64);
        WideCharToMultiByte(CP_ACP, 0, b, -1, a, sizeof a, NULL, NULL);
        lg("GetTimeFormatW = %d %s", r, (DWORD)a, 0);
        ck("GetTimeFormatW", r > 4, r, 0);
        r = GetDateFormatW(LOCALE_USER_DEFAULT, DATE_LONGDATE, NULL, NULL, b, 64);
        WideCharToMultiByte(CP_ACP, 0, b, -1, a, sizeof a, NULL, NULL);
        lg("GetDateFormatW = %d %s", r, (DWORD)a, 0);
        ck("CompareStringW", CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, L"abc", -1, L"ABD", -1) == 1, 0, 0);
        fh = FindFirstFileW(L"C:\\WINDOWS\\WIN*.INI", &fd);
        WideCharToMultiByte(CP_ACP, 0, fd.cFileName, -1, a, sizeof a, NULL, NULL);
        ck("FindFirstFileW", fh != INVALID_HANDLE_VALUE && fd.cFileName[0] == 'W', (DWORD)fh, 0);
        if (fh != INVALID_HANDLE_VALUE) FindClose(fh);
        {
            BY_HANDLE_FILE_INFORMATION bi;
            HANDLE fh2 = CreateFileA("C:\\WINDOWS\\WIN.INI", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            memset(&bi, 0x55, sizeof bi);
            r = GetFileInformationByHandle(fh2, &bi);
            lg("GetFileInformationByHandle = %d attr %08lX size %lu", r, bi.dwFileAttributes, bi.nFileSizeLow);
            lg("  high %08lX links %lu index %08lX", bi.nFileSizeHigh, bi.nNumberOfLinks, bi.nFileIndexLow);
            lg("  GetFileSize %lu, volume %08lX", GetFileSize(fh2, NULL), bi.dwVolumeSerialNumber, 0);
            ck("GetFileInformationByHandle", r && bi.nFileSizeHigh == 0 && bi.nFileSizeLow == GetFileSize(fh2, NULL), r, bi.nFileSizeHigh);
            CloseHandle(fh2);
        }
        env = GetEnvironmentStringsW();
        for (p = env, n = 0; p && *p; p += lstrlenW(p) + 1) n++;
        ck("GetEnvironmentStringsW", n > 0, n, 0);
        FreeEnvironmentStringsW(env);
        r = GetWindowsDirectoryW(b, 64);
        ck("GetWindowsDirectoryW", r > 3 && b[1] == ':', r, 0);
        tp[0] = (DWORD)L"one"; tp[1] = 2;
        r = FormatMessageW(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, L"a %1 b %2!d! c%%", 0, 0, b, 64, (va_list *)tp);
        ck("FormatMessageW", weq(b, L"a one b 2 c%"), r, 0);
        r = wsprintfW(b, L"%02d:%s|%c|%5s|%-3d|", 7, L"x", (int)L'q', L"ab", 4);
        WideCharToMultiByte(CP_ACP, 0, b, -1, a, sizeof a, NULL, NULL);
        lg("wsprintfW -> %s", (DWORD)a, 0, 0);
        ck("wsprintfW formats", weq(b, L"07:x|q|   ab|4  |"), r, 0);
    }

    c[0] = 0;
    MultiByteToWideChar(CP_ACP, 0, "\xe9", 1, c, 2);
    lg("ANSI E9 -> %04X", c[0], 0, 0);
    {
        HMODULE m;
        SetLastError(0);
        m = LoadLibraryA("W32SXU.DLL");
        lg("LoadLibraryA(W32SXU.DLL) = %08lX, error %lu, UInit %08lX", (DWORD)m, GetLastError(),
           m ? (DWORD)GetProcAddress(m, "UInit") : 0);
    }
    DestroyWindow(hw);
    lg("done, %d bad", nbad, 0, 0);
    CloseHandle(logf);
    ExitProcess(0);
}
