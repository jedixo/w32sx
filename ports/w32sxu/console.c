/* W32SXU: a console for Win32s (included by w32sxu.c).

   Win32s runs console programs (subsystem 3) but has no console: GetStdHandle
   returns INVALID_HANDLE_VALUE and the console functions are stubs. Here each
   console program gets a window that is its console: a screen buffer of
   CROWS x CCOLS character cells (OEM code page, attributes as on Windows NT),
   shown in a window the user can size, with scroll bars.

   The window has the controls of the Windows 95 and NT 4.0 consoles:
   - a toolbar (Windows 95): font size, Mark, Copy, Paste, Find, Properties;
   - the system menu's Edit menu (NT 4.0): Mark, Copy, Paste, Select All,
     Scroll, Find; and Toolbar and Properties;
   - selection with the keyboard (Mark) or the mouse (always in QuickEdit mode,
     otherwise after Mark); Enter or a right-click copies it; in QuickEdit mode
     a right-click with nothing selected pastes, otherwise it opens the Edit
     menu. While something is selected the program's output waits, as on NT;
   - fonts: the Terminal raster sizes (VGAOEM.FON, DOSAPP.FON) and Courier New;
   - the line editing and command history of NT's console (DOSKEY): arrows,
     Home/End, Ctrl+arrows, Insert/Delete, Esc, Up/Down, PgUp/PgDn, F3, F7
     (a menu of the history), F8, Alt+F7;
   - Properties: font, window size, cursor size, history size, QuickEdit,
     insert mode, screen colours, toolbar; saved in WIN.INI [Console] if asked.

   W32SX (w32sx.c) gives a console program pseudo-handles for its standard
   input, output and error (H_ConStd), sends ReadFile/WriteFile on them here
   (H_ConRead/H_ConWrite), and lets the window stay up when the program ends
   until a key is pressed (H_ConExit). Input is read by running the message
   loop: ReadConsole returns when a line (or, without ENABLE_LINE_INPUT, a
   character) is there; output also lets the message loop run now and then, so
   the window (and the rest of Windows) answers during long output. */

#define CCOLS 80
#define CROWS 300
#define CH_IN  ((HANDLE)0xC0C0C0C1)
#define CH_OUT ((HANDLE)0xC0C0C0C2)
#define CH_ERR ((HANDLE)0xC0C0C0C3)
#define ISCON(h) ((DWORD)(h) - 0xC0C0C0C1u < 3u)
#define NKEY 1024
#define NHIST 100
#define NFONT 40
#define TBH 28                            /* toolbar height, pixels */

/* menu and toolbar commands (system menu commands: low 4 bits clear) */
#define IDM_MARK    0x0100
#define IDM_COPY    0x0110
#define IDM_PASTE   0x0120
#define IDM_SELALL  0x0130
#define IDM_SCROLL  0x0140
#define IDM_FIND    0x0150
#define IDM_TOOLBAR 0x0160
#define IDM_PROPS   0x0170
#define IDC_FONTCB  0x0300

typedef struct {                          /* the settings Properties shows */
    int font, cols, rows, cursz, histmax, nodup, quick, insert, toolbar;
    BYTE colors;
} CSET;

typedef struct {
    DWORD pid;
    HWND hw, tw, cb, btn[5], find;        /* frame, text, toolbar font box and buttons, Find dialog */
    int cx, cy, top, left;                /* cursor; first row and column shown */
    int vrows, vcols;                     /* cells shown */
    WORD attr;
    DWORD inmode, outmode;
    BYTE ch[CROWS][CCOLS];
    BYTE at[CROWS][CCOLS];
    INPUT_RECORD in[NKEY];                /* input queue */
    int nin;
    char line[512];                       /* line being edited (line input mode) */
    int nline, lpos, lsx, lsy, linedone, lineout, lineact;
    char *hist[NHIST];
    int nhist, hpos;
    PHANDLER_ROUTINE handler[8];
    DWORD hpid[8];                      /* the process that set each one */
    int nhandler, ignorec, ended, closed;
    int fw, fh;
    HFONT hf;
    BOOL cursorvis;
    DWORD cursize;
    CSET s, ps;                           /* settings; the copy Properties edits */
    int mode;                             /* 0, MODE_MARK, MODE_SCROLL */
    int sel, sax, say, sbx, sby;          /* selection: anchor and the other corner */
    int mx, my, capture, eat, pcol, mbtn, mlx, mly, careth;
    char title[256];
    FINDREPLACEA fr;
    char findtxt[80];
    DWORD lastpump;
} CON;
#define MODE_MARK 1
#define MODE_SCROLL 2

static CON *cons[8];
static ATOM conclass;
static UINT findmsg;
static const COLORREF conpal[16] = {
    0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
    0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF
};

/* the fonts offered: Terminal (raster, OEM) sizes, then Courier New */
typedef struct { short tt, rh, w, h; } CFONT;
static CFONT cfonts[NFONT];
static int nfonts, deffont;

/* A console program started by a console program shares its console, as on
   NT (CMD.EXE running FIND): W32SX calls H_ConAttach in the new process with
   the parent's process ID. Win32s runs all processes in one address space, so
   the child writes into the parent's console; the parent's window is drawn
   and takes keys while the parent waits for the child (W32SX dispatches its
   messages then), and the child takes its keys from the shared input queue. */
static struct { DWORD child, parent; } catt[8];
static CON *con_own(DWORD pid)
{
    int i;
    for (i = 0; i < 8; i++) if (cons[i] && cons[i]->pid == pid) return cons[i];
    return NULL;
}
static CON *con_find(void)
{
    DWORD pid = GetCurrentProcessId();
    CON *c = con_own(pid);
    int i;
    if (c) return c;
    for (i = 0; i < 8; i++)
        if (catt[i].child == pid) {
            if ((c = con_own(catt[i].parent)) != NULL && c->hw && !c->ended) return c;
            catt[i].child = 0;          /* the parent's console is gone */
        }
    return NULL;
}
#define ATTACHED(c) ((c)->pid != GetCurrentProcessId())

VOID UAPI H_ConAttach(DWORD parent)
{
    DWORD me = GetCurrentProcessId();
    int i, n;
    /* a parent that is itself attached (HELP, started by CMD, starting FIND):
       the console's owner */
    for (n = 0; n < 8 && parent && !con_own(parent); n++) {
        for (i = 0; i < 8 && catt[i].child != parent; i++) ;
        if (i == 8) break;
        parent = catt[i].parent;
    }
    if (!parent || parent == me || !con_own(parent)) return;
    for (i = 0; i < 8 && catt[i].child && catt[i].child != me; i++) ;
    if (i == 8) return;
    catt[i].child = me; catt[i].parent = parent;
}

static void con_freeproc(void)          /* DllMain, process detach */
{
    DWORD pid = GetCurrentProcessId();
    int i, k;
    for (i = 0; i < 8; i++) if (catt[i].child == pid) catt[i].child = 0;
    for (i = 0; i < 8; i++)                 /* its handlers on a shared console */
        if (cons[i])
            for (k = cons[i]->nhandler - 1; k >= 0; k--)
                if (cons[i]->hpid[k] == pid) {
                    cons[i]->nhandler--;
                    cons[i]->handler[k] = cons[i]->handler[cons[i]->nhandler];
                    cons[i]->hpid[k] = cons[i]->hpid[cons[i]->nhandler];
                }
    for (i = 0; i < 8; i++)
        if (cons[i] && cons[i]->pid == pid) {
            for (k = 0; k < cons[i]->nhist; k++) LocalFree(cons[i]->hist[k]);
            LocalFree(cons[i]);
            cons[i] = NULL;
        }
}

static CON *con_of(HWND h)
{
    int i;
    for (i = 0; i < 8; i++) if (cons[i] && (cons[i]->hw == h || cons[i]->tw == h)) return cons[i];
    return NULL;
}

LRESULT UAPI con_wndproc(HWND h, UINT m, WPARAM w, LPARAM l);
LRESULT UAPI con_textproc(HWND h, UINT m, WPARAM w, LPARAM l);
static BOOL con_pump(CON *c, BOOL wait);

static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int cmem(const void *a, const void *b, unsigned n)
{
    const BYTE *p = a, *q = b;
    for (; n; n--, p++, q++) if (*p != *q) return *p - *q;
    return 0;
}

/* ------------------------------------------------------------------ fonts */

static int UAPI cf_enum(CONST LOGFONTA *lf, CONST TEXTMETRICA *tm, DWORD type, LPARAM l)
{
    int i;
    (void)lf; (void)l;
    if (!(type & RASTER_FONTTYPE) || nfonts >= NFONT - 12) return 1;
    for (i = 0; i < nfonts; i++) if (cfonts[i].w == tm->tmAveCharWidth && cfonts[i].h == tm->tmHeight) return 1;
    cfonts[nfonts].tt = 0;
    cfonts[nfonts].rh = (short)tm->tmHeight;
    cfonts[nfonts].w = (short)tm->tmAveCharWidth;
    cfonts[nfonts].h = (short)tm->tmHeight;
    nfonts++;
    return 1;
}

static HFONT cf_make(int i)
{
    LOGFONTA lf;
    memset(&lf, 0, sizeof lf);
    lf.lfHeight = cfonts[i].rh;
    lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
    if (cfonts[i].tt) {
        lf.lfCharSet = ANSI_CHARSET;
        lf.lfOutPrecision = OUT_TT_PRECIS;
        lstrcpyA(lf.lfFaceName, "Courier New");
    } else {
        lf.lfWidth = cfonts[i].w;
        lf.lfCharSet = OEM_CHARSET;
        lf.lfOutPrecision = OUT_RASTER_PRECIS;
        lstrcpyA(lf.lfFaceName, "Terminal");
    }
    return CreateFontIndirectA(&lf);
}

static void cf_name(int i, char *b)
{
    if (cfonts[i].tt) wsprintfA(b, "TT %d x %d", cfonts[i].w, cfonts[i].h);
    else wsprintfA(b, "%d x %d", cfonts[i].w, cfonts[i].h);
}

/* once for all processes (the table is in the DLL's shared data) */
static void cf_build(void)
{
    static const short tth[] = { 8, 10, 12, 14, 16, 18, 20, 24, 28, 32 };
    HDC dc;
    char p[MAX_PATH];
    TEXTMETRICA tm;
    int i, j;
    if (nfonts) return;
    /* the sizes Windows gives DOS windows (SYSTEM.INI [386Enh] woafont) */
    if (!GetPrivateProfileStringA("386Enh", "woafont", "dosapp.fon", p, sizeof p, "system.ini")) lstrcpyA(p, "dosapp.fon");
    AddFontResourceA(p);
    dc = GetDC(NULL);
    EnumFontFamiliesA(dc, "Terminal", (FONTENUMPROCA)cf_enum, 0);
    /* sort the raster sizes by width, then height */
    for (i = 1; i < nfonts; i++)
        for (j = i; j > 0 && (cfonts[j - 1].w > cfonts[j].w || (cfonts[j - 1].w == cfonts[j].w && cfonts[j - 1].h > cfonts[j].h)); j--) {
            CFONT t = cfonts[j]; cfonts[j] = cfonts[j - 1]; cfonts[j - 1] = t;
        }
    /* the default: the size of the OEM fixed font, as before */
    SelectObject(dc, GetStockObject(OEM_FIXED_FONT));
    GetTextMetricsA(dc, &tm);
    deffont = -1;
    for (i = 0; i < nfonts; i++) if (cfonts[i].w == tm.tmAveCharWidth && cfonts[i].h == tm.tmHeight) deffont = i;
    if (deffont < 0) {
        cfonts[nfonts].tt = 0; cfonts[nfonts].rh = (short)tm.tmHeight;
        cfonts[nfonts].w = (short)tm.tmAveCharWidth; cfonts[nfonts].h = (short)tm.tmHeight;
        deffont = nfonts++;
    }
    for (i = 0; i < (int)(sizeof tth / sizeof tth[0]) && nfonts < NFONT; i++) {
        HFONT f, o;
        cfonts[nfonts].tt = 1;
        cfonts[nfonts].rh = tth[i];
        f = cf_make(nfonts);
        if (!f) continue;
        o = SelectObject(dc, f);
        GetTextMetricsA(dc, &tm);
        SelectObject(dc, o);
        DeleteObject(f);
        if (!(tm.tmPitchAndFamily & TMPF_TRUETYPE)) continue;   /* no Courier New */
        cfonts[nfonts].w = (short)tm.tmAveCharWidth;
        cfonts[nfonts].h = (short)tm.tmHeight;
        for (j = 0; j < nfonts; j++) if (cfonts[j].tt && cfonts[j].w == tm.tmAveCharWidth && cfonts[j].h == tm.tmHeight) break;
        if (j == nfonts) nfonts++;
    }
    ReleaseDC(NULL, dc);
}

/* ------------------------------------------------------------------ settings */

