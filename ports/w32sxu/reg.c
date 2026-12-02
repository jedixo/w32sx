/* reg.c - the registry functions Win32s leaves out (included by w32sxu.c).

   Win32s's registry is Windows 3.1's REG.DAT: one tree (HKEY_CLASSES_ROOT),
   keys with one unnamed string value each. Its ANSI Windows 3.1 functions work
   (RegOpenKey, RegCreateKey, RegDeleteKey, RegQueryValue, RegSetValue,
   RegEnumKey, RegCloseKey); the Unicode ones and most Win32 additions are
   stubs that return ERROR_CALL_NOT_IMPLEMENTED (mov eax,78h / ret), which
   NT programs take as "try again" or "more data" - NT 4.0 File Manager loops
   for ever on RegEnumKeyW.
   - HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE and HKEY_USERS are vreg.c's, with
     named values of any type (WIN32REG.INI); W32SX's wrappers of the ANSI
     functions send their keys there (H_Reg...A);
   - HKEY_CLASSES_ROOT stays REG.DAT: the unnamed value (name NULL or "") is a
     key's string; named values are vreg.c's (WIN32CR.INI);
   - the Ex forms ignore options, access masks, classes and times. */

#include "vreg.c"

static BOOL strtype(DWORD t) { return t == REG_SZ || t == REG_EXPAND_SZ || t == REG_MULTI_SZ; }

static LONG regmore(LPCSTR a, LPWSTR w, DWORD cch)        /* copy a name out, NT's way */
{
    DWORD n = lstrlenA(a);
    if (!w || cch <= n) return ERROR_MORE_DATA;
    a2wb(a, n + 1, w, cch);
    return ERROR_SUCCESS;
}

/* Win32s's RegEnumKeyA ends a list with a Windows 3.1 registry error code;
   Win32 programs loop until ERROR_NO_MORE_ITEMS (NT 4.0 File Manager did not
   stop otherwise) */
static LONG enumkey(HKEY h, DWORD i, LPSTR a, DWORD n)
{
    LONG e;
    if (isvkey(h)) return venumkey(h, i, a, n, NULL);
    e = RegEnumKeyA(h, i, a, n);
    return e == ERROR_SUCCESS || e == ERROR_MORE_DATA ? e : ERROR_NO_MORE_ITEMS;
}

static void netprovider(HKEY h, LPCSTR sub);       /* net.c */
LONG UAPI U_RegOpenKeyW(HKEY h, LPCWSTR sub, PHKEY r)
{
    LPSTR a = wa(sub);
    LONG e;
    netprovider(h, a);
    e = isvkey(h) ? vopen(h, a, r) : RegOpenKeyA(h, a, r);
    ufree(a);
    return e;
}
LONG UAPI U_RegOpenKeyExW(HKEY h, LPCWSTR sub, DWORD opt, REGSAM sam, PHKEY r)
{
    (void)opt; (void)sam;
    return U_RegOpenKeyW(h, sub, r);
}
LONG UAPI U_RegCreateKeyW(HKEY h, LPCWSTR sub, PHKEY r)
{
    LPSTR a = wa(sub);
    LONG e = isvkey(h) ? vcreatekey(h, a, r, NULL) : RegCreateKeyA(h, a, r);
    ufree(a);
    return e;
}
LONG UAPI U_RegCreateKeyExW(HKEY h, LPCWSTR sub, DWORD res, LPWSTR cls, DWORD opt, REGSAM sam,
                            LPSECURITY_ATTRIBUTES sa, PHKEY r, LPDWORD disp)
{
    HKEY t;
    LPSTR a = wa(sub);
    LONG e;
    (void)res; (void)cls; (void)opt; (void)sam; (void)sa;
    if (isvkey(h)) e = vcreatekey(h, a, r, disp);
    else {
        if (disp) *disp = RegOpenKeyA(h, a, &t) == ERROR_SUCCESS ? (RegCloseKey(t), REG_OPENED_EXISTING_KEY)
                                                                 : REG_CREATED_NEW_KEY;
        e = RegCreateKeyA(h, a, r);
    }
    ufree(a);
    return e;
}
LONG UAPI U_RegDeleteKeyW(HKEY h, LPCWSTR sub)
{
    LPSTR a = wa(sub);
    LONG e = isvkey(h) ? vdelete(h, a) : RegDeleteKeyA(h, a);
    ufree(a);
    return e;
}
LONG UAPI U_RegFlushKey(HKEY h) { (void)h; return ERROR_SUCCESS; }

