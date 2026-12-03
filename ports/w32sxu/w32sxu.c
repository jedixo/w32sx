/* W32SXU - Unicode window functions for Win32s 1.30c (2026-11).

   Win32s implements the KERNEL32 wide-character functions (CreateFileW,
   lstrlenW, MultiByteToWideChar ...) but only stubs the USER32 and GDI32 ones:
   CreateWindowExW, RegisterClassW, GetMessageW, SendMessageW, DialogBoxParamW,
   LoadIconW and some 200 more fail with ERROR_CALL_NOT_IMPLEMENTED. Programs
   built for Windows NT in Unicode (the NT accessories, for one) import them
   and stop.

   This DLL implements them on top of the ANSI functions, the way Windows NT
   itself runs ANSI programs, the other way round:

   - Strings are converted through the ANSI code page.
   - Every window and dialog procedure the program supplies is given to
     Windows as an ANSI procedure: a small thunk that converts the messages
     (character codes, WM_SETTEXT/WM_GETTEXT, WM_CREATE's CREATESTRUCT, list
     and combo box strings ...) to their wide form and calls the program's
     procedure. A procedure that Windows hands back (GetWindowLongW, for one)
     is given to the program as a wide procedure: a thunk converting the other
     way. Thunks are found again from the procedure they wrap, so a procedure
     handed out and set back is the original.
   - Messages the program sends or posts are converted to ANSI.

   W32SCOMB.DLL (the Win32s core, with W32SX) points the stubs at small thunks
   that load this DLL in each process that calls one of them and jump through
   UTab, the table of the U_ functions here (utab.asm, made by build.py from
   this file). Each U_Name implements the Win32 function Name.

   Win32s runs all 32-bit programs in one address space, so the state here
   (the thunks) is shared by all of them; a thunk only names a procedure
   address and a direction, so it stays correct whoever uses it. */
#define WINVER 0x0400
#define _WIN32_WINNT 0x0400
#include <windows.h>
#include <dde.h>
#include <ddeml.h>

#define UAPI WINAPI
#define ISATOM(p) ((((DWORD)(p)) >> 16) == 0)

void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, unsigned n)
{
    unsigned char *p = d;
    const unsigned char *q = s;
    if (p < q) while (n--) *p++ = *q++;
    else { p += n; q += n; while (n--) *--p = *--q; }
    return d;
}

/* ------------------------------------------------------------------ strings */

