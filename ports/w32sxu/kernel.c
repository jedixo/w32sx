/* W32SXU: KERNEL32 wide-character functions (included by w32sxu.c).

   Win32s stubs nearly all of them (GetModuleFileNameW, FindFirstFileW, the
   profile and locale functions ...), although it implements the ANSI ones. */

/* per-process data: the wide command line, made on first use */
static struct { DWORD pid; LPWSTR cmd; } pp[64];

static int ppslot(void)
{
    DWORD pid = GetCurrentProcessId();
    int i, fr = -1;
    for (i = 0; i < 64; i++) {
        if (pp[i].pid == pid) return i;
        if (!pp[i].pid && fr < 0) fr = i;
    }
    if (fr >= 0) { pp[fr].pid = pid; pp[fr].cmd = NULL; }
    return fr;
}
static void ppfree(void)
{
    DWORD pid = GetCurrentProcessId();
    int i;
    for (i = 0; i < 64; i++) if (pp[i].pid == pid) { pp[i].pid = 0; pp[i].cmd = NULL; }
}

/* the copy of an ANSI result: n = ANSI length (no zero), out of cch wide
   characters; returns what the wide function returns (the length, or the
   size needed including the zero when it does not fit) */
static DWORD retw(LPCSTR a, DWORD n, LPWSTR out, DWORD cch)
{
    DWORD k = n ? MultiByteToWideChar(CP_ACP, 0, a, n, NULL, 0) : 0;
    if (!out || k >= cch) return k + 1;
    if (k) MultiByteToWideChar(CP_ACP, 0, a, n, out, k);
    out[k] = 0;
    return k;
}

/* a double-zero-terminated ANSI list (n bytes, counting the last zero) ->
   wide, into cch characters, ending in two zeros; returns the characters
   written not counting the last zero (as the profile functions do) */
static DWORD retlist(LPCSTR a, DWORD n, LPWSTR out, DWORD cch)
{
    DWORD k;
    if (!out || cch < 2) return 0;
    k = n ? MultiByteToWideChar(CP_ACP, 0, a, n, out, cch - 1) : 0;
    if (!k && n) { out[cch - 2] = 0; out[cch - 1] = 0; return cch - 2; }
    out[k] = 0;
    return k ? k - 1 : 0;
}

/* ------------------------------------------------------------------ process */

/* Win32s's working export is GetEnvironmentStrings (no A; that one is a stub),
   which the headers turn into GetEnvironmentStringsA */
static LPSTR envstrings(void)
{
    static LPSTR (WINAPI *f)(void);
    if (!f) f = (LPSTR (WINAPI *)(void))GetProcAddress(GetModuleHandleA("KERNEL32"), "GetEnvironmentStrings");
    return f ? f() : NULL;
}

LPWSTR UAPI U_GetCommandLineW(void)
{
    int i = ppslot();
    if (i < 0) return L"";
    if (!pp[i].cmd) pp[i].cmd = aw(GetCommandLineA());
    return pp[i].cmd ? pp[i].cmd : L"";
}

/* NT's CMD.EXE runs the parts of a pipeline that are its own commands with
   %COMSPEC% /C, and on NT COMSPEC is CMD.EXE; here the environment has MS-DOS's
   COMMAND.COM. When CMD.EXE first reads its environment (this function, at
   start), COMSPEC in its own process environment becomes CMD.EXE's path, as
   NT sets it; SET COMSPEC= still changes it, and MS-DOS programs get
   Windows' environment, with COMMAND.COM. */
static void cmd_comspec(void)
{
    char me[MAX_PATH], d[256];
    DWORD r = GetModuleFileNameA(NULL, me, sizeof me);
    int i, o;
    if (r <= 8 || r >= sizeof me || lstrcmpiA(me + r - 8, "\\CMD.EXE")) return;
    SetEnvironmentVariableA("COMSPEC", me);
    /* DIRCMD: AUTOEXEC.BAT's MS-DOS 7.1 switch /4 (four-digit years) is
       unknown to NT's DIR ("Invalid switch" on every DIR): dropped here */
    r = GetEnvironmentVariableA("DIRCMD", d, sizeof d);
    if (!r || r >= sizeof d) return;
    for (i = o = 0; d[i]; ) {
        if (d[i] == '/' && d[i + 1] == '4' && (!d[i + 2] || d[i + 2] == ' ' || d[i + 2] == '/')) {
            i += 2;
            while (d[i] == ' ') i++;
            continue;
        }
        d[o++] = d[i++];
    }
    while (o && d[o - 1] == ' ') o--;
    d[o] = 0;
    SetEnvironmentVariableA("DIRCMD", o ? d : NULL);
}

LPWSTR UAPI U_GetEnvironmentStringsW(void)
{
    LPCSTR a, p;
    LPWSTR w;
    DWORD n;
    static DWORD done[8];
    DWORD me = GetCurrentProcessId();
    int i;
    for (i = 0; i < 8 && done[i] != me; i++) ;
    if (i == 8) {
        for (i = 0; i < 8 && done[i]; i++) ;
        done[i & 7] = me;
        cmd_comspec();
    }
    a = envstrings(); p = a;
    if (!a) return NULL;
    while (*p) p += lstrlenA(p) + 1;
    n = (DWORD)(p - a) + 1;
    w = ualloc(2 * n + 2);
    if (w) { MultiByteToWideChar(CP_ACP, 0, a, n, w, n); w[n] = 0; }
    return w;
}
BOOL UAPI U_FreeEnvironmentStringsW(LPWSTR w) { if (w) LocalFree(w); return TRUE; }
LPSTR UAPI U_GetEnvironmentStringsA(void) { return envstrings(); }
BOOL UAPI U_FreeEnvironmentStringsA(LPSTR a) { (void)a; return TRUE; }

DWORD UAPI U_GetEnvironmentVariableW(LPCWSTR name, LPWSTR b, DWORD n)
{
    char a[1024];
    LPSTR nm = wa(name);
    DWORD r = GetEnvironmentVariableA(nm, a, sizeof a);
    ufree(nm);
    if (!r || r >= sizeof a) return 0;
    return retw(a, r, b, n);
}

BOOL UAPI U_SetEnvironmentVariableW(LPCWSTR name, LPCWSTR v)
{
    LPSTR a = wa(name), b = wa(v);
    BOOL r = SetEnvironmentVariableA(a, b);
    ufree(a); ufree(b);
    return r;
}

/* %NAME% -> its value; unknown names stay as they are */
DWORD UAPI U_ExpandEnvironmentStringsA(LPCSTR s, LPSTR d, DWORD n)
{
    char name[256], val[1024];
    DWORD k = 0, v, i;
    while (*s) {
        if (*s == '%') {
            LPCSTR e = s + 1;
            while (*e && *e != '%') e++;
            if (*e == '%' && e - s - 1 < (int)sizeof name && e > s + 1) {
                for (i = 0; s + 1 + i < e; i++) name[i] = s[1 + i];
                name[i] = 0;
                v = GetEnvironmentVariableA(name, val, sizeof val);
                if (v && v < sizeof val) {
                    for (i = 0; i < v; i++, k++) if (k < n) d[k] = val[i];
                    s = e + 1;
                    continue;
                }
            }
        }
        if (k < n) d[k] = *s;
        k++; s++;
    }
    if (k < n) d[k] = 0;
    else if (n) d[n - 1] = 0;
    return k + 1;
}

DWORD UAPI U_ExpandEnvironmentStringsW(LPCWSTR s, LPWSTR d, DWORD n)
{
    LPSTR a = wa(s), o;
    DWORD r, k;
    if (!a) return 0;
    r = U_ExpandEnvironmentStringsA(a, NULL, 0);
    o = ualloc(r + 1);
    if (!o) { ufree(a); return 0; }
    U_ExpandEnvironmentStringsA(a, o, r);
    ufree(a);
    k = MultiByteToWideChar(CP_ACP, 0, o, -1, NULL, 0);
    if (d && k <= n) MultiByteToWideChar(CP_ACP, 0, o, -1, d, n);
    LocalFree(o);
    return k;
}

