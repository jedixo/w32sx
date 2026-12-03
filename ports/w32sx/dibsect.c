/* W32SX: CreateDIBSection for Win32s (included by w32sx.c).

   The Windows 3.1 GDI has no DIB sections: a bitmap whose pixels both the
   program (through a pointer) and GDI (through a memory DC) draw on. Here a DIB
   section is a device-dependent bitmap (what GDI draws on) plus the pixel
   memory the program gets, and the two are made to agree at the points where
   one side can see the other's work:
     - SelectObject into or out of a DC, DeleteDC, DeleteObject;
     - BitBlt / StretchBlt / PatBlt / StretchDIBits / SetDIBitsToDevice with a
       DC that has a DIB section selected (before, and after when it is the
       destination);
     - GdiFlush, GetObject, GetDIBits, SetDIBits, Set/GetDIBColorTable.
   A shadow copy of the pixels as of the last sync shows what the program
   changed; the bitmap is read back when GDI may have drawn on it (it has been
   selected into a DC since), and the two are merged byte by byte: bytes the
   program changed win. Formats the 3.1 GDI cannot take (16 and 32 bits per
   pixel, bit fields, top-down) go through a 24-bit bottom-up copy, and 4 and 8
   bit pixels are read back as 24-bit colours and matched to the colour table
   (a true-colour bitmap cannot be read back in the table's own indices). */

/* W32SCOMB.DLL cannot grow past an image size of 0x44000 (see build.py), so
   only a small table of handles is static: each DIB section's state lives at
   the start of its own memory block. */
#define MAXDIB 128
#define CCN 509
struct dibs {
    HBITMAP hbm;
    HDC dc;                 /* DC it is selected into, or NULL */
    DWORD pid;
    struct slot *slot;
    struct { DWORD key; int ix; } cc[CCN];      /* colour -> index cache */
    BYTE *bits, *shadow, *tmp, *xfer;
    DWORD size, stride, xstride;
    int w, h, bpp, topdown, unative, pnative, touched, ncol;
    DWORD mask[3];
    int sh[3], nb[3];
    BITMAPINFO *bi;         /* as the program gave it (with 256 colours of room) */
    BITMAPINFO *ubi;        /* the same, bottom-up: SetDIBits straight from bits */
    BITMAPINFO *xbi;        /* the transfer copy: bottom-up, 1 or 24 bits per pixel */
    BITMAPINFO *gbi;        /* scratch for GetDIBits (it rewrites the colour table) */
    DWORD lut[3][256];      /* 16/32 bpp: 8-bit channel value -> its bits in the pixel */
    BYTE *xprev;            /* the transfer copy of GDI's bitmap as last read or written */
    int xvalid;             /* xprev, and tmp as its conversion, are good */
};
static struct slot { HBITMAP hbm; HDC dc; DWORD pid; struct dibs *e; } slot[MAXDIB];
static int ndib;            /* entries in use (for the fast path) */

static void setdc(struct dibs *e, HDC dc) { e->dc = e->slot->dc = dc; e->touched = dc != NULL; }

static struct dibs *dib_hbm(HGDIOBJ h)
{
    int i;
    DWORD pid;
    if (!ndib || !h) return NULL;
    pid = GetCurrentProcessId();
    for (i = 0; i < MAXDIB; i++) if (slot[i].hbm == (HBITMAP)h && slot[i].pid == pid) return slot[i].e;
    return NULL;
}
static struct dibs *dib_dc(HDC dc)
{
    int i;
    DWORD pid;
    if (!ndib || !dc) return NULL;
    pid = GetCurrentProcessId();
    for (i = 0; i < MAXDIB; i++) if (slot[i].hbm && slot[i].dc == dc && slot[i].pid == pid) return slot[i].e;
    return NULL;
}