static int wlen(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static void *ualloc(unsigned n) { return LocalAlloc(LMEM_FIXED, n ? n : 1); }

/* wide -> ANSI into a buffer of cb bytes; n = -1 for a zero-terminated string.
   Always terminates (if cb > 0); returns the bytes written, not counting it. */
static int w2ab(LPCWSTR w, int n, LPSTR a, int cb)
{
    int k;
    if (cb <= 0) return 0;
    if (!w) { a[0] = 0; return 0; }
    if (n < 0) n = wlen(w);
    k = n ? WideCharToMultiByte(CP_ACP, 0, w, n, a, cb - 1, NULL, NULL) : 0;
    if (k <= 0 && n) {                      /* too long for the buffer: as much as fits */
        k = WideCharToMultiByte(CP_ACP, 0, w, n, NULL, 0, NULL, NULL);
        if (k >= cb) {
            LPSTR t = ualloc(k + 1);
            if (t) { WideCharToMultiByte(CP_ACP, 0, w, n, t, k, NULL, NULL); memcpy(a, t, cb - 1); LocalFree(t); }
            k = cb - 1;
        } else k = 0;
    }
    a[k] = 0;
    return k;
}
/* ANSI -> wide into a buffer of cch characters, the same way. */
static int a2wb(LPCSTR a, int n, LPWSTR w, int cch)
{
    int k;
    if (cch <= 0) return 0;
    if (!a) { w[0] = 0; return 0; }
    if (n < 0) n = lstrlenA(a);
    k = n ? MultiByteToWideChar(CP_ACP, 0, a, n, w, cch - 1) : 0;
    if (k <= 0 && n) {
        k = MultiByteToWideChar(CP_ACP, 0, a, n, NULL, 0);
        if (k >= cch) {
            LPWSTR t = ualloc(2 * k + 2);
            if (t) { MultiByteToWideChar(CP_ACP, 0, a, n, t, k); memcpy(w, t, 2 * (cch - 1)); LocalFree(t); }
            k = cch - 1;
        } else k = 0;
    }
    w[k] = 0;
    return k;
}
/* New ANSI copy of a wide string (LocalAlloc). NULL and atoms / resource
   ordinals (high word zero) are passed through unchanged; ufree knows them. */
static LPSTR wa(LPCWSTR w)
{
    int n;
    LPSTR a;
    if (ISATOM(w)) return (LPSTR)w;
    n = wlen(w);
    a = ualloc(2 * n + 1);
    if (a) w2ab(w, n, a, 2 * n + 1);
    return a;
}
static LPWSTR aw(LPCSTR a)
{
    int n;
    LPWSTR w;
    if (ISATOM(a)) return (LPWSTR)a;
    n = lstrlenA(a);
    w = ualloc(2 * n + 2);
    if (w) a2wb(a, n, w, n + 1);
    return w;
}
static void ufree(const void *p) { if (!ISATOM(p)) LocalFree((HLOCAL)p); }

/* A window or control name may be a resource ordinal: 0xFFFF, id (wide) or
   0xFF, id (ANSI), as in dialog templates for icons. */
static LPSTR wname(LPCWSTR w)
{
    LPSTR a;
    if (!ISATOM(w) && w[0] == 0xFFFF) {
        a = ualloc(4);
        if (a) { a[0] = (char)0xFF; a[1] = (char)(w[1] & 0xFF); a[2] = (char)(w[1] >> 8); a[3] = 0; }
        return a;
    }
    return wa(w);
}
static LPWSTR aname(LPCSTR a)
{
    LPWSTR w;
    if (!ISATOM(a) && (BYTE)a[0] == 0xFF) {
        w = ualloc(6);
        if (w) { w[0] = 0xFFFF; w[1] = (WCHAR)((BYTE)a[1] | ((BYTE)a[2] << 8)); w[2] = 0; }
        return w;
    }
    return aw(a);
}

/* character codes (wParam of WM_CHAR ...): double-byte ANSI characters come
   with the lead byte in bits 8-15 */
static WPARAM a2wc(WPARAM c)
{
    char b[2];
    WCHAR w = 0;
    int n;
    if (c < 0x80) return c;
    if (c > 0xFF) { b[0] = (char)(c >> 8); b[1] = (char)c; n = 2; } else { b[0] = (char)c; n = 1; }
    return MultiByteToWideChar(CP_ACP, 0, b, n, &w, 1) == 1 ? w : c;
}
static WPARAM w2ac(WPARAM c)
{
    char b[2];
    WCHAR w = (WCHAR)c;
    int n;
    if (c < 0x80) return c;
    n = WideCharToMultiByte(CP_ACP, 0, &w, 1, b, 2, NULL, NULL);
    if (n == 2) return ((BYTE)b[0] << 8) | (BYTE)b[1];
    return n == 1 ? (BYTE)b[0] : '?';
}

/* ------------------------------------------------------------------ thunks */

/* A thunk is 12 bytes of code, called like a window procedure:
       pop ecx / push proc / push ecx / jmp handler
   so the handler gets the wrapped procedure as an extra first argument. */
#pragma pack(push, 1)
typedef struct { BYTE pop, push; DWORD proc; BYTE push2, jmp; DWORD rel; } THUNK;
#pragma pack(pop)
enum { K_ATOW = 1,      /* ANSI-callable, wraps a wide procedure of the program */
       K_WTOA = 2 };    /* wide-callable, wraps an ANSI procedure of Windows */
#define NTH 4096
static THUNK th[NTH];
static BYTE thk[NTH];
static int nth;

LRESULT UAPI h_atow(WNDPROC wp, HWND h, UINT m, WPARAM w, LPARAM l);
LRESULT UAPI h_wtoa(WNDPROC ap, HWND h, UINT m, WPARAM w, LPARAM l);

static int thkind(const void *p, WNDPROC *inner)
{
    DWORD o = (DWORD)p - (DWORD)th;
    if (o >= (DWORD)nth * sizeof(THUNK) || o % sizeof(THUNK)) return 0;
    *inner = (WNDPROC)th[o / sizeof(THUNK)].proc;
    return thk[o / sizeof(THUNK)];
}
static WNDPROC mkthunk(int k, WNDPROC p)
{
    int i;
    THUNK *t;
    for (i = 0; i < nth; i++) if (thk[i] == k && th[i].proc == (DWORD)p) return (WNDPROC)&th[i];
    if (nth == NTH) return p;
    t = &th[nth];
    t->pop = 0x59; t->push = 0x68; t->proc = (DWORD)p; t->push2 = 0x51; t->jmp = 0xE9;
    t->rel = (DWORD)(k == K_ATOW ? (void *)h_atow : (void *)h_wtoa) - (DWORD)(t + 1);
    thk[nth++] = (BYTE)k;
    return (WNDPROC)t;
}
/* the procedure a wide caller sees for an ANSI procedure, and back */
static WNDPROC proc_w(WNDPROC a)
{
    WNDPROC in;
    if (!a) return NULL;
    if (thkind(a, &in) == K_ATOW) return in;
    return mkthunk(K_WTOA, a);
}
static WNDPROC proc_a(WNDPROC w)
{
    WNDPROC in;
    if (!w) return NULL;
    if (thkind(w, &in) == K_WTOA) return in;
    return mkthunk(K_ATOW, w);
}

/* ------------------------------------------------------------------ messages */

typedef LRESULT (*SENDF)(void *c, HWND h, UINT m, WPARAM w, LPARAM l);

static BOOL lbstrings(HWND h)
{
    LONG s = GetWindowLongA(h, GWL_STYLE);
    return !(s & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE)) || (s & LBS_HASSTRINGS);
}
static BOOL cbstrings(HWND h)
{
    LONG s = GetWindowLongA(h, GWL_STYLE);
    return !(s & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) || (s & CBS_HASSTRINGS);
}
static BOOL ismdichild(HWND parent)
{
    char c[16];
    return parent && GetClassNameA(parent, c, sizeof c) && !lstrcmpiA(c, "MDICLIENT");
}

