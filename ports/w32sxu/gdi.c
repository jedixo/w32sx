/* W32SXU: GDI32 wide-character functions, and text drawing (included by w32sxu.c). */

/* ------------------------------------------------------------------ fonts */

/* LOGFONT is 28 bytes of numbers followed by the face name */
static void lf_a2w(const LOGFONTA *a, LOGFONTW *w)
{
    memcpy(w, a, 28);
    a2wb(a->lfFaceName, -1, w->lfFaceName, LF_FACESIZE);
}
static void lf_w2a(const LOGFONTW *w, LOGFONTA *a)
{
    memcpy(a, w, 28);
    w2ab(w->lfFaceName, -1, a->lfFaceName, LF_FACESIZE);
}

static void tm_a2w(const TEXTMETRICA *a, TEXTMETRICW *w)
{
    w->tmHeight = a->tmHeight; w->tmAscent = a->tmAscent; w->tmDescent = a->tmDescent;
    w->tmInternalLeading = a->tmInternalLeading; w->tmExternalLeading = a->tmExternalLeading;
    w->tmAveCharWidth = a->tmAveCharWidth; w->tmMaxCharWidth = a->tmMaxCharWidth;
    w->tmWeight = a->tmWeight; w->tmOverhang = a->tmOverhang;
    w->tmDigitizedAspectX = a->tmDigitizedAspectX; w->tmDigitizedAspectY = a->tmDigitizedAspectY;
    w->tmFirstChar = (WCHAR)a2wc((BYTE)a->tmFirstChar);
    w->tmLastChar = (WCHAR)a2wc((BYTE)a->tmLastChar);
    w->tmDefaultChar = (WCHAR)a2wc((BYTE)a->tmDefaultChar);
    w->tmBreakChar = (WCHAR)a2wc((BYTE)a->tmBreakChar);
    w->tmItalic = a->tmItalic; w->tmUnderlined = a->tmUnderlined; w->tmStruckOut = a->tmStruckOut;
    w->tmPitchAndFamily = a->tmPitchAndFamily; w->tmCharSet = a->tmCharSet;
}

HFONT UAPI U_CreateFontIndirectW(CONST LOGFONTW *w)
{
    LOGFONTA a;
    if (!w) return NULL;
    lf_w2a(w, &a);
    return CreateFontIndirectA(&a);
}

HFONT UAPI U_CreateFontW(int h, int w, int esc, int ori, int wt, DWORD it, DWORD ul, DWORD so,
                         DWORD cs, DWORD op, DWORD cp, DWORD q, DWORD pf, LPCWSTR face)
{
    char a[LF_FACESIZE];
    w2ab(face, -1, a, sizeof a);
    return CreateFontA(h, w, esc, ori, wt, it, ul, so, cs, op, cp, q, pf, face ? a : NULL);
}

int UAPI U_GetObjectW(HGDIOBJ h, int n, LPVOID p)
{
    LOGFONTA a;
    LOGFONTW w;
    if (GetObjectType(h) != OBJ_FONT) return GetObjectA(h, n, p);
    if (!p) return sizeof w;
    if (!GetObjectA(h, sizeof a, &a)) return 0;
    lf_a2w(&a, &w);
    if (n > (int)sizeof w) n = sizeof w;
    memcpy(p, &w, n);
    return n;
}

typedef struct { FONTENUMPROCW proc; LPARAM l; } ENUMW;

static int CALLBACK enum_a2w(CONST LOGFONTA *lf, CONST TEXTMETRICA *tm, DWORD type, LPARAM l)
{
    ENUMW *e = (ENUMW *)l;
    ENUMLOGFONTW elf;
    NEWTEXTMETRICW ntm;
    memset(&elf, 0, sizeof elf);
    memset(&ntm, 0, sizeof ntm);
    lf_a2w(lf, &elf.elfLogFont);
    if (type & TRUETYPE_FONTTYPE) {
        const ENUMLOGFONTA *ea = (const ENUMLOGFONTA *)lf;
        const NEWTEXTMETRICA *na = (const NEWTEXTMETRICA *)tm;
        a2wb((LPCSTR)ea->elfFullName, -1, elf.elfFullName, LF_FULLFACESIZE);
        a2wb((LPCSTR)ea->elfStyle, -1, elf.elfStyle, LF_FACESIZE);
        ntm.ntmFlags = na->ntmFlags; ntm.ntmSizeEM = na->ntmSizeEM;
        ntm.ntmCellHeight = na->ntmCellHeight; ntm.ntmAvgWidth = na->ntmAvgWidth;
    } else {
        a2wb(lf->lfFaceName, -1, elf.elfFullName, LF_FULLFACESIZE);
    }
    tm_a2w(tm, (TEXTMETRICW *)&ntm);
    return e->proc((LOGFONTW *)&elf, (TEXTMETRICW *)&ntm, type, e->l);
}

