/* W32SXU: USER32 wide-character functions (included by w32sxu.c). */

/* ------------------------------------------------------------------ classes */

static void wc_w2a(const WNDCLASSW *w, WNDCLASSA *a)
{
    a->style = w->style;
    a->lpfnWndProc = proc_a(w->lpfnWndProc);
    a->cbClsExtra = w->cbClsExtra;
    a->cbWndExtra = w->cbWndExtra;
    a->hInstance = w->hInstance;
    a->hIcon = w->hIcon;
    a->hCursor = w->hCursor;
    a->hbrBackground = w->hbrBackground;
    a->lpszMenuName = wa(w->lpszMenuName);
    a->lpszClassName = wa(w->lpszClassName);
}

ATOM UAPI U_RegisterClassW(CONST WNDCLASSW *w)
{
    WNDCLASSA a;
    ATOM r;
    if (!w) return 0;
    wc_w2a(w, &a);
    r = RegisterClassA(&a);
    ufree(a.lpszMenuName); ufree(a.lpszClassName);
    return r;
}

ATOM UAPI U_RegisterClassExW(CONST WNDCLASSEXW *w)
{
    WNDCLASSEXA a;
    WNDCLASSW t;
    WNDCLASSA b;
    ATOM r;
    if (!w) return 0;
    t.style = w->style; t.lpfnWndProc = w->lpfnWndProc; t.cbClsExtra = w->cbClsExtra;
    t.cbWndExtra = w->cbWndExtra; t.hInstance = w->hInstance; t.hIcon = w->hIcon;
    t.hCursor = w->hCursor; t.hbrBackground = w->hbrBackground;
    t.lpszMenuName = w->lpszMenuName; t.lpszClassName = w->lpszClassName;
    wc_w2a(&t, &b);
    a.cbSize = sizeof a; a.style = b.style; a.lpfnWndProc = b.lpfnWndProc;
    a.cbClsExtra = b.cbClsExtra; a.cbWndExtra = b.cbWndExtra; a.hInstance = b.hInstance;
    a.hIcon = b.hIcon; a.hCursor = b.hCursor; a.hbrBackground = b.hbrBackground;
    a.lpszMenuName = b.lpszMenuName; a.lpszClassName = b.lpszClassName; a.hIconSm = w->hIconSm;
    r = RegisterClassExA(&a);
    ufree(b.lpszMenuName); ufree(b.lpszClassName);
    return r;
}

BOOL UAPI U_UnregisterClassW(LPCWSTR c, HINSTANCE hi)
{
    LPSTR a = wa(c);
    BOOL r = UnregisterClassA(a, hi);
    ufree(a);
    return r;
}

static WCHAR menuname[64];

BOOL UAPI U_GetClassInfoW(HINSTANCE hi, LPCWSTR c, LPWNDCLASSW w)
{
    WNDCLASSA a;
    LPSTR s = wa(c);
    BOOL r = GetClassInfoA(hi, s, &a);
    ufree(s);
    if (!r) return FALSE;
    w->style = a.style; w->lpfnWndProc = proc_w(a.lpfnWndProc);
    w->cbClsExtra = a.cbClsExtra; w->cbWndExtra = a.cbWndExtra; w->hInstance = a.hInstance;
    w->hIcon = a.hIcon; w->hCursor = a.hCursor; w->hbrBackground = a.hbrBackground;
    if (ISATOM(a.lpszMenuName)) w->lpszMenuName = (LPCWSTR)a.lpszMenuName;
    else { a2wb(a.lpszMenuName, -1, menuname, 64); w->lpszMenuName = menuname; }
    w->lpszClassName = c;
    return TRUE;
}

BOOL UAPI U_GetClassInfoExW(HINSTANCE hi, LPCWSTR c, LPWNDCLASSEXW w)
{
    WNDCLASSW t;
    if (!U_GetClassInfoW(hi, c, &t)) return FALSE;
    w->style = t.style; w->lpfnWndProc = t.lpfnWndProc; w->cbClsExtra = t.cbClsExtra;
    w->cbWndExtra = t.cbWndExtra; w->hInstance = t.hInstance; w->hIcon = t.hIcon;
    w->hCursor = t.hCursor; w->hbrBackground = t.hbrBackground;
    w->lpszMenuName = t.lpszMenuName; w->lpszClassName = t.lpszClassName; w->hIconSm = NULL;
    return TRUE;
}

DWORD UAPI U_GetClassLongW(HWND h, int i)
{
    DWORD r = GetClassLongA(h, i);
    if (i == GCL_WNDPROC) r = (DWORD)proc_w((WNDPROC)r);
    return r;
}

DWORD UAPI U_SetClassLongW(HWND h, int i, LONG v)
{
    if (i == GCL_WNDPROC) return (DWORD)proc_w((WNDPROC)SetClassLongA(h, i, (LONG)proc_a((WNDPROC)v)));
    if (i == GCL_MENUNAME) {
        LPSTR a = wa((LPCWSTR)v);
        DWORD r = SetClassLongA(h, i, (LONG)a);
        ufree(a);
        return r;
    }
    return SetClassLongA(h, i, v);
}

int UAPI U_GetClassNameW(HWND h, LPWSTR b, int n)
{
    char a[256];
    if (!GetClassNameA(h, a, sizeof a)) return 0;
    return a2wb(a, -1, b, n);
}

/* ------------------------------------------------------------------ windows */

HWND UAPI U_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x, int y,
                            int cx, int cy, HWND parent, HMENU menu, HINSTANCE hi, LPVOID p)
{
    LPSTR c = wa(cls), n = wname(name);
    HWND r = CreateWindowExA(ex, c, n, style, x, y, cx, cy, parent, menu, hi, p);
    ufree(c); ufree(n);
    return r;
}