/* EM_SETHANDLE / EM_GETHANDLE: a Windows 3.1 edit control keeps its text in
   16-bit memory, so a Win32 program cannot have it in a local memory block of
   its own (Windows NT's Notepad loads files that way). The block the program
   gives is remembered: its text is put in the control, and EM_GETHANDLE fills
   it with the control's text again and returns it. */
static struct { HWND h; HLOCAL m; } edh[32];

static HLOCAL edh_get(HWND h)
{
    int i;
    for (i = 0; i < 32; i++) if (edh[i].h == h) return edh[i].m;
    return NULL;
}
static void edh_set(HWND h, HLOCAL m)
{
    int i, fr = -1;
    for (i = 0; i < 32; i++) {
        if (edh[i].h == h) { edh[i].m = m; return; }
        if (fr < 0 && (!edh[i].h || !IsWindow(edh[i].h))) fr = i;
    }
    if (fr < 0) fr = 0;
    edh[fr].h = h; edh[fr].m = m;
}

/* WM_DROPFILES from an NT program (NT 4.0 File Manager drops files on other
   programs so) carries NT's DROPFILES block: DWORD offset of the names (20),
   POINT, BOOL fNC, BOOL fWide, then the names. Every reader of a drop here -
   Windows 3.1 programs, and Win32s's DragQueryFile, which calls Windows 3.1's
   SHELL - expects Windows 3.1's: WORD offset (8), 16-bit POINT, WORD fNC,
   ANSI names. A new block in that form replaces it. */