static void con_defaults(CSET *s)
{
    char b[32];
    int i, tt, w, h;
    s->font = deffont;
    tt = GetProfileIntA("Console", "FontTT", -1);
    w = GetProfileIntA("Console", "FontWidth", 0);
    h = GetProfileIntA("Console", "FontHeight", 0);
    for (i = 0; i < nfonts; i++) if (cfonts[i].tt == tt && cfonts[i].w == w && cfonts[i].h == h) s->font = i;
    s->cols = GetProfileIntA("Console", "Columns", CCOLS);
    s->rows = GetProfileIntA("Console", "Rows", 25);
    s->cursz = GetProfileIntA("Console", "CursorSize", 25);
    s->histmax = GetProfileIntA("Console", "HistoryBufferSize", 50);
    s->nodup = GetProfileIntA("Console", "HistoryNoDup", 0);
    s->quick = GetProfileIntA("Console", "QuickEdit", 0);
    s->insert = GetProfileIntA("Console", "InsertMode", 1);
    s->toolbar = GetProfileIntA("Console", "Toolbar", 1);
    GetProfileStringA("Console", "ScreenColors", "07", b, sizeof b);
    for (i = 0, w = 0; b[i]; i++) w = w * 16 + (b[i] <= '9' ? b[i] - '0' : (b[i] | 0x20) - 'a' + 10);
    s->colors = (BYTE)w;
    if (s->cols < 10 || s->cols > CCOLS) s->cols = CCOLS;
    if (s->rows < 2 || s->rows > 100) s->rows = 25;
    if (s->histmax < 1 || s->histmax > NHIST) s->histmax = 50;
    if (s->cursz != 25 && s->cursz != 50 && s->cursz != 100) s->cursz = 25;
    if ((s->colors & 15) == (s->colors >> 4)) s->colors = 7;
}

static void con_wint(const char *k, int v) { char b[16]; wsprintfA(b, "%d", v); WriteProfileStringA("Console", k, b); }

static void con_save(CSET *s)
{
    char b[8];
    con_wint("FontTT", cfonts[s->font].tt);
    con_wint("FontWidth", cfonts[s->font].w);
    con_wint("FontHeight", cfonts[s->font].h);
    con_wint("Columns", s->cols);
    con_wint("Rows", s->rows);
    con_wint("CursorSize", s->cursz);
    con_wint("HistoryBufferSize", s->histmax);
    con_wint("HistoryNoDup", s->nodup);
    con_wint("QuickEdit", s->quick);
    con_wint("InsertMode", s->insert);
    con_wint("Toolbar", s->toolbar);
    wsprintfA(b, "%02X", s->colors);
    WriteProfileStringA("Console", "ScreenColors", b);
}

/* ------------------------------------------------------------------ the window */

static void con_scrollbars(CON *c)
{
    if (!c->tw) return;
    SetScrollRange(c->tw, SB_VERT, 0, imax(0, CROWS - c->vrows), FALSE);
    SetScrollPos(c->tw, SB_VERT, c->top, TRUE);
    SetScrollRange(c->tw, SB_HORZ, 0, imax(0, CCOLS - c->vcols), FALSE);
    SetScrollPos(c->tw, SB_HORZ, c->left, TRUE);
}

static void con_inval(CON *c) { if (c->tw) InvalidateRect(c->tw, NULL, FALSE); }

/* the caret: the cursor, or the mark in Mark mode */
static void con_caret(CON *c)
{
    int x, y;
    if (!c->tw || GetFocus() != c->tw) return;
    if (c->mode == MODE_MARK) { x = c->sel ? c->sbx : c->mx; y = c->sel ? c->sby : c->my; }
    else { x = c->cx; y = c->cy; }
    SetCaretPos((x - c->left) * c->fw, (y - c->top) * c->fh + c->fh - c->careth);
}

/* a new caret: cursor size; in line input, overwrite mode has the other size (as on NT) */
static void con_newcaret(CON *c)
{
    int h;
    if (!c->tw || GetFocus() != c->tw) return;
    h = imax(2, (int)c->cursize * c->fh / 100);
    if (c->lineact && !c->s.insert) h = c->cursize > 50 ? imax(2, c->fh / 4) : c->fh;
    if (c->mode == MODE_MARK) h = c->fh;
    DestroyCaret();
    CreateCaret(c->tw, NULL, c->fw, h);
    c->careth = h;
    con_caret(c);
    if (c->mode == MODE_MARK || (c->cursorvis && c->mode != MODE_SCROLL)) ShowCaret(c->tw);
}

static void con_settop(CON *c, int t, int l)
{
    t = imax(0, imin(t, CROWS - c->vrows));
    l = imax(0, imin(l, CCOLS - c->vcols));
    if (t == c->top && l == c->left) return;
    c->top = t; c->left = l;
    con_scrollbars(c);
    con_inval(c);
    con_newcaret(c);
}

/* keep the cursor in view */
static void con_follow(CON *c)
{
    int t = c->top, l = c->left;
    if (c->cy < t) t = c->cy;
    else if (c->cy >= t + c->vrows) t = c->cy - c->vrows + 1;
    if (c->cx < l) l = c->cx;
    else if (c->cx >= l + c->vcols) l = c->cx - c->vcols + 1;
    if (t != c->top || l != c->left) con_settop(c, t, l);
    else con_caret(c);
}

static void con_title(CON *c)
{
    char t[300];
    const char *p = c->mode == MODE_SCROLL ? "Scroll " : c->sel ? "Select " : c->mode == MODE_MARK ? "Mark " : "";
    if (!c->hw) return;
    lstrcpyA(t, p);
    lstrcatA(t, c->title);
    SetWindowTextA(c->hw, t);
    if (c->btn[1]) EnableWindow(c->btn[1], c->sel);
    if (c->btn[0]) InvalidateRect(c->btn[0], NULL, FALSE);
}

/* the size of the frame for a text area of cols x rows */
static void con_layout(CON *c)
{
    RECT r;
    int w, h;
    if (!c->hw) return;
    w = c->s.cols * c->fw + GetSystemMetrics(SM_CXVSCROLL);
    h = c->s.rows * c->fh + (c->s.cols < CCOLS ? GetSystemMetrics(SM_CYHSCROLL) : 0) + (c->s.toolbar ? TBH : 0);
    SetRect(&r, 0, 0, w, h);
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    if (IsZoomed(c->hw)) ShowWindow(c->hw, SW_RESTORE);
    SetWindowPos(c->hw, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
}

static void con_fillcb(CON *c)
{
    char b[32];
    int i;
    if (!c->cb) return;
    SendMessageA(c->cb, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < nfonts; i++) { cf_name(i, b); SendMessageA(c->cb, CB_ADDSTRING, 0, (LPARAM)b); }
    SendMessageA(c->cb, CB_SETCURSEL, c->s.font, 0);
}

static void con_setfont(CON *c, int i)
{
    HDC dc;
    TEXTMETRICA tm;
    HFONT f;
    if (i < 0 || i >= nfonts) i = deffont;
    f = cf_make(i);
    if (!f) return;
    if (c->hf) DeleteObject(c->hf);
    c->hf = f;
    c->s.font = i;
    dc = GetDC(NULL);
    f = SelectObject(dc, c->hf);
    GetTextMetricsA(dc, &tm);
    SelectObject(dc, f);
    ReleaseDC(NULL, dc);
    c->fw = imax(1, tm.tmAveCharWidth);
    c->fh = imax(1, tm.tmHeight);
    if (c->cb) SendMessageA(c->cb, CB_SETCURSEL, i, 0);
}

static void con_toolbar(CON *c)
{
    static const WORD ids[5] = { IDM_MARK, IDM_COPY, IDM_PASTE, IDM_FIND, IDM_PROPS };
    static const short xs[5] = { 100, 124, 148, 178, 208 };
    HINSTANCE hi = GetModuleHandleA("W32SXU");
    int i;
    if (c->s.toolbar && !c->cb) {
        c->cb = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWNLIST,
                              4, 3, 88, 200, c->hw, (HMENU)IDC_FONTCB, hi, NULL);
        if (c->cb) SendMessageA(c->cb, WM_SETFONT, (WPARAM)GetStockObject(ANSI_VAR_FONT), 0);
        con_fillcb(c);
        for (i = 0; i < 5; i++)
            c->btn[i] = CreateWindowA("BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                      xs[i], 3, 23, 22, c->hw, (HMENU)(UINT)ids[i], hi, NULL);
    } else if (!c->s.toolbar && c->cb) {
        DestroyWindow(c->cb);
        c->cb = NULL;
        for (i = 0; i < 5; i++) { DestroyWindow(c->btn[i]); c->btn[i] = NULL; }
    }
    con_title(c);
}

/* the console of this process, made on first use */
static CON *con_get(void)
{
    CON *c = con_find();
    int i;
    char t[MAX_PATH];
    HMENU sm, em;
    HINSTANCE hi = GetModuleHandleA("W32SXU");
    if (c && (c->hw || c->closed || ATTACHED(c))) return c;
    cf_build();
    if (!c) {
        for (i = 0; i < 8 && cons[i]; i++) ;
        if (i == 8) return NULL;
        c = LocalAlloc(LMEM_FIXED | LMEM_ZEROINIT, sizeof *c);
        if (!c) return NULL;
        c->pid = GetCurrentProcessId();
        con_defaults(&c->s);
        c->attr = c->s.colors;
        c->inmode = ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT;
        c->outmode = ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT;
        c->cursorvis = TRUE;
        c->cursize = c->s.cursz;
        c->vrows = c->s.rows;
        c->vcols = c->s.cols;
        memset(c->ch, ' ', sizeof c->ch);
        memset(c->at, c->s.colors, sizeof c->at);
        cons[i] = c;
    }
    if (!conclass) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof wc);
        wc.style = CS_GLOBALCLASS;
        wc.lpfnWndProc = con_wndproc;
        wc.hInstance = hi;
        wc.hIcon = LoadIconA(NULL, (LPCSTR)IDI_APPLICATION);
        wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = "W32SXConsole";
        conclass = RegisterClassA(&wc);
        wc.lpfnWndProc = con_textproc;
        wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_IBEAM);
        wc.hIcon = NULL;
        wc.hbrBackground = GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = "W32SXConText";
        RegisterClassA(&wc);
        findmsg = RegisterWindowMessageA(FINDMSGSTRINGA);
    }
    if (!GetModuleFileNameA(NULL, t, sizeof t)) lstrcpyA(t, "Console");
    if (!c->title[0]) lstrcpynA(c->title, t, sizeof c->title);
    c->hw = CreateWindowA("W32SXConsole", c->title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                          CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, NULL, NULL, hi, NULL);
    if (!c->hw) return c;
    con_setfont(c, c->s.font);
    c->tw = CreateWindowA("W32SXConText", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_CLIPSIBLINGS,
                          0, c->s.toolbar ? TBH : 0, 50, 50, c->hw, (HMENU)1, hi, NULL);
    sm = GetSystemMenu(c->hw, FALSE);
    em = CreatePopupMenu();
    AppendMenuA(em, MF_STRING, IDM_MARK, "Mar&k");
    AppendMenuA(em, MF_STRING, IDM_COPY, "Cop&y\tEnter");
    AppendMenuA(em, MF_STRING, IDM_PASTE, "&Paste");
    AppendMenuA(em, MF_STRING, IDM_SELALL, "&Select All");
    AppendMenuA(em, MF_STRING, IDM_SCROLL, "Sc&roll");
    AppendMenuA(em, MF_STRING, IDM_FIND, "&Find...");
    AppendMenuA(sm, MF_SEPARATOR, 0, NULL);
    AppendMenuA(sm, MF_POPUP, (UINT)em, "&Edit");
    AppendMenuA(sm, MF_STRING, IDM_TOOLBAR, "&Toolbar");
    AppendMenuA(sm, MF_STRING, IDM_PROPS, "&Properties...");
    con_toolbar(c);
    con_layout(c);
    con_scrollbars(c);
    ShowWindow(c->hw, SW_SHOWNORMAL);    UpdateWindow(c->hw);    return c;
}

static void con_scrollup(CON *c)
{
    memmove(c->ch[0], c->ch[1], (CROWS - 1) * CCOLS);
    memmove(c->at[0], c->at[1], (CROWS - 1) * CCOLS);
    memset(c->ch[CROWS - 1], ' ', CCOLS);
    memset(c->at[CROWS - 1], c->attr, CCOLS);
    if (c->lineact) c->lsy--;
}

static void con_newline(CON *c)
{
    c->cx = 0;
    if (++c->cy >= CROWS) { c->cy = CROWS - 1; con_scrollup(c); }
}

/* bytes in the OEM code page to the screen buffer */
static void con_put(CON *c, const BYTE *s, DWORD n)
{
    DWORD i;
    for (i = 0; i < n; i++) {
        BYTE b = s[i];
        if (c->outmode & ENABLE_PROCESSED_OUTPUT) {
            if (b == '\r') { c->cx = 0; continue; }
            if (b == '\n') { con_newline(c); continue; }
            if (b == '\b') { if (c->cx > 0) c->cx--; continue; }
            if (b == '\t') { do { c->ch[c->cy][c->cx] = ' '; c->at[c->cy][c->cx] = (BYTE)c->attr; c->cx++; } while (c->cx % 8 && c->cx < CCOLS);
                             if (c->cx >= CCOLS) con_newline(c); continue; }
            if (b == 7) { MessageBeep(0); continue; }
        }
        c->ch[c->cy][c->cx] = b;
        c->at[c->cy][c->cx] = (BYTE)c->attr;
        if (++c->cx >= CCOLS) {
            if (c->outmode & ENABLE_WRAP_AT_EOL_OUTPUT) con_newline(c);
            else c->cx = CCOLS - 1;
        }
    }
    con_inval(c);
    con_follow(c);
}