static void maskinfo(DWORD m, int *sh, int *nb)
{
    int s = 0, n = 0;
    if (m) { while (!(m & 1)) { m >>= 1; s++; } while (m & 1) { m >>= 1; n++; } }
    *sh = s; *nb = n;
}
static BYTE to8(DWORD v, int nb)
{
    if (!nb) return 0;
    if (nb >= 8) return (BYTE)(v >> (nb - 8));
    v <<= 8 - nb;
    return (BYTE)(v | (v >> nb));
}
static DWORD from8(BYTE v, int nb) { return nb >= 8 ? (DWORD)v << (nb - 8) : (DWORD)v >> (8 - nb); }

/* colour -> nearest colour-table index */
static int nearest(struct dibs *e, BYTE r, BYTE g, BYTE b)
{
    DWORD key = ((DWORD)r << 16) | ((DWORD)g << 8) | b | 0x1000000, best = 0xFFFFFFFF, d;
    int i, ix = 0, h = (int)(key % CCN);
    RGBQUAD *c = e->bi->bmiColors;
    if (e->cc[h].key == key) return e->cc[h].ix;
    for (i = 0; i < e->ncol; i++) {
        int dr = c[i].rgbRed - r, dg = c[i].rgbGreen - g, db = c[i].rgbBlue - b;
        d = (DWORD)(dr * dr + dg * dg + db * db);
        if (d < best) { best = d; ix = i; if (!d) break; }
    }
    e->cc[h].key = key; e->cc[h].ix = ix;
    return ix;
}

/* program format (bits/tmp) <-> transfer format (xfer: bottom-up, 1 or 24 bpp) */
static void to_xfer(struct dibs *e, BYTE *src)
{
    int y, x, k, ix;
    RGBQUAD *c = e->bi->bmiColors;
    for (y = 0; y < e->h; y++) {
        BYTE *s = src + (DWORD)(e->topdown ? e->h - 1 - y : y) * e->stride;
        BYTE *d = e->xfer + (DWORD)y * e->xstride;
        if (e->bpp == 1 || e->bpp == 24) { memcpy(d, s, e->stride); continue; }
        for (x = 0; x < e->w; x++) {
            if (e->bpp <= 8) {
                ix = e->bpp == 8 ? s[x] : (x & 1 ? s[x >> 1] & 15 : s[x >> 1] >> 4);
                d[3 * x] = c[ix].rgbBlue; d[3 * x + 1] = c[ix].rgbGreen; d[3 * x + 2] = c[ix].rgbRed;
            } else {
                DWORD p = e->bpp == 16 ? *(WORD *)(s + 2 * x) : *(DWORD *)(s + 4 * x);
                for (k = 0; k < 3; k++) d[3 * x + 2 - k] = to8((p & e->mask[k]) >> e->sh[k], e->nb[k]);
            }
        }
    }
}
/* Only the scan lines GDI changed since the last read-back or write are
   converted (the rest of dst, which is e->tmp, still holds them): an image
   list gets one icon drawn into it at a time, and converting all of it each
   time made filling a folder of 224 files in NewShell's Explorer quadratic. */
static void from_xfer_rows(struct dibs *e, BYTE *dst, int y0, int y1)
{
    int y, x, ix;
    for (y = y0; y < y1; y++) {
        BYTE *d = dst + (DWORD)(e->topdown ? e->h - 1 - y : y) * e->stride;
        BYTE *s = e->xfer + (DWORD)y * e->xstride;
        if (e->xvalid && dst == e->tmp && !memcmp(s, e->xprev + (DWORD)y * e->xstride, e->xstride)) continue;
        if (e->bpp == 1 || e->bpp == 24) { memcpy(d, s, e->stride); continue; }
        if (e->bpp == 4) memset(d, 0, e->stride);
        for (x = 0; x < e->w; x++) {
            if (e->bpp <= 8) {
                ix = nearest(e, s[3 * x + 2], s[3 * x + 1], s[3 * x]);
                if (e->bpp == 8) d[x] = (BYTE)ix;
                else d[x >> 1] |= (BYTE)(x & 1 ? ix : ix << 4);
            } else {
                /* a table per channel: this loop ran for every pixel of every
                   read-back and took 40% of NewShell Explorer's time */
                DWORD p = e->lut[0][s[3 * x + 2]] | e->lut[1][s[3 * x + 1]] | e->lut[2][s[3 * x]];
                if (e->bpp == 16) *(WORD *)(d + 2 * x) = (WORD)p; else *(DWORD *)(d + 4 * x) = p;
            }
        }
    }
}

