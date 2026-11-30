/* DIBT2.EXE - what Mesa's double buffering does, without OpenGL: a top-down DIB
   section at the display's depth in a memory DC of a DISPLAY DC, the pixels
   written directly, then BitBlt to the window, five times. Logs to C:\DIBT2.TXT. */
#include <windows.h>

static HANDLE logf;
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
static void lg(const char *fmt, DWORD a, DWORD b)
{
    char s[200]; DWORD n;
    wsprintfA(s, fmt, a, b); lstrcatA(s, "\r\n");
    WriteFile(logf, s, lstrlenA(s), &n, NULL);
}
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }

void __stdcall start(void)
{
    WNDCLASSA wc; HWND hw; HDC dc, ddc, mdc; HBITMAP bm; BITMAPINFO bi; BYTE *bits = NULL;
    int i, x, y, bpp, stride, r;
    MSG m;
    HINSTANCE hi = GetModuleHandleA(NULL);
    logf = CreateFileA("C:\\DIBT2.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    memset(&wc, 0, sizeof wc);
    wc.style = CS_OWNDC; wc.lpfnWndProc = wp; wc.hInstance = hi; wc.lpszClassName = "DIBT2";
    RegisterClassA(&wc);
    hw = CreateWindowA("DIBT2", "DIBT2", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 320, 240, NULL, NULL, hi, NULL);
    dc = GetDC(hw);
    ddc = CreateDCA("DISPLAY", NULL, NULL, NULL);
    bpp = GetDeviceCaps(ddc, BITSPIXEL) * GetDeviceCaps(ddc, PLANES);
    mdc = CreateCompatibleDC(ddc);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = 304; bi.bmiHeader.biHeight = -202;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = (WORD)bpp;
    bm = CreateDIBSection(mdc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    lg("bpp %d, DIB section %08lX", bpp, (DWORD)bm);
    lg("bits %08lX, selected %08lX", (DWORD)bits, (DWORD)SelectObject(mdc, bm));
    stride = ((304 * bpp + 31) / 32) * 4;
    for (i = 0; i < 5; i++) {
        for (y = 0; y < 202; y++)
            for (x = 0; x < stride; x++) bits[y * stride + x] = (BYTE)(x + y * 3 + i * 60);
        lg("frame %d: BitBlt", i, 0);
        r = BitBlt(dc, 0, 0, 304, 202, mdc, 0, 0, SRCCOPY);
        lg("frame %d: BitBlt -> %d", i, r);
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        Sleep(500);
    }
    lg("done", 0, 0);
    CloseHandle(logf);
    ExitProcess(0);
}
