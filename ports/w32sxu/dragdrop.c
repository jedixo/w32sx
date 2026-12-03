/* OLE drag and drop for one process (NewShell's Explorer: its folder windows,
   the desktop and the taskbar).

   Win32s's OLE32 passes DoDragDrop to 16-bit OLE 2, and a file dragged from
   an Explorer window and dropped on a folder was not moved: nothing happened.
   W32SX's GetProcAddress hands out these instead when a program asks OLE32
   for RegisterDragDrop, RevokeDragDrop or DoDragDrop (NewShell's SHELL32 loads
   OLE32 when it needs it); OLE32's other functions (the clipboard, OleInitialize
   ...) are Win32s's.

   RegisterDragDrop keeps the window and its IDropTarget (AddRef'd); Revoke
   lets it go. DoDragDrop works as OLE's: a hidden window of the calling thread
   has the mouse; at every mouse or key change the window under the pointer,
   or the nearest parent that has a drop target of this process, gets
   DragEnter / DragOver / DragLeave; the drop source says when to drop or
   cancel (QueryContinueDrag: the button let go, Esc) and picks the pointer
   (GiveFeedback; for the default ones, Windows 95's arrow with a box, a box
   and a plus, a box and an arrow, or the no-entry sign, made here: Windows
   3.1 has none of them). Drop goes to the target under the pointer. Targets
   in other processes are not reached (Win32s keeps every process in one
   address space, but their code runs in their own). */

typedef struct DT DT;
typedef struct {
    HRESULT (WINAPI *QueryInterface)(DT *, const void *, void **);
    ULONG (WINAPI *AddRef)(DT *);
    ULONG (WINAPI *Release)(DT *);
    HRESULT (WINAPI *DragEnter)(DT *, void *, DWORD, LONG, LONG, DWORD *);
    HRESULT (WINAPI *DragOver)(DT *, DWORD, LONG, LONG, DWORD *);
    HRESULT (WINAPI *DragLeave)(DT *);
    HRESULT (WINAPI *Drop)(DT *, void *, DWORD, LONG, LONG, DWORD *);
} DTV;
struct DT { DTV *v; };
typedef struct DS DS;
typedef struct {
    HRESULT (WINAPI *QueryInterface)(DS *, const void *, void **);
    ULONG (WINAPI *AddRef)(DS *);
    ULONG (WINAPI *Release)(DS *);
    HRESULT (WINAPI *QueryContinueDrag)(DS *, BOOL, DWORD);
    HRESULT (WINAPI *GiveFeedback)(DS *, DWORD);
} DSV;
struct DS { DSV *v; };

#define DRAGDROP_S_DROP_ 0x00040100L
#define DRAGDROP_S_CANCEL_ 0x00040101L
#define DRAGDROP_S_USEDEFAULTCURSORS_ 0x00040102L
#define DRAGDROP_E_NOTREGISTERED_ 0x80040100L
#define DRAGDROP_E_ALREADYREGISTERED_ 0x80040101L
#define DRAGDROP_E_INVALIDHWND_ 0x80040102L
#define MK_ALT_ 0x20
#define DD_NONE 0
#define DD_COPY 1
#define DD_MOVE 2
#define DD_LINK 4
#define DD_SCROLL 0x80000000u

#define NDT 64
static struct { HWND h; DT *t; DWORD pid; } dts[NDT];

static DWORD dd_pid(void)
{
    DWORD *t = NULL;
    _asm {
        mov eax, fs:[18h]
        mov t, eax
    }
    return t[8];
}

HRESULT UAPI H_RegisterDragDrop(HWND h, DT *t)
{
    int i, f = -1;
    if (!h || !IsWindow(h)) return DRAGDROP_E_INVALIDHWND_;
    if (!t) return E_INVALIDARG;
    for (i = 0; i < NDT; i++) {
        if (dts[i].h == h && IsWindow(h)) return DRAGDROP_E_ALREADYREGISTERED_;
        if (f < 0 && (!dts[i].h || !IsWindow(dts[i].h))) f = i;
    }
    if (f < 0) return E_OUTOFMEMORY;
    t->v->AddRef(t);
    dts[f].h = h; dts[f].t = t; dts[f].pid = dd_pid();
    return S_OK;
}

