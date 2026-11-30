/* W32SXT.EXE - exercises the Win32 functions W32SX adds to Win32s and logs
   the results to C:\W32SXT.TXT. Ends with a TrackPopupMenuEx(TPM_RETURNCMD)
   that is answered from the keyboard (Down, Enter). */
#define WINVER 0x0400
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static HANDLE logf;
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
static void lg(const char *fmt, DWORD a, DWORD b, DWORD c)
{
    char s[300]; DWORD n;
    wsprintfA(s, fmt, a, b, c);
    lstrcatA(s, "\r\n");
    WriteFile(logf, s, lstrlenA(s), &n, NULL);
}
static int nfam;
static int CALLBACK fcb(CONST LOGFONTA *lf, CONST TEXTMETRICA *tm, DWORD t, LPARAM lp)
{
    ENUMLOGFONTEXA *e = (ENUMLOGFONTEXA *)lf;
    (void)tm; (void)lp;
    if (nfam++ < 3) lg("  font %s / %s / %s", (DWORD)lf->lfFaceName, (DWORD)e->elfStyle, (DWORD)e->elfScript);
    (void)t;
    return 1;
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INITMENUPOPUP) lg("WM_INITMENUPOPUP reached the owner", 0, 0, 0);
    if (m == WM_COMMAND) lg("WM_COMMAND %lu reached the owner (should not with TPM_RETURNCMD)", w, 0, 0);
    return DefWindowProcA(h, m, w, l);
}