static void from_xfer(struct dibs *e, BYTE *dst) { from_xfer_rows(e, dst, 0, e->h); }

/* run f with the bitmap out of its DC (GetDIBits/SetDIBits need that) */
static HBITMAP dib_out(struct dibs *e)
{
    HBITMAP t;
    if (!e->dc) return NULL;
    t = CreateBitmap(1, 1, 1, 1, NULL);
    SelectObject(e->dc, t);
    return t;
}
static void dib_in(struct dibs *e, HBITMAP t)
{
    if (!t) return;
    SelectObject(e->dc, e->hbm);
    DeleteObject(t);
}

static void dib_push(struct dibs *e)
{
    HDC m = CreateCompatibleDC(NULL);
    HBITMAP t;
    GL(2, e->hbm, e->dc, e->size);
    t = dib_out(e);
    if (!e->unative) to_xfer(e, e->bits);
    if (!e->unative && !e->pnative) {          /* what GDI holds now, both ways */
        memcpy(e->xprev, e->xfer, e->xstride * e->h);
        memcpy(e->tmp, e->bits, e->size);
        e->xvalid = 1;
    } else e->xvalid = 0;
    GL(0x12, m, e->unative, e->h);
    SetDIBits(m, e->hbm, 0, e->h, e->unative ? e->bits : e->xfer, e->unative ? e->ubi : e->xbi, DIB_RGB_COLORS);
    dib_in(e, t);
    DeleteDC(m);
    GL(0x102, 0, 0, 0);
}

static void dib_pull(struct dibs *e)
{
    HDC m = CreateCompatibleDC(NULL);
    HBITMAP t;
    GL(3, e->hbm, e->dc, e->size);
    t = dib_out(e);
    memcpy(e->gbi, e->xbi, sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD));
    GetDIBits(m, e->hbm, 0, e->h, e->pnative ? e->tmp : e->xfer, e->gbi, DIB_RGB_COLORS);
    dib_in(e, t);
    DeleteDC(m);
    if (!e->pnative) {
        from_xfer(e, e->tmp);
        memcpy(e->xprev, e->xfer, e->xstride * e->h);
        e->xvalid = 1;
    }
    if (e->bpp == 1) {
        /* a monochrome bitmap reads back as 0 = black, 1 = white */
        RGBQUAD *c = e->bi->bmiColors;
        if (c[0].rgbRed + c[0].rgbGreen + c[0].rgbBlue > c[1].rgbRed + c[1].rgbGreen + c[1].rgbBlue) {
            DWORD i;
            for (i = 0; i < e->size; i++) e->tmp[i] = (BYTE)~e->tmp[i];
        }
    }
}

static int changed(struct dibs *e)
{
    DWORD *a = (DWORD *)e->bits, *b = (DWORD *)e->shadow, n = e->size / 4;
    while (n--) if (*a++ != *b++) return 1;
    return 0;
}

static void dib_sync(struct dibs *e)
{
    int app = changed(e);
    if (e->touched) {
        dib_pull(e);
        if (app) {
            DWORD i, n = e->size / 4;
            DWORD *b = (DWORD *)e->bits, *s = (DWORD *)e->shadow, *t = (DWORD *)e->tmp;
            for (i = 0; i < n; i++) {
                if (b[i] == s[i]) b[i] = t[i];
                else if (b[i] != t[i] && t[i] != s[i]) {
                    /* both changed this word: per byte, the program's change wins */
                    BYTE *bb = (BYTE *)(b + i), *ss = (BYTE *)(s + i), *tt = (BYTE *)(t + i);
                    int k;
                    for (k = 0; k < 4; k++) if (bb[k] == ss[k]) bb[k] = tt[k];
                }
            }
        } else memcpy(e->bits, e->tmp, e->size);
    }
    if (app) dib_push(e);
    memcpy(e->shadow, e->bits, e->size);
    e->touched = e->dc != NULL;
}