HWND UAPI U_CreateMDIWindowW(LPWSTR cls, LPWSTR name, DWORD style, int x, int y, int cx, int cy,
                             HWND parent, HINSTANCE hi, LPARAM l)
{
    MDICREATESTRUCTW m;
    m.szClass = cls; m.szTitle = name; m.hOwner = hi; m.x = x; m.y = y; m.cx = cx; m.cy = cy;
    m.style = style; m.lParam = l;
    return (HWND)to_a(f_send, NULL, parent, WM_MDICREATE, 0, (LPARAM)&m);
}

/* Windows 3.1 dialogs have DLGWINDOWEXTRA bytes of window data, DWL_DLGPROC
   among them. */
static BOOL isdialog(HWND h) { return GetClassLongA(h, GCL_CBWNDEXTRA) >= DLGWINDOWEXTRA; }

LONG UAPI U_GetWindowLongW(HWND h, int i)
{
    LONG r = GetWindowLongA(h, i);
    if (i == GWL_WNDPROC || (i == DWL_DLGPROC && isdialog(h))) r = (LONG)proc_w((WNDPROC)r);
    return r;
}

LONG UAPI U_SetWindowLongW(HWND h, int i, LONG v)
{
    if (i == GWL_WNDPROC || (i == DWL_DLGPROC && isdialog(h)))
        return (LONG)proc_w((WNDPROC)SetWindowLongA(h, i, (LONG)proc_a((WNDPROC)v)));
    return SetWindowLongA(h, i, v);
}

LRESULT UAPI U_CallWindowProcW(WNDPROC p, HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC in;
    switch (thkind(p, &in)) {
    case K_WTOA: return to_a(f_calla, (void *)in, h, m, w, l);
    case K_ATOW: return in(h, m, w, l);
    }
    if (!p) return 0;
    return p(h, m, w, l);
}

/* WM_NOTIFYFORMAT (NF_QUERY): NT's default procedures answer NFR_UNICODE for a
   wide window. Windows 3.1's answer 0, and NewShell's common controls then sent
   their tree and list views' GETDISPINFO notifications in ANSI, which Explorer
   ignores: every item came out without text. */
#define NFQ(m, l) ((m) == WM_NOTIFYFORMAT && (l) == NF_QUERY)
LRESULT UAPI U_DefWindowProcW(HWND h, UINT m, WPARAM w, LPARAM l) { return NFQ(m, l) ? NFR_UNICODE : to_a(f_def, NULL, h, m, w, l); }
LRESULT UAPI U_DefDlgProcW(HWND h, UINT m, WPARAM w, LPARAM l) { return NFQ(m, l) ? NFR_UNICODE : to_a(f_defdlg, NULL, h, m, w, l); }
LRESULT UAPI U_DefMDIChildProcW(HWND h, UINT m, WPARAM w, LPARAM l) { return NFQ(m, l) ? NFR_UNICODE : to_a(f_defmdi, NULL, h, m, w, l); }
LRESULT UAPI U_DefFrameProcW(HWND h, HWND cl, UINT m, WPARAM w, LPARAM l) { return NFQ(m, l) ? NFR_UNICODE : to_a(f_defframe, (void *)cl, h, m, w, l); }

int UAPI U_GetWindowTextLengthW(HWND h) { return GetWindowTextLengthA(h); }

int UAPI U_InternalGetWindowText(HWND h, LPWSTR b, int n)
{
    char a[512];
    GetWindowTextA(h, a, sizeof a);
    return a2wb(a, -1, b, n);
}

HWND UAPI U_FindWindowW(LPCWSTR c, LPCWSTR n)
{
    LPSTR a = wa(c), b = wa(n);
    HWND r = FindWindowA(a, b);
    ufree(a); ufree(b);
    return r;
}

HWND UAPI U_FindWindowExW(HWND p, HWND after, LPCWSTR c, LPCWSTR n)
{
    LPSTR a = wa(c), b = wa(n);
    HWND r = FindWindowExA(p, after, a, b);
    ufree(a); ufree(b);
    return r;
}

HANDLE UAPI U_GetPropW(HWND h, LPCWSTR n) { LPSTR a = wa(n); HANDLE r = GetPropA(h, a); ufree(a); return r; }
BOOL UAPI U_SetPropW(HWND h, LPCWSTR n, HANDLE v) { LPSTR a = wa(n); BOOL r = SetPropA(h, a, v); ufree(a); return r; }
HANDLE UAPI U_RemovePropW(HWND h, LPCWSTR n) { LPSTR a = wa(n); HANDLE r = RemovePropA(h, a); ufree(a); return r; }

UINT UAPI U_RegisterWindowMessageW(LPCWSTR n) { LPSTR a = wa(n); UINT r = RegisterWindowMessageA(a); ufree(a); return r; }
UINT UAPI U_RegisterClipboardFormatW(LPCWSTR n) { LPSTR a = wa(n); UINT r = RegisterClipboardFormatA(a); ufree(a); return r; }

int UAPI U_GetClipboardFormatNameW(UINT f, LPWSTR b, int n)
{
    char a[256];
    if (!GetClipboardFormatNameA(f, a, sizeof a)) return 0;
    return a2wb(a, -1, b, n);
}

/* ------------------------------------------------------------------ messages */

BOOL UAPI U_GetMessageW(LPMSG m, HWND h, UINT a, UINT b)
{
    BOOL r = GetMessageA(m, h, a, b);
    if (m) msg_a2w(m);
    return r;
}

