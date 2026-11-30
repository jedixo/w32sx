/* BANDT.EXE - how Win32s draws a band of a DIB (what NT Minesweeper does):
   a 16x64 4-bit DIB of four 16-line stripes (red, green, blue, yellow from the
   bottom). Each column draws the second stripe (green) a different way. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
static struct { BITMAPINFOHEADER h; RGBQUAD c[16]; } bi, bb;
static BYTE bits[8 * 64];
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        BYTE *band = bits + 8 * 16;                    /* scan lines 16..31: green */
        TextOutA(dc, 10, 10, "A banded  B band DIB  C Stretch  D full+ysrc", 44);
        /* A: what Minesweeper does: band pointer, full header, start 0 */
        SetDIBitsToDevice(dc, 10, 40, 16, 16, 0, 0, 0, 16, band, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        /* B: a header of just the band */
        SetDIBitsToDevice(dc, 70, 40, 16, 16, 0, 0, 0, 16, band, (BITMAPINFO *)&bb, DIB_RGB_COLORS);
        /* C: StretchDIBits of the band header */
        StretchDIBits(dc, 130, 40, 16, 16, 0, 0, 16, 16, band, (BITMAPINFO *)&bb, DIB_RGB_COLORS, SRCCOPY);
        /* D: whole DIB, y source 16 */
        SetDIBitsToDevice(dc, 190, 40, 16, 16, 0, 16, 0, 64, bits, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        /* E: whole DIB drawn (reference) */
        SetDIBitsToDevice(dc, 250, 10, 16, 64, 0, 0, 0, 64, bits, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
        /* F, G: into a memory DC (as Minesweeper), then BitBlt */
        {
            HDC m = CreateCompatibleDC(dc);
            HBITMAP b = CreateCompatibleBitmap(dc, 16, 16);
            HGDIOBJ o = SelectObject(m, b);
            SetDIBitsToDevice(m, 0, 0, 16, 16, 0, 0, 0, 16, band, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
            BitBlt(dc, 10, 80, 16, 16, m, 0, 0, SRCCOPY);
            StretchDIBits(m, 0, 0, 16, 16, 0, 0, 16, 16, band, (BITMAPINFO *)&bb, DIB_RGB_COLORS, SRCCOPY);
            BitBlt(dc, 70, 80, 16, 16, m, 0, 0, SRCCOPY);
            SetDIBitsToDevice(m, 0, 0, 16, 16, 0, 0, 0, 16, band, (BITMAPINFO *)&bb, DIB_RGB_COLORS);
            BitBlt(dc, 130, 80, 16, 16, m, 0, 0, SRCCOPY);
            SelectObject(m, o); DeleteObject(b); DeleteDC(m);
        }
        TextOutA(dc, 10, 100, "F mem band  G mem stretch  H mem bandDIB", 40);
        EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}

void __stdcall start(void)
{
    WNDCLASSA wc; MSG m; int i;
    static const BYTE col[4][3] = { {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0} };
    memset(&bi, 0, sizeof bi);
    bi.h.biSize = sizeof bi.h; bi.h.biWidth = 16; bi.h.biHeight = 64; bi.h.biPlanes = 1; bi.h.biBitCount = 4;
    for (i = 0; i < 4; i++) { bi.c[i + 1].rgbRed = col[i][0]; bi.c[i + 1].rgbGreen = col[i][1]; bi.c[i + 1].rgbBlue = col[i][2]; }
    for (i = 0; i < 64; i++) memset(bits + 8 * i, (i / 16 + 1) * 0x11, 8);
    bb = bi; bb.h.biHeight = 16; bb.h.biSizeImage = 8 * 16;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.lpszClassName = "BANDT";
    RegisterClassA(&wc);
    CreateWindowA("BANDT", "DIB band test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 200, 360, 170, NULL, NULL, wc.hInstance, NULL);
    while (GetMessageA(&m, NULL, 0, 0)) DispatchMessageA(&m);
    ExitProcess(0);
}
