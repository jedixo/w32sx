/* wpt.c: does a 32-bit wParam reach a 32-bit window procedure whole?
   Win32s passes messages through 16-bit USER; W32SX's wps table and its
   dispatcher patch (P_WpDisp) put the high word back. Writes C:\WPT.TXT. */
#include <windows.h>
#include <stdio.h>

static WPARAM got;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m >= WM_USER && m < WM_USER + 16) { got = w; return 0x5A5A; }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show)
{
    WNDCLASSA wc;
    HWND h, c;
    FILE *f;
    int bad = 0;
    static const WPARAM vals[] = { 0xFFFFFFFFUL, 0x12345678UL, 0x00010000UL, 0x0000FFFFUL, 7 };
    int i;
    (void)hp; (void)cmd; (void)show;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = proc; wc.hInstance = hi; wc.lpszClassName = "WPT";
    RegisterClassA(&wc);
    h = CreateWindowA("WPT", "wpt", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL, NULL, hi, NULL);
    c = CreateWindowA("WPT", "", WS_CHILD, 0, 0, 10, 10, h, (HMENU)5, hi, NULL);
    f = fopen("C:\\WPT.TXT", "w");
    for (i = 0; i < 5; i++) {
        LRESULT r;
        got = 0xDEAD;
        r = SendMessageA(h, WM_USER, vals[i], 0);
        fprintf(f, "SendMessageA        %08lX -> %08lX r=%lX %s\n", (DWORD)vals[i], (DWORD)got, (DWORD)r, got == vals[i] ? "ok" : "BAD");
        bad += got != vals[i];
        got = 0xDEAD;
        r = SendDlgItemMessageA(h, 5, WM_USER + 1, vals[i], 0);
        fprintf(f, "SendDlgItemMessageA %08lX -> %08lX r=%lX %s\n", (DWORD)vals[i], (DWORD)got, (DWORD)r, got == vals[i] ? "ok" : "BAD");
        bad += got != vals[i];
        got = 0xDEAD;
        r = SendMessageA(c, WM_USER + 2, vals[i], 0);
        fprintf(f, "SendMessageA child  %08lX -> %08lX r=%lX %s\n", (DWORD)vals[i], (DWORD)got, (DWORD)r, got == vals[i] ? "ok" : "BAD");
        bad += got != vals[i];
        /* posted: the MSG GetMessage returns, then the window procedure */
        {
            MSG m;
            got = 0xDEAD;
            PostMessageA(h, WM_USER + 3, vals[i], 100 + i);
            while (GetMessageA(&m, NULL, 0, 0) && m.message != WM_USER + 3) DispatchMessageA(&m);
            fprintf(f, "PostMessageA (MSG)  %08lX -> %08lX %s\n", (DWORD)vals[i], (DWORD)m.wParam, m.wParam == vals[i] ? "ok" : "BAD");
            bad += m.wParam != vals[i];
            DispatchMessageA(&m);
            fprintf(f, "PostMessageA (proc) %08lX -> %08lX %s\n", (DWORD)vals[i], (DWORD)got, got == vals[i] ? "ok" : "BAD");
            bad += got != vals[i];
        }
    }
    fprintf(f, "%d bad\n", bad);
    fclose(f);
    DestroyWindow(h);
    return 0;
}