BOOL UAPI U_PeekMessageW(LPMSG m, HWND h, UINT a, UINT b, UINT f)
{
    BOOL r = PeekMessageA(m, h, a, b, f);
    if (r && m) msg_a2w(m);
    return r;
}

LONG UAPI U_DispatchMessageW(CONST MSG *m)
{
    MSG t = *m;
    msg_w2a(&t);
    return DispatchMessageA(&t);
}

BOOL UAPI U_IsDialogMessageW(HWND h, LPMSG m)
{
    MSG t;
    /* only keyboard messages are a dialog's to handle (the rest the program
       dispatches itself, to the same effect): Windows 3.1's, given a mouse
       message in a property sheet (a dialog with dialogs in it), went through
       every window on the screen asking WM_GETDLGCODE, at each message after
       a click on its OK button, which never got it (Explorer's View Options) */
    if (!m || m->message < WM_KEYFIRST || m->message > WM_KEYLAST) return FALSE;
    t = *m;
    msg_w2a(&t);
    return IsDialogMessageA(h, &t);
}

int UAPI U_TranslateAcceleratorW(HWND h, HACCEL a, LPMSG m)
{
    MSG t = *m;
    msg_w2a(&t);
    return TranslateAcceleratorA(h, a, &t);
}

BOOL UAPI U_CallMsgFilterW(LPMSG m, int code)
{
    MSG t = *m;
    msg_w2a(&t);
    return CallMsgFilterA(&t, code);
}

LRESULT UAPI U_SendMessageW(HWND h, UINT m, WPARAM w, LPARAM l) { return to_a(f_send, NULL, h, m, w, l); }
BOOL UAPI U_PostMessageW(HWND h, UINT m, WPARAM w, LPARAM l) { return (BOOL)to_a(f_post, NULL, h, m, w, l); }
BOOL UAPI U_SendNotifyMessageW(HWND h, UINT m, WPARAM w, LPARAM l) { return (BOOL)to_a(f_notify, NULL, h, m, w, l); }

BOOL UAPI U_PostThreadMessageW(DWORD id, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_CHAR: case WM_DEADCHAR: case WM_SYSCHAR: case WM_SYSDEADCHAR: w = w2ac(w);
    }
    return PostThreadMessageA(id, m, w, l);
}
BOOL UAPI U_SendMessageCallbackW(HWND h, UINT m, WPARAM w, LPARAM l, SENDASYNCPROC cb, DWORD data)
{
    LRESULT r = U_SendMessageW(h, m, w, l);
    if (cb) cb(h, m, data, r);
    return TRUE;
}

LRESULT UAPI U_SendMessageTimeoutW(HWND h, UINT m, WPARAM w, LPARAM l, UINT fl, UINT ms, LPDWORD res)
{
    SMTO t;
    DWORD d;
    t.fl = fl; t.ms = ms; t.res = res ? res : &d;
    return to_a(f_timeout, &t, h, m, w, l);
}

LRESULT UAPI U_SendDlgItemMessageW(HWND h, int id, UINT m, WPARAM w, LPARAM l)
{
    HWND c = GetDlgItem(h, id);
    if (!c) return 0;
    return to_a(f_send, NULL, c, m, w, l);
}

BOOL UAPI U_SetDlgItemTextW(HWND h, int id, LPCWSTR s)
{
    HWND c = GetDlgItem(h, id);
    if (!c) return FALSE;
    return (BOOL)to_a(f_send, NULL, c, WM_SETTEXT, 0, (LPARAM)s);
}

UINT UAPI U_GetDlgItemTextW(HWND h, int id, LPWSTR s, int n)
{
    HWND c = GetDlgItem(h, id);
    if (!c) { if (n > 0) s[0] = 0; return 0; }
    return (UINT)to_a(f_send, NULL, c, WM_GETTEXT, n, (LPARAM)s);
}

HHOOK UAPI U_SetWindowsHookW(int id, HOOKPROC p) { return SetWindowsHookA(id, p); }
HHOOK UAPI U_SetWindowsHookExW(int id, HOOKPROC p, HINSTANCE hi, DWORD t) { return SetWindowsHookExA(id, p, hi, t); }

/* ------------------------------------------------------------------ dialogs */

/* Win32s cannot make a dialog box from an extended template (DIALOGEX, which
   Windows 95 and NT 4.0 programs use as a matter of course): it fails. dlgex()
   makes a standard Win32 template of one; it loses the help IDs and the font's
   weight, italic and character set. NULL if t is not extended. */