HBITMAP XAPI X_CreateDIBSection(HDC dc, CONST BITMAPINFO *bmi, UINT usage, VOID **ppv, HANDLE hs, DWORD off)
{
    CONST BITMAPINFOHEADER *bh;
    struct dibs *e;
    struct slot *sl = NULL;
    DWORD total, hdr = sizeof(BITMAPINFOHEADER) + 256 * sizeof(RGBQUAD);
    int i, w, h, bpp, ncol;
    HDC sdc;
    BYTE *mem;
    (void)hs; (void)off;
    if (ppv) *ppv = NULL;
    GL(6, dc, bmi ? bmi->bmiHeader.biWidth : 0, bmi ? bmi->bmiHeader.biHeight : 0);
    if (!bmi) return NULL;
    bh = &bmi->bmiHeader;
    w = bh->biWidth; h = bh->biHeight < 0 ? -bh->biHeight : bh->biHeight; bpp = bh->biBitCount;
    if (w <= 0 || !h || bh->biSize < sizeof(BITMAPINFOHEADER) || bh->biPlanes != 1) return NULL;
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return NULL;
    if (bh->biCompression != BI_RGB && !(bh->biCompression == BI_BITFIELDS && (bpp == 16 || bpp == 32))) return NULL;
    for (i = 0; i < MAXDIB; i++) {
        if (!slot[i].hbm) { sl = &slot[i]; break; }
        if (X_GetObjectType(slot[i].hbm) != OBJ_BITMAP) {      /* left by an ended program */
            slot[i].hbm = NULL; ndib--; sl = &slot[i]; break;
        }
    }
    if (!sl) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    total = sizeof(struct dibs) + 4 * hdr + 3 * ((((DWORD)w * bpp + 31) / 32) * 4 * h) +
            2 * ((bpp == 1 ? 1 : 24) * (DWORD)w * h / 8 + 4 * h) + 64;
    mem = VirtualAlloc(NULL, total, MEM_COMMIT, PAGE_READWRITE);
    if (!mem) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    memset(mem, 0, total);
    e = (struct dibs *)mem;
    mem += (sizeof(struct dibs) + 15) & ~15;
    e->w = w; e->h = h; e->bpp = bpp; e->topdown = bh->biHeight < 0;
    e->stride = (((DWORD)w * bpp + 31) / 32) * 4;
    e->size = e->stride * h;
    e->unative = !e->topdown && bpp != 16 && bpp != 32;
    e->pnative = !e->topdown && (bpp == 1 || bpp == 24);
    e->xstride = bpp == 1 ? e->stride : (((DWORD)w * 24 + 31) / 32) * 4;
    ncol = bpp <= 8 ? (bh->biClrUsed && bh->biClrUsed < (1UL << bpp) ? bh->biClrUsed : 1 << bpp) : 0;
    e->ncol = ncol;
    e->bits = mem; e->shadow = mem + e->size; e->tmp = mem + 2 * e->size;
    e->bi = (BITMAPINFO *)(mem + 3 * e->size);
    e->ubi = (BITMAPINFO *)((BYTE *)e->bi + hdr);
    e->xbi = (BITMAPINFO *)((BYTE *)e->ubi + hdr);
    e->gbi = (BITMAPINFO *)((BYTE *)e->xbi + hdr);
    e->xfer = (BYTE *)e->gbi + hdr;
    e->xprev = e->xfer + (bpp == 1 ? e->stride : (((DWORD)w * 24 + 31) / 32) * 4) * h;
    memcpy(e->bi, bh, sizeof(BITMAPINFOHEADER));
    e->bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    if (ncol) {
        if (usage == DIB_PAL_COLORS) {
            HPALETTE p = (HPALETTE)X_GetCurrentObject(dc, OBJ_PAL);
            CONST WORD *ix = (CONST WORD *)((CONST BYTE *)bh + bh->biSize);
            PALETTEENTRY pe;
            for (i = 0; i < ncol; i++) {
                if (!p || !GetPaletteEntries(p, ix[i], 1, &pe)) pe.peRed = pe.peGreen = pe.peBlue = 0;
                e->bi->bmiColors[i].rgbRed = pe.peRed; e->bi->bmiColors[i].rgbGreen = pe.peGreen;
                e->bi->bmiColors[i].rgbBlue = pe.peBlue;
            }
        } else memcpy(e->bi->bmiColors, (CONST BYTE *)bh + bh->biSize, ncol * sizeof(RGBQUAD));
    }
    if (bpp == 16 || bpp == 32) {
        if (bh->biCompression == BI_BITFIELDS) memcpy(e->mask, (CONST BYTE *)bh + bh->biSize, 12);
        else if (bpp == 16) { e->mask[0] = 0x7C00; e->mask[1] = 0x03E0; e->mask[2] = 0x001F; }
        else { e->mask[0] = 0xFF0000; e->mask[1] = 0xFF00; e->mask[2] = 0xFF; }
        for (i = 0; i < 3; i++) {
            int v;
            maskinfo(e->mask[i], &e->sh[i], &e->nb[i]);
            for (v = 0; v < 256; v++) e->lut[i][v] = (from8((BYTE)v, e->nb[i]) << e->sh[i]) & e->mask[i];
        }
    }
    memcpy(e->ubi, e->bi, hdr);
    e->ubi->bmiHeader.biHeight = h;
    e->ubi->bmiHeader.biSizeImage = 0;
    memcpy(e->xbi, e->ubi, hdr);
    e->xbi->bmiHeader.biCompression = BI_RGB;
    if (bpp != 1) { e->xbi->bmiHeader.biBitCount = 24; e->xbi->bmiHeader.biClrUsed = 0; }
    if (bpp == 1) e->hbm = CreateBitmap(w, h, 1, 1, NULL);
    else {
        sdc = GetDC(NULL);
        e->hbm = CreateCompatibleBitmap(sdc, w, h);
        ReleaseDC(NULL, sdc);
    }
    if (!e->hbm) { VirtualFree(e, 0, MEM_RELEASE); return NULL; }
    e->pid = GetCurrentProcessId();
    e->slot = sl;
    sl->hbm = e->hbm; sl->dc = NULL; sl->pid = e->pid; sl->e = e;
    ndib++;
    dib_push(e);                    /* the bitmap starts as the (zeroed) pixels */
    if (ppv) *ppv = e->bits;
    return e->hbm;
}

