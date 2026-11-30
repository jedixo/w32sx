/* icon.c - icons from resource bits, and MDI arrangement (included by
   w32sxu.c). Win32s stubs CreateIconFromResource(Ex) and
   LookupIconIdFromDirectory(Ex), which NT programs use to make icons of the
   bits they keep (NT 4.0 Program Manager its group items' icons), and
   TileChildWindows / CascadeChildWindows (its Window menu). */

/* the entry of an icon or cursor directory (RT_GROUP_ICON / RT_GROUP_CURSOR)
   that fits cx by cy best, preferring more colours up to the display's */
int UAPI U_LookupIconIdFromDirectoryEx(PBYTE dir, BOOL icon, int cx, int cy, UINT fl)
{
    WORD n, i;
    int best = -1, bscore = -1, bpp;
    HDC dc;
    (void)fl;
    if (!dir) return 0;
    n = *(WORD *)(dir + 4);
    if (!cx) cx = GetSystemMetrics(icon ? SM_CXICON : SM_CXCURSOR);
    if (!cy) cy = GetSystemMetrics(icon ? SM_CYICON : SM_CYCURSOR);
    dc = GetDC(NULL);
    bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    ReleaseDC(NULL, dc);
    for (i = 0; i < n; i++) {
        PBYTE e = dir + 6 + 14 * i;
        int w, h, b, score;
        if (icon) {
            w = e[0] ? e[0] : 256; h = e[1] ? e[1] : 256;
            b = *(WORD *)(e + 6);
            if (!b) b = e[2] == 2 ? 1 : e[2] == 16 ? 4 : e[2] ? 8 : 8;
        } else {                                   /* cursor: WORD width, WORD height (doubled) */
            w = *(WORD *)e; h = *(WORD *)(e + 2) / 2;
            b = 1;
        }
        score = 10000 - 100 * ((w > cx ? w - cx : cx - w) + (h > cy ? h - cy : cy - h));
        score += b <= bpp ? b : -b;
        if (score > bscore) { bscore = score; best = i; }
    }
    return best < 0 ? 0 : *(WORD *)(dir + 6 + 14 * best + 12);
}
int UAPI U_LookupIconIdFromDirectory(PBYTE dir, BOOL icon)
{
    return U_LookupIconIdFromDirectoryEx(dir, icon, 0, 0, 0);
}

/* an icon from its resource bits: BITMAPINFOHEADER (height doubled), colour
   table, XOR bits, AND bits; a cursor's start with its hot spot (2 WORDs) */
HICON UAPI U_CreateIconFromResourceEx(PBYTE bits, DWORD cb, BOOL icon, DWORD ver, int cx, int cy, UINT fl)
{
    BITMAPINFOHEADER *bh;
    struct { BITMAPINFOHEADER h; RGBQUAD q[2]; } mono;
    ICONINFO ii;
    BITMAPINFO *bi;
    PBYTE xorb, andb;
    int w, h, ncol;
    DWORD xs;
    HDC dc;
    HICON r = NULL;
    (void)ver; (void)cx; (void)cy; (void)fl;
    if (!bits || cb < sizeof(BITMAPINFOHEADER)) return NULL;
    ii.fIcon = icon;
    ii.xHotspot = ii.yHotspot = 0;
    if (!icon) {
        ii.xHotspot = ((WORD *)bits)[0];
        ii.yHotspot = ((WORD *)bits)[1];
        bits += 4;
    }
    bh = (BITMAPINFOHEADER *)bits;
    if (bh->biSize != sizeof(BITMAPINFOHEADER) || bh->biCompression != BI_RGB) return NULL;
    w = (int)bh->biWidth;
    h = (int)bh->biHeight / 2;
    ncol = bh->biBitCount <= 8 ? (bh->biClrUsed ? (int)bh->biClrUsed : 1 << bh->biBitCount) : 0;
    xorb = bits + bh->biSize + 4 * ncol;
    xs = (DWORD)((w * bh->biBitCount + 31) / 32 * 4) * (DWORD)h;
    andb = xorb + xs;
    /* a copy of the header with the real height */
    bi = ualloc(sizeof(BITMAPINFOHEADER) + 4 * 256);
    if (!bi) return NULL;
    memcpy(bi, bh, sizeof(BITMAPINFOHEADER) + 4 * ncol);
    bi->bmiHeader.biHeight = h;
    bi->bmiHeader.biSizeImage = 0;
    dc = GetDC(NULL);
    if (bh->biBitCount == 1) {                       /* monochrome: both halves one mask bitmap */
        ii.hbmColor = NULL;
        ii.hbmMask = CreateBitmap(w, 2 * h, 1, 1, NULL);
        bi->bmiHeader.biHeight = 2 * h;
        if (ii.hbmMask) SetDIBits(dc, ii.hbmMask, 0, 2 * h, xorb, bi, DIB_RGB_COLORS);
    } else {
        ii.hbmColor = CreateDIBitmap(dc, &bi->bmiHeader, CBM_INIT, xorb, bi, DIB_RGB_COLORS);
        ii.hbmMask = CreateBitmap(w, h, 1, 1, NULL);
        memset(&mono, 0, sizeof mono);
        mono.h.biSize = sizeof(BITMAPINFOHEADER);
        mono.h.biWidth = w;
        mono.h.biHeight = h;
        mono.h.biPlanes = 1;
        mono.h.biBitCount = 1;
        mono.q[1].rgbRed = mono.q[1].rgbGreen = mono.q[1].rgbBlue = 255;
        if (ii.hbmMask) SetDIBits(dc, ii.hbmMask, 0, h, andb, (BITMAPINFO *)&mono, DIB_RGB_COLORS);
    }
    ReleaseDC(NULL, dc);
    if (ii.hbmMask && (ii.hbmColor || bh->biBitCount == 1)) r = CreateIconIndirect(&ii);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    LocalFree(bi);
    return r;
}
HICON UAPI U_CreateIconFromResource(PBYTE bits, DWORD cb, BOOL icon, DWORD ver)
{
    return U_CreateIconFromResourceEx(bits, cb, icon, ver, 0, 0, 0);
}

/* the MDI client arranges its children itself */
BOOL UAPI U_TileChildWindows(HWND parent, UINT how)
{
    SendMessageA(parent, WM_MDITILE, how, 0);
    return TRUE;
}
BOOL UAPI U_CascadeChildWindows(HWND parent, UINT how)
{
    SendMessageA(parent, WM_MDICASCADE, how, 0);
    return TRUE;
}
