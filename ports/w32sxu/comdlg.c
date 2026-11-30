/* W32SXU: COMDLG32 wide-character functions (included by w32sxu.c).

   Win32s's COMDLG32.DLL stubs all of its W functions; comdlg.py points them
   here the same way build.py does for W32SCOMB.DLL. Each one converts the
   structure, calls the ANSI dialog and converts the results back. Hook
   procedures get the ANSI messages through the usual procedure thunks. */
#include <commdlg.h>
#include <cderr.h>

/* a list of zero-terminated strings ending in an empty one */
static LPSTR walist(LPCWSTR w)
{
    LPCWSTR p = w;
    DWORD n;
    LPSTR a;
    if (!w) return NULL;
    while (*p) p += wlen(p) + 1;
    n = (DWORD)(p - w) + 1;
    a = ualloc(2 * n + 2);
    if (a) { WideCharToMultiByte(CP_ACP, 0, w, n, a, 2 * n, NULL, NULL); a[2 * n] = a[2 * n + 1] = 0; }
    return a;
}
static void awlist(LPCSTR a, LPWSTR w, DWORD cch)
{
    LPCSTR p = a;
    DWORD n;
    if (!w || !cch) return;
    while (*p) p += lstrlenA(p) + 1;
    n = (DWORD)(p - a) + 1;
    if (!MultiByteToWideChar(CP_ACP, 0, a, n, w, cch)) { w[0] = 0; if (cch > 1) w[1] = 0; }
}

/* ------------------------------------------------------------------ open / save */

static BOOL ofn(int save, LPOPENFILENAMEW w)
{
    OPENFILENAMEA a;
    BOOL r;
    LPSTR file, title = NULL, cust = NULL;
    DWORD nf = w->nMaxFile ? w->nMaxFile : 1;
    memset(&a, 0, sizeof a);
    a.lStructSize = sizeof a;
    a.hwndOwner = w->hwndOwner;
    a.hInstance = w->hInstance;
    a.lpstrFilter = walist(w->lpstrFilter);
    if (w->lpstrCustomFilter && w->nMaxCustFilter) {
        cust = ualloc(2 * w->nMaxCustFilter + 2);
        if (cust) { cust[0] = cust[1] = 0; w2ab(w->lpstrCustomFilter, -1, cust, 2 * w->nMaxCustFilter); }
        a.lpstrCustomFilter = cust;
        a.nMaxCustFilter = 2 * w->nMaxCustFilter;
    }
    a.nFilterIndex = w->nFilterIndex;
    file = ualloc(2 * nf + 2);
    if (!file) return FALSE;
    file[0] = 0;
    if (w->lpstrFile) w2ab(w->lpstrFile, -1, file, 2 * nf);
    a.lpstrFile = file;
    a.nMaxFile = 2 * nf;
    if (w->lpstrFileTitle && w->nMaxFileTitle) {
        title = ualloc(2 * w->nMaxFileTitle + 2);
        if (title) title[0] = 0;
        a.lpstrFileTitle = title;
        a.nMaxFileTitle = 2 * w->nMaxFileTitle;
    }
    a.lpstrInitialDir = wa(w->lpstrInitialDir);
    a.lpstrTitle = wa(w->lpstrTitle);
    a.Flags = w->Flags;
    a.lpstrDefExt = wa(w->lpstrDefExt);
    a.lCustData = w->lCustData;
    /* optional fields are only valid with their flag (programs leave garbage) */
    a.lpfnHook = (w->Flags & OFN_ENABLEHOOK) ? (LPOFNHOOKPROC)proc_a((WNDPROC)w->lpfnHook) : NULL;
    a.lpTemplateName = (w->Flags & OFN_ENABLETEMPLATE) ? wa(w->lpTemplateName) : NULL;
    r = save ? GetSaveFileNameA(&a) : GetOpenFileNameA(&a);
    if (r) {
        if (w->lpstrFile) {
            if (a.Flags & OFN_ALLOWMULTISELECT) awlist(file, w->lpstrFile, nf);
            else a2wb(file, -1, w->lpstrFile, nf);
        }
        w->nFileOffset = (WORD)(a.nFileOffset ? MultiByteToWideChar(CP_ACP, 0, file, a.nFileOffset, NULL, 0) : 0);
        w->nFileExtension = (WORD)(a.nFileExtension ? MultiByteToWideChar(CP_ACP, 0, file, a.nFileExtension, NULL, 0) : 0);
        if (title) a2wb(title, -1, w->lpstrFileTitle, w->nMaxFileTitle);
        if (cust) awlist(cust, w->lpstrCustomFilter, w->nMaxCustFilter);
        w->nFilterIndex = a.nFilterIndex;
        w->Flags = a.Flags;
    }
    ufree((void *)a.lpstrFilter); ufree((void *)a.lpstrInitialDir); ufree((void *)a.lpstrTitle);
    ufree((void *)a.lpstrDefExt); ufree((void *)a.lpTemplateName);
    LocalFree(file);
    if (title) LocalFree(title);
    if (cust) LocalFree(cust);
    return r;
}
BOOL UAPI U_GetOpenFileNameW(LPOPENFILENAMEW w) { return ofn(0, w); }
BOOL UAPI U_GetSaveFileNameW(LPOPENFILENAMEW w) { return ofn(1, w); }