HRESULT UAPI H_RevokeDragDrop(HWND h)
{
    int i;
    for (i = 0; i < NDT; i++)
        if (dts[i].h == h) {
            DT *t = dts[i].t;
            dts[i].h = NULL; dts[i].t = NULL;
            if (t && dts[i].pid == dd_pid()) t->v->Release(t);
            return S_OK;
        }
    return DRAGDROP_E_NOTREGISTERED_;
}

/* the drop target at window w or its nearest parent (this process's) */
static DT *dd_target(HWND w, HWND *at)
{
    DWORD pid = dd_pid();
    int i, k;
    for (k = 0; w && k < 32; k++, w = GetParent(w))
        for (i = 0; i < NDT; i++)
            if (dts[i].h == w && dts[i].pid == pid) { *at = w; return dts[i].t; }
    *at = NULL;
    return NULL;
}

/* ------------------------------------------------------------ pointers */
/* 32 x 32: 'X' black, '.' white, else see-through; the arrow and a mark */
static const char *const dd_arrow[19] = {
    "X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X.......X", "X........X",
    "X.....XXXXX", "X..X..X", "X.X X..X", "XX  X..X", "X    X..X", "     X..X", "      X..X", "      X..X", "       XX"
};
static const char *const dd_box[9] = {                  /* move: a box */
    "X X X X X X", " .........X", "X.........", " .........X", "X.........", " .........X", "X.........",
    " .........X", "X X X X X X"
};
static const char *const dd_plus[9] = {                 /* copy: a box with a plus */
    "XXXXXXXXXXX", "X.........X", "X...XXX...X", "X...X.X...X", "X.XXX.XXX.X", "X.........X", "X.XXX.XXX.X",
    "X...X.X...X", "X...XXX...X"
};
static const char *const dd_link[9] = {                 /* link: a box with a bent arrow */
    "XXXXXXXXXXX", "X.........X", "X....XXXX.X", "X.....XXX.X", "X....X.XX.X", "X...X...X.X", "X..X.....X",
    "X..X.....X", "XXXXXXXXXXX"
};
static const char *const dd_no[19] = {                  /* none: no entry */
    "      XXXXXXX", "    XX.......XX", "   X...XXXXX...X", "  X..XX     X...X", " X..X      X....X",
    " X.X      X..X..X", "X..X     X..X X..X", "X.X     X..X  X.X", "X.X    X..X   X.X", "X.X   X..X    X.X",
    "X.X  X..X     X.X", "X..XX..X     X..X", " X....X      X.X", " X...X      X..X", "  X...XXXXXX..X",
    "   X..........X", "    XX......XX", "      XXXXXXX", ""
};
static HCURSOR dd_cur[4];                               /* none, copy, move, link */

static void dd_put(BYTE *andm, BYTE *xorm, const char *const *art, int rows, int x0, int y0)
{
    int x, y;
    for (y = 0; y < rows; y++)
        for (x = 0; art[y][x]; x++) {
            int px = x0 + x, py = y0 + y, bit;
            char c = art[y][x];
            if (px >= 32 || py >= 32 || (c != 'X' && c != '.')) continue;
            bit = 0x80 >> (px & 7);
            andm[py * 4 + px / 8] &= (BYTE)~bit;
            if (c == '.') xorm[py * 4 + px / 8] |= (BYTE)bit; else xorm[py * 4 + px / 8] &= (BYTE)~bit;
        }
}
static HCURSOR dd_cursor(DWORD eff)
{
    int k = (eff & DD_MOVE) ? 2 : (eff & DD_COPY) ? 1 : (eff & DD_LINK) ? 3 : 0;
    if (!dd_cur[k]) {
        BYTE andm[128], xorm[128];
        int i;
        for (i = 0; i < 128; i++) { andm[i] = 0xFF; xorm[i] = 0; }
        if (k == 0) dd_put(andm, xorm, dd_no, 19, 0, 0);
        else {
            dd_put(andm, xorm, dd_arrow, 19, 0, 0);
            dd_put(andm, xorm, k == 2 ? dd_box : k == 1 ? dd_plus : dd_link, 9, 9, 20);
        }
        dd_cur[k] = CreateCursor(GetModuleHandleA("W32SXU.DLL"), k == 0 ? 9 : 0, k == 0 ? 9 : 0, 32, 32, andm, xorm);
    }
    return dd_cur[k];
}