LONG UAPI U_RegEnumKeyW(HKEY h, DWORD i, LPWSTR name, DWORD cch)
{
    char a[MAX_PATH];
    LONG e = enumkey(h, i, a, sizeof a);
    return e != ERROR_SUCCESS ? e : regmore(a, name, cch);
}
LONG UAPI U_RegEnumKeyExA(HKEY h, DWORD i, LPSTR name, LPDWORD cch, LPDWORD res, LPSTR cls, LPDWORD ccls, PFILETIME ft)
{
    char a[MAX_PATH];
    DWORD n;
    LONG e = enumkey(h, i, a, sizeof a);
    (void)res;
    if (e != ERROR_SUCCESS) return e;
    n = lstrlenA(a);
    if (cls && ccls && *ccls) *cls = 0;
    if (ccls) *ccls = 0;
    if (ft) ft->dwLowDateTime = ft->dwHighDateTime = 0;
    if (!name || !cch || *cch <= n) { if (cch) *cch = n + 1; return ERROR_MORE_DATA; }
    lstrcpyA(name, a);
    *cch = n;
    return ERROR_SUCCESS;
}
LONG UAPI U_RegEnumKeyExW(HKEY h, DWORD i, LPWSTR name, LPDWORD cch, LPDWORD res, LPWSTR cls, LPDWORD ccls, PFILETIME ft)
{
    char a[MAX_PATH];
    DWORD n;
    LONG e = enumkey(h, i, a, sizeof a);
    (void)res;
    if (e != ERROR_SUCCESS) return e;
    n = lstrlenA(a);
    if (cls && ccls && *ccls) *cls = 0;
    if (ccls) *ccls = 0;
    if (ft) ft->dwLowDateTime = ft->dwHighDateTime = 0;
    if (!name || !cch || *cch <= n) { if (cch) *cch = n + 1; return ERROR_MORE_DATA; }
    a2wb(a, n + 1, name, *cch);
    *cch = n;
    return ERROR_SUCCESS;
}

/* RegQueryValueW: lpcb is in bytes; the string comes back wide */
LONG UAPI U_RegQueryValueW(HKEY h, LPCWSTR sub, LPWSTR data, PLONG cb)
{
    LPSTR a = wa(sub);
    char v[1024];
    LONG n = sizeof v, e = isvkey(h) ? H_RegQueryValueA(h, a, v, &n) : RegQueryValueA(h, a, v, &n);
    ufree(a);
    if (e != ERROR_SUCCESS) return e;
    n = lstrlenA(v) + 1;
    if (!data) { if (cb) *cb = n * 2; return ERROR_SUCCESS; }
    if (!cb || *cb < n * 2) { if (cb) *cb = n * 2; return ERROR_MORE_DATA; }
    a2wb(v, n, data, *cb / 2);
    *cb = n * 2;
    return ERROR_SUCCESS;
}
LONG UAPI U_RegSetValueW(HKEY h, LPCWSTR sub, DWORD type, LPCWSTR data, DWORD cb)
{
    LPSTR a = wa(sub), v = wa(data);
    LONG e;
    (void)cb;
    e = isvkey(h) ? H_RegSetValueA(h, a, type, v ? v : "", 0) : RegSetValueA(h, a, type, v ? v : "", 0);
    ufree(a); ufree(v);
    return e;
}