static HGLOBAL drop_w31(HGLOBAL hd)
{
    BYTE *p = hd ? GlobalLock(hd) : NULL, *q, *e;
    DWORD sz, n = 0, k;
    HGLOBAL r;
    if (!p) return hd;
    sz = GlobalSize(hd);
    if (sz < 22 || *(DWORD *)p != 20 || *(DWORD *)(p + 16) > 1) { GlobalUnlock(hd); return hd; }
    e = p + sz;
    for (q = p + 20; q < e; ) {                       /* the names' length in ANSI */
        if (*(DWORD *)(p + 16)) {
            LPCWSTR t = (LPCWSTR)q;
            if (q + 2 > e || !*t) break;
            k = WideCharToMultiByte(CP_ACP, 0, t, -1, NULL, 0, NULL, NULL);
            n += k;
            while (q + 2 <= e && *(LPCWSTR)q) q += 2;
            q += 2;
        } else {
            if (!*q) break;
            k = lstrlenA((LPCSTR)q) + 1;
            n += k;
            q += k;
        }
    }
    r = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, 8 + n + 1);
    if (!r || (q = GlobalLock(r)) == NULL) { if (r) GlobalFree(r); GlobalUnlock(hd); return hd; }
    *(WORD *)q = 8;
    *(SHORT *)(q + 2) = (SHORT)*(LONG *)(p + 4);
    *(SHORT *)(q + 4) = (SHORT)*(LONG *)(p + 8);
    *(WORD *)(q + 6) = (WORD)(*(DWORD *)(p + 12) != 0);
    if (*(DWORD *)(p + 16)) {
        BYTE *t = p + 20;
        for (k = 0; k < n && t + 2 <= e && *(LPCWSTR)t; ) {
            k += WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)t, -1, (LPSTR)q + 8 + k, (int)(n - k), NULL, NULL);
            while (t + 2 <= e && *(LPCWSTR)t) t += 2;
            t += 2;
        }
    } else memcpy(q + 8, p + 20, n);
    GlobalUnlock(r);
    GlobalUnlock(hd);
    GlobalFree(hd);
    return r;
}