/* ------------------------------------------------------------ DoDragDrop */
static DWORD dd_keys(void)
{
    return (GetKeyState(VK_LBUTTON) < 0 ? MK_LBUTTON : 0) | (GetKeyState(VK_RBUTTON) < 0 ? MK_RBUTTON : 0) |
           (GetKeyState(VK_MBUTTON) < 0 ? MK_MBUTTON : 0) | (GetKeyState(VK_SHIFT) < 0 ? MK_SHIFT : 0) |
           (GetKeyState(VK_CONTROL) < 0 ? MK_CONTROL : 0) | (GetKeyState(VK_MENU) < 0 ? MK_ALT_ : 0);
}
static LRESULT CALLBACK dd_wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_SETCURSOR) return TRUE;                 /* the drag sets it */
    return DefWindowProcA(h, m, w, l);
}

HRESULT UAPI H_DoDragDrop(void *pdo, DS *ds, DWORD ok, DWORD *peff)
{
    static BOOL reg;
    WNDCLASSA wc;
    HWND trk, curw = NULL;
    DT *cur = NULL;
    POINT pt, last;
    DWORD ks, lastks = (DWORD)-1, eff = DD_NONE;
    BOOL esc = FALSE;
    HRESULT r;
    MSG m;
    if (!pdo || !ds || !peff) return E_INVALIDARG;
    *peff = DD_NONE;
    if (!reg) {
        memset(&wc, 0, sizeof wc);
        wc.lpfnWndProc = dd_wndproc;
        wc.hInstance = GetModuleHandleA("W32SXU.DLL");
        wc.lpszClassName = "W32SXDragTracker";
        reg = RegisterClassA(&wc) != 0;
    }
    trk = CreateWindowExA(0, "W32SXDragTracker", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, GetModuleHandleA("W32SXU.DLL"), NULL);
    if (!trk) return E_OUTOFMEMORY;
    SetCapture(trk);
    last.x = last.y = -32768;
    for (;;) {
        ks = dd_keys();
        r = ds->v->QueryContinueDrag(ds, esc, ks);
        if (r != S_OK) break;
        GetCursorPos(&pt);
        if (pt.x != last.x || pt.y != last.y || ks != lastks) {
            HWND at;
            DT *t = dd_target(WindowFromPoint(pt), &at);
            last = pt; lastks = ks;
            if (t != cur || at != curw) {
                if (cur) cur->v->DragLeave(cur);
                cur = t; curw = at;
                eff = ok;
                if (cur && cur->v->DragEnter(cur, pdo, ks, pt.x, pt.y, &eff) != S_OK) eff = DD_NONE;
            } else if (cur) {
                eff = ok;
                if (cur->v->DragOver(cur, ks, pt.x, pt.y, &eff) != S_OK) eff = DD_NONE;
            }
            if (!cur) eff = DD_NONE;
            eff &= ok | DD_SCROLL;
            if (ds->v->GiveFeedback(ds, eff & ~DD_SCROLL) == DRAGDROP_S_USEDEFAULTCURSORS_)
                SetCursor(dd_cursor(eff & ~DD_SCROLL));
        }
        if (GetCapture() != trk) SetCapture(trk);
        if (!GetMessageA(&m, NULL, 0, 0)) {             /* WM_QUIT: given back, the drag ends */
            PostQuitMessage((int)m.wParam);
            r = DRAGDROP_S_CANCEL_;
            break;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) esc = TRUE;
        if ((m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST) || (m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST))
            continue;                                   /* the drag's: the keys and buttons are read above */
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    ReleaseCapture();
    DestroyWindow(trk);
    eff &= ~DD_SCROLL;
    if (r == DRAGDROP_S_DROP_ && cur && eff != DD_NONE) {
        DWORD e = eff;
        GetCursorPos(&pt);
        if (cur->v->Drop(cur, pdo, ks, pt.x, pt.y, &e) != S_OK) e = DD_NONE;
        *peff = e;
        return e != DD_NONE ? DRAGDROP_S_DROP_ : DRAGDROP_S_CANCEL_;
    }
    if (cur) cur->v->DragLeave(cur);
    return r == DRAGDROP_S_DROP_ ? DRAGDROP_S_CANCEL_ : (SUCCEEDED(r) ? DRAGDROP_S_CANCEL_ : r);
}