int UAPI U_EnumFontFamiliesW(HDC dc, LPCWSTR fam, FONTENUMPROCW p, LPARAM l)
{
    ENUMW e;
    char a[LF_FACESIZE];
    e.proc = p; e.l = l;
    w2ab(fam, -1, a, sizeof a);
    return EnumFontFamiliesA(dc, fam ? a : NULL, (FONTENUMPROCA)enum_a2w, (LPARAM)&e);
}

int UAPI U_EnumFontsW(HDC dc, LPCWSTR face, FONTENUMPROCW p, LPARAM l)
{
    ENUMW e;
    char a[LF_FACESIZE];
    e.proc = p; e.l = l;
    w2ab(face, -1, a, sizeof a);
    return EnumFontsA(dc, face ? a : NULL, (FONTENUMPROCA)enum_a2w, (LPARAM)&e);
}

int UAPI U_EnumFontFamiliesExW(HDC dc, LPLOGFONTW lf, FONTENUMPROCW p, LPARAM l, DWORD fl)
{
    ENUMW e;
    LOGFONTA a;
    e.proc = p; e.l = l;
    lf_w2a(lf, &a);
    return EnumFontFamiliesExA(dc, &a, (FONTENUMPROCA)enum_a2w, (LPARAM)&e, fl);
}

int UAPI U_AddFontResourceW(LPCWSTR f) { char a[MAX_PATH]; w2ab(f, -1, a, sizeof a); return AddFontResourceA(a); }
BOOL UAPI U_RemoveFontResourceW(LPCWSTR f) { char a[MAX_PATH]; w2ab(f, -1, a, sizeof a); return RemoveFontResourceA(a); }

BOOL UAPI U_GetCharWidth32A(HDC dc, UINT a, UINT b, LPINT w) { return GetCharWidthA(dc, a, b, w); }

/* the widths of wide characters a..b, through the ANSI code page */
BOOL UAPI U_GetCharWidth32W(HDC dc, UINT a, UINT b, LPINT w)
{
    UINT c;
    if (b < 0x80) return GetCharWidthA(dc, a, b, w);
    for (c = a; c <= b; c++, w++) {
        UINT k = (UINT)w2ac(c) & 0xFF;
        if (!GetCharWidthA(dc, k, k, w)) return FALSE;
    }
    return TRUE;
}

DWORD UAPI U_GetGlyphOutlineW(HDC dc, UINT c, UINT f, LPGLYPHMETRICS gm, DWORD n, LPVOID b, CONST MAT2 *m)
{
    return GetGlyphOutlineA(dc, (UINT)w2ac(c), f, gm, n, b, m);
}

DWORD UAPI U_GetKerningPairsW(HDC dc, DWORD n, LPKERNINGPAIR k)
{
    DWORD r = GetKerningPairsA(dc, n, k), i;
    if (k) for (i = 0; i < r && i < n; i++) {
        k[i].wFirst = (WORD)a2wc(k[i].wFirst & 0xFF);
        k[i].wSecond = (WORD)a2wc(k[i].wSecond & 0xFF);
    }
    return r;
}

/* ------------------------------------------------------------------ text */

/* wide string -> ANSI copy of n characters (n = -1: zero-terminated); *na = its length */
static LPSTR wan(LPCWSTR s, int n, int *na)
{
    LPSTR a;
    if (n < 0) n = wlen(s);
    a = ualloc(2 * n + 5);
    if (a) *na = w2ab(s, n, a, 2 * n + 1); else *na = 0;
    return a;
}

int UAPI U_DrawTextW(HDC dc, LPCWSTR s, int n, LPRECT rc, UINT f)
{
    int na, r;
    LPSTR a = wan(s, n, &na);
    if (!a) return 0;
    r = DrawTextA(dc, a, na, rc, f);
    if ((f & DT_MODIFYSTRING) && n < 0) a2wb(a, -1, (LPWSTR)s, wlen(s) + 5);
    LocalFree(a);
    return r;
}

int UAPI U_DrawTextExW(HDC dc, LPWSTR s, int n, LPRECT rc, UINT f, LPDRAWTEXTPARAMS p)
{
    int na, r;
    LPSTR a = wan(s, n, &na);
    if (!a) return 0;
    r = DrawTextExA(dc, a, na, rc, f, p);
    if ((f & DT_MODIFYSTRING) && n < 0) a2wb(a, -1, s, wlen(s) + 5);
    LocalFree(a);
    return r;
}