short UAPI U_GetFileTitleW(LPCWSTR f, LPWSTR b, WORD n)
{
    char a[MAX_PATH], t[MAX_PATH];
    short r;
    w2ab(f, -1, a, sizeof a);
    r = GetFileTitleA(a, t, sizeof t);
    if (r) return r;
    r = (short)(MultiByteToWideChar(CP_ACP, 0, t, -1, NULL, 0));
    if (!b || r > (short)n) return r;
    a2wb(t, -1, b, n);
    return 0;
}

/* ------------------------------------------------------------------ fonts, colours */

BOOL UAPI U_ChooseFontW(LPCHOOSEFONTW w)
{
    CHOOSEFONTA a;
    LOGFONTA lf;
    char style[LF_FACESIZE * 2];
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.lStructSize = sizeof a;
    if (w->lpLogFont) { lf_w2a(w->lpLogFont, &lf); a.lpLogFont = &lf; }
    /* lpszStyle, the hook and the template are only valid with their flags */
    a.lpszStyle = NULL;
    if ((w->Flags & CF_USESTYLE) && w->lpszStyle) { w2ab(w->lpszStyle, -1, style, sizeof style); a.lpszStyle = style; }
    a.lpfnHook = (w->Flags & CF_ENABLEHOOK) ? (LPCFHOOKPROC)proc_a((WNDPROC)w->lpfnHook) : NULL;
    a.lpTemplateName = (w->Flags & CF_ENABLETEMPLATE) ? wa(w->lpTemplateName) : NULL;
    r = ChooseFontA(&a);
    ufree((void *)a.lpTemplateName);
    if (r) {
        if (w->lpLogFont) lf_a2w(&lf, w->lpLogFont);
        if (a.lpszStyle) a2wb(style, -1, w->lpszStyle, LF_FACESIZE);
        w->Flags = a.Flags; w->rgbColors = a.rgbColors; w->iPointSize = a.iPointSize;
        w->nFontType = a.nFontType;
    }
    return r;
}

BOOL UAPI U_ChooseColorW(LPCHOOSECOLORW w)
{
    CHOOSECOLORA a;
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.lStructSize = sizeof a;
    a.lpfnHook = (w->Flags & CC_ENABLEHOOK) ? (LPCCHOOKPROC)proc_a((WNDPROC)w->lpfnHook) : NULL;
    a.lpTemplateName = (w->Flags & CC_ENABLETEMPLATE) ? wa(w->lpTemplateName) : NULL;
    r = ChooseColorA(&a);
    ufree((void *)a.lpTemplateName);
    if (r) { w->rgbResult = a.rgbResult; w->Flags = a.Flags; }
    return r;
}

/* ------------------------------------------------------------------ find / replace */

/* The dialogs are modeless and tell their owner through the registered
   FINDMSGSTRING message, whose lParam is the FINDREPLACE structure: to_w
   (w32sxu.c) gives the program its own wide structure, brought up to date. */
static struct { FINDREPLACEA *a; LPFINDREPLACEW w; int dead; } fr[8];