static void dib_free(struct dibs *e)
{
    memset(e->slot, 0, sizeof *e->slot);
    VirtualFree(e, 0, MEM_RELEASE);
    ndib--;
}

UINT XAPI X_SetDIBColorTable(HDC dc, UINT start, UINT n, CONST RGBQUAD *c)
{
    struct dibs *e = dib_dc(dc);
    UINT i;
    if (!e || !e->ncol || start >= (UINT)e->ncol) return 0;
    dib_sync(e);
    if (n > e->ncol - start) n = e->ncol - start;
    for (i = 0; i < n; i++) e->bi->bmiColors[start + i] = e->ubi->bmiColors[start + i] = c[i];
    memset(e->cc, 0, sizeof e->cc);
    e->xvalid = 0;
    dib_push(e);
    return n;
}

UINT XAPI X_GetDIBColorTable(HDC dc, UINT start, UINT n, RGBQUAD *c)
{
    struct dibs *e = dib_dc(dc);
    UINT i;
    if (!e || !e->ncol || start >= (UINT)e->ncol) return 0;
    if (n > e->ncol - start) n = e->ncol - start;
    for (i = 0; i < n; i++) c[i] = e->bi->bmiColors[start + i];
    return n;
}

/* --- wrappers of functions Win32s does implement (W_Name wraps Name) --- */