/* a wide message (from the program) to an ANSI receiver f */
static LRESULT to_a(SENDF f, void *c, HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r;
    LPSTR s;
    int n;
    switch (m) {
    case WM_DROPFILES:
        w = (WPARAM)drop_w31((HGLOBAL)w);
        break;
    /* status bars (COMCTL32): the wide messages to the ANSI ones */
    case WM_USER + 11: case WM_USER + 12: case WM_USER + 13: {    /* SB_SETTEXTW, SB_GETTEXTLENGTHW, SB_GETTEXTW */
        char cls[24];
        if (!GetClassNameA(h, cls, sizeof cls) || lstrcmpiA(cls, "msctls_statusbar32")) break;
        if (m == WM_USER + 12) return f(c, h, WM_USER + 3, w, l);
        if (m == WM_USER + 11) {
            if ((w & 0x1000) || !l) return f(c, h, WM_USER + 1, w, l);          /* SBT_OWNERDRAW: data */
            s = wa((LPCWSTR)l);
            r = f(c, h, WM_USER + 1, w, (LPARAM)s);
            ufree(s);
            return r;
        }
        n = LOWORD(f(c, h, WM_USER + 3, w, 0));
        s = ualloc(n + 1);
        if (!s || !l) { if (s) LocalFree(s); return f(c, h, WM_USER + 3, w, 0); }
        s[0] = 0;
        r = f(c, h, WM_USER + 2, w, (LPARAM)s);
        a2wb(s, -1, (LPWSTR)l, n + 1);
        LocalFree(s);
        return r;
    }
    case EM_SETHANDLE: {
        LPCWSTR t = w ? LocalLock((HLOCAL)w) : NULL;
        s = t ? wa(t) : NULL;
        if (w) LocalUnlock((HLOCAL)w);
        f(c, h, WM_SETTEXT, 0, (LPARAM)(s ? s : ""));
        f(c, h, EM_SETMODIFY, FALSE, 0);
        if (s) ufree(s);
        edh_set(h, (HLOCAL)w);
        return 0;
    }
    case EM_GETHANDLE: {
        HLOCAL hl = edh_get(h);
        LPWSTR t;
        n = (int)f(c, h, WM_GETTEXTLENGTH, 0, 0);
        s = ualloc(n + 1);
        if (!s) return (LRESULT)hl;
        s[0] = 0;
        f(c, h, WM_GETTEXT, n + 1, (LPARAM)s);
        n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
        hl = hl ? LocalReAlloc(hl, 2 * n + 2, LMEM_MOVEABLE) : LocalAlloc(LMEM_MOVEABLE, 2 * n + 2);
        if (hl && (t = LocalLock(hl)) != NULL) {
            MultiByteToWideChar(CP_ACP, 0, s, -1, t, n);
            LocalUnlock(hl);
        }
        LocalFree(s);
        edh_set(h, hl);
        return (LRESULT)hl;
    }
    case WM_CHAR: case WM_DEADCHAR: case WM_SYSCHAR: case WM_SYSDEADCHAR: case EM_SETPASSWORDCHAR:
        return f(c, h, m, w2ac(w), l);
    case WM_MENUCHAR: case WM_CHARTOITEM:
        return f(c, h, m, MAKEWPARAM(w2ac(LOWORD(w)), HIWORD(w)), l);
    case LB_ADDSTRING: case LB_INSERTSTRING: case LB_FINDSTRING: case LB_FINDSTRINGEXACT: case LB_SELECTSTRING:
        if (!lbstrings(h)) break;
        goto str;
    case CB_ADDSTRING: case CB_INSERTSTRING: case CB_FINDSTRING: case CB_FINDSTRINGEXACT: case CB_SELECTSTRING:
        if (!cbstrings(h)) break;
        goto str;
    case WM_SETTEXT: case WM_WININICHANGE: case WM_DEVMODECHANGE: case EM_REPLACESEL:
    case LB_DIR: case CB_DIR: case LB_ADDFILE:
    str:
        if (!l) break;
        s = wa((LPCWSTR)l);
        r = f(c, h, m, w, (LPARAM)s);
        ufree(s);
        return r;
    case WM_GETTEXT:
        if (!l || (int)w <= 0) break;
        s = ualloc(2 * w + 1);
        if (!s) return 0;
        s[0] = 0;
        f(c, h, m, 2 * w, (LPARAM)s);
        n = a2wb(s, -1, (LPWSTR)l, w);
        LocalFree(s);
        return n;
    case LB_GETTEXT:
        if (!lbstrings(h)) break;
        n = (int)f(c, h, LB_GETTEXTLEN, w, 0);
        goto gettext;
    case CB_GETLBTEXT:
        if (!cbstrings(h)) break;
        n = (int)f(c, h, CB_GETLBTEXTLEN, w, 0);
    gettext:
        if (n < 0 || !l) return n;
        s = ualloc(n + 1);
        if (!s) return -1;
        s[0] = 0;
        r = f(c, h, m, w, (LPARAM)s);
        if (r >= 0) r = a2wb(s, -1, (LPWSTR)l, n + 1);
        LocalFree(s);
        return r;
    case EM_GETLINE:
        if (!l) break;
        n = *(WORD *)l;
        s = ualloc(2 * n + 2);
        if (!s) return 0;
        *(WORD *)s = (WORD)(2 * n > 0xFFFF ? 0xFFFF : 2 * n);
        r = f(c, h, m, w, (LPARAM)s);
        r = r > 0 && n ? MultiByteToWideChar(CP_ACP, 0, s, (int)r, (LPWSTR)l, n) : 0;
        LocalFree(s);
        return r;
    case EM_GETPASSWORDCHAR:
        return a2wc(f(c, h, m, w, l));
    case WM_NCCREATE: case WM_CREATE: {
        CREATESTRUCTW *cw = (CREATESTRUCTW *)l;
        CREATESTRUCTA ca;
        if (!cw) break;
        memcpy(&ca, cw, sizeof ca);
        ca.lpszName = wname(cw->lpszName);
        ca.lpszClass = wa(cw->lpszClass);
        r = f(c, h, m, w, (LPARAM)&ca);
        ufree(ca.lpszName); ufree(ca.lpszClass);
        return r;
    }
    case WM_MDICREATE: {
        MDICREATESTRUCTW *mw = (MDICREATESTRUCTW *)l;
        MDICREATESTRUCTA ma;
        if (!mw) break;
        memcpy(&ma, mw, sizeof ma);
        ma.szClass = wa(mw->szClass);
        ma.szTitle = wa(mw->szTitle);
        r = f(c, h, m, w, (LPARAM)&ma);
        ufree(ma.szClass); ufree(ma.szTitle);
        return r;
    }
    }
    return f(c, h, m, w, l);
}