static LPARAM fr_a2w(LPARAM l)
{
    int i;
    for (i = 0; i < 8; i++) if (fr[i].a && (LPARAM)fr[i].a == l) {
        FINDREPLACEA *a = fr[i].a;
        LPFINDREPLACEW w = fr[i].w;
        w->Flags = a->Flags;
        if (w->lpstrFindWhat) a2wb(a->lpstrFindWhat, -1, w->lpstrFindWhat, w->wFindWhatLen);
        if (w->lpstrReplaceWith && a->lpstrReplaceWith) a2wb(a->lpstrReplaceWith, -1, w->lpstrReplaceWith, w->wReplaceWithLen);
        if (a->Flags & FR_DIALOGTERM) fr[i].dead = 1;   /* freed at the next FindText/ReplaceText */
        return (LPARAM)w;
    }
    return l;
}

static HWND findrep(int rep, LPFINDREPLACEW w)
{
    FINDREPLACEA *a;
    int i, nf = w->wFindWhatLen ? w->wFindWhatLen : 1, nr = rep && w->wReplaceWithLen ? w->wReplaceWithLen : 1;
    HWND r;
    for (i = 0; i < 8; i++) if (fr[i].a && fr[i].dead) { LocalFree(fr[i].a); fr[i].a = NULL; }
    for (i = 0; i < 8 && fr[i].a; i++) ;
    if (i == 8) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    if (!findmsg) findmsg = RegisterWindowMessageA(FINDMSGSTRINGA);
    /* the structure and its two buffers in one block that outlives the call */
    a = ualloc(sizeof *a + 2 * nf + 2 * nr + 4);
    if (!a) return NULL;
    memcpy(a, w, sizeof *a);
    a->lStructSize = sizeof *a;
    a->lpstrFindWhat = (LPSTR)(a + 1);
    w2ab(w->lpstrFindWhat, -1, a->lpstrFindWhat, 2 * nf);
    a->wFindWhatLen = (WORD)(2 * nf);
    if (rep) {
        a->lpstrReplaceWith = a->lpstrFindWhat + 2 * nf + 2;
        w2ab(w->lpstrReplaceWith, -1, a->lpstrReplaceWith, 2 * nr);
        a->wReplaceWithLen = (WORD)(2 * nr);
    } else {
        a->lpstrReplaceWith = NULL;
        a->wReplaceWithLen = 0;
    }
    a->lpfnHook = (w->Flags & FR_ENABLEHOOK) ? (LPFRHOOKPROC)proc_a((WNDPROC)w->lpfnHook) : NULL;
    a->lpTemplateName = NULL;
    if (w->Flags & FR_ENABLETEMPLATE) a->Flags &= ~FR_ENABLETEMPLATE;
    fr[i].a = a; fr[i].w = w; fr[i].dead = 0;
    r = rep ? ReplaceTextA(a) : FindTextA(a);
    if (!r) { fr[i].a = NULL; LocalFree(a); }
    return r;
}
HWND UAPI U_FindTextW(LPFINDREPLACEW w) { return findrep(0, w); }
HWND UAPI U_ReplaceTextW(LPFINDREPLACEW w) { return findrep(1, w); }

/* ------------------------------------------------------------------ printing */

/* DEVMODE and DEVNAMES in global memory, both ways */
static HGLOBAL gdm_w2a(HGLOBAL hw)
{
    DEVMODEW *w;
    DEVMODEA *a;
    HGLOBAL ha = NULL;
    if (!hw || !(w = GlobalLock(hw))) return NULL;
    a = dm_w2a(w);
    GlobalUnlock(hw);
    if (!a) return NULL;
    ha = GlobalAlloc(GMEM_MOVEABLE, a->dmSize + a->dmDriverExtra);
    if (ha) { memcpy(GlobalLock(ha), a, a->dmSize + a->dmDriverExtra); GlobalUnlock(ha); }
    LocalFree(a);
    return ha;
}
static HGLOBAL gdm_a2w(HGLOBAL ha)
{
    DEVMODEA *a;
    HGLOBAL hw = NULL;
    if (!ha || !(a = GlobalLock(ha))) return NULL;
    hw = GlobalAlloc(GMEM_MOVEABLE, sizeof(DEVMODEW));
    if (hw) { dm_a2w(a, GlobalLock(hw)); GlobalUnlock(hw); }
    GlobalUnlock(ha);
    return hw;
}
/* DEVNAMES: four WORD offsets (in characters) to the driver, device and
   port names, and a flags word */