static void con_selrect(CON *c, RECT *r)
{
    r->left = imin(c->sax, c->sbx); r->right = imax(c->sax, c->sbx);
    r->top = imin(c->say, c->sby); r->bottom = imax(c->say, c->sby);
}

static void con_paint(CON *c, HDC dc)
{
    int y, x, x0, ncol, nrow, tt = cfonts[c->s.font].tt;
    char tb[CCOLS];
    RECT r, cr;
    HFONT of = SelectObject(dc, c->hf);
    GetClientRect(c->tw, &cr);
    ncol = imin(CCOLS - c->left, c->vcols + 1);
    nrow = imin(CROWS - c->top, c->vrows + 1);
    for (y = 0; y < nrow; y++) {
        int row = c->top + y;
        for (x = c->left; x < c->left + ncol; x = x0) {
            BYTE a = c->at[row][x];
            for (x0 = x; x0 < c->left + ncol && c->at[row][x0] == a; x0++) ;
            SetTextColor(dc, conpal[a & 15]);
            SetBkColor(dc, conpal[(a >> 4) & 15]);
            SetRect(&r, (x - c->left) * c->fw, y * c->fh, (x0 - c->left) * c->fw, (y + 1) * c->fh);
            if (tt) { OemToCharBuffA((LPCSTR)&c->ch[row][x], tb, x0 - x); ExtTextOutA(dc, r.left, r.top, ETO_OPAQUE, &r, tb, x0 - x, NULL); }
            else ExtTextOutA(dc, r.left, r.top, ETO_OPAQUE, &r, (LPCSTR)&c->ch[row][x], x0 - x, NULL);
        }
    }
    /* beyond the buffer */
    SetRect(&r, ncol * c->fw, 0, cr.right, cr.bottom);
    if (r.left < r.right) FillRect(dc, &r, GetStockObject(BLACK_BRUSH));
    SetRect(&r, 0, nrow * c->fh, cr.right, cr.bottom);
    if (r.top < r.bottom) FillRect(dc, &r, GetStockObject(BLACK_BRUSH));
    if (c->sel) {
        RECT s;
        con_selrect(c, &s);
        SetRect(&r, (s.left - c->left) * c->fw, (s.top - c->top) * c->fh, (s.right + 1 - c->left) * c->fw, (s.bottom + 1 - c->top) * c->fh);
        InvertRect(dc, &r);
    }
    SelectObject(dc, of);
}

/* Ctrl+C / Ctrl+Break / closing the window: the handlers, newest first; the
   default one ends the program */
static void con_ctrl(CON *c, DWORD ev)
{
    int i;
    if (ev == CTRL_C_EVENT && c->ignorec) return;
    for (i = c->nhandler - 1; i >= 0; i--) if (c->handler[i](ev)) return;
    ExitProcess(0xC000013A);
}

static void con_key(CON *c, WORD vk, WORD scan, char ch, DWORD state)
{
    KEY_EVENT_RECORD *k;
    if (ch == 3 && (c->inmode & ENABLE_PROCESSED_INPUT)) { con_ctrl(c, CTRL_C_EVENT); return; }
    if (c->nin == NKEY) return;
    c->in[c->nin].EventType = KEY_EVENT;
    k = &c->in[c->nin++].Event.KeyEvent;
    k->bKeyDown = TRUE;
    k->wRepeatCount = 1;
    k->wVirtualKeyCode = vk;
    k->wVirtualScanCode = scan;
    k->uChar.AsciiChar = ch;
    k->dwControlKeyState = state;
}

static DWORD con_keystate(void)
{
    DWORD s = 0;
    if (GetKeyState(VK_SHIFT) < 0) s |= SHIFT_PRESSED;
    if (GetKeyState(VK_CONTROL) < 0) s |= LEFT_CTRL_PRESSED;
    if (GetKeyState(VK_MENU) < 0) s |= LEFT_ALT_PRESSED;
    if (GetKeyState(VK_CAPITAL) & 1) s |= CAPSLOCK_ON;
    if (GetKeyState(VK_NUMLOCK) & 1) s |= NUMLOCK_ON;
    return s;
}

static void con_mouse(CON *c, int x, int y, DWORD btn, DWORD flags)
{
    MOUSE_EVENT_RECORD *m;
    if (!(c->inmode & ENABLE_MOUSE_INPUT) || c->nin == NKEY) return;
    if (flags == MOUSE_MOVED && x == c->mlx && y == c->mly) return;
    c->mlx = x; c->mly = y;
    c->in[c->nin].EventType = MOUSE_EVENT;
    m = &c->in[c->nin++].Event.MouseEvent;
    m->dwMousePosition.X = (SHORT)x;
    m->dwMousePosition.Y = (SHORT)y;
    m->dwButtonState = btn;
    m->dwControlKeyState = con_keystate();
    m->dwEventFlags = flags;
}

/* ------------------------------------------------------------------ the clipboard, selection, find */

static void con_copy(CON *c)
{
    RECT s;
    HGLOBAL g, ga;
    char *p, *q;
    int x, y, n;
    if (!c->sel) return;
    con_selrect(c, &s);
    g = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (s.bottom - s.top + 1) * (s.right - s.left + 3) + 1);
    ga = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (s.bottom - s.top + 1) * (s.right - s.left + 3) + 1);
    if (!g || !ga) { if (g) GlobalFree(g); if (ga) GlobalFree(ga); return; }
    p = q = GlobalLock(g);
    for (y = s.top; y <= s.bottom; y++) {
        for (n = s.right; n >= s.left && c->ch[y][n] == ' '; n--) ;     /* without trailing blanks */
        for (x = s.left; x <= n; x++) *q++ = c->ch[y][x];
        if (s.bottom > s.top) { *q++ = '\r'; *q++ = '\n'; }
    }
    *q = 0;
    OemToCharA(p, GlobalLock(ga));
    GlobalUnlock(ga);
    GlobalUnlock(g);
    if (OpenClipboard(c->hw)) {
        EmptyClipboard();
        SetClipboardData(CF_OEMTEXT, g);
        SetClipboardData(CF_TEXT, ga);
        CloseClipboard();
    } else { GlobalFree(g); GlobalFree(ga); }
}

static void con_paste(CON *c)
{
    HGLOBAL g;
    const BYTE *p;
    if (!OpenClipboard(c->hw)) return;
    g = GetClipboardData(CF_OEMTEXT);
    if (g && (p = GlobalLock(g)) != NULL) {
        BYTE prev = 0;
        for (; *p; prev = *p++) {
            char a;
            if (*p == '\n' && prev == '\r') continue;
            if (*p == '\r' || *p == '\n') { con_key(c, VK_RETURN, 0x1C, '\r', 0); continue; }
            OemToCharBuffA((LPCSTR)p, &a, 1);
            con_key(c, (WORD)(VkKeyScanA(a) & 0xFF), 0, (char)*p, 0);
        }
        GlobalUnlock(g);
    }
    CloseClipboard();
}

static void con_endsel(CON *c)
{
    if (c->capture) { ReleaseCapture(); c->capture = 0; }
    c->sel = 0;
    c->mode = 0;
    con_inval(c);
    con_title(c);
    con_newcaret(c);
}

static void con_startmode(CON *c, int mode)
{
    c->sel = 0;
    c->mode = mode;
    c->mx = c->left;
    c->my = c->top;
    con_inval(c);
    con_title(c);
    if (c->tw) SetFocus(c->tw);
    con_newcaret(c);
}

/* the selection's corner (or the mark) into view */
static void con_showsel(CON *c, int x, int y)
{
    int t = c->top, l = c->left;
    if (y < t) t = y; else if (y >= t + c->vrows) t = y - c->vrows + 1;
    if (x < l) l = x; else if (x >= l + c->vcols) l = x - c->vcols + 1;
    con_settop(c, t, l);
    con_inval(c);
    con_caret(c);
}

static void con_findnext(CON *c)
{
    char pat[80], row[CCOLS + 1];
    int n, y, x, y0, x0, dn = (c->fr.Flags & FR_DOWN) != 0, mc = (c->fr.Flags & FR_MATCHCASE) != 0, i;
    lstrcpynA(pat, c->findtxt, sizeof pat);
    n = lstrlenA(pat);
    if (!n) return;
    if (!mc) CharUpperBuffA(pat, n);
    /* from the selection (or the window's top) */
    if (c->sel) { y0 = imin(c->say, c->sby); x0 = imin(c->sax, c->sbx) + (dn ? 1 : -1); }
    else { y0 = dn ? c->top : c->top + c->vrows - 1; x0 = dn ? 0 : CCOLS; }
    for (i = 0; i <= CROWS; i++) {
        y = dn ? y0 + i : y0 - i;
        if (y < 0 || y >= CROWS) break;
        OemToCharBuffA((LPCSTR)c->ch[y], row, CCOLS);
        if (!mc) CharUpperBuffA(row, CCOLS);
        if (dn) {
            for (x = i ? 0 : x0; x + n <= CCOLS; x++) if (!cmem(row + x, pat, n)) goto found;
        } else {
            for (x = i ? CCOLS - n : imin(x0, CCOLS - n); x >= 0; x--) if (!cmem(row + x, pat, n)) goto found;
        }
    }
    {
        char m[128];
        wsprintfA(m, "Cannot find \"%s\".", c->findtxt);
        MessageBoxA(c->find ? c->find : c->hw, m, c->title, MB_OK | MB_ICONINFORMATION);
    }
    return;
found:
    c->mode = MODE_MARK;
    c->sel = 1;
    c->sax = x; c->say = y; c->sbx = x + n - 1; c->sby = y;
    con_title(c);
    con_showsel(c, x, y);
}

/* ------------------------------------------------------------------ Properties */

static int dt_n;
static WORD *dt_str(WORD *p, const char *s)
{
    int n = lstrlenA(s);
    p += MultiByteToWideChar(CP_ACP, 0, s, n, p, n + 1);
    *p++ = 0;
    return p;
}
static WORD *dt_item(WORD *p, DWORD style, int x, int y, int cx, int cy, WORD id, WORD cls, const char *t)
{
    p = (WORD *)(((DWORD)p + 3) & ~3u);
    dt_n++;
    style |= WS_CHILD | WS_VISIBLE;
    *p++ = LOWORD(style); *p++ = HIWORD(style);
    *p++ = 0; *p++ = 0;
    *p++ = (WORD)x; *p++ = (WORD)y; *p++ = (WORD)cx; *p++ = (WORD)cy;
    *p++ = id;
    *p++ = 0xFFFF; *p++ = cls;
    p = dt_str(p, t);
    *p++ = 0;
    return p;
}

#define PR_FONT 101
#define PR_COLS 102
#define PR_ROWS 103
#define PR_CSMALL 104
#define PR_CMED 105
#define PR_CBIG 106
#define PR_HIST 107
#define PR_NODUP 108
#define PR_QUICK 109
#define PR_INSERT 110
#define PR_TEXT 111
#define PR_BACK 112
#define PR_TOOLBAR 113
#define PR_SAVE 114
#define PR_PREVIEW 115
#define PR_SWATCH 120
static DWORD prbuf[1800];
#define prtpl ((WORD *)prbuf)