HGDIOBJ XAPI W_SelectObject(HDC dc, HGDIOBJ o)
{
    struct dibs *n, *cur;
    HGDIOBJ r;
    if (!ndib) return SelectObject(dc, o);
    n = dib_hbm(o); cur = dib_dc(dc);
    if (!n && !cur) return SelectObject(dc, o);
    if (n == cur) return o;
    if (cur && X_GetObjectType(o) == OBJ_BITMAP) dib_sync(cur);     /* GDI's drawing so far */
    if (n) dib_sync(n);                                            /* the program's */
    r = SelectObject(dc, o);
    if (r) {
        if (cur && r == (HGDIOBJ)cur->hbm) setdc(cur, NULL);
        if (n) setdc(n, dc);
    }
    return r;
}

BOOL XAPI W_DeleteDC(HDC dc)
{
    struct dibs *e = dib_dc(dc);
    if (e) { dib_sync(e); setdc(e, NULL); }
    return DeleteDC(dc);
}

BOOL XAPI W_DeleteObject(HGDIOBJ o)
{
    struct dibs *e = dib_hbm(o);
    BOOL r;
    if (e && e->dc) return FALSE;       /* still selected, as Windows says */
    r = DeleteObject(o);
    if (r && e) dib_free(e);
    return r;
}

/* Before a blit only the program's own changes have to reach GDI's bitmap:
   if it has not touched the pixels since the last sync, GDI's copy is
   current and nothing is read back (a source is only read; a destination is
   read back after the blit anyway). Syncing every source in full - read back
   the whole bitmap, convert, merge - made each icon NewShell's Explorer drew
   from its image list cost a read-back of the whole list. */
static struct dibs *pre(HDC d, HDC s)
{
    struct dibs *ed = dib_dc(d), *es = s && s != d ? dib_dc(s) : NULL;
    if (es && changed(es)) dib_sync(es);
    if (ed && changed(ed)) dib_sync(ed);
    return ed;
}
static void post(struct dibs *ed) { if (ed) { ed->touched = 1; dib_sync(ed); } }

BOOL XAPI W_BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop)
{
    struct dibs *ed;
    BOOL r;
    if (!ndib) return BitBlt(d, x, y, w, h, s, sx, sy, rop);
    GL(1, d, s, (w << 16) | (h & 0xFFFF));
    ed = pre(d, s);
    GL(0x11, d, s, ed);
    r = BitBlt(d, x, y, w, h, s, sx, sy, rop);
    GL(0x21, r, 0, 0);
    post(ed);
    GL(0x101, r, 0, 0);
    return r;
}

BOOL XAPI W_StretchBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, int sw, int sh, DWORD rop)
{
    struct dibs *ed;
    BOOL r;
    if (!ndib) return StretchBlt(d, x, y, w, h, s, sx, sy, sw, sh, rop);
    ed = pre(d, s);
    r = StretchBlt(d, x, y, w, h, s, sx, sy, sw, sh, rop);
    post(ed);
    return r;
}

BOOL XAPI W_PatBlt(HDC d, int x, int y, int w, int h, DWORD rop)
{
    struct dibs *ed;
    BOOL r;
    if (!ndib) return PatBlt(d, x, y, w, h, rop);
    ed = pre(d, NULL);
    r = PatBlt(d, x, y, w, h, rop);
    post(ed);
    return r;
}

int XAPI W_StretchDIBits(HDC d, int x, int y, int w, int h, int sx, int sy, int sw, int sh,
                         CONST VOID *bits, CONST BITMAPINFO *bi, UINT use, DWORD rop)
{
    struct dibs *ed;
    int r;
    if (!ndib) return StretchDIBits(d, x, y, w, h, sx, sy, sw, sh, bits, bi, use, rop);
    ed = pre(d, NULL);
    r = StretchDIBits(d, x, y, w, h, sx, sy, sw, sh, bits, bi, use, rop);
    post(ed);
    return r;
}