static const WORD *szord(const WORD *p, WORD **o)
{
    if (*p == 0xFFFF) { *(*o)++ = *p++; *(*o)++ = *p++; return p; }
    do *(*o)++ = *p; while (*p++);
    return p;
}
#define DALIGN(p, b) ((void *)(((DWORD)(p) - (DWORD)(b) + 3 & ~3u) + (DWORD)(b)))
static void *dlgex(const void *t)
{
    const WORD *p = t;
    WORD *o, *r;
    DWORD style;
    int n, i;
    if (!p || p[0] != 1 || p[1] != 0xFFFF) return NULL;
    r = o = ualloc(8192 + 0);
    if (!r) return NULL;
    style = *(DWORD *)(p + 6);
    *(DWORD *)o = style;                    /* style, extended style */
    *(DWORD *)(o + 2) = *(DWORD *)(p + 4);
    n = p[8];
    o[4] = (WORD)n;                         /* items, x, y, cx, cy */
    o[5] = p[9]; o[6] = p[10]; o[7] = p[11]; o[8] = p[12];
    o += 9;
    p += 13;
    p = szord(p, &o);                       /* menu, class, title */
    p = szord(p, &o);
    p = szord(p, &o);
    if (style & DS_SETFONT) {
        *o++ = *p;                          /* point size; weight, italic, charset dropped */
        p += 3;
        do *o++ = *p; while (*p++);         /* typeface */
    }
    for (i = 0; i < n; i++) {
        p = DALIGN(p, t);
        o = DALIGN(o, r);
        if ((BYTE *)o - (BYTE *)r > 8000) { ufree(r); return NULL; }
        *(DWORD *)o = *(DWORD *)(p + 4);     /* style */
        *(DWORD *)(o + 2) = *(DWORD *)(p + 2);   /* extended style */
        o[4] = p[6]; o[5] = p[7]; o[6] = p[8]; o[7] = p[9];
        o[8] = p[10];                       /* ID (a DWORD in the extended form) */
        o += 9;
        p += 12;
        p = szord(p, &o);                   /* class, title */
        p = szord(p, &o);
        *o++ = *p ? *p + 2 : 0;             /* creation data (counting this word here) */
        memcpy(o, p + 1, *p);
        o = (WORD *)((BYTE *)o + *p);
        p = (const WORD *)((const BYTE *)(p + 1) + *p);
    }
    return r;
}
/* the template of a dialog box resource, converted if it is extended */
static void *dlgres(HINSTANCE hi, LPCSTR name)
{
    HRSRC r = FindResourceA(hi, name, RT_DIALOG);
    return r ? dlgex(LockResource(LoadResource(hi, r))) : NULL;
}

/* W32SX: DialogBoxParamA, CreateDialogParamA and the indirect forms with an
   extended template (ind: t is a template, not a resource name) */
LRESULT UAPI H_DlgEx(HINSTANCE hi, LPCVOID t, HWND p, DLGPROC d, LPARAM l, DWORD fl)
{
    void *x = (fl & 2) ? dlgex(t) : dlgres(hi, t);
    LRESULT r;
    if (!x) { SetLastError(ERROR_RESOURCE_NAME_NOT_FOUND); return (fl & 1) ? -1 : 0; }
    r = (fl & 1) ? DialogBoxIndirectParamA(hi, x, p, d, l) : (LRESULT)CreateDialogIndirectParamA(hi, x, p, d, l);
    ufree(x);
    return r;
}

/* Extended menu templates (MENUEX, version 1), which Windows 95 and NT 4.0
   programs use and Win32s's LoadMenu cannot read: the menu is built here with
   CreateMenu / CreatePopupMenu / AppendMenuA. Each item: DWORD type, state,
   id; WORD flags (0x80 last, 0x01 popup); the wide text; padding to a DWORD;
   a popup then has a DWORD help ID and its items. Lost on Windows 3.1:
   MFT_RADIOCHECK and MFS_DEFAULT. Returns the position after the items. */
static const BYTE *menuex_items(HMENU m, const BYTE *p)
{
    for (;;) {
        DWORD type = ((const DWORD *)p)[0], state = ((const DWORD *)p)[1], id = ((const DWORD *)p)[2];
        WORD res = *(const WORD *)(p + 12);
        LPCWSTR text = (LPCWSTR)(p + 14);
        UINT fl = (type & (MFT_MENUBARBREAK | MFT_MENUBREAK | MFT_RIGHTJUSTIFY)) |
                  (state & (MFS_GRAYED | MFS_CHECKED));
        LPSTR a;
        int n = 0;
        while (text[n]) n++;
        p = (const BYTE *)(text + n + 1);
        p = (const BYTE *)(((DWORD)p + 3) & ~3u);
        a = wa(text);
        if (res & 1) {
            HMENU sub = CreatePopupMenu();
            p += 4;                                       /* help ID */
            p = menuex_items(sub, p);
            AppendMenuA(m, fl | MF_POPUP | MF_STRING, (UINT)sub, a);
            if (id) {                                     /* a popup's ID: W32SX keeps it */
                MENUITEMINFOA mi;
                memset(&mi, 0, sizeof mi);
                mi.cbSize = sizeof mi;
                mi.fMask = MIIM_ID;
                mi.wID = id;
                SetMenuItemInfoA(m, GetMenuItemCount(m) - 1, TRUE, &mi);
            }
        } else if (type & MFT_SEPARATOR) {
            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
        } else if (type & MFT_BITMAP) {
            AppendMenuA(m, fl | MF_BITMAP, id, (LPCSTR)text);
        } else {
            AppendMenuA(m, fl | (type & MFT_OWNERDRAW ? MF_OWNERDRAW : MF_STRING), id,
                        type & MFT_OWNERDRAW ? (LPCSTR)0 : a);
        }
        ufree(a);
        if (res & 0x80) return p;
    }
}

/* W32SX: the data of menu items (MENUITEMINFO's dwItemData, an owner-drawn item's
   in InsertMenu), which Windows 3.1 gives only to WM_MEASUREITEM and WM_DRAWITEM.
   Kept by menu and position; W32SX's wrappers of the menu functions tell of every
   item inserted (op 1, 3 with data), taken out (2) and set (4), and of new menus (5);
   op 0 asks. (Explorer's Send To menu finds its target by it.) */