static UINT findmsg;                    /* FINDMSGSTRING, once FindTextW has run */
static LPARAM fr_a2w(LPARAM l);         /* comdlg.c */

/* an ANSI message (from Windows) to a wide receiver f */
static LRESULT to_w(SENDF f, void *c, HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r;
    LPWSTR s;
    if (findmsg && m == findmsg) return f(c, h, m, w, fr_a2w(l));
    switch (m) {
    case WM_CHAR: case WM_DEADCHAR: case WM_SYSCHAR: case WM_SYSDEADCHAR: case EM_SETPASSWORDCHAR:
        return f(c, h, m, a2wc(w), l);
    case WM_MENUCHAR: case WM_CHARTOITEM:
        return f(c, h, m, MAKEWPARAM(a2wc(LOWORD(w)), HIWORD(w)), l);
    case WM_SETTEXT: case WM_WININICHANGE: case WM_DEVMODECHANGE:
        if (!l) break;
        s = aw((LPCSTR)l);
        r = f(c, h, m, w, (LPARAM)s);
        ufree(s);
        return r;
    case WM_GETTEXT:
        if (!l || (int)w <= 0) break;
        s = ualloc(2 * w + 2);
        if (!s) return 0;
        s[0] = 0;
        r = f(c, h, m, w, (LPARAM)s);
        if (r >= 0 && r < (int)w) s[r] = 0; else s[w - 1] = 0;
        r = w2ab(s, -1, (LPSTR)l, w);
        LocalFree(s);
        return r;
    case WM_NCCREATE: case WM_CREATE: {
        CREATESTRUCTA *ca = (CREATESTRUCTA *)l;
        CREATESTRUCTW cw;
        MDICREATESTRUCTW mw;
        MDICREATESTRUCTA *ma;
        if (!ca) break;
        memcpy(&cw, ca, sizeof cw);
        cw.lpszName = aname(ca->lpszName);
        cw.lpszClass = aw(ca->lpszClass);
        ma = NULL;
        if (ca->lpCreateParams && ismdichild(ca->hwndParent)) {
            ma = (MDICREATESTRUCTA *)ca->lpCreateParams;
            memcpy(&mw, ma, sizeof mw);
            mw.szClass = aw(ma->szClass);
            mw.szTitle = aw(ma->szTitle);
            cw.lpCreateParams = &mw;
        }
        r = f(c, h, m, w, (LPARAM)&cw);
        ufree(cw.lpszName); ufree(cw.lpszClass);
        if (ma) { ufree(mw.szClass); ufree(mw.szTitle); }
        return r;
    }
    }
    return f(c, h, m, w, l);
}