static BOOL unnamed(LPCWSTR n) { return !n || !*n; }
/* a string value kept as ANSI, out as Unicode (cb in bytes both ways) */
static LONG wout(LPCSTR a, DWORD an, LPBYTE d, LPDWORD cb)
{
    DWORD n = an ? (DWORD)MultiByteToWideChar(CP_ACP, 0, a, (int)an, NULL, 0) * 2 : 0;
    if (!n && an) n = an * 2;
    if (!d) { if (cb) *cb = n; return ERROR_SUCCESS; }
    if (!cb || *cb < n) { if (cb) *cb = n; return ERROR_MORE_DATA; }
    if (an) MultiByteToWideChar(CP_ACP, 0, a, (int)an, (LPWSTR)d, (int)(*cb / 2));
    *cb = n;
    return ERROR_SUCCESS;
}
LONG UAPI U_RegQueryValueExW(HKEY h, LPCWSTR name, LPDWORD res, LPDWORD type, LPBYTE data, LPDWORD cb)
{
    (void)res;
    if (isvkey(h) || !unnamed(name)) {
        LPSTR a = wa(name);
        DWORD t, n = 0;
        LONG e = vqueryvalue(h, a, &t, NULL, &n);
        if (e == ERROR_SUCCESS) {
            LPBYTE b = ualloc(n + 2);
            if (!b) e = ERROR_NOT_ENOUGH_MEMORY;
            else {
                vqueryvalue(h, a, &t, b, &n);
                if (type) *type = t;
                if (strtype(t)) e = wout((LPCSTR)b, n, data, cb);
                else if (!data) { if (cb) *cb = n; }
                else if (!cb || *cb < n) { if (cb) *cb = n; e = ERROR_MORE_DATA; }
                else { memcpy(data, b, n); *cb = n; }
                LocalFree(b);
            }
        }
        ufree(a);
        return e;
    } else {
        LONG l, e;
        l = cb ? (LONG)*cb : 0;
        e = U_RegQueryValueW(h, NULL, (LPWSTR)data, cb ? &l : NULL);
        if (type) *type = REG_SZ;
        if (cb) *cb = (DWORD)l;
        return e;
    }
}
LONG UAPI U_RegSetValueExW(HKEY h, LPCWSTR name, DWORD res, DWORD type, CONST BYTE *data, DWORD cb)
{
    (void)res;
    if (isvkey(h) || !unnamed(name)) {
        LPSTR a = wa(name);
        LONG e;
        if (strtype(type)) {
            int n = cb >= 2 ? WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)data, (int)(cb / 2), NULL, 0, NULL, NULL) : 0;
            LPSTR s = ualloc(n + 2);
            if (!s) e = ERROR_NOT_ENOUGH_MEMORY;
            else {
                if (n) WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)data, (int)(cb / 2), s, n + 1, NULL, NULL);
                e = vsetvalue(h, a, type, (CONST BYTE *)s, (DWORD)n);
                LocalFree(s);
            }
        } else e = vsetvalue(h, a, type, data, cb);
        ufree(a);
        return e;
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ) return ERROR_ACCESS_DENIED;
    return U_RegSetValueW(h, NULL, REG_SZ, (LPCWSTR)data, 0);
}