#define MD_N 512
static struct { HMENU m; int pos; DWORD d; } md[MD_N];
static int mdn;
DWORD UAPI H_MenuData(HMENU m, int pos, DWORD op, DWORD d)
{
    int i, o;
    if (op == 1 || op == 3) {
        for (i = 0; i < mdn; i++) if (md[i].m == m && md[i].pos >= pos) md[i].pos++;
    } else if (op == 2) {
        for (i = o = 0; i < mdn; i++) {
            if (md[i].m == m && md[i].pos == pos) continue;
            md[o] = md[i];
            if (md[o].m == m && md[o].pos > pos) md[o].pos--;
            o++;
        }
        mdn = o;
        return 0;
    } else if (op == 5) {
        for (i = o = 0; i < mdn; i++) if (md[i].m != m && IsMenu(md[i].m)) md[o++] = md[i];
        mdn = o;
        return 0;
    }
    for (i = 0; i < mdn; i++) if (md[i].m == m && md[i].pos == pos) break;
    if (op == 0) return i < mdn ? md[i].d : 0;
    if (op == 1) return 0;
    if (i == mdn) {
        if (mdn == MD_N) H_MenuData(NULL, 0, 5, 0);
        if (mdn == MD_N) return 0;
        i = mdn++;
    }
    md[i].m = m; md[i].pos = pos; md[i].d = d;
    return 0;
}

/* W32SX: LoadMenuA / LoadMenuIndirectA with a version-1 template */
HMENU UAPI H_MenuEx(LPCVOID t)
{
    const BYTE *p = t;
    HMENU m = CreateMenu();
    if (!m) return NULL;
    menuex_items(m, p + 4 + *(const WORD *)(p + 2));
    return m;
}

HWND UAPI U_CreateDialogParamW(HINSTANCE hi, LPCWSTR t, HWND p, DLGPROC d, LPARAM l)
{
    LPSTR a = wa(t);
    void *x = dlgres(hi, a);
    HWND r;
    if (x) r = CreateDialogIndirectParamA(hi, x, p, (DLGPROC)proc_a((WNDPROC)d), l);
    else r = CreateDialogParamA(hi, a, p, (DLGPROC)proc_a((WNDPROC)d), l);
    ufree(x);
    ufree(a);
    return r;
}

int UAPI U_DialogBoxParamW(HINSTANCE hi, LPCWSTR t, HWND p, DLGPROC d, LPARAM l)
{
    LPSTR a = wa(t);
    void *x = dlgres(hi, a);
    int r;
    if (x) r = DialogBoxIndirectParamA(hi, x, p, (DLGPROC)proc_a((WNDPROC)d), l);
    else r = DialogBoxParamA(hi, a, p, (DLGPROC)proc_a((WNDPROC)d), l);
    ufree(x);
    ufree(a);
    return r;
}

/* Win32 dialog templates are the same for both (the strings are wide) */
HWND UAPI U_CreateDialogIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND p, DLGPROC d, LPARAM l)
{
    void *x = dlgex(t);
    HWND r = CreateDialogIndirectParamA(hi, x ? x : (LPCDLGTEMPLATEA)t, p, (DLGPROC)proc_a((WNDPROC)d), l);
    ufree(x);
    return r;
}

int UAPI U_DialogBoxIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND p, DLGPROC d, LPARAM l)
{
    void *x = dlgex(t);
    int r = DialogBoxIndirectParamA(hi, x ? x : (LPCDLGTEMPLATEA)t, p, (DLGPROC)proc_a((WNDPROC)d), l);
    ufree(x);
    return r;
}

HWND UAPI U_CreateDialogIndirectParamAorW(HINSTANCE hi, LPCVOID t, HWND p, DLGPROC d, LPARAM l, DWORD fl)
{
    if (fl) return U_CreateDialogIndirectParamW(hi, t, p, d, l);
    return CreateDialogIndirectParamA(hi, t, p, d, l);
}

int UAPI U_DialogBoxIndirectParamAorW(HINSTANCE hi, LPCVOID t, HWND p, DLGPROC d, LPARAM l, DWORD fl)
{
    if (fl) return U_DialogBoxIndirectParamW(hi, t, p, d, l);
    return DialogBoxIndirectParamA(hi, t, p, d, l);
}

int UAPI U_MessageBoxW(HWND h, LPCWSTR t, LPCWSTR c, UINT f)
{
    LPSTR a = wa(t), b = wa(c);
    int r = MessageBoxA(h, a, b, f);
    ufree(a); ufree(b);
    return r;
}

int UAPI U_MessageBoxExW(HWND h, LPCWSTR t, LPCWSTR c, UINT f, WORD lang)
{
    (void)lang;
    return U_MessageBoxW(h, t, c, f);
}

int UAPI U_MessageBoxIndirectW(CONST MSGBOXPARAMSW *p)
{
    MSGBOXPARAMSA a;
    int r;
    memcpy(&a, p, sizeof a);
    a.cbSize = sizeof a;
    a.lpszText = wa(p->lpszText);
    a.lpszCaption = wa(p->lpszCaption);
    a.lpszIcon = (p->dwStyle & MB_USERICON) ? wa(p->lpszIcon) : NULL;   /* else not valid */
    r = MessageBoxIndirectA(&a);
    ufree(a.lpszText); ufree(a.lpszCaption); ufree(a.lpszIcon);
    return r;
}

/* path in and out: the buffer is at least MAX_PATH */
int UAPI U_DlgDirListW(HWND h, LPWSTR path, int lb, int st, UINT ty)
{
    char a[MAX_PATH];
    int r;
    if (!path) return DlgDirListA(h, NULL, lb, st, ty);
    w2ab(path, -1, a, sizeof a);
    r = DlgDirListA(h, a, lb, st, ty);
    a2wb(a, -1, path, MAX_PATH);
    return r;
}