int XAPI W_SetDIBitsToDevice(HDC d, int x, int y, DWORD w, DWORD h, int sx, int sy, UINT start, UINT n,
                             CONST VOID *bits, CONST BITMAPINFO *bi, UINT use)
{
    struct dibs *ed;
    int r;
    CONST BITMAPINFOHEADER *bh = bi ? &bi->bmiHeader : NULL;
    LONG ht = bh ? (bh->biHeight < 0 ? -bh->biHeight : bh->biHeight) : 0;
    if (bh && n && (LONG)n < ht && bh->biSize >= sizeof(BITMAPINFOHEADER)) {
        /* A band of a taller DIB (Win32: bits hold scan lines start..start+n-1,
           y source counted in the whole DIB). Windows 3.1 reads the band
           differently, so pass a DIB that is just the band. */
        struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } t;
        DWORD nc = bh->biBitCount <= 8 ? (bh->biClrUsed ? bh->biClrUsed : 1UL << bh->biBitCount)
                                       : (bh->biCompression == BI_BITFIELDS ? 3 : 0);
        DWORD cb = nc * (use == DIB_PAL_COLORS && bh->biBitCount <= 8 ? 2 : 4);
        if (cb > sizeof t.c) cb = sizeof t.c;
        memcpy(&t.h, bh, sizeof t.h);
        memcpy(t.c, (CONST BYTE *)bh + bh->biSize, cb);
        t.h.biSize = sizeof t.h;
        t.h.biHeight = bh->biHeight < 0 ? -(LONG)n : (LONG)n;
        t.h.biSizeImage = ((t.h.biWidth * t.h.biBitCount + 31) / 32) * 4 * n;
        if (bh->biHeight > 0) sy -= start;
        else sy -= (int)(ht - start - n);
        return W_SetDIBitsToDevice(d, x, y, w, h, sx, sy, 0, n, bits, (CONST BITMAPINFO *)&t, use);
    }
    /* Windows 3.1 (with VBESVGA at least) draws nothing for SetDIBitsToDevice
       into a memory DC (test\bandt.c, cases F1-F5: fresh bitmaps stayed as
       they were); StretchDIBits at 1:1 does. NT Minesweeper builds its tiles
       so (its field was black). A whole DIB only, which a band is by now. */
    if (bh && start == 0 && (LONG)n >= ht && X_GetCurrentObject(d, OBJ_BITMAP)) {
        r = W_StretchDIBits(d, x, y, (int)w, (int)h, sx, sy, (int)w, (int)h, bits, bi, use, SRCCOPY);
        return r ? (int)n : 0;
    }
    if (!ndib) return SetDIBitsToDevice(d, x, y, w, h, sx, sy, start, n, bits, bi, use);
    ed = pre(d, NULL);
    r = SetDIBitsToDevice(d, x, y, w, h, sx, sy, start, n, bits, bi, use);
    post(ed);
    return r;
}

BOOL XAPI W_GdiFlush(VOID)
{
    int i;
    DWORD pid;
    if (ndib) {
        pid = GetCurrentProcessId();
        for (i = 0; i < MAXDIB; i++) if (slot[i].hbm && slot[i].pid == pid && slot[i].dc) dib_sync(slot[i].e);
    }
    return GdiFlush();
}