/* does a REG.DAT key have its unnamed string? */
static BOOL crdef(HKEY h)
{
    char a[8];
    LONG n = sizeof a, e;
    a[0] = 0;
    e = RegQueryValueA(h, NULL, a, &n);
    return (e == ERROR_SUCCESS && a[0]) || (e != ERROR_SUCCESS && n > 1);
}
/* the i-th value's name: in HKEY_CLASSES_ROOT the unnamed one first, then vreg.c's named ones */
static LONG enumname(HKEY h, DWORD i, char *n, DWORD cch, DWORD *len)
{
    if (!isvkey(h) && crdef(h)) {
        if (i == 0) {
            if (len) *len = 0;
            if (!n || !cch) return ERROR_MORE_DATA;
            n[0] = 0;
            return ERROR_SUCCESS;
        }
        i--;
    }
    return venumname(h, i, n, cch, len);
}
LONG UAPI U_RegEnumValueA(HKEY h, DWORD i, LPSTR n, LPDWORD cn, LPDWORD res, LPDWORD t, LPBYTE d, LPDWORD cd)
{
    DWORD k = 0;
    LONG e;
    (void)res;
    e = enumname(h, i, n, cn ? *cn : 0, &k);
    if (e == ERROR_MORE_DATA) { if (cn) *cn = k + 1; return e; }
    if (e != ERROR_SUCCESS) return e;
    if (cn) *cn = k;
    if (!d && !cd && !t) return ERROR_SUCCESS;
    if (!isvkey(h) && !k) {                             /* REG.DAT's own */
        LONG l = cd ? (LONG)*cd : 0;
        if (t) *t = REG_SZ;
        if (!cd) return ERROR_SUCCESS;
        e = RegQueryValueA(h, NULL, (LPSTR)d, &l);
        *cd = (DWORD)l;
        return e;
    }
    return vqueryvalue(h, n, t, d, cd);
}
LONG UAPI U_RegEnumValueW(HKEY h, DWORD i, LPWSTR n, LPDWORD cn, LPDWORD res, LPDWORD t, LPBYTE d, LPDWORD cd)
{
    char a[MAX_PATH];
    DWORD k = 0;
    LONG e;
    (void)res;
    e = enumname(h, i, a, sizeof a, &k);
    if (e != ERROR_SUCCESS) return e;
    if (!n || !cn || *cn <= k) { if (cn) *cn = k + 1; return ERROR_MORE_DATA; }
    a2wb(a, k + 1, n, *cn);
    *cn = k;
    if (!d && !cd && !t) return ERROR_SUCCESS;
    {
        LPWSTR w = aw(a);
        e = U_RegQueryValueExW(h, w, NULL, t, d, cd);
        ufree(w);
    }
    return e;
}
static LONG delvalue(HKEY h, LPCSTR n)
{
    if (isvkey(h) || (n && *n)) return vdelvalue(h, n);
    return crdef(h) ? RegSetValueA(h, NULL, REG_SZ, "", 0) : ERROR_FILE_NOT_FOUND;
}
LONG UAPI U_RegDeleteValueA(HKEY h, LPCSTR n) { return delvalue(h, n); }
LONG UAPI U_RegDeleteValueW(HKEY h, LPCWSTR n)
{
    LPSTR a;
    LONG e;
    a = wa(n);
    e = delvalue(h, a);
    ufree(a);
    return e;
}

/* RegQueryInfoKey: the subkeys counted; in HKEY_CLASSES_ROOT the unnamed value
   and vreg.c's named ones */