int UAPI U_DlgDirListComboBoxW(HWND h, LPWSTR path, int cb, int st, UINT ty)
{
    char a[MAX_PATH];
    int r;
    if (!path) return DlgDirListComboBoxA(h, NULL, cb, st, ty);
    w2ab(path, -1, a, sizeof a);
    r = DlgDirListComboBoxA(h, a, cb, st, ty);
    a2wb(a, -1, path, MAX_PATH);
    return r;
}

BOOL UAPI U_DlgDirSelectExW(HWND h, LPWSTR s, int n, int id)
{
    char a[MAX_PATH];
    BOOL r = DlgDirSelectExA(h, a, sizeof a, id);
    a2wb(a, -1, s, n);
    return r;
}

BOOL UAPI U_DlgDirSelectComboBoxExW(HWND h, LPWSTR s, int n, int id)
{
    char a[MAX_PATH];
    BOOL r = DlgDirSelectComboBoxExA(h, a, sizeof a, id);
    a2wb(a, -1, s, n);
    return r;
}

BOOL UAPI U_WinHelpW(HWND h, LPCWSTR file, UINT cmd, DWORD data)
{
    LPSTR a = wa(file), d = NULL;
    BOOL r;
    if ((cmd == HELP_KEY || cmd == HELP_PARTIALKEY || cmd == HELP_COMMAND) && data) {
        d = wa((LPCWSTR)data);
        data = (DWORD)d;
    }
    r = WinHelpA(h, a, cmd, data);
    ufree(a);
    if (d) ufree(d);
    return r;
}

/* ------------------------------------------------------------------ resources */

HICON UAPI U_LoadIconW(HINSTANCE hi, LPCWSTR n) { LPSTR a = wa(n); HICON r = LoadIconA(hi, a); ufree(a); return r; }
HCURSOR UAPI U_LoadCursorW(HINSTANCE hi, LPCWSTR n) { LPSTR a = wa(n); HCURSOR r = LoadCursorA(hi, a); ufree(a); return r; }
HBITMAP UAPI U_LoadBitmapW(HINSTANCE hi, LPCWSTR n) { LPSTR a = wa(n); HBITMAP r = LoadBitmapA(hi, a); ufree(a); return r; }
HMENU UAPI U_LoadMenuW(HINSTANCE hi, LPCWSTR n) { LPSTR a = wa(n); HMENU r = LoadMenuA(hi, a); ufree(a); return r; }
HACCEL UAPI U_LoadAcceleratorsW(HINSTANCE hi, LPCWSTR n) { LPSTR a = wa(n); HACCEL r = LoadAcceleratorsA(hi, a); ufree(a); return r; }
HANDLE UAPI U_LoadImageW(HINSTANCE hi, LPCWSTR n, UINT ty, int cx, int cy, UINT f)
{
    LPSTR a = wa(n);
    HANDLE r = LoadImageA(hi, a, ty, cx, cy, f);
    ufree(a);
    return r;
}
HMENU UAPI U_LoadMenuIndirectW(CONST MENUTEMPLATEW *t) { return LoadMenuIndirectA((CONST MENUTEMPLATEA *)t); }
int UAPI U_CopyAcceleratorTableW(HACCEL h, LPACCEL a, int n) { return CopyAcceleratorTableA(h, a, n); }

/* ------------------------------------------------------------------ menus */

static BOOL menustr(UINT f) { return !(f & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)); }

BOOL UAPI U_InsertMenuW(HMENU m, UINT pos, UINT f, UINT id, LPCWSTR s)
{
    LPSTR a;
    BOOL r;
    tslice();
    a = menustr(f) ? wa(s) : (LPSTR)s;
    r = InsertMenuA(m, pos, f, id, a);
    if (menustr(f)) ufree(a);
    return r;
}

BOOL UAPI U_AppendMenuW(HMENU m, UINT f, UINT id, LPCWSTR s)
{
    LPSTR a = menustr(f) ? wa(s) : (LPSTR)s;
    BOOL r = AppendMenuA(m, f, id, a);
    if (menustr(f)) ufree(a);
    return r;
}

BOOL UAPI U_ModifyMenuW(HMENU m, UINT pos, UINT f, UINT id, LPCWSTR s)
{
    LPSTR a = menustr(f) ? wa(s) : (LPSTR)s;
    BOOL r = ModifyMenuA(m, pos, f, id, a);
    if (menustr(f)) ufree(a);
    return r;
}

int UAPI U_GetMenuStringW(HMENU m, UINT id, LPWSTR s, int n, UINT f)
{
    char a[512];
    int r = GetMenuStringA(m, id, a, sizeof a, f);
    if (!s || n <= 0) return r;
    if (!r) { s[0] = 0; return 0; }
    return a2wb(a, -1, s, n);
}

static int typestr(const MENUITEMINFOW *w)
{
    return (w->fMask & MIIM_TYPE) && !(w->fType & (MFT_BITMAP | MFT_SEPARATOR | MFT_OWNERDRAW));
}

BOOL UAPI U_GetMenuItemInfoW(HMENU m, UINT it, BOOL pos, LPMENUITEMINFOW w)
{
    MENUITEMINFOA a;
    LPWSTR out = w->dwTypeData;
    UINT n = w->cch;
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.cbSize = sizeof a;
    if ((w->fMask & MIIM_TYPE) && out && n) {
        a.dwTypeData = ualloc(2 * n + 1);
        a.cch = 2 * n;
    }
    r = GetMenuItemInfoA(m, it, pos, &a);
    memcpy(w, &a, sizeof a);
    w->cbSize = sizeof *w;
    w->dwTypeData = out;
    w->cch = n;
    if ((w->fMask & MIIM_TYPE) && out && n) {
        if (r && !(a.fType & (MFT_BITMAP | MFT_SEPARATOR | MFT_OWNERDRAW))) w->cch = a2wb(a.dwTypeData, -1, out, n);
        else if (r) w->dwTypeData = (LPWSTR)a.dwTypeData;
        LocalFree(a.dwTypeData);
    } else if ((w->fMask & MIIM_TYPE) && r) {
        w->cch = a.cch;
        if (a.fType & (MFT_BITMAP | MFT_SEPARATOR | MFT_OWNERDRAW)) w->dwTypeData = (LPWSTR)a.dwTypeData;
    }
    return r;
}