LONG UAPI U_TabbedTextOutW(HDC dc, int x, int y, LPCWSTR s, int n, int nt, LPINT t, int org)
{
    int na;
    LONG r;
    LPSTR a = wan(s, n, &na);
    if (!a) return 0;
    r = TabbedTextOutA(dc, x, y, a, na, nt, t, org);
    LocalFree(a);
    return r;
}

DWORD UAPI U_GetTabbedTextExtentW(HDC dc, LPCWSTR s, int n, int nt, LPINT t)
{
    int na;
    DWORD r;
    LPSTR a = wan(s, n, &na);
    if (!a) return 0;
    r = GetTabbedTextExtentA(dc, a, na, nt, t);
    LocalFree(a);
    return r;
}

/* With no output procedure, GrayString's data is the string to draw */
BOOL UAPI U_GrayStringW(HDC dc, HBRUSH br, GRAYSTRINGPROC p, LPARAM d, int n, int x, int y, int cx, int cy)
{
    int na;
    BOOL r;
    LPSTR a;
    if (p) return GrayStringA(dc, br, p, d, n, x, y, cx, cy);
    a = wan((LPCWSTR)d, n ? n : -1, &na);
    if (!a) return FALSE;
    r = GrayStringA(dc, br, NULL, (LPARAM)a, na, x, y, cx, cy);
    LocalFree(a);
    return r;
}

BOOL UAPI U_DrawStateW(HDC dc, HBRUSH br, DRAWSTATEPROC p, LPARAM d, WPARAM w, int x, int y, int cx, int cy, UINT f)
{
    int na, t = f & 0xF;
    BOOL r;
    LPSTR a;
    if ((t != DST_TEXT && t != DST_PREFIXTEXT) || p) return DrawStateA(dc, br, p, d, w, x, y, cx, cy, f);
    a = wan((LPCWSTR)d, w ? (int)w : -1, &na);
    if (!a) return FALSE;
    r = DrawStateA(dc, br, NULL, (LPARAM)a, na, x, y, cx, cy, f);
    LocalFree(a);
    return r;
}

BOOL UAPI U_GetTextExtentExPointW(HDC dc, LPCWSTR s, int n, int max, LPINT fit, LPINT dx, LPSIZE sz)
{
    int na, k, i, j;
    BOOL r;
    LPINT da = NULL;
    LPSTR a = wan(s, n, &na);
    if (!a) return FALSE;
    if (dx && na != n) da = ualloc(sizeof(int) * (na + 1));
    r = GetTextExtentExPointA(dc, a, na, max, fit ? &k : NULL, da ? da : dx, sz);
    if (r && (fit || da)) {
        /* byte positions -> character positions (double-byte code pages) */
        if (da || na != n) {
            int bytes = fit ? k : na, chars = 0;
            for (i = 0, j = 0; i < bytes && j < n; j++) {
                i += IsDBCSLeadByte((BYTE)a[i]) ? 2 : 1;
                if (da) dx[j] = da[i - 1 < na ? i - 1 : na - 1];
                chars++;
            }
            if (fit) *fit = chars;
        } else if (fit) *fit = k;
    }
    if (da) LocalFree(da);
    LocalFree(a);
    return r;
}

/* ------------------------------------------------------------------ device contexts */

/* DEVMODEW -> DEVMODEA: the two 32-character names shrink to 32 bytes each */
static DEVMODEA *dm_w2a(CONST DEVMODEW *w)
{
    DEVMODEA *a;
    int fw = (int)((BYTE *)&w->dmFormName - (BYTE *)w);
    int sz, size;
    if (!w) return NULL;
    size = w->dmSize;
    sz = size - 64 + w->dmDriverExtra;
    a = ualloc(sz < (int)sizeof *a ? sizeof *a : sz);
    if (!a) return NULL;
    memset(a, 0, sizeof *a);
    w2ab(w->dmDeviceName, CCHDEVICENAME, (LPSTR)a->dmDeviceName, CCHDEVICENAME);
    memcpy((BYTE *)a + CCHDEVICENAME, (BYTE *)w + 2 * CCHDEVICENAME, fw - 2 * CCHDEVICENAME);
    if (size > fw) {
        w2ab(w->dmFormName, CCHFORMNAME, (LPSTR)a->dmFormName, CCHFORMNAME);
        if (size > fw + 2 * CCHFORMNAME)
            memcpy((BYTE *)a + fw - CCHDEVICENAME + CCHFORMNAME, (BYTE *)w + fw + 2 * CCHFORMNAME,
                   size - fw - 2 * CCHFORMNAME);
    }
    a->dmSize = (WORD)(size - (size > fw ? 64 : 32));
    memcpy((BYTE *)a + a->dmSize, (BYTE *)w + size, w->dmDriverExtra);
    return a;
}