static void pr_build(void)
{
    WORD *p = prtpl, *cnt;
    DWORD st = DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_SETFONT;
    int i;
    if (prtpl[0]) return;
    *p++ = LOWORD(st); *p++ = HIWORD(st);
    *p++ = 0; *p++ = 0;
    cnt = p++;
    dt_n = 0;
    *p++ = 0; *p++ = 0; *p++ = 270; *p++ = 226;
    *p++ = 0; *p++ = 0;
    p = dt_str(p, "Console Properties");
    *p++ = 8;
    p = dt_str(p, "MS Sans Serif");
    p = dt_item(p, BS_GROUPBOX, 6, 4, 128, 96, 0xFFFF, 0x80, "Font size");
    p = dt_item(p, LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP, 12, 15, 116, 82, PR_FONT, 0x83, "");
    p = dt_item(p, BS_GROUPBOX, 140, 4, 124, 40, 0xFFFF, 0x80, "Window size");
    p = dt_item(p, SS_LEFT, 148, 17, 50, 9, 0xFFFF, 0x82, "&Columns:");
    p = dt_item(p, ES_LEFT | WS_BORDER | WS_TABSTOP, 204, 15, 30, 12, PR_COLS, 0x81, "");
    p = dt_item(p, SS_LEFT, 148, 30, 50, 9, 0xFFFF, 0x82, "&Lines:");
    p = dt_item(p, ES_LEFT | WS_BORDER | WS_TABSTOP, 204, 28, 30, 12, PR_ROWS, 0x81, "");
    p = dt_item(p, BS_GROUPBOX, 140, 48, 124, 24, 0xFFFF, 0x80, "Cursor size");
    p = dt_item(p, BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 146, 58, 36, 10, PR_CSMALL, 0x80, "&Small");
    p = dt_item(p, BS_AUTORADIOBUTTON, 184, 58, 40, 10, PR_CMED, 0x80, "&Medium");
    p = dt_item(p, BS_AUTORADIOBUTTON, 226, 58, 34, 10, PR_CBIG, 0x80, "La&rge");
    p = dt_item(p, BS_GROUPBOX, 140, 76, 124, 38, 0xFFFF, 0x80, "Command history");
    p = dt_item(p, SS_LEFT, 148, 89, 54, 9, 0xFFFF, 0x82, "&Buffer size:");
    p = dt_item(p, ES_LEFT | WS_BORDER | WS_TABSTOP | WS_GROUP, 204, 87, 30, 12, PR_HIST, 0x81, "");
    p = dt_item(p, BS_AUTOCHECKBOX | WS_TABSTOP, 148, 101, 110, 10, PR_NODUP, 0x80, "&Discard old duplicates");
    p = dt_item(p, BS_GROUPBOX, 6, 104, 128, 36, 0xFFFF, 0x80, "Edit options");
    p = dt_item(p, BS_AUTOCHECKBOX | WS_TABSTOP, 12, 115, 110, 10, PR_QUICK, 0x80, "&QuickEdit mode");
    p = dt_item(p, BS_AUTOCHECKBOX | WS_TABSTOP, 12, 127, 110, 10, PR_INSERT, 0x80, "&Insert mode");
    p = dt_item(p, BS_OWNERDRAW | WS_DISABLED, 140, 118, 124, 22, PR_PREVIEW, 0x80, "");
    p = dt_item(p, BS_GROUPBOX, 6, 144, 258, 42, 0xFFFF, 0x80, "Colours");
    p = dt_item(p, BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 12, 156, 80, 10, PR_TEXT, 0x80, "Screen &text");
    p = dt_item(p, BS_AUTORADIOBUTTON, 12, 169, 80, 10, PR_BACK, 0x80, "Screen bac&kground");
    for (i = 0; i < 16; i++)
        p = dt_item(p, BS_OWNERDRAW | (i ? 0 : WS_GROUP | WS_TABSTOP), 98 + i * 10, 158, 9, 18, (WORD)(PR_SWATCH + i), 0x80, "");
    p = dt_item(p, BS_AUTOCHECKBOX | WS_TABSTOP | WS_GROUP, 8, 192, 80, 10, PR_TOOLBAR, 0x80, "Show tool&bar");
    p = dt_item(p, BS_AUTOCHECKBOX | WS_TABSTOP, 92, 192, 170, 10, PR_SAVE, 0x80, "Sa&ve for future console windows");
    p = dt_item(p, BS_DEFPUSHBUTTON | WS_TABSTOP | WS_GROUP, 150, 207, 54, 14, IDOK, 0x80, "OK");
    p = dt_item(p, BS_PUSHBUTTON | WS_TABSTOP, 210, 207, 54, 14, IDCANCEL, 0x80, "Cancel");
    *cnt = (WORD)dt_n;
}

static void pr_preview(CON *c, DRAWITEMSTRUCT *d)
{
    static const char *ln[] = { "C:\\WINDOWS>dir", " Volume in drive C" };
    HFONT f = cf_make(c->ps.font), o;
    int i, h = cfonts[c->ps.font].h;
    char b[40];
    HBRUSH br = CreateSolidBrush(conpal[c->ps.colors >> 4]);
    FillRect(d->hDC, &d->rcItem, br);
    DeleteObject(br);
    o = SelectObject(d->hDC, f);
    SetTextColor(d->hDC, conpal[c->ps.colors & 15]);
    SetBkMode(d->hDC, TRANSPARENT);
    for (i = 0; i < 2; i++) {
        lstrcpyA(b, ln[i]);
        TextOutA(d->hDC, d->rcItem.left + 2, d->rcItem.top + 1 + i * h, b, lstrlenA(b));
    }
    SelectObject(d->hDC, o);
    DeleteObject(f);
}

BOOL UAPI con_prproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    static CON *pc;                       /* modal: one at a time */
    CON *c = pc;
    char b[32];
    int i;
    switch (m) {
    case WM_INITDIALOG:
        pc = c = (CON *)l;
        c->ps = c->s;
        c->pcol = 0;
        for (i = 0; i < nfonts; i++) { cf_name(i, b); SendDlgItemMessageA(h, PR_FONT, LB_ADDSTRING, 0, (LPARAM)b); }
        SendDlgItemMessageA(h, PR_FONT, LB_SETCURSEL, c->ps.font, 0);
        SetDlgItemInt(h, PR_COLS, c->ps.cols, FALSE);
        SetDlgItemInt(h, PR_ROWS, c->ps.rows, FALSE);
        SetDlgItemInt(h, PR_HIST, c->ps.histmax, FALSE);
        CheckRadioButton(h, PR_CSMALL, PR_CBIG, c->ps.cursz >= 100 ? PR_CBIG : c->ps.cursz >= 50 ? PR_CMED : PR_CSMALL);
        CheckDlgButton(h, PR_NODUP, c->ps.nodup);
        CheckDlgButton(h, PR_QUICK, c->ps.quick);
        CheckDlgButton(h, PR_INSERT, c->ps.insert);
        CheckDlgButton(h, PR_TOOLBAR, c->ps.toolbar);
        CheckRadioButton(h, PR_TEXT, PR_BACK, PR_TEXT);
        return TRUE;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        if (!c) break;
        if (d->CtlID == PR_PREVIEW) { pr_preview(c, d); return TRUE; }
        if (d->CtlID >= PR_SWATCH && d->CtlID < PR_SWATCH + 16) {
            int k = d->CtlID - PR_SWATCH, cur = c->pcol ? c->ps.colors >> 4 : c->ps.colors & 15;
            HBRUSH br = CreateSolidBrush(conpal[k]);
            RECT r = d->rcItem;
            FrameRect(d->hDC, &r, GetStockObject(k == cur ? BLACK_BRUSH : GRAY_BRUSH));
            InflateRect(&r, -1, -1);
            if (k == cur) { FrameRect(d->hDC, &r, GetStockObject(WHITE_BRUSH)); InflateRect(&r, -1, -1); FrameRect(d->hDC, &r, GetStockObject(BLACK_BRUSH)); InflateRect(&r, -1, -1); }
            FillRect(d->hDC, &r, br);
            DeleteObject(br);
            if (d->itemState & ODS_FOCUS) { r = d->rcItem; DrawFocusRect(d->hDC, &r); }
            return TRUE;
        }
        break;
    }
    case WM_COMMAND:
        if (!c) break;
        i = LOWORD(w);
        if (i == PR_FONT && HIWORD(w) == LBN_SELCHANGE) {
            int k = (int)SendDlgItemMessageA(h, PR_FONT, LB_GETCURSEL, 0, 0);
            if (k >= 0 && k < nfonts) c->ps.font = k;
            InvalidateRect(GetDlgItem(h, PR_PREVIEW), NULL, FALSE);
        } else if (i == PR_TEXT || i == PR_BACK) {
            c->pcol = i == PR_BACK;
            for (i = 0; i < 16; i++) InvalidateRect(GetDlgItem(h, PR_SWATCH + i), NULL, FALSE);
        } else if (i >= PR_SWATCH && i < PR_SWATCH + 16) {
            int k = i - PR_SWATCH;
            BYTE col = c->pcol ? (BYTE)((c->ps.colors & 15) | (k << 4)) : (BYTE)((c->ps.colors & 0xF0) | k);
            if ((col & 15) != (col >> 4)) c->ps.colors = col;
            for (i = 0; i < 16; i++) InvalidateRect(GetDlgItem(h, PR_SWATCH + i), NULL, FALSE);
            InvalidateRect(GetDlgItem(h, PR_PREVIEW), NULL, FALSE);
        } else if (i == IDOK) {
            BOOL ok;
            int v;
            v = GetDlgItemInt(h, PR_COLS, &ok, FALSE); if (ok) c->ps.cols = imax(10, imin(CCOLS, v));
            v = GetDlgItemInt(h, PR_ROWS, &ok, FALSE); if (ok) c->ps.rows = imax(2, imin(100, v));
            v = GetDlgItemInt(h, PR_HIST, &ok, FALSE); if (ok) c->ps.histmax = imax(1, imin(NHIST, v));
            c->ps.cursz = IsDlgButtonChecked(h, PR_CBIG) ? 100 : IsDlgButtonChecked(h, PR_CMED) ? 50 : 25;
            c->ps.nodup = IsDlgButtonChecked(h, PR_NODUP);
            c->ps.quick = IsDlgButtonChecked(h, PR_QUICK);
            c->ps.insert = IsDlgButtonChecked(h, PR_INSERT);
            c->ps.toolbar = IsDlgButtonChecked(h, PR_TOOLBAR);
            if (IsDlgButtonChecked(h, PR_SAVE)) con_save(&c->ps);
            pc = NULL;
            EndDialog(h, 1);
        } else if (i == IDCANCEL) { pc = NULL; EndDialog(h, 0); }
        return TRUE;
    }
    return FALSE;
}

static void con_hist_trim(CON *c)
{
    while (c->nhist > c->s.histmax) {
        LocalFree(c->hist[0]);
        memmove(c->hist, c->hist + 1, --c->nhist * sizeof c->hist[0]);
    }
    if (c->hpos > c->nhist) c->hpos = c->nhist;
}

static void con_apply(CON *c, CSET *n)
{
    BYTE old = c->s.colors;
    int y, x, relayout = n->font != c->s.font || n->cols != c->s.cols || n->rows != c->s.rows || n->toolbar != c->s.toolbar;
    if (n->colors != old) {                 /* as NT: the cells in the old screen colours */
        for (y = 0; y < CROWS; y++) for (x = 0; x < CCOLS; x++) if (c->at[y][x] == old) c->at[y][x] = n->colors;
        if (c->attr == old) c->attr = n->colors;
    }
    if (n->cursz != c->s.cursz) c->cursize = n->cursz;
    c->s = *n;
    con_hist_trim(c);
    if (relayout) {
        con_setfont(c, n->font);
        con_toolbar(c);
        con_layout(c);
    }
    con_inval(c);
    con_newcaret(c);
}

static void con_props(CON *c)
{
    pr_build();
    if (DialogBoxIndirectParamA(GetModuleHandleA("W32SXU"), (LPCDLGTEMPLATEA)prtpl, c->hw, (DLGPROC)con_prproc, (LPARAM)c) == 1)
        con_apply(c, &c->ps);
    if (c->tw) SetFocus(c->tw);
}

/* ------------------------------------------------------------------ commands */

static void con_cmd(CON *c, int id)
{
    switch (id) {
    case IDM_MARK: if (c->mode == MODE_MARK) con_endsel(c); else con_startmode(c, MODE_MARK); break;
    case IDM_COPY: con_copy(c); con_endsel(c); break;
    case IDM_PASTE: if (c->sel || c->mode) con_endsel(c); con_paste(c); break;
    case IDM_SELALL: {
        int y;
        for (y = CROWS - 1; y > c->cy; y--) { int x; for (x = 0; x < CCOLS && c->ch[y][x] == ' '; x++) ; if (x < CCOLS) break; }
        c->mode = MODE_MARK; c->sel = 1;
        c->sax = 0; c->say = 0; c->sbx = CCOLS - 1; c->sby = y;
        con_inval(c); con_title(c); con_newcaret(c);
        break;
    }
    case IDM_SCROLL: con_startmode(c, MODE_SCROLL); break;
    case IDM_FIND:
        if (c->find) { SetFocus(c->find); break; }
        memset(&c->fr, 0, sizeof c->fr);
        c->fr.lStructSize = sizeof c->fr;
        c->fr.hwndOwner = c->hw;
        c->fr.lpstrFindWhat = c->findtxt;
        c->fr.wFindWhatLen = sizeof c->findtxt;
        c->fr.Flags = FR_DOWN | FR_HIDEWHOLEWORD;
        c->find = FindTextA(&c->fr);
        break;
    case IDM_TOOLBAR: c->ps = c->s; c->ps.toolbar = !c->s.toolbar; con_apply(c, &c->ps); break;
    case IDM_PROPS: con_props(c); break;
    }
    if (id != IDM_FIND && c->tw && c->hw && GetActiveWindow() == c->hw) SetFocus(c->tw);
}

static HMENU con_editmenu(CON *c)
{
    HMENU m = CreatePopupMenu();
    BOOL clip = IsClipboardFormatAvailable(CF_TEXT) || IsClipboardFormatAvailable(CF_OEMTEXT);
    AppendMenuA(m, MF_STRING | (c->mode == MODE_MARK ? MF_CHECKED : 0), IDM_MARK, "Mar&k");
    AppendMenuA(m, MF_STRING | (c->sel ? 0 : MF_GRAYED), IDM_COPY, "Cop&y\tEnter");
    AppendMenuA(m, MF_STRING | (clip ? 0 : MF_GRAYED), IDM_PASTE, "&Paste");
    AppendMenuA(m, MF_STRING, IDM_SELALL, "&Select All");
    AppendMenuA(m, MF_STRING, IDM_SCROLL, "Sc&roll");
    AppendMenuA(m, MF_STRING, IDM_FIND, "&Find...");
    AppendMenuA(m, MF_SEPARATOR, 0, NULL);
    AppendMenuA(m, MF_STRING, IDM_PROPS, "&Properties...");
    return m;
}