BOOL UAPI U_SetMenuItemInfoW(HMENU m, UINT it, BOOL pos, LPCMENUITEMINFOW w)
{
    MENUITEMINFOA a;
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.cbSize = sizeof a;
    if (typestr(w)) a.dwTypeData = wa(w->dwTypeData);
    r = SetMenuItemInfoA(m, it, pos, &a);
    if (typestr(w)) ufree(a.dwTypeData);
    return r;
}

BOOL UAPI U_InsertMenuItemW(HMENU m, UINT it, BOOL pos, LPCMENUITEMINFOW w)
{
    MENUITEMINFOA a;
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.cbSize = sizeof a;
    if (typestr(w)) a.dwTypeData = wa(w->dwTypeData);
    r = InsertMenuItemA(m, it, pos, &a);
    if (typestr(w)) ufree(a.dwTypeData);
    return r;
}

/* ------------------------------------------------------------------ characters and keys */

LPWSTR UAPI U_CharNextW(LPCWSTR p) { return (LPWSTR)(*p ? p + 1 : p); }
LPWSTR UAPI U_CharPrevW(LPCWSTR s, LPCWSTR p) { return (LPWSTR)(p > s ? p - 1 : s); }

BOOL UAPI U_IsCharLowerW(WCHAR c) { WCHAR t = c; CharUpperBuffW(&t, 1); return t != c || (c >= 'a' && c <= 'z'); }
BOOL UAPI U_IsCharUpperW(WCHAR c) { WCHAR t = c; CharLowerBuffW(&t, 1); return t != c || (c >= 'A' && c <= 'Z'); }

BOOL UAPI U_CharToOemBuffW(LPCWSTR s, LPSTR d, DWORD n)
{
    LPSTR a = ualloc(2 * n + 1);
    int k;
    if (!a) return FALSE;
    k = n ? WideCharToMultiByte(CP_ACP, 0, s, n, a, 2 * n, NULL, NULL) : 0;
    CharToOemBuffA(a, d, k < (int)n ? k : n);
    LocalFree(a);
    return TRUE;
}
BOOL UAPI U_CharToOemW(LPCWSTR s, LPSTR d) { return U_CharToOemBuffW(s, d, wlen(s) + 1); }

BOOL UAPI U_OemToCharBuffW(LPCSTR s, LPWSTR d, DWORD n)
{
    LPSTR a = ualloc(n + 1);
    if (!a) return FALSE;
    OemToCharBuffA(s, a, n);
    if (n) MultiByteToWideChar(CP_ACP, 0, a, n, d, n);
    LocalFree(a);
    return TRUE;
}
BOOL UAPI U_OemToCharW(LPCSTR s, LPWSTR d) { return U_OemToCharBuffW(s, d, lstrlenA(s) + 1); }

int UAPI U_GetKeyNameTextW(LONG l, LPWSTR b, int n)
{
    char a[128];
    if (!GetKeyNameTextA(l, a, sizeof a)) { if (n > 0) b[0] = 0; return 0; }
    return a2wb(a, -1, b, n);
}

UINT UAPI U_MapVirtualKeyW(UINT c, UINT t)
{
    UINT r = MapVirtualKeyA(c, t);
    if (t == 2) r = (r & 0x80000000) | (UINT)a2wc(r & 0xFFFF);
    return r;
}
UINT UAPI U_MapVirtualKeyExW(UINT c, UINT t, HKL k) { (void)k; return U_MapVirtualKeyW(c, t); }
SHORT UAPI U_VkKeyScanW(WCHAR c) { return VkKeyScanA((CHAR)w2ac(c)); }
SHORT UAPI U_VkKeyScanExW(WCHAR c, HKL k) { (void)k; return VkKeyScanA((CHAR)w2ac(c)); }

BOOL UAPI U_GetKeyboardLayoutNameW(LPWSTR b)
{
    char a[KL_NAMELENGTH];
    if (!GetKeyboardLayoutNameA(a)) return FALSE;
    a2wb(a, -1, b, KL_NAMELENGTH);
    return TRUE;
}

/* wvsprintfW: the wsprintf formats, with %s a wide string (%hs ANSI) and %c a
   wide character */
/* ap is the caller's argument pointer (all wsprintf arguments are 4 bytes);
   Watcom's va_list is not the same type, so it is walked here by hand. */