static void dm_a2w(CONST DEVMODEA *a, DEVMODEW *w)
{
    int fa = (int)((BYTE *)&a->dmFormName - (BYTE *)a);
    int size = a->dmSize;
    memset(w, 0, sizeof *w);
    a2wb((LPCSTR)a->dmDeviceName, CCHDEVICENAME, w->dmDeviceName, CCHDEVICENAME);
    memcpy((BYTE *)w + 2 * CCHDEVICENAME, (BYTE *)a + CCHDEVICENAME, fa - CCHDEVICENAME);
    if (size > fa) {
        a2wb((LPCSTR)a->dmFormName, CCHFORMNAME, w->dmFormName, CCHFORMNAME);
        if (size > fa + CCHFORMNAME && size - fa - CCHFORMNAME <= (int)sizeof *w - (fa + CCHDEVICENAME + 2 * CCHFORMNAME))
            memcpy((BYTE *)w + fa + CCHDEVICENAME + 2 * CCHFORMNAME, (BYTE *)a + fa + CCHFORMNAME, size - fa - CCHFORMNAME);
    }
    w->dmSize = (WORD)(size + (size > fa ? 64 : 32));
    w->dmDriverExtra = 0;
}

static HDC mkdc(int ic, LPCWSTR drv, LPCWSTR dev, LPCWSTR out, CONST DEVMODEW *dm)
{
    LPSTR a = wa(drv), b = wa(dev), c = wa(out);
    DEVMODEA *d = dm_w2a(dm);
    HDC r = ic ? CreateICA(a, b, c, d) : CreateDCA(a, b, c, d);
    ufree(a); ufree(b); ufree(c);
    if (d) LocalFree(d);
    return r;
}
HDC UAPI U_CreateDCW(LPCWSTR drv, LPCWSTR dev, LPCWSTR out, CONST DEVMODEW *dm) { return mkdc(0, drv, dev, out, dm); }
HDC UAPI U_CreateICW(LPCWSTR drv, LPCWSTR dev, LPCWSTR out, CONST DEVMODEW *dm) { return mkdc(1, drv, dev, out, dm); }

HDC UAPI U_ResetDCW(HDC dc, CONST DEVMODEW *dm)
{
    DEVMODEA *d = dm_w2a(dm);
    HDC r = ResetDCA(dc, d);
    if (d) LocalFree(d);
    return r;
}

int UAPI U_StartDocW(HDC dc, CONST DOCINFOW *w)
{
    DOCINFOA a;
    int r;
    memset(&a, 0, sizeof a);
    a.cbSize = sizeof a;
    a.lpszDocName = wa(w->lpszDocName);
    a.lpszOutput = wa(w->lpszOutput);
    r = StartDocA(dc, &a);
    ufree(a.lpszDocName); ufree(a.lpszOutput);
    return r;
}

BOOL UAPI U_EnumDisplaySettingsW(LPCWSTR dev, DWORD i, LPDEVMODEW w)
{
    DEVMODEA a;
    LPSTR d = wa(dev);
    BOOL r;
    memset(&a, 0, sizeof a);
    a.dmSize = sizeof a;
    r = EnumDisplaySettingsA(d, i, &a);
    ufree(d);
    if (r) {
        WORD sz = w->dmSize;
        DEVMODEW t;
        dm_a2w(&a, &t);
        memcpy(w, &t, sz && sz < sizeof t ? sz : sizeof t);
        w->dmSize = sz ? sz : sizeof t;
    }
    return r;
}

LONG UAPI U_ChangeDisplaySettingsW(LPDEVMODEW w, DWORD f)
{
    DEVMODEA *a = dm_w2a(w);
    LONG r = ChangeDisplaySettingsA(a, f);
    if (a) LocalFree(a);
    return r;
}

/* ------------------------------------------------------------------ metafiles */

HDC UAPI U_CreateMetaFileW(LPCWSTR f) { LPSTR a = wa(f); HDC r = CreateMetaFileA(a); ufree(a); return r; }
HMETAFILE UAPI U_GetMetaFileW(LPCWSTR f) { LPSTR a = wa(f); HMETAFILE r = GetMetaFileA(a); ufree(a); return r; }
HMETAFILE UAPI U_CopyMetaFileW(HMETAFILE m, LPCWSTR f) { LPSTR a = wa(f); HMETAFILE r = CopyMetaFileA(m, a); ufree(a); return r; }