/* a toolbar button's picture, drawn (16 x 16 at x, y) */
static void tb_icon(HDC dc, int id, int x, int y, BOOL dis)
{
    HPEN pk = CreatePen(PS_SOLID, 1, dis ? GetSysColor(COLOR_BTNSHADOW) : 0), op = SelectObject(dc, pk);
    HBRUSH wb = GetStockObject(dis ? NULL_BRUSH : WHITE_BRUSH), ob = SelectObject(dc, wb);
    switch (id) {
    case IDM_MARK: {
        HPEN d = CreatePen(PS_DOT, 1, 0);
        SelectObject(dc, d);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, x + 2, y + 3, x + 14, y + 13);
        SelectObject(dc, pk);
        DeleteObject(d);
        MoveToEx(dc, x + 8, y + 6, NULL); LineTo(dc, x + 8, y + 11);  /* an I-beam */
        MoveToEx(dc, x + 6, y + 5, NULL); LineTo(dc, x + 11, y + 5);
        MoveToEx(dc, x + 6, y + 11, NULL); LineTo(dc, x + 11, y + 11);
        break;
    }
    case IDM_COPY:
        Rectangle(dc, x + 1, y + 1, x + 10, y + 11);
        Rectangle(dc, x + 6, y + 5, x + 15, y + 15);
        MoveToEx(dc, x + 8, y + 8, NULL); LineTo(dc, x + 13, y + 8);
        MoveToEx(dc, x + 8, y + 10, NULL); LineTo(dc, x + 13, y + 10);
        MoveToEx(dc, x + 8, y + 12, NULL); LineTo(dc, x + 13, y + 12);
        break;
    case IDM_PASTE: {
        HBRUSH bb = CreateSolidBrush(dis ? GetSysColor(COLOR_BTNFACE) : RGB(128, 96, 32));
        SelectObject(dc, bb);
        Rectangle(dc, x + 1, y + 2, x + 12, y + 15);
        SelectObject(dc, GetStockObject(GRAY_BRUSH));
        Rectangle(dc, x + 4, y + 1, x + 9, y + 4);
        SelectObject(dc, wb);
        Rectangle(dc, x + 6, y + 6, x + 15, y + 15);
        SelectObject(dc, ob);
        DeleteObject(bb);
        MoveToEx(dc, x + 8, y + 9, NULL); LineTo(dc, x + 13, y + 9);
        MoveToEx(dc, x + 8, y + 11, NULL); LineTo(dc, x + 13, y + 11);
        break;
    }
    case IDM_FIND:
        Ellipse(dc, x + 1, y + 1, x + 11, y + 11);
        MoveToEx(dc, x + 9, y + 9, NULL); LineTo(dc, x + 15, y + 15);
        MoveToEx(dc, x + 10, y + 9, NULL); LineTo(dc, x + 15, y + 14);
        MoveToEx(dc, x + 9, y + 10, NULL); LineTo(dc, x + 14, y + 15);
        break;
    case IDM_PROPS:
        Rectangle(dc, x + 2, y + 1, x + 14, y + 15);
        MoveToEx(dc, x + 4, y + 4, NULL); LineTo(dc, x + 12, y + 4);
        MoveToEx(dc, x + 4, y + 7, NULL); LineTo(dc, x + 12, y + 7);
        MoveToEx(dc, x + 4, y + 10, NULL); LineTo(dc, x + 9, y + 10);
        {
            HPEN r = CreatePen(PS_SOLID, 2, dis ? GetSysColor(COLOR_GRAYTEXT) : RGB(192, 0, 0));
            SelectObject(dc, r);
            MoveToEx(dc, x + 8, y + 12, NULL); LineTo(dc, x + 10, y + 14); LineTo(dc, x + 15, y + 8);
            SelectObject(dc, pk);
            DeleteObject(r);
        }
        break;
    }
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(pk);
}

static void tb_draw(CON *c, DRAWITEMSTRUCT *d)
{
    RECT r = d->rcItem;
    HDC dc = d->hDC;
    BOOL down = (d->itemState & ODS_SELECTED) || (d->CtlID == IDM_MARK && c->mode == MODE_MARK);
    HPEN hi = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNHIGHLIGHT)), sh = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW));
    HPEN bk = GetStockObject(BLACK_PEN), op;
    HBRUSH f = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
    FillRect(dc, &r, f);
    DeleteObject(f);
    op = SelectObject(dc, down ? bk : hi);
    MoveToEx(dc, r.left, r.bottom - 1, NULL); LineTo(dc, r.left, r.top); LineTo(dc, r.right - 1, r.top);
    SelectObject(dc, down ? hi : bk);
    LineTo(dc, r.right - 1, r.bottom - 1); LineTo(dc, r.left - 1, r.bottom - 1);
    SelectObject(dc, sh);
    if (down) { MoveToEx(dc, r.left + 1, r.bottom - 2, NULL); LineTo(dc, r.left + 1, r.top + 1); LineTo(dc, r.right - 1, r.top + 1); }
    else { MoveToEx(dc, r.right - 2, r.top + 1, NULL); LineTo(dc, r.right - 2, r.bottom - 2); LineTo(dc, r.left, r.bottom - 2); }
    SelectObject(dc, op);
    DeleteObject(hi);
    DeleteObject(sh);
    tb_icon(dc, d->CtlID, r.left + 3 + down, r.top + 3 + down, (d->itemState & ODS_DISABLED) != 0);
}

/* ------------------------------------------------------------------ window procedures */