VOID UAPI U_GetStartupInfoW(LPSTARTUPINFOW w)
{
    STARTUPINFOA a;
    GetStartupInfoA(&a);
    memcpy(w, &a, sizeof *w);
    w->cb = sizeof *w;
    w->lpReserved = NULL;
    w->lpDesktop = NULL;
    w->lpTitle = NULL;
}

BOOL UAPI U_TerminateProcess(HANDLE h, UINT code)
{
    if (h == GetCurrentProcess()) ExitProcess(code);
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}

BOOL UAPI U_CreateProcessW(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta,
                           BOOL inh, DWORD fl, LPVOID env, LPCWSTR dir, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    LPSTR a = wpa(app), c = lcmd(cmd), d = wpa(dir);
    STARTUPINFOA s;
    BOOL r;
    memcpy(&s, si, sizeof s);
    s.cb = sizeof s;
    s.lpReserved = NULL;
    s.lpDesktop = wa(si->lpDesktop);
    s.lpTitle = wa(si->lpTitle);
    r = CreateProcessA(a, c, pa, ta, inh, fl & ~CREATE_UNICODE_ENVIRONMENT, (fl & CREATE_UNICODE_ENVIRONMENT) ? NULL : env, d, &s, pi);
    ufree(a); ufree(c); ufree(d); ufree(s.lpDesktop); ufree(s.lpTitle);
    return r;
}

/* ------------------------------------------------------------------ modules and resources */

DWORD UAPI U_GetModuleFileNameW(HMODULE h, LPWSTR b, DWORD n)
{
    char a[MAX_PATH];
    DWORD r = GetModuleFileNameA(h, a, sizeof a);
    if (!r || !n) return 0;
    if (r >= n) r = n - 1;
    return a2wb(a, r, b, n);
}

HMODULE UAPI U_GetModuleHandleW(LPCWSTR n) { LPSTR a = wa(n); HMODULE r = GetModuleHandleA(a); ufree(a); return r; }
/* LoadLibrary: on NT a DLL that is not there is a NULL return; Windows 3.1
   asks the user in a "Cannot find" box first (NT 4.0 File Manager tries
   ACLEDIT.DLL again and again), unless SEM_NOOPENFILEERRORBOX is set */
/* Win32s loads Windows 3.1 programs and DLLs too, giving their 16-bit module
   handles, which no Win32 function can use (and FreeLibrary of one ends the
   process); NT refuses them (ERROR_BAD_EXE_FORMAT), and NT programs count on
   that: NT 4.0 Program Manager reads an item's icon from the module
   LoadLibrary gives, else with ExtractIconResInfo, and loops for ever when
   neither works. A file found (as LoadLibrary would search: ".dll" added to a
   name without extension) that is no PE image is refused unloaded. */