int XAPI W_GetObjectA(HGDIOBJ h, int cb, LPVOID pv)
{
    struct dibs *e = dib_hbm(h);
    DIBSECTION *ds = pv;
    if (!e) return GetObjectA(h, cb, pv);
    if (!pv) return sizeof(DIBSECTION);
    if (cb < (int)sizeof(BITMAP)) return 0;
    if (e->dc) dib_sync(e);
    ds->dsBm.bmType = 0; ds->dsBm.bmWidth = e->w; ds->dsBm.bmHeight = e->h;
    ds->dsBm.bmWidthBytes = e->stride; ds->dsBm.bmPlanes = 1; ds->dsBm.bmBitsPixel = (WORD)e->bpp;
    ds->dsBm.bmBits = e->bits;
    if (cb < (int)sizeof(DIBSECTION)) return sizeof(BITMAP);
    memcpy(&ds->dsBmih, e->bi, sizeof(BITMAPINFOHEADER));
    ds->dsBmih.biSizeImage = e->size;
    memcpy(ds->dsBitfields, e->mask, sizeof ds->dsBitfields);
    ds->dshSection = NULL; ds->dsOffset = 0;
    return sizeof(DIBSECTION);
}

/* Win32s's GetDIBits of a device bitmap gives the bits but leaves the colour
   table it used empty (zeros) for 1 and 4 bits per pixel: an image saved so
   (NewShell's icon cache: ImageList_Write) came back all black. Windows 3.1
   makes those with black and white, and the 16 standard VGA colours. */
static void dib_stdcolours(LPBITMAPINFO bi, UINT use)
{
    static const BYTE vga[16][3] = {
        { 0, 0, 0 }, { 0x80, 0, 0 }, { 0, 0x80, 0 }, { 0x80, 0x80, 0 }, { 0, 0, 0x80 }, { 0x80, 0, 0x80 }, { 0, 0x80, 0x80 },
        { 0xC0, 0xC0, 0xC0 }, { 0x80, 0x80, 0x80 }, { 0xFF, 0, 0 }, { 0, 0xFF, 0 }, { 0xFF, 0xFF, 0 }, { 0, 0, 0xFF },
        { 0xFF, 0, 0xFF }, { 0, 0xFF, 0xFF }, { 0xFF, 0xFF, 0xFF }
    };
    int i, k, nc;
    BYTE *c;
    if (!bi || use != DIB_RGB_COLORS || bi->bmiHeader.biSize < sizeof(BITMAPINFOHEADER)) return;
    k = bi->bmiHeader.biBitCount;
    if (k != 1 && k != 4) return;
    nc = 1 << k;
    c = (BYTE *)bi->bmiColors;
    for (i = 0; i < nc * 4; i++) if (c[i]) return;     /* Windows gave one */
    for (i = 0; i < nc; i++) {
        const BYTE *v = k == 1 ? (i ? vga[15] : vga[0]) : vga[i];
        c[4 * i] = v[2]; c[4 * i + 1] = v[1]; c[4 * i + 2] = v[0]; c[4 * i + 3] = 0;
    }
}

int XAPI W_GetDIBits(HDC dc, HBITMAP hb, UINT start, UINT n, LPVOID bits, LPBITMAPINFO bi, UINT use)
{
    struct dibs *e = dib_hbm(hb);
    HBITMAP t;
    int r;
    if (!e) {
        r = GetDIBits(dc, hb, start, n, bits, bi, use);
        if (r) dib_stdcolours(bi, use);
        return r;
    }
    dib_sync(e);
    t = dib_out(e);
    r = GetDIBits(dc, hb, start, n, bits, bi, use);
    dib_in(e, t);
    if (r) dib_stdcolours(bi, use);                 /* GDI's copy is a device bitmap: the same */
    return r;
}

int XAPI W_SetDIBits(HDC dc, HBITMAP hb, UINT start, UINT n, CONST VOID *bits, CONST BITMAPINFO *bi, UINT use)
{
    struct dibs *e = dib_hbm(hb);
    HBITMAP t;
    int r;
    if (!e) return SetDIBits(dc, hb, start, n, bits, bi, use);
    dib_sync(e);
    t = dib_out(e);
    r = SetDIBits(dc, hb, start, n, bits, bi, use);
    dib_in(e, t);
    e->touched = 1;
    dib_sync(e);
    return r;
}