static HGLOBAL gdn_conv(HGLOBAL h, int towide)
{
    WORD *s, *d;
    HGLOBAL r;
    int i, off = 4;
    if (!h || !(s = GlobalLock(h))) return NULL;
    r = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 8 + 3 * 2 * 256);
    if (!r) { GlobalUnlock(h); return NULL; }
    d = GlobalLock(r);
    for (i = 0; i < 3; i++) {
        int k;
        if (towide) {
            LPCSTR src = (LPCSTR)s + s[i];
            k = a2wb(src, -1, (LPWSTR)d + off, 256);
            d[i] = (WORD)off;
            off += k + 1;
        } else {
            LPCWSTR src = (LPCWSTR)s + s[i];
            k = w2ab(src, -1, (LPSTR)d + 2 * off, 512);
            d[i] = (WORD)(2 * off);
            off += (k + 2) / 2;
        }
    }
    d[3] = s[3];
    GlobalUnlock(r);
    GlobalUnlock(h);
    return r;
}

BOOL UAPI U_PrintDlgW(LPPRINTDLGW w)
{
    PRINTDLGA a;
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.lStructSize = sizeof a;
    a.hDevMode = gdm_w2a(w->hDevMode);
    a.hDevNames = gdn_conv(w->hDevNames, 0);
    a.lpfnPrintHook = (w->Flags & PD_ENABLEPRINTHOOK) ? (LPPRINTHOOKPROC)proc_a((WNDPROC)w->lpfnPrintHook) : NULL;
    a.lpfnSetupHook = (w->Flags & PD_ENABLESETUPHOOK) ? (LPSETUPHOOKPROC)proc_a((WNDPROC)w->lpfnSetupHook) : NULL;
    a.lpPrintTemplateName = (w->Flags & PD_ENABLEPRINTTEMPLATE) ? wa(w->lpPrintTemplateName) : NULL;
    a.lpSetupTemplateName = (w->Flags & PD_ENABLESETUPTEMPLATE) ? wa(w->lpSetupTemplateName) : NULL;
    r = PrintDlgA(&a);
    ufree((void *)a.lpPrintTemplateName); ufree((void *)a.lpSetupTemplateName);
    if (r) {
        if (w->hDevMode) GlobalFree(w->hDevMode);
        if (w->hDevNames) GlobalFree(w->hDevNames);
        w->hDevMode = gdm_a2w(a.hDevMode);
        w->hDevNames = gdn_conv(a.hDevNames, 1);
        w->hDC = a.hDC; w->Flags = a.Flags;
        w->nFromPage = a.nFromPage; w->nToPage = a.nToPage; w->nCopies = a.nCopies;
    }
    if (a.hDevMode) GlobalFree(a.hDevMode);
    if (a.hDevNames) GlobalFree(a.hDevNames);
    return r;
}

BOOL UAPI U_PageSetupDlgW(LPPAGESETUPDLGW w)
{
    PAGESETUPDLGA a;
    BOOL r;
    memcpy(&a, w, sizeof a);
    a.lStructSize = sizeof a;
    a.hDevMode = gdm_w2a(w->hDevMode);
    a.hDevNames = gdn_conv(w->hDevNames, 0);
    a.lpfnPageSetupHook = (w->Flags & PSD_ENABLEPAGESETUPHOOK) ? (LPPAGESETUPHOOK)proc_a((WNDPROC)w->lpfnPageSetupHook) : NULL;
    a.lpfnPagePaintHook = (w->Flags & PSD_ENABLEPAGEPAINTHOOK) ? (LPPAGEPAINTHOOK)proc_a((WNDPROC)w->lpfnPagePaintHook) : NULL;
    a.lpPageSetupTemplateName = (w->Flags & PSD_ENABLEPAGESETUPTEMPLATE) ? wa(w->lpPageSetupTemplateName) : NULL;
    r = PageSetupDlgA(&a);
    ufree((void *)a.lpPageSetupTemplateName);
    if (r) {
        if (w->hDevMode) GlobalFree(w->hDevMode);
        if (w->hDevNames) GlobalFree(w->hDevNames);
        w->hDevMode = gdm_a2w(a.hDevMode);
        w->hDevNames = gdn_conv(a.hDevNames, 1);
        w->Flags = a.Flags; w->ptPaperSize = a.ptPaperSize;
        w->rtMinMargin = a.rtMinMargin; w->rtMargin = a.rtMargin;
    }
    if (a.hDevMode) GlobalFree(a.hDevMode);
    if (a.hDevNames) GlobalFree(a.hDevNames);
    return r;
}