static BOOL notpe(LPCSTR n)
{
    char o[MAX_PATH];
    LPSTR fp;
    HANDLE f;
    BYTE h[64];
    DWORD k, lf;
    BOOL r = FALSE;
    if (!n || !SearchPathA(NULL, n, ".dll", sizeof o, o, &fp)) return FALSE;
    f = CreateFileA(o, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    if (ReadFile(f, h, 64, &k, NULL) && k == 64 && h[0] == 'M' && h[1] == 'Z') {
        lf = *(DWORD *)(h + 60);
        r = TRUE;
        if (SetFilePointer(f, (LONG)lf, NULL, FILE_BEGIN) == lf && ReadFile(f, h, 4, &k, NULL) && k == 4
            && h[0] == 'P' && h[1] == 'E' && !h[2] && !h[3]) r = FALSE;
    }
    CloseHandle(f);
    return r;
}
static HMODULE w32only(HMODULE r)
{
    char path[MAX_PATH];
    /* Win32s's handles of 32-bit modules are small too (0x082E): a module
       whose file is a PE is one (notpe could not open a bare name such as
       "fmifs.dll" that LoadLibrary found on its search path) */
    if (r && (DWORD)r < 0x10000 && GetModuleFileNameA(r, path, sizeof path) && !notpe(path)) return r;
    if (r && (DWORD)r < 0x10000) {                  /* not found by notpe: left loaded */
        SetLastError(ERROR_BAD_EXE_FORMAT);
        return NULL;
    }
    return r;
}
HMODULE UAPI U_LoadLibraryW(LPCWSTR n)
{
    LPSTR a = wpa(n);
    UINT em;
    HMODULE r;
    if (notpe(a)) { ufree(a); SetLastError(ERROR_BAD_EXE_FORMAT); return NULL; }
    em = SetErrorMode(SEM_NOOPENFILEERRORBOX | SEM_FAILCRITICALERRORS);
    r = LoadLibraryA(a);
    SetErrorMode(em);
    ufree(a);
    return w32only(r);
}
HMODULE UAPI U_LoadLibraryExW(LPCWSTR n, HANDLE f, DWORD fl)
{
    LPSTR a = wpa(n);
    UINT em;
    HMODULE r;
    if (notpe(a)) { ufree(a); SetLastError(ERROR_BAD_EXE_FORMAT); return NULL; }
    em = SetErrorMode(SEM_NOOPENFILEERRORBOX | SEM_FAILCRITICALERRORS);
    r = LoadLibraryExA(a, f, fl);
    SetErrorMode(em);
    ufree(a);
    return w32only(r);
}

HRSRC UAPI U_FindResourceW(HMODULE h, LPCWSTR n, LPCWSTR t)
{
    LPSTR a = wa(n), b = wa(t);
    HRSRC r = FindResourceA(h, a, b);
    ufree(a); ufree(b);
    return r;
}

typedef struct { BOOL (CALLBACK *fn)(HMODULE, LPCWSTR, LPWSTR, LONG); LPCWSTR type; LONG l; } ERN;
static BOOL CALLBACK ern(HMODULE h, LPCSTR t, LPSTR n, LONG l)
{
    ERN *e = (ERN *)l;
    LPWSTR w = aw(n);
    BOOL r = e->fn(h, e->type, w, e->l);
    (void)t;
    ufree(w);
    return r;
}
BOOL UAPI U_EnumResourceNamesW(HMODULE h, LPCWSTR t, ENUMRESNAMEPROC fn, LONG l)
{
    ERN e;
    LPSTR a = wa(t);
    BOOL r;
    e.fn = (BOOL (CALLBACK *)(HMODULE, LPCWSTR, LPWSTR, LONG))fn; e.type = t; e.l = l;
    r = EnumResourceNamesA(h, a, (ENUMRESNAMEPROC)ern, (LONG)&e);
    ufree(a);
    return r;
}
HRSRC UAPI U_FindResourceExW(HMODULE h, LPCWSTR t, LPCWSTR n, WORD lang)
{
    LPSTR a = wa(t), b = wa(n);
    HRSRC r = FindResourceExA(h, a, b, lang);
    ufree(a); ufree(b);
    return r;
}

/* OSVERSIONINFOW, or OSVERSIONINFOEXW (284 bytes: service pack, suite, product type
   after the CSD string); W32SX's GetVersionExA answers both (COMPAT.INI) */
BOOL UAPI U_GetVersionExW(LPOSVERSIONINFOW w)
{
    struct { OSVERSIONINFOA a; WORD spmaj, spmin, suite; BYTE ptype, rsv; } x;
    int ex = w->dwOSVersionInfoSize == sizeof(OSVERSIONINFOW) + 8;
    if (!ex && w->dwOSVersionInfoSize != sizeof(OSVERSIONINFOW)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    x.a.dwOSVersionInfoSize = ex ? sizeof x : sizeof x.a;
    if (!GetVersionExA(&x.a)) return FALSE;
    w->dwMajorVersion = x.a.dwMajorVersion; w->dwMinorVersion = x.a.dwMinorVersion;
    w->dwBuildNumber = x.a.dwBuildNumber; w->dwPlatformId = x.a.dwPlatformId;
    a2wb(x.a.szCSDVersion, -1, w->szCSDVersion, 128);
    if (ex) memcpy(w + 1, &x.spmaj, 8);
    return TRUE;
}

VOID UAPI U_OutputDebugStringW(LPCWSTR s) { LPSTR a = wa(s); OutputDebugStringA(a ? a : ""); ufree(a); }
VOID UAPI U_FatalAppExitW(UINT u, LPCWSTR s) { LPSTR a = wa(s); FatalAppExitA(u, a ? a : ""); ufree(a); }

/* ------------------------------------------------------------------ files */

static void fd_a2w(const WIN32_FIND_DATAA *a, LPWIN32_FIND_DATAW w)
{
    memcpy(w, a, (BYTE *)&a->cFileName - (BYTE *)a);
    a2wb(a->cFileName, -1, w->cFileName, MAX_PATH);
    a2wb(a->cAlternateFileName, -1, w->cAlternateFileName, 14);
}

/* debugging: with C:\W32SXU.LOG present, path strings too */
#ifdef W32SXU_SLOG
static void slog(const char *tag, LPCSTR v)
{
    char t[300];
    DWORD k;
    HANDLE f = CreateFileA("C:\\W32SXU.LOG", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    SetFilePointer(f, 0, NULL, FILE_END);
    k = wsprintfA(t, "    %s \"%.250s\"\r\n", tag, v ? v : "(null)");
    WriteFile(f, t, k, &k, NULL);
    CloseHandle(f);
}
#endif


/* A search for one file (no wildcards) gets its answer and gives Win32s's handle
   back at once: the program gets ONEFIND, which FindNextFile ends and W32SX's
   FindClose takes. Win32s has few search handles; NewShell's Control Panel
   folder looks up its .CPL file once per applet and never closes the search
   (NT has handles enough): after it every folder was "not accessible.
   Storage to process this request is not available". */
#define ONEFIND ((HANDLE)0x7FFFF00Du)
HANDLE UAPI U_FindFirstFileW(LPCWSTR n, LPWIN32_FIND_DATAW w)
{
    WIN32_FIND_DATAA a;
    HANDLE r;
    const WCHAR *s;
    BOOL wild = FALSE;
    tslice();
    r = lfirst(n, &a);
    if (r == INVALID_HANDLE_VALUE) return r;
    fd_a2w(&a, w);
    for (s = n; *s; s++) if (*s == '*' || *s == '?') wild = TRUE;
    if (!wild && lfslot(r) < 0) { FindClose(r); r = ONEFIND; }
    return r;
}

BOOL UAPI U_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW w)
{
    WIN32_FIND_DATAA a;
    tslice();
    if (h == ONEFIND) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
    if (!lnext(h, &a)) return FALSE;
    fd_a2w(&a, w);
    return TRUE;
}

BOOL UAPI U_DeleteFileW(LPCWSTR n)
{
    char a[MAX_PATH];
    if (!lpath(n, a, 0) || !DeleteFileA(a)) return FALSE;
    lgone(a);
    return TRUE;
}
BOOL UAPI U_RemoveDirectoryW(LPCWSTR n)
{
    char a[MAX_PATH];
    if (!lpath(n, a, 0)) return FALSE;
    lempty(a);
    if (!RemoveDirectoryA(a)) return FALSE;
    lgone(a);
    return TRUE;
}
BOOL UAPI U_SetCurrentDirectoryW(LPCWSTR n) { char a[MAX_PATH]; return lpath(n, a, 0) && SetCurrentDirectoryA(a); }

BOOL UAPI U_CreateDirectoryW(LPCWSTR n, LPSECURITY_ATTRIBUTES sa)
{
    char a[MAX_PATH];
    BOOL r;
    if (!lpath(n, a, 1)) return FALSE;
    r = CreateDirectoryA(a, sa);
    ldone(r);
    return r;
}
BOOL UAPI U_CreateDirectoryExW(LPCWSTR t, LPCWSTR n, LPSECURITY_ATTRIBUTES sa) { (void)t; return U_CreateDirectoryW(n, sa); }
BOOL UAPI U_CreateDirectoryExA(LPCSTR t, LPCSTR n, LPSECURITY_ATTRIBUTES sa) { (void)t; return CreateDirectoryA(n, sa); }
BOOL UAPI U_SetFileAttributesW(LPCWSTR n, DWORD f) { char a[MAX_PATH]; return lpath(n, a, 0) && SetFileAttributesA(a, f); }

BOOL UAPI U_CopyFileW(LPCWSTR s, LPCWSTR d, BOOL fail)
{
    char a[MAX_PATH], b[MAX_PATH];
    BOOL r;
    if (!lpath(s, a, 0) || !lpath(d, b, 1)) return FALSE;
    r = CopyFileA(a, b, fail);
    ldone(r);
    return r;
}

BOOL UAPI U_MoveFileExA(LPCSTR s, LPCSTR d, DWORD fl)
{
    if (!d) return DeleteFileA(s);
    if (MoveFileA(s, d)) return TRUE;
    if ((fl & MOVEFILE_REPLACE_EXISTING) && GetFileAttributesA(d) != (DWORD)-1) {
        DeleteFileA(d);
        if (MoveFileA(s, d)) return TRUE;
    }
    if ((fl & MOVEFILE_COPY_ALLOWED) && CopyFileA(s, d, !(fl & MOVEFILE_REPLACE_EXISTING)))
        return DeleteFileA(s);
    return FALSE;
}

BOOL UAPI U_MoveFileExW(LPCWSTR s, LPCWSTR d, DWORD fl)
{
    char a[MAX_PATH], b[MAX_PATH];
    BOOL r;
    if (!lpath(s, a, 0) || (d && !lpath(d, b, 1))) return FALSE;
    r = U_MoveFileExA(a, d ? b : NULL, fl);
    if (r && (!d || lstrcmpiA(a, b))) {
        if (d) ldone(TRUE);
        lgone(a);
    } else lnew.alias[0] = 0;
    return r;
}
BOOL UAPI U_MoveFileW(LPCWSTR s, LPCWSTR d) { return U_MoveFileExW(s, d, MOVEFILE_COPY_ALLOWED); }

/* the full path of one with long names: GetFullPathNameA is MS-DOS's, so here as
   text (the current directory, "." and ".." worked out) */
static DWORD fullpath(LPCSTR a, LPSTR o)
{
    char cd[MAX_PATH];
    int i = 0, j, k;
    cd[0] = 0;
    GetCurrentDirectoryA(sizeof cd, cd);
    if (a[0] && a[1] == ':') {
        o[0] = lup(a[0]); i = 2;
        if (lup(cd[0]) != o[0]) cd[2] = 0;             /* another drive: its root */
    } else o[0] = cd[0];
    o[1] = ':';
    k = 2;
    if (!lsep(a[i])) {
        lstrcpyA(o + 2, cd[0] && cd[2] ? cd + 2 : "");
        k = lstrlenA(o);
        while (k > 2 && lsep(o[k - 1])) k--;
    }
    while (a[i]) {
        while (lsep(a[i])) i++;
        for (j = i; a[j] && !lsep(a[j]); j++) ;
        if (j - i == 2 && a[i] == '.' && a[i + 1] == '.') {
            while (k > 2 && !lsep(o[k - 1])) k--;
            if (k > 2) k--;
        } else if (j > i && !(j - i == 1 && a[i] == '.')) {
            if (k + j - i + 1 >= MAX_PATH) return 0;
            o[k++] = '\\';
            memcpy(o + k, a + i, j - i); k += j - i;
        }
        i = j;
    }
    if (k == 2) o[k++] = '\\';
    o[k] = 0;
    return k;
}
static BOOL all83(LPCSTR a)
{
    int i = 0, j;
    if (a[0] && a[1] == ':') i = 2;
    for (; a[i]; i = j) {
        while (lsep(a[i])) i++;
        for (j = i; a[j] && !lsep(a[j]); j++) ;
        if (j > i && !n83(a + i, j - i)) return FALSE;
    }
    return TRUE;
}
DWORD UAPI U_GetFullPathNameW(LPCWSTR n, DWORD cch, LPWSTR b, LPWSTR *part)
{
    char a[MAX_PATH], o[MAX_PATH];
    LPSTR p;
    DWORD r;
    w2ab(n, -1, a, sizeof a);
    r = all83(a) || (a[0] == '\\' && a[1] == '\\') ? GetFullPathNameA(a, sizeof o, o, &p) : fullpath(a, o);
    if (!r || r >= sizeof o) return 0;
    r = retw(o, r, b, cch);
    if (part && b && r < cch) {
        int i = wlen(b);
        while (i > 0 && b[i - 1] != '\\' && b[i - 1] != '/' && b[i - 1] != ':') i--;
        *part = b[i] ? b + i : NULL;
    }
    return r;
}

DWORD UAPI U_GetShortPathNameW(LPCWSTR n, LPWSTR b, DWORD cch)
{
    char a[MAX_PATH], o[MAX_PATH];
    DWORD r;
    if (!lpath(n, a, 0)) return 0;
    r = GetShortPathNameA(a, o, sizeof o);
    if (!r || r >= sizeof o) return 0;
    return retw(o, r, b, cch);
}

#define DIRFN(fn, call) \
    UINT UAPI U_##fn(LPWSTR b, UINT n) { char a[MAX_PATH]; UINT r = call; if (!r || r >= sizeof a) return 0; return retw(a, r, b, n); }
DIRFN(GetWindowsDirectoryW, GetWindowsDirectoryA(a, sizeof a))
DIRFN(GetSystemDirectoryW, GetSystemDirectoryA(a, sizeof a))
DWORD UAPI U_GetTempPathW(DWORD n, LPWSTR b) { char a[MAX_PATH]; DWORD r = GetTempPathA(sizeof a, a); if (!r || r >= sizeof a) return 0; return retw(a, r, b, n); }
DWORD UAPI U_GetCurrentDirectoryW(DWORD n, LPWSTR b) { char a[MAX_PATH]; DWORD r = GetCurrentDirectoryA(sizeof a, a); if (!r || r >= sizeof a) return 0; return retw(a, r, b, n); }

UINT UAPI U_GetTempFileNameW(LPCWSTR p, LPCWSTR pre, UINT u, LPWSTR b)
{
    char a[MAX_PATH], c[16], o[MAX_PATH];
    UINT r;
    if (!lpath(p, a, 0)) return 0;
    w2ab(pre, -1, c, sizeof c);
    r = GetTempFileNameA(a, c, u, o);
    if (r) a2wb(o, -1, b, MAX_PATH);
    return r;
}

UINT UAPI U_GetDriveTypeW(LPCWSTR n) { char a[MAX_PATH]; w2ab(n, -1, a, sizeof a); return GetDriveTypeA(n ? a : NULL); }

BOOL UAPI U_GetDiskFreeSpaceW(LPCWSTR n, LPDWORD s, LPDWORD b, LPDWORD f, LPDWORD t)
{
    char a[MAX_PATH];
    if (n && !lpath(n, a, 0)) return FALSE;
    return GetDiskFreeSpaceA(n ? a : NULL, s, b, f, t);
}

/* The volume serial number, which Win32s reports as 0: MS-DOS's media ID
   (generic IOCTL 0866h), asked through W32SX16.DLL (ports\w32sx\w32sx16.c)
   by Universal Thunk.
   0 where it cannot be had (no W32SX16.DLL, a network drive). */
#pragma pack(1)
typedef struct { WORD intno, ax, bx, cx, dx, si, di, flags, len; BYTE data[64]; } UTBLK;
#pragma pack()
typedef DWORD (WINAPI *UT32PROC)(LPVOID, DWORD, LPVOID *);
typedef BOOL (WINAPI *UTREG)(HANDLE, LPCSTR, LPCSTR, LPCSTR, UT32PROC *, FARPROC, LPVOID);
static UTBLK x16b;
static UT32PROC x16ut;                     /* W32SX16's thunk, registered by utowner */
static DWORD utowner;
/* call W32SX16.DLL function fn with x16b; FALSE if it is not there */
static BOOL x16(DWORD fn)
{
    /* One registration for all processes: Win32s allows a DLL one, whichever
       process made it (a second UTRegister fails), and keeps it after that
       process has ended although its thunk no longer works. So the process
       that registers owns it, the others use it, and the owner unregisters
       when it ends (x16_freeproc); the next caller registers again. */
    UTREG reg;
    if (!x16ut) {
        /* by name, then by its path in SYSTEM: UTRegister does not find a
           16-bit DLL in SYSTEM by name alone (Setup puts W32SX16.DLL there) */
        char path[MAX_PATH];
        UINT n = GetSystemDirectoryA(path, MAX_PATH - 13);
        if (n && n < MAX_PATH - 13) lstrcpyA(path + n, "\\W32SX16.DLL"); else lstrcpyA(path, "W32SX16.DLL");
        reg = (UTREG)GetProcAddress(GetModuleHandleA("KERNEL32"), "UTRegister");
        if (!reg || (!reg(GetModuleHandleA("W32SXU"), "W32SX16.DLL", "UTInit", "UTProc", &x16ut, NULL, NULL) &&
                     !reg(GetModuleHandleA("W32SXU"), path, "UTInit", "UTProc", &x16ut, NULL, NULL))) x16ut = NULL;
        if (x16ut) utowner = GetCurrentProcessId();
    }
    return x16ut && x16ut(&x16b, fn, NULL);
}
static void x16_freeproc(void)          /* DllMain, process detach */
{
    FARPROC unreg;
    if (!x16ut || utowner != GetCurrentProcessId()) return;
    unreg = GetProcAddress(GetModuleHandleA("KERNEL32"), "UTUnRegister");
    if (unreg) ((VOID (WINAPI *)(HANDLE))unreg)(GetModuleHandleA("W32SXU"));
    x16ut = NULL; utowner = 0;
}
/* W32SX's ExitWindowsEx with EWX_REBOOT: Windows 3.1's ExitWindows(code) through
   W32SX16 (Win32s's ExitWindowsEx goes back to MS-DOS whatever it is asked) */
BOOL UAPI H_ExitWin(DWORD code)
{
    x16b.ax = (WORD)code;
    return x16(9);
}
static DWORD media_serial(int drive)
{
    UTBLK *b = &x16b;
    if (drive < 0 || drive > 25) return 0;
    memset(b, 0, sizeof *b);
    b->intno = 0x21; b->ax = 0x440D; b->bx = (WORD)(drive + 1); b->cx = 0x0866; b->len = 25;
    if (!x16(1) || (b->flags & 1)) return 0;
    return b->data[2] | (b->data[3] << 8) | ((DWORD)b->data[4] << 16) | ((DWORD)b->data[5] << 24);
}

BOOL UAPI U_GetVolumeInformationW(LPCWSTR root, LPWSTR vol, DWORD nv, LPDWORD ser, LPDWORD len,
                                  LPDWORD fl, LPWSTR fs, DWORD nfs)
{
    char r[MAX_PATH], v[MAX_PATH], f[64];
    DWORD spc, bps, fc, tc;
    BOOL ok;
    w2ab(root, -1, r, sizeof r);
    ok = GetVolumeInformationA(root ? r : NULL, v, sizeof v, ser, len, fl, f, sizeof f);
    if (!ok && GetLastError() == ERROR_FILE_NOT_FOUND) {
        /* Win32s fails on a disk without a label; on NT that is an empty string */
        UINT t = GetDriveTypeA(root ? r : NULL);
        if (t == DRIVE_FIXED || t == DRIVE_RAMDISK || (t > 1 && GetDiskFreeSpaceA(root ? r : NULL, &spc, &bps, &fc, &tc))) {
            v[0] = 0;
            lstrcpyA(f, "FAT");
            if (ser) *ser = 0;
            if (len) *len = 12;
            if (fl) *fl = 0;
            ok = TRUE;
        }
    }
    if (ok && ser && !*ser) {
        int c = root ? r[0] : 0;
        if (!root && GetCurrentDirectoryA(sizeof v, v)) c = v[0];   /* v is filled again below */
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c >= 'A' && c <= 'Z' && (!root || r[1] == ':')) *ser = media_serial(c - 'A');
        if (!root) GetVolumeInformationA(NULL, v, sizeof v, NULL, NULL, NULL, NULL, 0);
    }
    if (ok && len && *len < 255) {                     /* long names: lfn.c */
        UINT t = GetDriveTypeA(root ? r : NULL);
        if (t != DRIVE_REMOTE && t != DRIVE_CDROM) *len = 255;
    }
    if (ok) {
        if (vol && nv) a2wb(v, -1, vol, nv);
        if (fs && nfs) a2wb(f, -1, fs, nfs);
    }
    return ok;
}

DWORD UAPI U_GetLogicalDriveStringsA(DWORD n, LPSTR b)
{
    DWORD m = GetLogicalDrives(), k = 0, i;
    for (i = 0; i < 26; i++) if (m & (1u << i)) {
        if (k + 4 < n) { b[k] = (char)('A' + i); b[k + 1] = ':'; b[k + 2] = '\\'; b[k + 3] = 0; }
        k += 4;
    }
    if (k < n) b[k] = 0;
    return k < n ? k : k + 1;
}

DWORD UAPI U_GetLogicalDriveStringsW(DWORD n, LPWSTR b)
{
    char a[26 * 4 + 1];
    DWORD k = U_GetLogicalDriveStringsA(sizeof a, a), i;
    if (k >= n) return k + 1;
    for (i = 0; i <= k; i++) b[i] = (BYTE)a[i];
    return k;
}

DWORD UAPI U_SearchPathW(LPCWSTR path, LPCWSTR f, LPCWSTR ext, DWORD n, LPWSTR b, LPWSTR *part)
{
    LPSTR p = wpa(path), fa = wpa(f), e = wa(ext), fp;
    char o[MAX_PATH];
    DWORD r = SearchPathA(p, fa, e, sizeof o, o, &fp);
    ufree(p); ufree(fa); ufree(e);
    if (!r || r >= sizeof o) return 0;
    r = retw(o, r, b, n);
    if (part && b && r < n) {
        int i = wlen(b);
        while (i > 0 && b[i - 1] != '\\') i--;
        *part = b + i;
    }
    return r;
}

DWORD UAPI U_GetCompressedFileSizeW(LPCWSTR n, LPDWORD hi)
{
    WIN32_FIND_DATAW w;
    HANDLE h = U_FindFirstFileW(n, &w);
    if (h == INVALID_HANDLE_VALUE) return (DWORD)-1;
    FindClose(h);
    if (hi) *hi = w.nFileSizeHigh;
    return w.nFileSizeLow;
}
DWORD UAPI U_GetCompressedFileSizeA(LPCSTR n, LPDWORD hi)
{
    WIN32_FIND_DATAA w;
    HANDLE h = FindFirstFileA(n, &w);
    if (h == INVALID_HANDLE_VALUE) return (DWORD)-1;
    FindClose(h);
    if (hi) *hi = w.nFileSizeHigh;
    return w.nFileSizeLow;
}

HANDLE UAPI U_CreateFileMappingW(HANDLE f, LPSECURITY_ATTRIBUTES sa, DWORD pr, DWORD hi, DWORD lo, LPCWSTR n)
{
    LPSTR a = wa(n);
    HANDLE r = CreateFileMappingA(f, sa, pr, hi, lo, a);
    ufree(a);
    return r;
}

HANDLE UAPI U_OpenFileMappingW(DWORD acc, BOOL inh, LPCWSTR n)
{
    LPSTR a = wa(n);
    HANDLE r = OpenFileMappingA(acc, inh, a);
    ufree(a);
    return r;
}

/* ------------------------------------------------------------------ profiles */

DWORD UAPI U_GetPrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR def, LPWSTR b, DWORD n, LPCWSTR file)
{
    LPSTR s = wa(sec), k = wa(key), d = wa(def), f = wpa(file), o;
    DWORD r, sz = n * 2 + 2;
    o = ualloc(sz);
    if (!o) return 0;
    r = file ? GetPrivateProfileStringA(s, k, d ? d : "", o, sz, f) : GetProfileStringA(s, k, d ? d : "", o, sz);
    ufree(s); ufree(k); ufree(d); ufree(f);
    if (!sec || !key) r = retlist(o, r + 1, b, n);   /* a list of names */
    else if (n) {
        r = a2wb(o, r, b, n);
    }
    LocalFree(o);
    return r;
}
DWORD UAPI U_GetProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR def, LPWSTR b, DWORD n)
{
    return U_GetPrivateProfileStringW(sec, key, def, b, n, NULL);
}