LRESULT UAPI con_wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    CON *c = con_of(h);
    if (!c) return DefWindowProcA(h, m, w, l);
    if (m == findmsg && findmsg) {
        FINDREPLACEA *f = (FINDREPLACEA *)l;
        if (f->Flags & FR_DIALOGTERM) { c->find = NULL; if (c->tw) SetFocus(c->tw); }
        else if (f->Flags & FR_FINDNEXT) con_findnext(c);
        return 0;
    }
    switch (m) {
    case WM_SIZE:
        if (c->tw) {
            int t = c->s.toolbar ? TBH : 0;
            MoveWindow(c->tw, 0, t, LOWORD(l), imax(0, (int)HIWORD(l) - t), TRUE);
        }
        break;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)l;
        RECT r;
        SetRect(&r, 0, 0, CCOLS * c->fw + GetSystemMetrics(SM_CXVSCROLL), CROWS * c->fh + (c->s.toolbar ? TBH : 0));
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        if (c->fw > 1) {
            mm->ptMaxTrackSize.x = r.right - r.left;
            mm->ptMaxSize.x = imin(mm->ptMaxSize.x, r.right - r.left);
        }
        return 0;
    }
    case WM_SETFOCUS:
        if (c->tw) SetFocus(c->tw);
        return 0;
    case WM_INITMENUPOPUP: {
        HMENU mn = (HMENU)w;
        BOOL clip = IsClipboardFormatAvailable(CF_TEXT) || IsClipboardFormatAvailable(CF_OEMTEXT);
        CheckMenuItem(mn, IDM_TOOLBAR, MF_BYCOMMAND | (c->s.toolbar ? MF_CHECKED : 0));
        CheckMenuItem(mn, IDM_MARK, MF_BYCOMMAND | (c->mode == MODE_MARK ? MF_CHECKED : 0));
        CheckMenuItem(mn, IDM_SCROLL, MF_BYCOMMAND | (c->mode == MODE_SCROLL ? MF_CHECKED : 0));
        EnableMenuItem(mn, IDM_COPY, MF_BYCOMMAND | (c->sel ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(mn, IDM_PASTE, MF_BYCOMMAND | (clip ? MF_ENABLED : MF_GRAYED));
        break;
    }
    case WM_SYSCOMMAND:
        if ((w & 0xFFF0) >= IDM_MARK && (w & 0xFFF0) <= IDM_PROPS) { con_cmd(c, (int)(w & 0xFFF0)); return 0; }
        break;
    case WM_COMMAND:
        if (LOWORD(w) == IDC_FONTCB) {
            if (HIWORD(w) == CBN_SELCHANGE) {
                int k = (int)SendMessageA(c->cb, CB_GETCURSEL, 0, 0);
                if (k >= 0 && k < nfonts && k != c->s.font) { c->ps = c->s; c->ps.font = k; con_apply(c, &c->ps); }
            }
            if (HIWORD(w) == CBN_CLOSEUP || HIWORD(w) == CBN_SELCHANGE) PostMessageA(h, WM_USER + 1, 0, 0);
            return 0;
        }
        if (LOWORD(w) >= IDM_MARK && LOWORD(w) <= IDM_PROPS) { con_cmd(c, LOWORD(w)); return 0; }
        break;
    case WM_USER + 1:                       /* back from the toolbar's font box */
        if (c->tw && GetFocus() == c->cb) SetFocus(c->tw);
        return 0;
    case WM_DRAWITEM:
        tb_draw(c, (DRAWITEMSTRUCT *)l);
        return TRUE;
    case WM_PAINT:
        if (c->s.toolbar) {                 /* the toolbar's edge */
            PAINTSTRUCT ps;
            RECT r;
            BeginPaint(h, &ps);
            GetClientRect(h, &r);
            SelectObject(ps.hdc, GetStockObject(WHITE_PEN));
            MoveToEx(ps.hdc, 0, 0, NULL); LineTo(ps.hdc, r.right, 0);
            EndPaint(h, &ps);
            return 0;
        }
        break;
    case WM_CLOSE:
        if (c->ended) { DestroyWindow(h); return 0; }
        c->closed = 1;
        con_ctrl(c, CTRL_CLOSE_EVENT);
        return 0;
    case WM_DESTROY:
        c->hw = NULL;
        c->tw = NULL;
        c->cb = NULL;
        memset(c->btn, 0, sizeof c->btn);
        c->find = NULL;
        c->closed = 1;
        if (c->hf) { DeleteObject(c->hf); c->hf = NULL; }
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

static void con_cell(CON *c, LPARAM l, int *x, int *y)
{
    *x = imax(0, imin(CCOLS - 1, c->left + (short)LOWORD(l) / c->fw));
    *y = imax(0, imin(CROWS - 1, c->top + (short)HIWORD(l) / c->fh));
}

/* keys in Mark and Scroll modes, and while something is selected */
static void con_modekey(CON *c, WPARAM vk)
{
    int sh = GetKeyState(VK_SHIFT) < 0, dx = 0, dy = 0;
    if (vk == VK_ESCAPE) { c->eat = 1; con_endsel(c); return; }
    if (vk == VK_RETURN) { c->eat = 1; if (c->sel) con_copy(c); con_endsel(c); return; }
    if (c->mode == MODE_SCROLL) {
        int t = c->top, lf = c->left;
        switch (vk) {
        case VK_UP: t--; break;
        case VK_DOWN: t++; break;
        case VK_PRIOR: t -= c->vrows; break;
        case VK_NEXT: t += c->vrows; break;
        case VK_LEFT: lf--; break;
        case VK_RIGHT: lf++; break;
        case VK_HOME: t = 0; break;
        case VK_END: t = c->cy - c->vrows + 1; break;
        }
        con_settop(c, t, lf);
        return;
    }
    if (c->mode != MODE_MARK) return;       /* QuickEdit selection: other keys wait */
    switch (vk) {
    case VK_LEFT: dx = -1; break;
    case VK_RIGHT: dx = 1; break;
    case VK_UP: dy = -1; break;
    case VK_DOWN: dy = 1; break;
    case VK_PRIOR: dy = -c->vrows; break;
    case VK_NEXT: dy = c->vrows; break;
    case VK_HOME: dx = -CCOLS; break;
    case VK_END: dx = CCOLS; break;
    default: return;
    }
    if (sh) {
        if (!c->sel) { c->sel = 1; c->sax = c->sbx = c->mx; c->say = c->sby = c->my; }
        c->sbx = imax(0, imin(CCOLS - 1, c->sbx + dx));
        c->sby = imax(0, imin(CROWS - 1, c->sby + dy));
        con_title(c);
        con_showsel(c, c->sbx, c->sby);
    } else {
        if (c->sel) { c->mx = c->sbx; c->my = c->sby; c->sel = 0; con_title(c); }
        c->mx = imax(0, imin(CCOLS - 1, c->mx + dx));
        c->my = imax(0, imin(CROWS - 1, c->my + dy));
        con_showsel(c, c->mx, c->my);
    }
}

LRESULT UAPI con_textproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    CON *c = con_of(h);
    PAINTSTRUCT ps;
    int x, y;
    if (!c) return DefWindowProcA(h, m, w, l);
    switch (m) {
    case WM_PAINT:
        BeginPaint(h, &ps);
        con_paint(c, ps.hdc);
        EndPaint(h, &ps);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE: {
        int nc = imax(1, imin(CCOLS, LOWORD(l) / c->fw)), nr = imax(1, imin(CROWS, HIWORD(l) / c->fh));
        if (!IsIconic(c->hw)) {
            c->vcols = nc; c->vrows = nr;
            if (!IsZoomed(c->hw)) { c->s.cols = imax(10, nc); c->s.rows = imax(2, imin(100, nr)); }
            c->top = imax(0, imin(c->top, CROWS - nr));
            c->left = imax(0, imin(c->left, CCOLS - nc));
            con_scrollbars(c);
            con_follow(c);
            con_inval(c);
        }
        return 0;
    }
    case WM_SETFOCUS:
        con_newcaret(c);
        return 0;
    case WM_KILLFOCUS:
        DestroyCaret();
        return 0;
    case WM_VSCROLL: case WM_HSCROLL: {
        int t = m == WM_VSCROLL ? c->top : c->left, page = m == WM_VSCROLL ? c->vrows : c->vcols;
        switch (LOWORD(w)) {
        case SB_LINEUP: t--; break;
        case SB_LINEDOWN: t++; break;
        case SB_PAGEUP: t -= page; break;
        case SB_PAGEDOWN: t += page; break;
        case SB_THUMBPOSITION: case SB_THUMBTRACK: t = (short)HIWORD(w); break;
        case SB_TOP: t = 0; break;
        case SB_BOTTOM: t = CROWS; break;
        default: return 0;
        }
        if (m == WM_VSCROLL) con_settop(c, t, c->left); else con_settop(c, c->top, t);
        return 0;
    }
    case WM_CHAR:
        if (c->eat) { c->eat = 0; return 0; }
        if (c->mode || c->sel) return 0;
        /* WM_CHAR is ANSI: the program reads the OEM code page */
        {
            char a = (char)w, o;
            CharToOemBuffA(&a, &o, 1);
            con_key(c, (WORD)VkKeyScanA(a) & 0xFF, (WORD)((l >> 16) & 0xFF), o, con_keystate());
        }
        return 0;
    case WM_KEYDOWN:
        c->eat = 0;
        if (c->mode || c->sel) { con_modekey(c, w); return 0; }
        if (w == VK_CANCEL) { con_ctrl(c, CTRL_BREAK_EVENT); return 0; }
        /* keys without a character (arrows, function keys ...) */
        if ((w >= VK_PRIOR && w <= VK_DELETE) || (w >= VK_F1 && w <= VK_F12) || w == VK_INSERT)
            con_key(c, (WORD)w, (WORD)((l >> 16) & 0xFF), 0, con_keystate() | ((l & 0x1000000) ? ENHANCED_KEY : 0));
        return 0;
    case WM_SYSKEYDOWN:
        if (w == VK_F7) { con_key(c, VK_F7, (WORD)((l >> 16) & 0xFF), 0, con_keystate()); return 0; }
        break;
    case WM_LBUTTONDOWN:
        SetFocus(h);
        con_cell(c, l, &x, &y);
        if (c->s.quick || c->mode == MODE_MARK) {
            if (c->mode == MODE_SCROLL) c->mode = 0;
            c->mode = c->s.quick && c->mode != MODE_MARK ? 0 : MODE_MARK;
            c->sel = 1;
            c->sax = c->sbx = x; c->say = c->sby = y;
            c->mx = x; c->my = y;
            c->capture = 1;
            SetCapture(h);
            con_inval(c);
            con_title(c);
            con_newcaret(c);
        } else if (c->sel || c->mode) con_endsel(c);
        else { c->mbtn |= FROM_LEFT_1ST_BUTTON_PRESSED; con_mouse(c, x, y, c->mbtn, 0); }
        return 0;
    case WM_MOUSEMOVE:
        if (c->capture) {
            short py = (short)HIWORD(l);
            con_cell(c, l, &x, &y);
            if (py < 0 && c->top > 0) con_settop(c, c->top - 1, c->left);          /* drag past the edge */
            else if (py >= c->vrows * c->fh && c->top < CROWS - c->vrows) con_settop(c, c->top + 1, c->left);
            if (x != c->sbx || y != c->sby) { c->sbx = x; c->sby = y; con_inval(c); con_caret(c); }
        } else if (!c->mode && !c->sel) {
            con_cell(c, l, &x, &y);
            con_mouse(c, x, y, c->mbtn, MOUSE_MOVED);
        }
        return 0;
    case WM_LBUTTONUP:
        if (c->capture) {
            ReleaseCapture();
            c->capture = 0;
            if (c->sax == c->sbx && c->say == c->sby) {       /* a click: no selection */
                c->sel = 0;
                if (c->mode != MODE_MARK) c->mode = 0;
                con_inval(c);
                con_title(c);
                con_newcaret(c);
            }
        } else if (c->mbtn & FROM_LEFT_1ST_BUTTON_PRESSED) {
            c->mbtn &= ~FROM_LEFT_1ST_BUTTON_PRESSED;
            con_cell(c, l, &x, &y);
            con_mouse(c, x, y, c->mbtn, 0);
        }
        return 0;
    case WM_LBUTTONDBLCLK:
        return 0;
    case WM_RBUTTONDOWN:
        if (!c->s.quick && !c->mode && !c->sel && (c->inmode & ENABLE_MOUSE_INPUT)) {
            con_cell(c, l, &x, &y);
            c->mbtn |= RIGHTMOST_BUTTON_PRESSED;
            con_mouse(c, x, y, c->mbtn, 0);
        }
        return 0;
    case WM_RBUTTONUP:
        if (c->mbtn & RIGHTMOST_BUTTON_PRESSED) {
            c->mbtn &= ~RIGHTMOST_BUTTON_PRESSED;
            con_cell(c, l, &x, &y);
            con_mouse(c, x, y, c->mbtn, 0);
            return 0;
        }
        if (c->sel) { con_copy(c); con_endsel(c); return 0; }
        if (c->s.quick) { con_endsel(c); con_paste(c); return 0; }
        {
            HMENU mn = con_editmenu(c);
            POINT pt;
            int id;
            pt.x = (short)LOWORD(l); pt.y = (short)HIWORD(l);
            ClientToScreen(h, &pt);
            id = (int)TrackPopupMenuEx(mn, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, c->hw, NULL);
            DestroyMenu(mn);
            if (id) con_cmd(c, id);
        }
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

/* run the message loop once; FALSE when the window is gone */
static BOOL con_pump(CON *c, BOOL wait)
{
    MSG m;
    if (ATTACHED(c)) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage(m.wParam); return FALSE; }
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        if (wait) Sleep(20);
        return c->hw != NULL && !c->ended;
    }
    for (;;) {
        if (wait) {
            if (!GetMessageA(&m, NULL, 0, 0)) { PostQuitMessage(m.wParam); return FALSE; }
        } else {
            if (!PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) break;
            if (m.message == WM_QUIT) { PostQuitMessage(m.wParam); return FALSE; }
        }
        if (!c->find || !IsDialogMessageA(c->find, &m)) {
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        if (wait) break;
    }
    c->lastpump = GetTickCount();
    return c->hw != NULL;
}

/* output waits while something is selected (or in Mark / Scroll mode), as on NT */
static void con_hold(CON *c)
{
    if (GetTickCount() - c->lastpump > 100) con_pump(c, FALSE);
    while (c->hw && (c->mode || c->sel) && !c->ended) if (!con_pump(c, TRUE)) break;
}

static BOOL con_takekey(CON *c, KEY_EVENT_RECORD *k)
{
    while (c->nin) {
        INPUT_RECORD r = c->in[0];
        c->nin--;
        memmove(c->in, c->in + 1, c->nin * sizeof c->in[0]);
        if (r.EventType == KEY_EVENT) { *k = r.Event.KeyEvent; return TRUE; }
    }
    return FALSE;
}

/* ------------------------------------------------------------------ line editing */

static void con_lxy(CON *c, int i, int *x, int *y) { int p = c->lsx + i; *x = p % CCOLS; *y = c->lsy + p / CCOLS; }

/* show the line from index from on, blanking up to old characters */
static void con_ldraw(CON *c, int from, int old)
{
    int i, x, y, end = imax(c->nline, old);
    if (!(c->inmode & ENABLE_ECHO_INPUT)) return;
    while (c->lsy + (c->lsx + end) / CCOLS >= CROWS && c->lsy > 0) { con_scrollup(c); }
    for (i = from; i < end; i++) {
        con_lxy(c, i, &x, &y);
        if (y < 0 || y >= CROWS) continue;
        c->ch[y][x] = i < c->nline ? c->line[i] : ' ';
        c->at[y][x] = (BYTE)c->attr;
    }
    con_lxy(c, c->lpos, &x, &y);
    c->cx = x; c->cy = imax(0, imin(CROWS - 1, y));
    con_inval(c);
    con_follow(c);
}

static void con_lset(CON *c, const char *s, int pos)
{
    int old = c->nline;
    c->nline = imin(lstrlenA(s), (int)sizeof c->line - 3);
    memcpy(c->line, s, c->nline);
    c->lpos = pos < 0 ? c->nline : imin(pos, c->nline);
    con_ldraw(c, 0, old);
}

static void con_histadd(CON *c)
{
    char *s;
    int i;
    if (!c->nline) return;
    if (c->nhist && (int)lstrlenA(c->hist[c->nhist - 1]) == c->nline && !cmem(c->hist[c->nhist - 1], c->line, c->nline)) return;
    if (c->s.nodup)
        for (i = 0; i < c->nhist; i++)
            if ((int)lstrlenA(c->hist[i]) == c->nline && !cmem(c->hist[i], c->line, c->nline)) {
                LocalFree(c->hist[i]);
                memmove(c->hist + i, c->hist + i + 1, (--c->nhist - i) * sizeof c->hist[0]);
                break;
            }
    if (!(s = LocalAlloc(LMEM_FIXED, c->nline + 1))) return;
    memcpy(s, c->line, c->nline);
    s[c->nline] = 0;
    if (c->nhist == NHIST) { LocalFree(c->hist[0]); memmove(c->hist, c->hist + 1, --c->nhist * sizeof c->hist[0]); }
    c->hist[c->nhist++] = s;
    con_hist_trim(c);
}

/* F7: the history as a menu at the cursor */
static void con_histmenu(CON *c)
{
    HMENU mn;
    POINT pt;
    int i, k, id, first = imax(0, c->nhist - 20);
    char b[80];
    if (!c->nhist || !c->tw) return;
    mn = CreatePopupMenu();
    for (i = first, k = 0; i < c->nhist; i++, k++) {
        char a[64];
        lstrcpynA(a, c->hist[i], sizeof a);
        OemToCharA(a, a);
        wsprintfA(b, "&%c: %s", k < 10 ? '0' + k : 'A' + k - 10, a);
        AppendMenuA(mn, MF_STRING | (i == c->hpos ? MF_CHECKED : 0), 0x200 + i, b);
    }
    pt.x = (c->cx - c->left) * c->fw; pt.y = (c->cy - c->top + 1) * c->fh;
    ClientToScreen(c->tw, &pt);
    id = (int)TrackPopupMenuEx(mn, TPM_RETURNCMD, pt.x, pt.y, c->hw, NULL);
    DestroyMenu(mn);
    if (id >= 0x200 && id - 0x200 < c->nhist) { c->hpos = id - 0x200; con_lset(c, c->hist[c->hpos], -1); }
}

static int isword(char ch) { return ch != ' ' && ch != '\t'; }

/* one key of line input */
static void con_lkey(CON *c, KEY_EVENT_RECORD *e)
{
    char ch = e->uChar.AsciiChar;
    int i, ctrl = (e->dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
    int alt = (e->dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
    int echo = (c->inmode & ENABLE_ECHO_INPUT) != 0;
    if (ch == '\r') {
        c->lpos = c->nline;
        con_ldraw(c, c->nline, 0);
        if (echo) con_histadd(c);
        c->line[c->nline++] = '\r';
        c->line[c->nline++] = '\n';
        if (echo) con_put(c, (const BYTE *)"\r\n", 2);
        c->linedone = 1;
        c->lineact = 0;
        con_newcaret(c);
        return;
    }
    if (ch == '\b') {
        if (c->lpos > 0) {
            memmove(c->line + c->lpos - 1, c->line + c->lpos, c->nline - c->lpos);
            c->lpos--; c->nline--;
            con_ldraw(c, c->lpos, c->nline + 1);
        }
        return;
    }
    if (ch == 27) { int o = c->nline; c->nline = c->lpos = 0; c->hpos = c->nhist; con_ldraw(c, 0, o); return; }
    if (ch) {
        if (c->s.insert || c->lpos == c->nline) {
            if (c->nline >= (int)sizeof c->line - 3) return;
            memmove(c->line + c->lpos + 1, c->line + c->lpos, c->nline - c->lpos);
            c->nline++;
        }
        c->line[c->lpos++] = ch;
        con_ldraw(c, c->lpos - 1, c->nline);
        return;
    }
    if (!echo) return;
    switch (e->wVirtualKeyCode) {
    case VK_LEFT:
        if (ctrl) { while (c->lpos > 0 && !isword(c->line[c->lpos - 1])) c->lpos--; while (c->lpos > 0 && isword(c->line[c->lpos - 1])) c->lpos--; }
        else if (c->lpos > 0) c->lpos--;
        break;
    case VK_RIGHT:
        if (ctrl) { while (c->lpos < c->nline && isword(c->line[c->lpos])) c->lpos++; while (c->lpos < c->nline && !isword(c->line[c->lpos])) c->lpos++; }
        else if (c->lpos < c->nline) c->lpos++;
        else if (c->nhist && c->lpos < lstrlenA(c->hist[c->nhist - 1])) {   /* F1: a character of the last line */
            c->line[c->nline++] = c->hist[c->nhist - 1][c->lpos];
            c->lpos++;
        }
        break;
    case VK_HOME:
        if (ctrl) { int o = c->nline; memmove(c->line, c->line + c->lpos, c->nline - c->lpos); c->nline -= c->lpos; c->lpos = 0; con_ldraw(c, 0, o); return; }
        c->lpos = 0;
        break;
    case VK_END:
        if (ctrl) { int o = c->nline; c->nline = c->lpos; con_ldraw(c, c->lpos, o); return; }
        c->lpos = c->nline;
        break;
    case VK_DELETE:
        if (c->lpos < c->nline) {
            memmove(c->line + c->lpos, c->line + c->lpos + 1, c->nline - c->lpos - 1);
            c->nline--;
            con_ldraw(c, c->lpos, c->nline + 1);
        }
        return;
    case VK_INSERT:
        c->s.insert = !c->s.insert;
        con_newcaret(c);
        return;
    case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT:
        if (!c->nhist) return;
        i = c->hpos;
        if (e->wVirtualKeyCode == VK_UP) i--;
        else if (e->wVirtualKeyCode == VK_DOWN) i++;
        else i = e->wVirtualKeyCode == VK_PRIOR ? 0 : c->nhist - 1;
        if (i < 0) i = 0;
        if (i >= c->nhist) { i = c->nhist; if (c->hpos == i) return; c->hpos = i; con_lset(c, "", 0); return; }
        c->hpos = i;
        con_lset(c, c->hist[i], -1);
        return;
    case VK_F1: case VK_F3:
        if (c->nhist) {
            const char *p = c->hist[c->nhist - 1];
            int n = lstrlenA(p);
            if (e->wVirtualKeyCode == VK_F1) { if (c->lpos < n) { if (c->lpos == c->nline) c->nline++; c->line[c->lpos] = p[c->lpos]; c->lpos++; } }
            else if (n > c->nline) { memcpy(c->line + c->nline, p + c->nline, n - c->nline); c->nline = n; c->lpos = n; }
            con_ldraw(c, 0, c->nline);
        }
        return;
    case VK_F7:
        if (alt) { while (c->nhist) LocalFree(c->hist[--c->nhist]); c->hpos = 0; return; }
        con_histmenu(c);
        return;
    case VK_F8:
        for (i = (c->hpos > 0 ? c->hpos : c->nhist) - 1; i >= 0; i--)
            if (!c->lpos || (lstrlenA(c->hist[i]) >= c->lpos && !cmem(c->hist[i], c->line, c->lpos))) {
                c->hpos = i;
                con_lset(c, c->hist[i], c->lpos);
                return;
            }
        return;
    default:
        return;
    }
    con_ldraw(c, 0, c->nline);
}

/* ReadConsole / ReadFile: OEM bytes */
static DWORD con_read(CON *c, LPSTR buf, DWORD n)
{
    DWORD k = 0;
    KEY_EVENT_RECORD e;
    if (!(c->inmode & ENABLE_LINE_INPUT)) {
        while (k < n) {
            while (!c->nin) { if (k || !con_pump(c, TRUE)) return k; }
            if (!con_takekey(c, &e)) continue;
            if (e.uChar.AsciiChar) buf[k++] = e.uChar.AsciiChar;
            if (k && !c->nin) break;
        }
        return k;
    }
    if (!c->linedone && !c->lineact) {
        c->lineact = 1;
        c->nline = c->lpos = 0;
        c->lsx = c->cx; c->lsy = c->cy;
        c->hpos = c->nhist;
        con_newcaret(c);
    }
    while (!c->linedone) {
        while (!c->nin) if (!con_pump(c, TRUE)) { c->linedone = 1; c->lineact = 0; break; }
        if (c->linedone) break;
        if (con_takekey(c, &e)) con_lkey(c, &e);
    }
    while (k < n && c->lineout < c->nline) buf[k++] = c->line[c->lineout++];
    if (c->lineout >= c->nline) { c->nline = c->lineout = c->linedone = 0; }
    return k;
}

/* ------------------------------------------------------------------ W32SX's entries */

/* GetStdHandle (from W32SX, when Win32s has no handle): pseudo-handles for a
   console program, nothing for a Windows one */
HANDLE UAPI H_ConStd(DWORD n)
{
    /* the subsystem in the program's file header. Not cached: Win32s reuses
       process IDs. The loader keeps the file open in compatibility mode, so a
       sharing open of it (CreateFile) fails; a compatibility-mode one from the
       same task does not. */
    char f[MAX_PATH];
    BYTE h[0x200];
    int con = 0, got = 0;
    DWORD o;
    HFILE fh;
    if (GetModuleFileNameA(NULL, f, sizeof f) && (fh = _lopen(f, OF_READ | OF_SHARE_COMPAT)) != HFILE_ERROR) {
        got = (int)_lread(fh, h, sizeof h);
        _lclose(fh);
        if (got >= 0x40) {
            o = *(DWORD *)(h + 0x3C);
            if (o + 0x5E <= (DWORD)got && h[o] == 'P' && h[o + 1] == 'E') con = *(WORD *)(h + o + 0x5C) == IMAGE_SUBSYSTEM_WINDOWS_CUI;
        }
    }
       if (!con) return INVALID_HANDLE_VALUE;
    return n == STD_INPUT_HANDLE ? CH_IN : n == STD_OUTPUT_HANDLE ? CH_OUT : CH_ERR;
}

BOOL UAPI H_ConWrite(HANDLE h, LPCVOID b, DWORD n, LPDWORD w)
{
    CON *c = con_get();
    (void)h;
    if (w) *w = n;
    if (!c) return FALSE;
    con_hold(c);
    con_put(c, b, n);
    if (c->tw && !ATTACHED(c)) UpdateWindow(c->tw);     /* the owner draws an attached one's output */
    return TRUE;
}

BOOL UAPI H_ConRead(HANDLE h, LPVOID b, DWORD n, LPDWORD r)
{
    CON *c = con_get();
    DWORD k;
    (void)h;
    if (r) *r = 0;
    if (!c) return FALSE;
    k = con_read(c, b, n);
    if (r) *r = k;
    return TRUE;
}

/* the program is ending: keep the window until a key is pressed */
VOID UAPI H_ConExit(UINT code)
{
    CON *c = con_find();
    static const char msg[] = "\r\n[The program has ended. Press a key to close this window.]";
    KEY_EVENT_RECORD e;
    (void)code;
    if (!c || !c->hw) return;
    if (ATTACHED(c)) return;                /* the console stays its owner's */
    if (c->closed) { c->ended = 1; DestroyWindow(c->hw); return; }
    c->ended = 1;
    c->lineact = 0;
    c->inmode = 0;
    c->outmode = ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT;
    c->attr = c->s.colors;
    con_put(c, (const BYTE *)msg, sizeof msg - 1);
    c->nin = 0;
    for (;;) {
        while (c->hw && !c->nin) if (!con_pump(c, TRUE)) break;
        if (!c->hw || !c->nin) break;
        if (con_takekey(c, &e)) break;       /* a key, not a mouse event */
    }
    if (c->hw) DestroyWindow(c->hw);
}

/* ------------------------------------------------------------------ the console API */

BOOL UAPI U_AllocConsole(void) { return con_get() != NULL; }
BOOL UAPI U_FreeConsole(void)
{
    CON *c = con_find();
    if (c && c->hw) { c->ended = 1; DestroyWindow(c->hw); }
    return TRUE;
}

BOOL UAPI U_GetConsoleMode(HANDLE h, LPDWORD m)
{
    CON *c;
    if (!ISCON(h) || !(c = con_get())) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    *m = h == CH_IN ? c->inmode : c->outmode;
    return TRUE;
}

BOOL UAPI U_SetConsoleMode(HANDLE h, DWORD m)
{
    CON *c;
    if (!ISCON(h) || !(c = con_get())) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (h == CH_IN) c->inmode = m; else c->outmode = m;
    return TRUE;
}

BOOL UAPI U_WriteConsoleA(HANDLE h, CONST VOID *b, DWORD n, LPDWORD w, LPVOID r)
{
    (void)r;
    return H_ConWrite(h, b, n, w);
}

BOOL UAPI U_WriteConsoleW(HANDLE h, CONST VOID *b, DWORD n, LPDWORD w, LPVOID r)
{
    char *a = ualloc(2 * n + 1);
    int k;
    BOOL ok;
    (void)r;
    if (!a) return FALSE;
    k = n ? WideCharToMultiByte(CP_OEMCP, 0, b, n, a, 2 * n, NULL, NULL) : 0;
    ok = H_ConWrite(h, a, k, NULL);
    LocalFree(a);
    if (w) *w = n;
    return ok;
}

BOOL UAPI U_ReadConsoleA(HANDLE h, LPVOID b, DWORD n, LPDWORD r, LPVOID x)
{
    (void)x;
    return H_ConRead(h, b, n, r);
}

BOOL UAPI U_ReadConsoleW(HANDLE h, LPVOID b, DWORD n, LPDWORD r, LPVOID x)
{
    char a[512];
    DWORD k = 0;
    (void)x;
    if (n > sizeof a) n = sizeof a;
    if (!H_ConRead(h, a, n, &k)) return FALSE;
    k = k ? MultiByteToWideChar(CP_OEMCP, 0, a, k, b, n) : 0;
    if (r) *r = k;
    return TRUE;
}

static int con_maxrows(CON *c)
{
    int h = GetSystemMetrics(SM_CYSCREEN) - GetSystemMetrics(SM_CYCAPTION) - 2 * GetSystemMetrics(SM_CYFRAME)
            - GetSystemMetrics(SM_CYHSCROLL) - (c->s.toolbar ? TBH : 0);
    return imax(2, imin(CROWS, h / c->fh));
}

BOOL UAPI U_GetConsoleScreenBufferInfo(HANDLE h, PCONSOLE_SCREEN_BUFFER_INFO i)
{
    CON *c = con_get();
    (void)h;
    if (!c) return FALSE;
    i->dwSize.X = CCOLS; i->dwSize.Y = CROWS;
    i->dwCursorPosition.X = (SHORT)c->cx; i->dwCursorPosition.Y = (SHORT)c->cy;
    i->wAttributes = c->attr;
    i->srWindow.Left = (SHORT)c->left; i->srWindow.Right = (SHORT)(c->left + c->vcols - 1);
    i->srWindow.Top = (SHORT)c->top; i->srWindow.Bottom = (SHORT)(c->top + c->vrows - 1);
    i->dwMaximumWindowSize.X = CCOLS; i->dwMaximumWindowSize.Y = (SHORT)con_maxrows(c);
    return TRUE;
}

BOOL UAPI U_SetConsoleCursorPosition(HANDLE h, COORD p)
{
    CON *c = con_get();
    (void)h;
    if (!c || p.X < 0 || p.Y < 0 || p.X >= CCOLS || p.Y >= CROWS) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    c->cx = p.X; c->cy = p.Y;
    con_follow(c);
    return TRUE;
}

BOOL UAPI U_SetConsoleTextAttribute(HANDLE h, WORD a) { CON *c = con_get(); (void)h; if (!c) return FALSE; c->attr = a & 0xFF; return TRUE; }

static BOOL con_fill(int which, WORD v, DWORD n, COORD p, LPDWORD done)
{
    CON *c = con_get();
    DWORD i = 0;
    int x = p.X, y = p.Y;
    if (!c) return FALSE;
    for (; i < n && y < CROWS; i++) {
        if (which) c->at[y][x] = (BYTE)v; else c->ch[y][x] = (BYTE)v;
        if (++x >= CCOLS) { x = 0; y++; }
    }
    if (done) *done = i;
    con_inval(c);
    return TRUE;
}
BOOL UAPI U_FillConsoleOutputCharacterA(HANDLE h, CHAR ch, DWORD n, COORD p, LPDWORD d) { (void)h; return con_fill(0, (BYTE)ch, n, p, d); }
BOOL UAPI U_FillConsoleOutputCharacterW(HANDLE h, WCHAR ch, DWORD n, COORD p, LPDWORD d)
{
    char a = '?';
    (void)h;
    WideCharToMultiByte(CP_OEMCP, 0, &ch, 1, &a, 1, NULL, NULL);
    return con_fill(0, (BYTE)a, n, p, d);
}
BOOL UAPI U_FillConsoleOutputAttribute(HANDLE h, WORD a, DWORD n, COORD p, LPDWORD d) { (void)h; return con_fill(1, a, n, p, d); }

static BOOL con_writecells(int which, CONST void *src, int wide, DWORD n, COORD p, LPDWORD done)
{
    CON *c = con_get();
    DWORD i = 0;
    int x = p.X, y = p.Y;
    if (!c) return FALSE;
    for (; i < n && y < CROWS; i++) {
        if (which) c->at[y][x] = (BYTE)((const WORD *)src)[i];
        else if (wide) { char a = '?'; WideCharToMultiByte(CP_OEMCP, 0, (LPCWSTR)src + i, 1, &a, 1, NULL, NULL); c->ch[y][x] = a; }
        else c->ch[y][x] = ((const BYTE *)src)[i];
        if (++x >= CCOLS) { x = 0; y++; }
    }
    if (done) *done = i;
    con_inval(c);
    return TRUE;
}
BOOL UAPI U_WriteConsoleOutputCharacterA(HANDLE h, LPCSTR s, DWORD n, COORD p, LPDWORD d) { (void)h; return con_writecells(0, s, 0, n, p, d); }
BOOL UAPI U_WriteConsoleOutputCharacterW(HANDLE h, LPCWSTR s, DWORD n, COORD p, LPDWORD d) { (void)h; return con_writecells(0, s, 1, n, p, d); }
BOOL UAPI U_WriteConsoleOutputAttribute(HANDLE h, CONST WORD *a, DWORD n, COORD p, LPDWORD d) { (void)h; return con_writecells(1, a, 0, n, p, d); }

static BOOL con_readcells(int which, void *dst, DWORD n, COORD p, LPDWORD done)
{
    CON *c = con_get();
    DWORD i = 0;
    int x = p.X, y = p.Y;
    if (!c) return FALSE;
    for (; i < n && y < CROWS; i++) {
        if (which) ((WORD *)dst)[i] = c->at[y][x]; else ((BYTE *)dst)[i] = c->ch[y][x];
        if (++x >= CCOLS) { x = 0; y++; }
    }
    if (done) *done = i;
    return TRUE;
}
BOOL UAPI U_ReadConsoleOutputCharacterA(HANDLE h, LPSTR s, DWORD n, COORD p, LPDWORD d) { (void)h; return con_readcells(0, s, n, p, d); }
BOOL UAPI U_ReadConsoleOutputAttribute(HANDLE h, LPWORD a, DWORD n, COORD p, LPDWORD d) { (void)h; return con_readcells(1, a, n, p, d); }

/* rectangles of CHAR_INFO */
static BOOL con_rect(int write, int wide, PCHAR_INFO buf, COORD size, COORD at, PSMALL_RECT r)
{
    CON *c = con_get();
    int x, y;
    if (!c) return FALSE;
    if (r->Left < 0) r->Left = 0;
    if (r->Top < 0) r->Top = 0;
    if (r->Right >= CCOLS) r->Right = CCOLS - 1;
    if (r->Bottom >= CROWS) r->Bottom = CROWS - 1;
    for (y = r->Top; y <= r->Bottom; y++)
        for (x = r->Left; x <= r->Right; x++) {
            int bx = at.X + x - r->Left, by = at.Y + y - r->Top;
            CHAR_INFO *ci;
            if (bx >= size.X || by >= size.Y) continue;
            ci = &buf[by * size.X + bx];
            if (write) {
                if (wide) { char a = '?'; WideCharToMultiByte(CP_OEMCP, 0, &ci->Char.UnicodeChar, 1, &a, 1, NULL, NULL); c->ch[y][x] = a; }
                else c->ch[y][x] = ci->Char.AsciiChar;
                c->at[y][x] = (BYTE)ci->Attributes;
            } else {
                if (wide) { WCHAR w = 0; MultiByteToWideChar(CP_OEMCP, 0, (LPCSTR)&c->ch[y][x], 1, &w, 1); ci->Char.UnicodeChar = w; }
                else ci->Char.AsciiChar = c->ch[y][x];
                ci->Attributes = c->at[y][x];
            }
        }
    if (write) con_inval(c);
    return TRUE;
}
BOOL UAPI U_WriteConsoleOutputA(HANDLE h, CONST CHAR_INFO *b, COORD s, COORD a, PSMALL_RECT r) { (void)h; return con_rect(1, 0, (PCHAR_INFO)b, s, a, r); }
BOOL UAPI U_WriteConsoleOutputW(HANDLE h, CONST CHAR_INFO *b, COORD s, COORD a, PSMALL_RECT r) { (void)h; return con_rect(1, 1, (PCHAR_INFO)b, s, a, r); }
BOOL UAPI U_ReadConsoleOutputA(HANDLE h, PCHAR_INFO b, COORD s, COORD a, PSMALL_RECT r) { (void)h; return con_rect(0, 0, b, s, a, r); }
BOOL UAPI U_ReadConsoleOutputW(HANDLE h, PCHAR_INFO b, COORD s, COORD a, PSMALL_RECT r) { (void)h; return con_rect(0, 1, b, s, a, r); }

static BOOL con_scroll(CONST SMALL_RECT *sr, CONST SMALL_RECT *clip, COORD to, CHAR_INFO fill)
{
    CON *c = con_get();
    SMALL_RECT s = *sr, cl;
    static BYTE tch[CROWS][CCOLS], tat[CROWS][CCOLS];
    int x, y;
    if (!c) return FALSE;
    if (clip) cl = *clip; else { cl.Left = 0; cl.Top = 0; cl.Right = CCOLS - 1; cl.Bottom = CROWS - 1; }
    if (s.Left < 0) s.Left = 0;
    if (s.Top < 0) s.Top = 0;
    if (s.Right >= CCOLS) s.Right = CCOLS - 1;
    if (s.Bottom >= CROWS) s.Bottom = CROWS - 1;
    memcpy(tch, c->ch, sizeof tch);
    memcpy(tat, c->at, sizeof tat);
    /* the source is filled, then the copy is written at the destination */
    for (y = s.Top; y <= s.Bottom; y++)
        for (x = s.Left; x <= s.Right; x++)
            if (x >= cl.Left && x <= cl.Right && y >= cl.Top && y <= cl.Bottom) {
                c->ch[y][x] = fill.Char.AsciiChar;
                c->at[y][x] = (BYTE)fill.Attributes;
            }
    for (y = s.Top; y <= s.Bottom; y++)
        for (x = s.Left; x <= s.Right; x++) {
            int dx = to.X + x - s.Left, dy = to.Y + y - s.Top;
            if (dx < 0 || dy < 0 || dx >= CCOLS || dy >= CROWS) continue;
            if (dx < cl.Left || dx > cl.Right || dy < cl.Top || dy > cl.Bottom) continue;
            c->ch[dy][dx] = tch[y][x];
            c->at[dy][dx] = tat[y][x];
        }
    con_inval(c);
    return TRUE;
}
BOOL UAPI U_ScrollConsoleScreenBufferA(HANDLE h, CONST SMALL_RECT *s, CONST SMALL_RECT *cl, COORD to, CONST CHAR_INFO *f)
{
    (void)h;
    return con_scroll(s, cl, to, *f);
}
BOOL UAPI U_ScrollConsoleScreenBufferW(HANDLE h, CONST SMALL_RECT *s, CONST SMALL_RECT *cl, COORD to, CONST CHAR_INFO *f)
{
    CHAR_INFO a = *f;
    char o = ' ';
    (void)h;
    WideCharToMultiByte(CP_OEMCP, 0, &f->Char.UnicodeChar, 1, &o, 1, NULL, NULL);
    a.Char.AsciiChar = o;
    return con_scroll(s, cl, to, a);
}

BOOL UAPI U_SetConsoleTitleA(LPCSTR t)
{
    CON *c = con_get();
    if (c) { lstrcpynA(c->title, t, sizeof c->title); con_title(c); }
    return TRUE;
}
BOOL UAPI U_SetConsoleTitleW(LPCWSTR t) { LPSTR a = wa(t); BOOL r = U_SetConsoleTitleA(a ? a : ""); ufree(a); return r; }
DWORD UAPI U_GetConsoleTitleA(LPSTR t, DWORD n) { CON *c = con_get(); if (!c || !n) return 0; lstrcpynA(t, c->title, n); return lstrlenA(t); }
DWORD UAPI U_GetConsoleTitleW(LPWSTR t, DWORD n)
{
    char a[256];
    if (!U_GetConsoleTitleA(a, sizeof a)) return 0;
    return a2wb(a, -1, t, n);
}

BOOL UAPI U_SetConsoleCtrlHandler(PHANDLER_ROUTINE r, BOOL add)
{
    CON *c = con_get();
    int i;
    if (!c) return FALSE;
    /* a program sharing its parent's console (FIND under CMD.EXE) leaves the
       parent's Ctrl+C setting alone, and its handlers go when it ends
       (con_freeproc): they are its code */
    if (!r) { if (!ATTACHED(c)) c->ignorec = add; return TRUE; }
    if (add) {
        if (c->nhandler < 8) { c->hpid[c->nhandler] = GetCurrentProcessId(); c->handler[c->nhandler++] = r; }
        return TRUE;
    }
    for (i = 0; i < c->nhandler; i++)
        if (c->handler[i] == r) {
            c->nhandler--;
            c->handler[i] = c->handler[c->nhandler];
            c->hpid[i] = c->hpid[c->nhandler];
            return TRUE;
        }
    return FALSE;
}

BOOL UAPI U_GenerateConsoleCtrlEvent(DWORD ev, DWORD g)
{
    CON *c = con_get();
    (void)g;
    if (c) con_ctrl(c, ev);
    return TRUE;
}

BOOL UAPI U_GetNumberOfConsoleInputEvents(HANDLE h, LPDWORD n)
{
    CON *c = con_get();
    (void)h;
    if (!c) return FALSE;
    con_pump(c, FALSE);
    *n = c->nin;
    return TRUE;
}

static BOOL con_input(PINPUT_RECORD b, DWORD n, LPDWORD got, BOOL wide, BOOL peek)
{
    CON *c = con_get();
    DWORD i;
    if (!c) return FALSE;
    if (peek) con_pump(c, FALSE);
    else while (!c->nin) if (!con_pump(c, TRUE)) { *got = 0; return TRUE; }
    for (i = 0; i < n && (int)i < c->nin; i++) {
        b[i] = c->in[i];
        if (wide && b[i].EventType == KEY_EVENT) {
            WCHAR w = 0;
            char a = c->in[i].Event.KeyEvent.uChar.AsciiChar;
            if (a) MultiByteToWideChar(CP_OEMCP, 0, &a, 1, &w, 1);
            b[i].Event.KeyEvent.uChar.UnicodeChar = w;
        }
    }
    *got = i;
    if (!peek) { c->nin -= i; memmove(c->in, c->in + i, c->nin * sizeof c->in[0]); }
    return TRUE;
}
BOOL UAPI U_ReadConsoleInputA(HANDLE h, PINPUT_RECORD b, DWORD n, LPDWORD g) { (void)h; return con_input(b, n, g, FALSE, FALSE); }
BOOL UAPI U_ReadConsoleInputW(HANDLE h, PINPUT_RECORD b, DWORD n, LPDWORD g) { (void)h; return con_input(b, n, g, TRUE, FALSE); }
BOOL UAPI U_PeekConsoleInputA(HANDLE h, PINPUT_RECORD b, DWORD n, LPDWORD g) { (void)h; return con_input(b, n, g, FALSE, TRUE); }
BOOL UAPI U_PeekConsoleInputW(HANDLE h, PINPUT_RECORD b, DWORD n, LPDWORD g) { (void)h; return con_input(b, n, g, TRUE, TRUE); }
BOOL UAPI U_FlushConsoleInputBuffer(HANDLE h) { CON *c = con_get(); (void)h; if (c) { con_pump(c, FALSE); c->nin = 0; } return TRUE; }

UINT UAPI U_GetConsoleCP(void) { return GetOEMCP(); }
UINT UAPI U_GetConsoleOutputCP(void) { return GetOEMCP(); }
BOOL UAPI U_SetConsoleCP(UINT cp) { (void)cp; return TRUE; }
BOOL UAPI U_SetConsoleOutputCP(UINT cp) { (void)cp; return TRUE; }

BOOL UAPI U_GetConsoleCursorInfo(HANDLE h, PCONSOLE_CURSOR_INFO i)
{
    CON *c = con_get();
    (void)h;
    if (!c) return FALSE;
    i->dwSize = c->cursize;
    i->bVisible = c->cursorvis;
    return TRUE;
}
BOOL UAPI U_SetConsoleCursorInfo(HANDLE h, CONST CONSOLE_CURSOR_INFO *i)
{
    CON *c = con_get();
    (void)h;
    if (!c) return FALSE;
    c->cursize = imax(1, imin(100, (int)i->dwSize));
    c->cursorvis = i->bVisible;
    con_newcaret(c);
    if (c->tw && GetFocus() == c->tw && !c->cursorvis && !c->mode) HideCaret(c->tw);
    return TRUE;
}

COORD UAPI U_GetLargestConsoleWindowSize(HANDLE h) { COORD r; CON *c = con_get(); (void)h; r.X = CCOLS; r.Y = (SHORT)(c ? con_maxrows(c) : 25); return r; }
BOOL UAPI U_SetConsoleScreenBufferSize(HANDLE h, COORD s) { (void)h; return s.X == CCOLS && s.Y <= CROWS; }
BOOL UAPI U_SetConsoleWindowInfo(HANDLE h, BOOL abs, CONST SMALL_RECT *r)
{
    CON *c = con_get();
    int t, l, b, rt;
    (void)h;
    if (!c) return FALSE;
    t = abs ? r->Top : c->top + r->Top;
    l = abs ? r->Left : c->left + r->Left;
    b = abs ? r->Bottom : c->top + c->vrows - 1 + r->Bottom;
    rt = abs ? r->Right : c->left + c->vcols - 1 + r->Right;
    if (t < 0 || l < 0 || b >= CROWS || rt >= CCOLS || b < t || rt < l) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (b - t + 1 != c->vrows || rt - l + 1 != c->vcols) {
        c->s.rows = imax(2, imin(con_maxrows(c), b - t + 1));
        c->s.cols = imax(10, rt - l + 1);
        con_layout(c);
    }
    con_settop(c, t, l);
    return TRUE;
}
HANDLE UAPI U_CreateConsoleScreenBuffer(DWORD a, DWORD s, CONST SECURITY_ATTRIBUTES *sa, DWORD f, LPVOID d)
{
    (void)a; (void)s; (void)sa; (void)f; (void)d;
    return con_get() ? CH_OUT : INVALID_HANDLE_VALUE;
}
BOOL UAPI U_SetConsoleActiveScreenBuffer(HANDLE h) { (void)h; return TRUE; }
BOOL UAPI U_GetNumberOfConsoleMouseButtons(LPDWORD n) { *n = 2; return TRUE; }