static void msg_a2w(MSG *m)
{
    switch (m->message) {
    case WM_CHAR: case WM_DEADCHAR: case WM_SYSCHAR: case WM_SYSDEADCHAR:
        m->wParam = a2wc(m->wParam);
    }
}
static void msg_w2a(MSG *m)
{
    switch (m->message) {
    case WM_CHAR: case WM_DEADCHAR: case WM_SYSCHAR: case WM_SYSDEADCHAR:
        m->wParam = w2ac(m->wParam);
    }
}

static LRESULT f_proc(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { return ((WNDPROC)c)(h, m, w, l); }
static LRESULT f_calla(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { return CallWindowProcA((WNDPROC)c, h, m, w, l); }
static LRESULT f_def(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { (void)c; return DefWindowProcA(h, m, w, l); }
static LRESULT f_defdlg(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { (void)c; return DefDlgProcA(h, m, w, l); }
static LRESULT f_defmdi(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { (void)c; return DefMDIChildProcA(h, m, w, l); }
static LRESULT f_defframe(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { return DefFrameProcA(h, (HWND)c, m, w, l); }
/* Win32s keeps only the low 16 bits of wParam when a message goes from a
   32-bit program to a 32-bit window procedure through 16-bit USER: -1 arrives
   as 65535 (NT 4.0 File Manager asks its tree for "the current selection"
   with -1). While a message sent here is out, wps holds its window, message
   and full wParam; h_atow, the way into every wide window procedure, puts the
   full value back when window, message and low word match. Messages whose
   wParam Win32s converts itself arrive with their high word rebuilt, or had
   none. Win32s DLL data is shared, so a message to another process's window
   finds its entry too. */
#define WPMAX 32
static struct { HWND h; UINT m; WPARAM w; } wps[WPMAX];
static int wpn;                                     /* entries up to the last in use */
static int wppush(HWND h, UINT m, WPARAM w)
{
    int k;
    if (!HIWORD(w)) return -1;
    for (k = 0; k < WPMAX && wps[k].h; k++) ;
    if (k == WPMAX) return -1;
    wps[k].h = h; wps[k].m = m; wps[k].w = w;
    if (k >= wpn) wpn = k + 1;
    return k;
}
static void wppop(int k)
{
    if (k < 0) return;
    wps[k].h = NULL;
    while (wpn && !wps[wpn - 1].h) wpn--;
}
static WPARAM wpfix(HWND h, UINT m, WPARAM w)
{
    int i;
    if (HIWORD(w) || !wpn) return w;
    for (i = wpn - 1; i >= 0; i--)
        if (wps[i].h == h && wps[i].m == m && LOWORD(wps[i].w) == w) return wps[i].w;
    return w;
}
static LRESULT f_send(void *c, HWND h, UINT m, WPARAM w, LPARAM l)
{
    int k = wppush(h, m, w);
    LRESULT r = SendMessageA(h, m, w, l);
    (void)c;
    wppop(k);
    return r;
}
static LRESULT f_post(void *c, HWND h, UINT m, WPARAM w, LPARAM l) { (void)c; return PostMessageA(h, m, w, l); }
static LRESULT f_notify(void *c, HWND h, UINT m, WPARAM w, LPARAM l)
{
    int k = wppush(h, m, w);
    LRESULT r = SendNotifyMessageA(h, m, w, l);
    (void)c;
    wppop(k);
    return r;
}
typedef struct { UINT fl, ms; DWORD *res; } SMTO;
static LRESULT f_timeout(void *c, HWND h, UINT m, WPARAM w, LPARAM l)
{
    SMTO *t = c;
    int k = wppush(h, m, w);
    LRESULT r = SendMessageTimeoutA(h, m, w, l, t->fl, t->ms, t->res);
    wppop(k);
    return r;
}

LRESULT UAPI h_atow(WNDPROC wp, HWND h, UINT m, WPARAM w, LPARAM l)
{
    return to_w(f_proc, (void *)wp, h, m, wpfix(h, m, w), l);
}
LRESULT UAPI h_wtoa(WNDPROC ap, HWND h, UINT m, WPARAM w, LPARAM l) { return to_a(f_calla, (void *)ap, h, m, w, l); }

static void tslice(void);                  /* thread.c */
#include "gdi.c"
#include "user.c"
#include "lfn.c"
#include "kernel.c"
#include "comdlg.c"
#include "console.c"
#include "thread.c"
#include "reg.c"
#include "icon.c"
#include "net.c"
#include "dragdrop.c"

/* ------------------------------------------------------------------ loading */

/* Shared with W32SCOMB.DLL's thunks (w32sx.c): the process that last went
   through them, the table, and the processes that have loaded this DLL. */
struct ustate { DWORD pid; void **tab; DWORD n; DWORD list[60]; };
extern void *UTab[], *ULogTab[];
extern const char *UNames[];
static struct ustate *st;
static int attached, fresh;

/* Debugging: while C:\W32SXU.LOG exists, the processes that load this DLL get
   ULogTab (utab.asm), which appends each call (process, function, the first
   four arguments) to that file before going on to the function. */
void UAPI ulog_entry(DWORD i, const DWORD *a)
{
    char s[160];
    DWORD n, e = GetLastError();
    HANDLE f = CreateFileA("C:\\W32SXU.LOG", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    SetFilePointer(f, 0, NULL, FILE_END);
    n = wsprintfA(s, "%08lX %8lu %s(%08lX %08lX %08lX %08lX)", GetCurrentProcessId(), GetTickCount(), UNames[i],
                  a[0], a[1], a[2], a[3]);
    WriteFile(f, s, n, &n, NULL);
    {   /* arguments that point to wide text (Latin characters): the text too */
        int k, j;
        for (k = 0; k < 4; k++) {
            const WCHAR *w = (const WCHAR *)a[k];
            if (a[k] < 0x10000 || IsBadReadPtr(w, 2)) continue;
            for (j = 0; j < 60 && !IsBadReadPtr(w + j, 2) && w[j] >= 0x20 && w[j] < 0x7F; j++) s[j] = (char)w[j];
            if (j < 2 || (j < 60 && !IsBadReadPtr(w + j, 2) && w[j])) continue;
            s[j] = 0;
            n = wsprintfA(s + 64, " %d\"", k);
            WriteFile(f, s + 64, n, &n, NULL);
            WriteFile(f, s, j, &n, NULL);
            WriteFile(f, "\"", 1, &n, NULL);
        }
    }
    WriteFile(f, "\r\n", 2, &n, NULL);
    CloseHandle(f);
    SetLastError(e);
}

void ** UAPI UInit(struct ustate *s)
{
    DWORD pid = GetCurrentProcessId(), i;
    st = s;
    if (fresh) { s->n = 0; fresh = 0; }
    for (i = 0; i < s->n && s->list[i] != pid; i++) ;
    if (i == s->n && s->n < sizeof s->list / sizeof s->list[0]) s->list[s->n++] = pid;
    return GetFileAttributesA("C:\\W32SXU.LOG") != (DWORD)-1 ? ULogTab : UTab;
}

BOOL WINAPI DllMain(HINSTANCE hi, DWORD r, LPVOID p)
{
    DWORD pid, i;
    (void)hi; (void)p;
    if (r == DLL_PROCESS_ATTACH) {
        if (!attached++) fresh = 1;
    } else if (r == DLL_PROCESS_DETACH) {
        ppfree();
        lf_freeproc();
        x16_freeproc();
        con_freeproc();
        th_freeproc();
        if (st) {
            pid = GetCurrentProcessId();
            for (i = 0; i < st->n; i++)
                if (st->list[i] == pid) { st->list[i] = st->list[--st->n]; break; }
            if (st->pid == pid) st->pid = 0;
            if (attached == 1) { st->pid = 0; st->tab = NULL; st->n = 0; }
        }
        if (attached) attached--;
    }
    return TRUE;
}