UINT UAPI U_GetPrivateProfileIntW(LPCWSTR sec, LPCWSTR key, INT def, LPCWSTR file)
{
    LPSTR s = wa(sec), k = wa(key), f = wpa(file);
    UINT r = file ? GetPrivateProfileIntA(s, k, def, f) : GetProfileIntA(s, k, def);
    ufree(s); ufree(k); ufree(f);
    return r;
}
UINT UAPI U_GetProfileIntW(LPCWSTR sec, LPCWSTR key, INT def) { return U_GetPrivateProfileIntW(sec, key, def, NULL); }

BOOL UAPI U_WritePrivateProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR v, LPCWSTR file)
{
    LPSTR s = wa(sec), k = wa(key), a = wa(v), f = wpac(file);
    BOOL r = file ? WritePrivateProfileStringA(s, k, a, f) : WriteProfileStringA(s, k, a);
    ldone(file != NULL && r);
    ufree(s); ufree(k); ufree(a); ufree(f);
    return r;
}
BOOL UAPI U_WriteProfileStringW(LPCWSTR sec, LPCWSTR key, LPCWSTR v) { return U_WritePrivateProfileStringW(sec, key, v, NULL); }

DWORD UAPI U_GetPrivateProfileSectionW(LPCWSTR sec, LPWSTR b, DWORD n, LPCWSTR file)
{
    LPSTR s = wa(sec), f = wpa(file), o;
    DWORD r, sz = n * 2 + 2;
    o = ualloc(sz);
    if (!o) return 0;
    r = file ? GetPrivateProfileSectionA(s, o, sz, f) : GetProfileSectionA(s, o, sz);
    ufree(s); ufree(f);
    r = retlist(o, r + 1, b, n);
    LocalFree(o);
    return r;
}
DWORD UAPI U_GetProfileSectionW(LPCWSTR sec, LPWSTR b, DWORD n) { return U_GetPrivateProfileSectionW(sec, b, n, NULL); }