void __stdcall start(void)
{
    char b[128]; SIZE sz; HDC dc, sdc; HWND hw; HMENU bar, pop; MENUITEMINFOA mi;
    HGDIOBJ o; CHARSETINFO cs; LOGFONTA lf; DWORD t0, r; DEVMODEA dm; WNDCLASSA wc;
    POINT bz[7] = { {20, 100}, {60, 20}, {120, 180}, {160, 100}, {200, 20}, {260, 180}, {300, 100} };
    HINSTANCE hi = GetModuleHandleA(NULL);
    logf = CreateFileA("C:\\W32SXT.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    lg("W32SXT version %08lX", GetVersion(), 0, 0);
    sdc = GetDC(NULL);
    sz.cx = sz.cy = 0;
    lg("GetTextExtentPoint32A %d -> %d x %d", GetTextExtentPoint32A(sdc, "Hello", 5, &sz), sz.cx, sz.cy);
    { int fit = 0, dx[5]; GetTextExtentExPointA(sdc, "Hello", 5, 20, &fit, dx, &sz);
      lg("GetTextExtentExPointA fit %d of 5 in 20px, dx[4]=%d", fit, dx[4], 0); }
    lg("GetObjectType pen %lu brush %lu font %lu", GetObjectType(GetStockObject(BLACK_PEN)),
       GetObjectType(GetStockObject(GRAY_BRUSH)), GetObjectType(GetStockObject(ANSI_VAR_FONT)));
    { HRGN rg = CreateRectRgn(0, 0, 5, 5); HBITMAP bm = CreateBitmap(4, 4, 1, 1, NULL);
      lg("GetObjectType region %lu bitmap %lu palette %lu", GetObjectType(rg), GetObjectType(bm),
         GetObjectType(GetStockObject(DEFAULT_PALETTE)));
      lg("GetObjectType dc %lu", GetObjectType(sdc), 0, 0);
      DeleteObject(rg); DeleteObject(bm); }
    o = SelectObject(sdc, GetStockObject(ANSI_FIXED_FONT));
    lg("GetCurrentObject font ok %d, pen %08lX", GetCurrentObject(sdc, OBJ_FONT) == GetStockObject(ANSI_FIXED_FONT),
       (DWORD)GetCurrentObject(sdc, OBJ_PEN), 0);
    SelectObject(sdc, o);
    lg("TranslateCharsetInfo(1252) %d -> charset %u", TranslateCharsetInfo((DWORD *)1252, &cs, TCI_SRCCODEPAGE), cs.ciCharset, 0);
    lg("GetTextCharset %d", GetTextCharset(sdc), 0, 0);
    memset(&lf, 0, sizeof lf); lf.lfCharSet = DEFAULT_CHARSET;
    EnumFontFamiliesExA(sdc, &lf, (FONTENUMPROCA)fcb, 0, 0);
    lg("EnumFontFamiliesExA: %d families", nfam, 0, 0);
    GetKeyboardLayoutNameA(b);
    lg("GetKeyboardLayoutNameA %s, layout %08lX", (DWORD)b, (DWORD)GetKeyboardLayout(0), 0);
    memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
    lg("EnumDisplaySettingsA %d", EnumDisplaySettingsA(NULL, (DWORD)-1, &dm), 0, 0);
    lg("  %lu x %lu, %lu bpp", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmBitsPerPel);
    ReleaseDC(NULL, sdc);
    t0 = GetTickCount();
    r = MsgWaitForMultipleObjects(0, NULL, FALSE, 300, QS_ALLINPUT);
    lg("MsgWaitForMultipleObjects -> %lu after %lu ms", r, GetTickCount() - t0, 0);

    /* menus */
    bar = CreateMenu(); pop = CreatePopupMenu();
    AppendMenuA(pop, MF_STRING, 101, "&Open");
    AppendMenuA(pop, MF_STRING | MF_GRAYED, 102, "&Save");
    AppendMenuA(pop, MF_SEPARATOR, 0, NULL);
    AppendMenuA(pop, MF_STRING, 103, "E&xit");
    AppendMenuA(bar, MF_POPUP, (UINT)pop, "&File");
    memset(&mi, 0, sizeof mi); mi.cbSize = 44;
    mi.fMask = MIIM_TYPE | MIIM_STATE | MIIM_ID; mi.dwTypeData = b; mi.cch = sizeof b;
    lg("GetMenuItemInfoA(102) %d: '%s' state %lu", GetMenuItemInfoA(bar, 102, FALSE, &mi), (DWORD)b, mi.fState);
    lg("  id %u type %lu", mi.wID, mi.fType, 0);
    mi.fMask = MIIM_TYPE | MIIM_SUBMENU; mi.dwTypeData = b; mi.cch = sizeof b;
    GetMenuItemInfoA(bar, 0, TRUE, &mi);
    lg("GetMenuItemInfoA(bar pos 0) '%s' submenu ok %d", (DWORD)b, mi.hSubMenu == pop, 0);
    mi.fMask = MIIM_TYPE; mi.fType = MFT_STRING; mi.dwTypeData = "&Datei";
    lg("SetMenuItemInfoA(popup text) %d, submenu still a menu %d", SetMenuItemInfoA(bar, 0, TRUE, &mi), IsMenu(pop), 0);
    mi.fMask = MIIM_TYPE | MIIM_SUBMENU; mi.dwTypeData = b; mi.cch = sizeof b;
    GetMenuItemInfoA(bar, 0, TRUE, &mi);
    lg("  now '%s', same submenu %d, items %d", (DWORD)b, mi.hSubMenu == pop, GetMenuItemCount(pop));
    mi.fMask = MIIM_STATE; mi.fState = MFS_ENABLED | MFS_CHECKED;
    SetMenuItemInfoA(pop, 102, FALSE, &mi);
    lg("SetMenuItemInfoA(102 state) -> GetMenuState %04X", GetMenuState(pop, 102, MF_BYCOMMAND), 0, 0);
    mi.fMask = MIIM_TYPE | MIIM_ID; mi.fType = MFT_STRING; mi.wID = 104; mi.dwTypeData = "&New";
    lg("InsertMenuItemA %d, count %d", InsertMenuItemA(pop, 0, TRUE, &mi), GetMenuItemCount(pop), 0);
    CheckMenuRadioItem(pop, 101, 103, 101, MF_BYCOMMAND);
    lg("CheckMenuRadioItem: 101 %04X 103 %04X", GetMenuState(pop, 101, MF_BYCOMMAND), GetMenuState(pop, 103, MF_BYCOMMAND), 0);

    /* drawing */
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp; wc.hInstance = hi; wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.lpszClassName = "W32SXT";
    RegisterClassA(&wc);
    hw = CreateWindowA("W32SXT", "W32SX test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 340, 300, NULL, bar, hi, NULL);
    UpdateWindow(hw);
    dc = GetDC(hw);
    lg("WindowFromDC ok %d", WindowFromDC(dc) == hw, 0, 0);
    lg("PolyBezier %d", PolyBezier(dc, bz, 7), 0, 0);
    MoveToEx(dc, 20, 200, NULL);
    lg("PolyBezierTo %d", PolyBezierTo(dc, bz + 1, 6), 0, 0);
    lg("DrawStateA text %d", DrawStateA(dc, NULL, NULL, (LPARAM)"Disabled text", 0, 20, 220, 0, 0, DST_TEXT | DSS_DISABLED), 0, 0);
    { RECT rc = { 160, 220, 320, 250 }; DRAWTEXTPARAMS dp; memset(&dp, 0, sizeof dp); dp.cbSize = sizeof dp; dp.iLeftMargin = 10;
      lg("DrawTextExA %d", DrawTextExA(dc, "DrawTextEx", -1, &rc, DT_LEFT, &dp), 0, 0); }
    /* DIB sections: 8-bit bottom-up and 32-bit top-down */
    {
        struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } bi;
        BYTE *p8; DWORD *p32; HBITMAP b8, b32; HDC m; HGDIOBJ ob; int i, x, y, n; DIBSECTION ds;
        memset(&bi, 0, sizeof bi);
        bi.h.biSize = sizeof bi.h; bi.h.biWidth = 64; bi.h.biHeight = 64; bi.h.biPlanes = 1; bi.h.biBitCount = 8;
        for (i = 0; i < 256; i++) { bi.c[i].rgbRed = (BYTE)i; bi.c[i].rgbGreen = (BYTE)(255 - i); bi.c[i].rgbBlue = 128; }
        b8 = CreateDIBSection(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&p8, NULL, 0);
        lg("CreateDIBSection 8bpp %08lX bits %08lX", (DWORD)b8, (DWORD)p8, 0);
        if (b8) {
            for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) p8[y * 64 + x] = (BYTE)(x * 4);
            m = CreateCompatibleDC(dc);
            ob = SelectObject(m, b8);
            SetBkMode(m, TRANSPARENT); SetTextColor(m, RGB(255, 0, 128));
            TextOutA(m, 2, 20, "DIB", 3);
            BitBlt(dc, 20, 140, 64, 64, m, 0, 0, SRCCOPY);
            GdiFlush();
            for (n = 0, i = 0; i < 64 * 64; i++) if (p8[i] != (BYTE)((i & 63) * 4)) n++;
            lg("  GDI text reached the bits: %d pixels changed, now %u", n, p8[(63 - 26) * 64 + 6], 0);
            SelectObject(m, ob);
            lg("  GetObject %d, bmBits ok %d, bpp %u", GetObjectA(b8, sizeof ds, &ds), ds.dsBm.bmBits == p8, ds.dsBm.bmBitsPixel);
            DeleteDC(m);
            lg("  DeleteObject %d", DeleteObject(b8), 0, 0);
        }
        bi.h.biBitCount = 32; bi.h.biHeight = -64;
        b32 = CreateDIBSection(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&p32, NULL, 0);
        lg("CreateDIBSection 32bpp top-down %08lX", (DWORD)b32, 0, 0);
        if (b32) {
            for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) p32[y * 64 + x] = (DWORD)((y * 4) << 16 | (x * 4));
            m = CreateCompatibleDC(dc);
            ob = SelectObject(m, b32);
            BitBlt(dc, 100, 140, 64, 64, m, 0, 0, SRCCOPY);
            PatBlt(m, 0, 0, 8, 8, BLACKNESS);
            lg("  after PatBlt BLACKNESS: top-left %08lX, bottom-right %08lX", p32[0], p32[64 * 64 - 1], 0);
            SelectObject(m, ob); DeleteDC(m); DeleteObject(b32);
        }
    }
    ReleaseDC(hw, dc);
    lg("SetMenuDefaultItem %d", SetMenuDefaultItem(pop, 101, FALSE), 0, 0);
    lg("TrackPopupMenuEx: waiting for the keyboard", 0, 0, 0);
    FlushFileBuffers(logf);
    SetForegroundWindow(hw);
    r = TrackPopupMenuEx(pop, TPM_RETURNCMD | TPM_LEFTALIGN, 200, 200, hw, NULL);
    lg("TrackPopupMenuEx -> %lu", r, 0, 0);
    lg("done", 0, 0, 0);
    CloseHandle(logf);
    MessageBoxA(hw, "W32SXT finished; see C:\\W32SXT.TXT", "W32SXT", MB_OK);
    DestroyWindow(hw);
    ExitProcess(0);
}