static LONG keyinfo(HKEY h, LPDWORD nsub, LPDWORD maxsub, LPDWORD nval, LPDWORD maxval, LPDWORD maxdata)
{
    char a[MAX_PATH];
    DWORD i, m = 0, nv, mv, md, l;
    if (isvkey(h)) return vinfo(h, nsub, maxsub, nval, maxval, maxdata);
    for (i = 0; enumkey(h, i, a, sizeof a) == ERROR_SUCCESS; i++) {
        DWORD l = lstrlenA(a);
        if (l > m) m = l;
    }
    if (nsub) *nsub = i;
    if (maxsub) *maxsub = m;
    vvalinfo(h, &nv, &mv, &md);
    if (crdef(h)) {
        LONG n = 0;
        nv++;
        RegQueryValueA(h, NULL, NULL, &n);
        l = (DWORD)n * 2;
        if (l > md) md = l;
    }
    if (nval) *nval = nv;
    if (maxval) *maxval = mv;
    if (maxdata) *maxdata = md;
    return ERROR_SUCCESS;
}
LONG UAPI U_RegQueryInfoKeyA(HKEY h, LPSTR cls, LPDWORD ccls, LPDWORD res, LPDWORD nsub, LPDWORD maxsub,
                             LPDWORD maxcls, LPDWORD nval, LPDWORD maxval, LPDWORD maxdata, LPDWORD sec, PFILETIME ft)
{
    (void)res;
    if (cls && ccls && *ccls) *cls = 0;
    if (ccls) *ccls = 0;
    if (maxcls) *maxcls = 0;
    if (sec) *sec = 0;
    if (ft) ft->dwLowDateTime = ft->dwHighDateTime = 0;
    return keyinfo(h, nsub, maxsub, nval, maxval, maxdata);
}
LONG UAPI U_RegQueryInfoKeyW(HKEY h, LPWSTR cls, LPDWORD ccls, LPDWORD res, LPDWORD nsub, LPDWORD maxsub,
                             LPDWORD maxcls, LPDWORD nval, LPDWORD maxval, LPDWORD maxdata, LPDWORD sec, PFILETIME ft)
{
    (void)res;
    if (cls && ccls && *ccls) *cls = 0;
    if (ccls) *ccls = 0;
    if (maxcls) *maxcls = 0;
    if (sec) *sec = 0;
    if (ft) ft->dwLowDateTime = ft->dwHighDateTime = 0;
    return keyinfo(h, nsub, maxsub, nval, maxval, maxdata);
}
/* no security on these keys; changes are not reported (the event is never set) */
LONG UAPI U_RegSetKeySecurity(HKEY h, SECURITY_INFORMATION si, PSECURITY_DESCRIPTOR sd)
{
    (void)h; (void)si; (void)sd;
    return ERROR_SUCCESS;
}
LONG UAPI U_RegNotifyChangeKeyValue(HKEY h, BOOL sub, DWORD filter, HANDLE ev, BOOL async)
{
    (void)h; (void)sub; (void)filter; (void)ev; (void)async;
    return ERROR_SUCCESS;
}

/* Security: Windows for Workgroups has one user and no privileges. NT programs
   ask for one before they act (NewShell's Shut Down: SeShutdownPrivilege
   before ExitWindowsEx; it did nothing when OpenProcessToken failed), so a
   process has a token and every privilege. */
#define TOKEN_PSEUDO ((HANDLE)0xC1F00001u)
BOOL UAPI U_OpenProcessToken(HANDLE p, DWORD acc, PHANDLE t) { (void)p; (void)acc; if (t) *t = TOKEN_PSEUDO; return TRUE; }
BOOL UAPI U_OpenThreadToken(HANDLE th, DWORD acc, BOOL self, PHANDLE t) { (void)th; (void)acc; (void)self; if (t) *t = TOKEN_PSEUDO; return TRUE; }
BOOL UAPI U_LookupPrivilegeValueW(LPCWSTR sys, LPCWSTR name, PLUID l)
{
    DWORD h = 5381;
    (void)sys;
    while (name && *name) h = h * 33 + *name++;
    if (l) { l->LowPart = (h & 0xFFFF) | 2; l->HighPart = 0; }
    return TRUE;
}
BOOL UAPI U_LookupPrivilegeValueA(LPCSTR sys, LPCSTR name, PLUID l)
{
    DWORD h = 5381;
    (void)sys;
    while (name && *name) h = h * 33 + (BYTE)*name++;
    if (l) { l->LowPart = (h & 0xFFFF) | 2; l->HighPart = 0; }
    return TRUE;
}
BOOL UAPI U_AdjustTokenPrivileges(HANDLE t, BOOL all, PTOKEN_PRIVILEGES np, DWORD cb, PTOKEN_PRIVILEGES pp, PDWORD rl)
{
    (void)t; (void)all; (void)np;
    if (pp && cb >= sizeof(DWORD)) pp->PrivilegeCount = 0;
    if (rl) *rl = sizeof(DWORD);
    SetLastError(ERROR_SUCCESS);
    return TRUE;
}