#define ARG(t) (ap += 4, *(t *)(ap - 4))
int UAPI U_wvsprintfW(LPWSTR out, LPCWSTR f, const BYTE *ap)
{
    LPWSTR o = out, lim = out + 1023;
    char num[40];
    while (*f && o < lim) {
        int left = 0, zero = 0, width = 0, prec = -1, lng = 0, sh = 0, wide = 0, n, i;
        WCHAR c, pad;
        if (*f != '%') { *o++ = *f++; continue; }
        f++;
        if (*f == '%') { *o++ = *f++; continue; }
        if (*f == '-') { left = 1; f++; }
        if (*f == '#') f++;
        if (*f == '0') { zero = 1; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == '.') { prec = 0; f++; while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0'); }
        if (*f == 'l') { lng = 1; f++; } else if (*f == 'h') { sh = 1; f++; } else if (*f == 'w') { wide = 1; f++; }
        c = *f ? *f++ : 0;
        pad = zero && !left ? '0' : ' ';
        switch (c) {
        case 'c': case 'C': {
            WCHAR ch = (WCHAR)ARG(int);
            if (sh || c == 'C') ch = (WCHAR)a2wc(ch & 0xFF);
            for (i = 1; i < width && !left && o < lim; i++) *o++ = ' ';
            if (o < lim) *o++ = ch;
            for (i = 1; i < width && left && o < lim; i++) *o++ = ' ';
            break;
        }
        case 's': case 'S': {
            LPCWSTR s;
            LPWSTR tmp = NULL;
            void *p = ARG(void *);
            if ((sh || c == 'S') && !wide) { tmp = aw(p ? (LPCSTR)p : "(null)"); s = tmp; }
            else s = p ? (LPCWSTR)p : L"(null)";
            n = wlen(s);
            if (prec >= 0 && n > prec) n = prec;
            for (i = n; i < width && !left && o < lim; i++) *o++ = ' ';
            for (i = 0; i < n && o < lim; i++) *o++ = s[i];
            for (i = n; i < width && left && o < lim; i++) *o++ = ' ';
            if (tmp) ufree(tmp);
            break;
        }
        case 'd': case 'i': case 'u': case 'x': case 'X': {
            unsigned long v = ARG(unsigned long);
            int neg = 0, k = 0;
            const char *dg = c == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            unsigned base = (c == 'x' || c == 'X') ? 16 : 10;
            (void)lng;
            if ((c == 'd' || c == 'i') && (long)v < 0) { neg = 1; v = (unsigned long)(-(long)v); }
            do { num[k++] = dg[v % base]; v /= base; } while (v && k < 38);
            while (prec > k && k < 38) num[k++] = '0';
            n = k + neg;
            if (neg && pad == '0' && o < lim) *o++ = '-';
            for (i = n; i < width && !left && o < lim; i++) *o++ = pad;
            if (neg && pad != '0' && o < lim) *o++ = '-';
            while (k && o < lim) *o++ = num[--k];
            for (i = n; i < width && left && o < lim; i++) *o++ = ' ';
            break;
        }
        default:
            if (c && o < lim) *o++ = c;
        }
    }
    *o = 0;
    return (int)(o - out);
}

BOOL UAPI U_SystemParametersInfoW(UINT a, UINT ui, PVOID pv, UINT f)
{
    switch (a) {
    case SPI_GETICONTITLELOGFONT: {
        LOGFONTA l;
        if (!SystemParametersInfoA(a, sizeof l, &l, f)) return FALSE;
        lf_a2w(&l, pv);
        return TRUE;
    }
    case SPI_GETNONCLIENTMETRICS: {
        /* the wide structure holds LOGFONTWs (W32SX answers the ANSI one); passed
           through, NewShell's status bar got a font some 28,000 pixels high */
        NONCLIENTMETRICSA na;
        NONCLIENTMETRICSW *nw = pv;
        if (!nw) return FALSE;
        na.cbSize = sizeof na;
        if (!SystemParametersInfoA(a, sizeof na, &na, f)) return FALSE;
        nw->cbSize = sizeof *nw;
        nw->iBorderWidth = na.iBorderWidth;
        nw->iScrollWidth = na.iScrollWidth;
        nw->iScrollHeight = na.iScrollHeight;
        nw->iCaptionWidth = na.iCaptionWidth;
        nw->iCaptionHeight = na.iCaptionHeight;
        lf_a2w(&na.lfCaptionFont, &nw->lfCaptionFont);
        nw->iSmCaptionWidth = na.iSmCaptionWidth;
        nw->iSmCaptionHeight = na.iSmCaptionHeight;
        lf_a2w(&na.lfSmCaptionFont, &nw->lfSmCaptionFont);
        nw->iMenuWidth = na.iMenuWidth;
        nw->iMenuHeight = na.iMenuHeight;
        lf_a2w(&na.lfMenuFont, &nw->lfMenuFont);
        lf_a2w(&na.lfStatusFont, &nw->lfStatusFont);
        lf_a2w(&na.lfMessageFont, &nw->lfMessageFont);
        return TRUE;
    }
    case SPI_SETDESKWALLPAPER: {
        LPSTR s = wa(pv);
        BOOL r = SystemParametersInfoA(a, ui, s, f);
        ufree(s);
        return r;
    }
    }
    return SystemParametersInfoA(a, ui, pv, f);
}

/* ------------------------------------------------------------------ DDE */

UINT UAPI U_DdeInitializeW(LPDWORD id, PFNCALLBACK cb, DWORD cmd, DWORD res)
{
    return DdeInitializeA(id, cb, cmd, res);
}

HSZ UAPI U_DdeCreateStringHandleW(DWORD id, LPCWSTR s, int cp)
{
    LPSTR a = wa(s);
    HSZ r;
    (void)cp;
    r = DdeCreateStringHandleA(id, a, CP_WINANSI);
    ufree(a);
    return r;
}

DWORD UAPI U_DdeQueryStringW(DWORD id, HSZ h, LPWSTR s, DWORD n, int cp)
{
    char a[256];
    DWORD r;
    (void)cp;
    r = DdeQueryStringA(id, h, a, sizeof a, CP_WINANSI);
    if (s && n) return a2wb(a, -1, s, n);
    return r;
}