BOOL UAPI U_WritePrivateProfileSectionW(LPCWSTR sec, LPCWSTR v, LPCWSTR file)
{
    LPSTR s = wa(sec), f = wpac(file), a = NULL;
    BOOL r;
    if (v) {
        LPCWSTR p = v;
        DWORD n;
        while (*p) p += wlen(p) + 1;
        n = (DWORD)(p - v) + 1;
        a = ualloc(2 * n + 2);
        if (a) WideCharToMultiByte(CP_ACP, 0, v, n, a, 2 * n, NULL, NULL);
    }
    r = file ? WritePrivateProfileSectionA(s, a, f) : WriteProfileSectionA(s, a);
    ldone(file != NULL && r);
    ufree(s); ufree(f);
    if (a) LocalFree(a);
    return r;
}
/* GetPrivateProfileStruct / WritePrivateProfileStruct: the bytes in hexadecimal and a
   checksum byte, as Windows NT writes them */
BOOL UAPI U_WritePrivateProfileStructA(LPCSTR sec, LPCSTR key, LPVOID d, UINT cb, LPCSTR file)
{
    static const char hx[] = "0123456789ABCDEF";
    LPSTR b;
    BYTE sum = 0;
    UINT i;
    BOOL r;
    if (!d) return WritePrivateProfileStringA(sec, key, NULL, file);
    b = ualloc(2 * cb + 3);
    if (!b) return FALSE;
    for (i = 0; i <= cb; i++) {
        BYTE v = i < cb ? ((BYTE *)d)[i] : sum;
        sum = (BYTE)(sum + v);
        b[2 * i] = hx[v >> 4]; b[2 * i + 1] = hx[v & 15];
    }
    b[2 * cb + 2] = 0;
    r = WritePrivateProfileStringA(sec, key, b, file);
    ufree(b);
    return r;
}
static int hexd(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
BOOL UAPI U_GetPrivateProfileStructA(LPCSTR sec, LPCSTR key, LPVOID d, UINT cb, LPCSTR file)
{
    LPSTR b = ualloc(2 * cb + 8);
    BYTE sum = 0;
    UINT i;
    BOOL r = FALSE;
    if (!b) return FALSE;
    if (GetPrivateProfileStringA(sec, key, "", b, 2 * cb + 8, file) == 2 * cb + 2) {
        for (i = 0; i <= cb; i++) {
            int x = hexd(b[2 * i]), y = hexd(b[2 * i + 1]);
            if (x < 0 || y < 0) break;
            if (i == cb) r = sum == (BYTE)(x * 16 + y);
            else { ((BYTE *)d)[i] = (BYTE)(x * 16 + y); sum = (BYTE)(sum + x * 16 + y); }
        }
    }
    ufree(b);
    if (!r) SetLastError(ERROR_INVALID_DATA);
    return r;
}
BOOL UAPI U_WritePrivateProfileStructW(LPCWSTR sec, LPCWSTR key, LPVOID d, UINT cb, LPCWSTR file)
{
    LPSTR s = wa(sec), k = wa(key), f = wpac(file);
    BOOL r = U_WritePrivateProfileStructA(s, k, d, cb, f);
    ldone(file != NULL && r);
    ufree(s); ufree(k); ufree(f);
    return r;
}
BOOL UAPI U_GetPrivateProfileStructW(LPCWSTR sec, LPCWSTR key, LPVOID d, UINT cb, LPCWSTR file)
{
    LPSTR s = wa(sec), k = wa(key), f = wpa(file);
    BOOL r = U_GetPrivateProfileStructA(s, k, d, cb, f);
    ufree(s); ufree(k); ufree(f);
    return r;
}
BOOL UAPI U_WriteProfileSectionW(LPCWSTR sec, LPCWSTR v) { return U_WritePrivateProfileSectionW(sec, v, NULL); }

/* ------------------------------------------------------------------ locale and strings */

int UAPI U_GetLocaleInfoW(LCID lc, LCTYPE t, LPWSTR b, int n)
{
    char a[256];
    int r = GetLocaleInfoA(lc, t, a, sizeof a);
    if (!r) return 0;
    if (!n) return MultiByteToWideChar(CP_ACP, 0, a, r, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, a, r, b, n);
}

#define DTFMT(fn, fa, ST) \
int UAPI U_##fn(LCID lc, DWORD fl, CONST ST *t, LPCWSTR f, LPWSTR b, int n) \
{ \
    char a[256]; \
    LPSTR fs = wa(f); \
    int r = fa(lc, fl, t, fs, a, sizeof a); \
    ufree(fs); \
    if (!r) return 0; \
    if (!n) return MultiByteToWideChar(CP_ACP, 0, a, r, NULL, 0); \
    return MultiByteToWideChar(CP_ACP, 0, a, r, b, n); \
}
DTFMT(GetTimeFormatW, GetTimeFormatA, SYSTEMTIME)

/* GetDateFormat without a format, where Win32s's fails (DATE_LONGDATE: the
   taskbar clock's tooltip came out empty, so it never showed): the date in
   WIN.INI [intl] sLongDate / sShortDate, as Windows for Workgroups' International
   settings set them; the names from GetLocaleInfoA, else English */
static const char *const dnames[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char *const mnames[12] = { "January", "February", "March", "April", "May", "June", "July",
                                        "August", "September", "October", "November", "December" };
static int dtname(char *o, int day, int idx, int abbr)
{
    /* LOCALE_SDAYNAME1 is Monday; SYSTEMTIME's wDayOfWeek 0 is Sunday */
    LCTYPE t = day ? (abbr ? LOCALE_SABBREVDAYNAME1 : LOCALE_SDAYNAME1) + (idx + 6) % 7
                   : (abbr ? LOCALE_SABBREVMONTHNAME1 : LOCALE_SMONTHNAME1) + idx;
    int n = GetLocaleInfoA(LOCALE_USER_DEFAULT, t, o, 40);
    if (n > 1) return n - 1;
    lstrcpyA(o, day ? dnames[idx] : mnames[idx]);
    if (abbr) o[3] = 0;
    return lstrlenA(o);
}
static int datefmt(DWORD fl, const SYSTEMTIME *t, char *o, int size)
{
    char fmt[80], *p, *s = o;
    SYSTEMTIME now;
    if (!t) { GetLocalTime(&now); t = &now; }
    if (fl & DATE_LONGDATE) GetProfileStringA("intl", "sLongDate", "dddd, MMMM dd, yyyy", fmt, sizeof fmt);
    else GetProfileStringA("intl", "sShortDate", "M/d/yy", fmt, sizeof fmt);
    for (p = fmt; *p && s - o < size - 48; ) {
        char c = *p;
        int k = 0;
        if (c == '\'') {                       /* quoted text */
            for (p++; *p && *p != '\''; ) *s++ = *p++;
            if (*p) p++;
            continue;
        }
        if (c != 'd' && c != 'M' && c != 'y') { *s++ = *p++; continue; }
        while (p[k] == c) k++;
        p += k;
        if (c == 'd') {
            if (k >= 4) s += dtname(s, 1, t->wDayOfWeek, 0);
            else if (k == 3) s += dtname(s, 1, t->wDayOfWeek, 1);
            else s += wsprintfA(s, k == 2 ? "%02u" : "%u", t->wDay);
        } else if (c == 'M') {
            if (k >= 4) s += dtname(s, 0, t->wMonth - 1, 0);
            else if (k == 3) s += dtname(s, 0, t->wMonth - 1, 1);
            else s += wsprintfA(s, k == 2 ? "%02u" : "%u", t->wMonth);
        } else s += wsprintfA(s, k >= 3 ? "%u" : "%02u", k >= 3 ? t->wYear : t->wYear % 100);
    }
    *s++ = 0;
    return (int)(s - o);
}
int UAPI U_GetDateFormatW(LCID lc, DWORD fl, CONST SYSTEMTIME *t, LPCWSTR f, LPWSTR b, int n)
{
    char a[256];
    LPSTR fs = wa(f);
    int r = GetDateFormatA(lc, fl, t, fs, a, sizeof a);
    ufree(fs);
    if (!r && f) return 0;
    if (!r) r = datefmt(fl, t, a, sizeof a);
    if (!n) return MultiByteToWideChar(CP_ACP, 0, a, r, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, a, r, b, n);
}

int UAPI U_GetNumberFormatW(LCID lc, DWORD fl, LPCWSTR v, CONST NUMBERFMTW *f, LPWSTR b, int n)
{
    char a[256];
    LPSTR va = wa(v);
    NUMBERFMTA fa;
    int r;
    if (f) {
        fa.NumDigits = f->NumDigits; fa.LeadingZero = f->LeadingZero; fa.Grouping = f->Grouping;
        fa.lpDecimalSep = wa(f->lpDecimalSep); fa.lpThousandSep = wa(f->lpThousandSep);
        fa.NegativeOrder = f->NegativeOrder;
    }
    r = GetNumberFormatA(lc, fl, va, f ? &fa : NULL, a, sizeof a);
    ufree(va);
    if (f) { ufree(fa.lpDecimalSep); ufree(fa.lpThousandSep); }
    if (!r) return 0;
    if (!n) return MultiByteToWideChar(CP_ACP, 0, a, r, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, a, r, b, n);
}

int UAPI U_GetCurrencyFormatW(LCID lc, DWORD fl, LPCWSTR v, CONST CURRENCYFMTW *f, LPWSTR b, int n)
{
    char a[256];
    LPSTR va = wa(v);
    CURRENCYFMTA fa;
    int r;
    if (f) {
        fa.NumDigits = f->NumDigits; fa.LeadingZero = f->LeadingZero; fa.Grouping = f->Grouping;
        fa.lpDecimalSep = wa(f->lpDecimalSep); fa.lpThousandSep = wa(f->lpThousandSep);
        fa.NegativeOrder = f->NegativeOrder; fa.PositiveOrder = f->PositiveOrder;
        fa.lpCurrencySymbol = wa(f->lpCurrencySymbol);
    }
    r = GetCurrencyFormatA(lc, fl, va, f ? &fa : NULL, a, sizeof a);
    ufree(va);
    if (f) { ufree(fa.lpDecimalSep); ufree(fa.lpThousandSep); ufree(fa.lpCurrencySymbol); }
    if (!r) return 0;
    if (!n) return MultiByteToWideChar(CP_ACP, 0, a, r, NULL, 0);
    return MultiByteToWideChar(CP_ACP, 0, a, r, b, n);
}

/* a wide string of n characters (-1: to the zero) -> new ANSI copy, one byte
   per character where the code page allows (so positions stay comparable) */
static LPSTR wacount(LPCWSTR s, int n, int *na)
{
    LPSTR a;
    if (n < 0) n = wlen(s) + 1;
    a = ualloc(2 * n + 2);
    if (!a) { *na = 0; return NULL; }
    *na = n ? WideCharToMultiByte(CP_ACP, 0, s, n, a, 2 * n + 1, NULL, NULL) : 0;
    a[*na] = 0;
    return a;
}

int UAPI U_CompareStringW(LCID lc, DWORD fl, LPCWSTR s1, int n1, LPCWSTR s2, int n2)
{
    int a1, a2, r;
    LPSTR x = wacount(s1, n1, &a1), y = wacount(s2, n2, &a2);
    if (!x || !y) { if (x) LocalFree(x); if (y) LocalFree(y); return 0; }
    if (n1 < 0) a1 = -1;
    if (n2 < 0) a2 = -1;
    r = CompareStringA(lc, fl, x, a1, y, a2);
    LocalFree(x); LocalFree(y);
    return r;
}

int UAPI U_LCMapStringW(LCID lc, DWORD fl, LPCWSTR s, int n, LPWSTR d, int nd)
{
    int na, r;
    LPSTR a = wacount(s, n, &na), o;
    if (!a) return 0;
    if (fl & LCMAP_SORTKEY) {                 /* the result is bytes */
        r = LCMapStringA(lc, fl, a, na, (LPSTR)d, nd);
        LocalFree(a);
        return r;
    }
    o = ualloc(2 * na + 2);
    r = o ? LCMapStringA(lc, fl, a, na, o, 2 * na + 1) : 0;
    LocalFree(a);
    if (r) r = nd ? MultiByteToWideChar(CP_ACP, 0, o, r, d, nd) : MultiByteToWideChar(CP_ACP, 0, o, r, NULL, 0);
    if (o) LocalFree(o);
    return r;
}

BOOL UAPI U_GetStringTypeW(DWORD t, LPCWSTR s, int n, LPWORD out)
{
    int i;
    if (n < 0) n = wlen(s) + 1;
    for (i = 0; i < n; i++) {
        char c[2];
        int k = WideCharToMultiByte(CP_ACP, 0, s + i, 1, c, 2, NULL, NULL);
        WORD w[2] = { 0, 0 };
        if (k > 0 && (k == 1 || IsDBCSLeadByte((BYTE)c[0]))) GetStringTypeA(LOCALE_USER_DEFAULT, t, c, k, w);
        out[i] = w[0];
    }
    return TRUE;
}
BOOL UAPI U_GetStringTypeExW(LCID lc, DWORD t, LPCWSTR s, int n, LPWORD out) { (void)lc; return U_GetStringTypeW(t, s, n, out); }

int UAPI U_FoldStringW(DWORD fl, LPCWSTR s, int n, LPWSTR d, int nd)
{
    int i;
    (void)fl;
    if (n < 0) n = wlen(s) + 1;
    if (!nd) return n;
    if (n > nd) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    for (i = 0; i < n; i++) d[i] = s[i];
    return n;
}

/* as NT's: the count is taken down to zero, so a negative one (NewShell's
   Explorer passes -1) copies the whole string */
LPWSTR UAPI U_lstrcpynW(LPWSTR d, LPCWSTR s, int n)
{
    LPWSTR o = d;
    if (!n) return d;
    while (n && *s) { *o++ = *s++; n--; }
    if (n) *o = 0; else o[-1] = 0;
    return d;
}

/* Unicode text: a byte-order mark, or many zero high bytes (Latin text) */
BOOL UAPI U_IsTextUnicode(CONST VOID *p, int n, LPINT res)
{
    const BYTE *b = p;
    int i, z = 0, k = n / 2, r = 0;
    if (n >= 2 && b[0] == 0xFF && b[1] == 0xFE) r = IS_TEXT_UNICODE_SIGNATURE;
    else if (n >= 2 && b[0] == 0xFE && b[1] == 0xFF) r = IS_TEXT_UNICODE_REVERSE_SIGNATURE;
    else if (k >= 2) {
        for (i = 0; i < k; i++) if (b[2 * i + 1] == 0 && b[2 * i] != 0) z++;
        if (z * 4 >= k * 3) r = IS_TEXT_UNICODE_STATISTICS;
    }
    if (res) {
        int want = *res;
        *res = r;
        if (want) return (want & r) != 0;
    }
    return r != 0;
}

/* ------------------------------------------------------------------ atoms */

ATOM UAPI U_AddAtomW(LPCWSTR n) { LPSTR a = wa(n); ATOM r = AddAtomA(a); ufree(a); return r; }
ATOM UAPI U_FindAtomW(LPCWSTR n) { LPSTR a = wa(n); ATOM r = FindAtomA(a); ufree(a); return r; }
ATOM UAPI U_GlobalAddAtomW(LPCWSTR n) { LPSTR a = wa(n); ATOM r = GlobalAddAtomA(a); ufree(a); return r; }
ATOM UAPI U_GlobalFindAtomW(LPCWSTR n) { LPSTR a = wa(n); ATOM r = GlobalFindAtomA(a); ufree(a); return r; }
UINT UAPI U_GetAtomNameW(ATOM t, LPWSTR b, int n) { char a[256]; UINT r = GetAtomNameA(t, a, sizeof a); return r ? (UINT)a2wb(a, r, b, n) : 0; }
UINT UAPI U_GlobalGetAtomNameW(ATOM t, LPWSTR b, int n) { char a[256]; UINT r = GlobalGetAtomNameA(t, a, sizeof a); return r ? (UINT)a2wb(a, r, b, n) : 0; }

/* ------------------------------------------------------------------ system */

static void netname(LPCSTR key, LPCSTR def, LPSTR b, DWORD n)
{
    GetPrivateProfileStringA("network", key, def, b, n, "system.ini");
    if (!b[0]) lstrcpynA(b, def, n);
}

BOOL UAPI U_GetComputerNameA(LPSTR b, LPDWORD n)
{
    char a[64];
    DWORD k;
    netname("ComputerName", "WFW311", a, sizeof a);
    k = lstrlenA(a);
    if (k >= *n) { *n = k + 1; SetLastError(ERROR_BUFFER_OVERFLOW); return FALSE; }
    lstrcpyA(b, a);
    *n = k;
    return TRUE;
}
BOOL UAPI U_GetComputerNameW(LPWSTR b, LPDWORD n)
{
    char a[64];
    DWORD k = sizeof a;
    if (!U_GetComputerNameA(a, &k)) return FALSE;
    if (k >= *n) { *n = k + 1; SetLastError(ERROR_BUFFER_OVERFLOW); return FALSE; }
    *n = a2wb(a, k, b, *n);
    return TRUE;
}

BOOL UAPI U_GetUserNameA(LPSTR b, LPDWORD n)
{
    char a[64];
    DWORD k;
    netname("UserName", "User", a, sizeof a);
    k = lstrlenA(a);
    if (k >= *n) { *n = k + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    lstrcpyA(b, a);
    *n = k + 1;
    return TRUE;
}
BOOL UAPI U_GetUserNameW(LPWSTR b, LPDWORD n)
{
    char a[64];
    DWORD k = sizeof a;
    if (!U_GetUserNameA(a, &k)) return FALSE;
    if (k > *n) { *n = k; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    a2wb(a, -1, b, *n);
    *n = k;
    return TRUE;
}

VOID UAPI U_GetSystemTimeAsFileTime(LPFILETIME f)
{
    SYSTEMTIME s;
    GetSystemTime(&s);
    SystemTimeToFileTime(&s, f);
}

BOOL UAPI U_IsDebuggerPresent(void) { return FALSE; }
BOOL UAPI U_DisableThreadLibraryCalls(HMODULE h) { (void)h; return TRUE; }
BOOL UAPI U_SetThreadPriority(HANDLE h, int p) { (void)h; (void)p; return TRUE; }
int UAPI U_GetThreadPriority(HANDLE h) { (void)h; return THREAD_PRIORITY_NORMAL; }
BOOL UAPI U_SetPriorityClass(HANDLE h, DWORD p) { (void)h; (void)p; return TRUE; }
DWORD UAPI U_GetPriorityClass(HANDLE h) { (void)h; return NORMAL_PRIORITY_CLASS; }

/* ------------------------------------------------------------------ formatting */

/* wsprintfW (C calling convention): see U_wvsprintfW */
int __cdecl U_wsprintfW(LPWSTR out, LPCWSTR f, ...)
{
    return U_wvsprintfW(out, f, (const BYTE *)(&f + 1));
}

/* FormatMessageW: the message (a string, or ANSI from a module / the system)
   with its inserts done here: %1 .. %99 with an optional !printf format!
   (default !s!, a wide string), %0 %% %n %r %t %. %space %! */
DWORD UAPI U_FormatMessageW(DWORD fl, LPCVOID src, DWORD id, DWORD lang, LPWSTR buf, DWORD n, void *args)
{
    LPWSTR msg = NULL, out, o;
    DWORD cap = 4096, k;
    const DWORD *argv;
    if (fl & FORMAT_MESSAGE_FROM_STRING) {
        msg = (LPWSTR)src;
    } else {
        LPSTR a = NULL;
        k = FormatMessageA((fl & (FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_FROM_SYSTEM)) |
                           FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_IGNORE_INSERTS,
                           src, id, lang, (LPSTR)&a, 0, NULL);
        if (!k || !a) return 0;
        msg = aw(a);
        LocalFree(a);
        if (!msg) return 0;
    }
    out = ualloc(2 * cap + 2);
    if (!out) { if (!(fl & FORMAT_MESSAGE_FROM_STRING)) ufree(msg); return 0; }
    argv = (fl & FORMAT_MESSAGE_ARGUMENT_ARRAY) ? (const DWORD *)args : (args ? *(const DWORD **)args : NULL);
    o = out;
    {
        LPCWSTR p = msg;
        WCHAR tmp[1024], spec[32];
        while (*p && o < out + cap) {
            if (*p != '%') { *o++ = *p++; continue; }
            p++;
            if (*p == '0') break;
            if (*p >= '1' && *p <= '9' && !(fl & FORMAT_MESSAGE_IGNORE_INSERTS) && argv) {
                int num = *p++ - '0', i;
                if (*p >= '0' && *p <= '9') num = num * 10 + (*p++ - '0');
                spec[0] = '%';
                k = 1;
                if (*p == '!') {
                    p++;
                    while (*p && *p != '!' && k < 30) spec[k++] = *p++;
                    if (*p == '!') p++;
                } else spec[k++] = 's';
                spec[k] = 0;
                U_wvsprintfW(tmp, spec, (const BYTE *)(argv + num - 1));
                for (i = 0; tmp[i] && o < out + cap; i++) *o++ = tmp[i];
                continue;
            }
            if (*p >= '1' && *p <= '9') { *o++ = '%'; continue; }   /* inserts ignored: kept */
            switch (*p) {
            case 'n': *o++ = '\r'; if (o < out + cap) *o++ = '\n'; break;
            case 'r': *o++ = '\r'; break;
            case 't': *o++ = '\t'; break;
            case 0: continue;
            default: *o++ = *p;
            }
            p++;
        }
    }
    *o = 0;
    if (!(fl & FORMAT_MESSAGE_FROM_STRING)) ufree(msg);
    k = (DWORD)(o - out);
    if (fl & FORMAT_MESSAGE_ALLOCATE_BUFFER) {
        LPWSTR r = (LPWSTR)LocalAlloc(LMEM_FIXED, 2 * (k + 1 > n ? k + 1 : n));
        if (!r) { LocalFree(out); return 0; }
        memcpy(r, out, 2 * (k + 1));
        *(LPWSTR *)buf = r;
    } else {
        if (k + 1 > n) { LocalFree(out); SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
        memcpy(buf, out, 2 * (k + 1));
    }
    LocalFree(out);
    return k;
}

/* ------------------------------------------------------------------ for CMD.EXE */

/* One window station and desktop, as in Windows 95. */
HWINSTA UAPI U_GetProcessWindowStation(VOID) { return (HWINSTA)1; }
HDESK UAPI U_GetThreadDesktop(DWORD tid) { (void)tid; return (HDESK)2; }
BOOL UAPI U_GetUserObjectInformationW(HANDLE h, int i, PVOID buf, DWORD n, LPDWORD need)
{
    static const WCHAR ws[] = { 'W','i','n','S','t','a','0',0 }, dt[] = { 'D','e','f','a','u','l','t',0 };
    const WCHAR *s = h == (HANDLE)1 ? ws : dt;
    DWORD k = 2 * (wlen(s) + 1);
    if (i != UOI_NAME) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (need) *need = k;
    if (n < k) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    memcpy(buf, s, k);
    return TRUE;
}

/* What a program file is, from its header. */
BOOL UAPI U_GetBinaryTypeA(LPCSTR name, LPDWORD type)
{
    HANDLE f = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    BYTE h[64];
    DWORD n = 0, off, sig = 0;
    int len = lstrlenA(name);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    ReadFile(f, h, sizeof h, &n, NULL);
    if (n == sizeof h && h[0] == 'M' && h[1] == 'Z') {
        off = *(DWORD *)(h + 60);
        if (*(WORD *)(h + 24) >= 0x40 && SetFilePointer(f, off, NULL, FILE_BEGIN) == off) ReadFile(f, &sig, 4, &n, NULL);
        *type = sig == 0x4550 ? SCS_32BIT_BINARY : (WORD)sig == 0x454E ? SCS_WOW_BINARY : SCS_DOS_BINARY;
        CloseHandle(f);
        return TRUE;
    }
    CloseHandle(f);
    if (len > 4 && !lstrcmpiA(name + len - 4, ".COM")) { *type = SCS_DOS_BINARY; return TRUE; }
    SetLastError(ERROR_BAD_EXE_FORMAT);
    return FALSE;
}
BOOL UAPI U_GetBinaryTypeW(LPCWSTR name, LPDWORD type)
{
    LPSTR a = wa(name);
    BOOL r = U_GetBinaryTypeA(a, type);
    ufree(a);
    return r;
}

/* Windows NT keeps the MS-DOS subsystem's current directories in step with
   CMD.EXE's; there is none here. */
DWORD UAPI U_GetVDMCurrentDirectories(DWORD n, LPSTR buf) { (void)n; (void)buf; return 0; }
VOID UAPI U_CmdBatNotification(BOOL on) { (void)on; }
