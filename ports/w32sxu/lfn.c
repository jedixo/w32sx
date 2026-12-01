/* lfn.c - long file names for Unicode programs (included by w32sxu.c).

   MS-DOS and Windows for Workgroups have 8.3 names. Programs built for Windows
   NT in Unicode (NewShell's Explorer and Program Group Converter, NT's CMD and
   File Manager) make and use long ones: "Start Menu", "Program Manager.lnk".
   The wide file functions here give a file or folder whose name is not 8.3 an
   8.3 alias, as VFAT does (PROGRA~1.LNK), and keep the long name in a hidden
   file LONGNAME.W32 in the same folder, a line "PROGRA~1.LNK=Program
   Manager.lnk" for each. The folder's other files are not in it.

   - A path with a name that is not 8.3 is turned into its aliases; a path of
     8.3 names only goes to Windows as it is, unread.
   - FindFirstFile/FindNextFile give the long name (and the alias as the
     alternate name), and leave out LONGNAME.W32 itself.
   - Creating, renaming, copying and deleting keep the file up to date. An
     alias whose file an 8.3 program deleted counts for nothing.
   - Programs using the ANSI functions, 16-bit and MS-DOS programs see the
     aliases; CreateProcessW gives them those in the command line.
   Not for network paths. */

#define LMAP "LONGNAME.W32"

static char lup(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

/* is the n characters at c a name MS-DOS can have? ("." and ".." too) */
static BOOL n83(const char *c, int n)
{
    static const char bad[] = " +,;=[]\"<>|:*?";
    int i, dot = -1, k;
    if (n == 1 && c[0] == '.') return TRUE;
    if (n == 2 && c[0] == '.' && c[1] == '.') return TRUE;
    for (i = 0; i < n; i++) {
        if (c[i] == '.') { if (dot >= 0 || i == 0) return FALSE; dot = i; continue; }
        for (k = 0; bad[k]; k++) if (c[i] == bad[k]) return FALSE;
        if ((unsigned char)c[i] < 32) return FALSE;
    }
    if (dot < 0) return n <= 8;
    return dot <= 8 && n - dot - 1 <= 3;
}
static BOOL haswild(const char *c, int n)
{
    for (; n; n--, c++) if (*c == '*' || *c == '?') return TRUE;
    return FALSE;
}
static BOOL lsep(char c) { return c == '\\' || c == '/'; }

/* the folder's LONGNAME.W32 (dir: its path with the backslash, or "") as a
   string, NULL if none */
static LPSTR lread(const char *dir)
{
    char f[MAX_PATH];
    HANDLE h;
    DWORD n, k;
    LPSTR b;
    if (lstrlenA(dir) + sizeof LMAP > MAX_PATH) return NULL;
    lstrcpyA(f, dir); lstrcatA(f, LMAP);
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL);
    b = n != (DWORD)-1 && n < 0x100000 ? ualloc(n + 1) : NULL;
    if (b) {
        if (!ReadFile(h, b, n, &k, NULL)) k = 0;
        b[k] = 0;
    }
    CloseHandle(h);
    return b;
}
/* the next line of a map: short name and long name (not terminated); NULL at the end */
static const char *lline(const char *p, const char **s, int *sn, const char **l, int *ln)
{
    for (;;) {
        while (*p == '\r' || *p == '\n') p++;
        if (!*p) return NULL;
        *s = p;
        while (*p && *p != '=' && *p != '\r' && *p != '\n') p++;
        if (*p != '=') continue;
        *sn = (int)(p - *s);
        *l = ++p;
        while (*p && *p != '\r' && *p != '\n') p++;
        *ln = (int)(p - *l);
        return p;
    }
}
static BOOL leq(const char *a, int an, const char *b, int bn)
{
    if (an != bn) return FALSE;
    for (; an; an--, a++, b++) if (lup(*a) != lup(*b)) return FALSE;
    return TRUE;
}
/* long -> alias (into o, 13 bytes) and alias -> long in a map */
static BOOL lfind(const char *map, const char *l, int ln, char *o)
{
    const char *s, *x;
    int sn, xn;
    while (map && (map = lline(map, &s, &sn, &x, &xn)) != NULL)
        if (sn < 13 && leq(x, xn, l, ln)) { memcpy(o, s, sn); o[sn] = 0; return TRUE; }
    return FALSE;
}
static BOOL lfindlong(const char *map, const char *a, char *o, int cb)
{
    const char *s, *x;
    int sn, xn, n = lstrlenA(a);
    while (map && (map = lline(map, &s, &sn, &x, &xn)) != NULL)
        if (leq(s, sn, a, n) && xn < cb) { memcpy(o, x, xn); o[xn] = 0; return TRUE; }
    return FALSE;
}

/* names looked up lately, in all processes (changes by programs that do not go
   through here are found out by the file not being there) */
#define LC_N 48
static struct { char dir[100], lng[100], alias[13]; } lc[LC_N];
static int lcnext;
static void lforget(void) { memset(lc, 0, sizeof lc); }

/* the alias of a long name in a folder, FALSE if it has none */
static BOOL lalias(const char *dir, const char *l, int ln, char *o)
{
    LPSTR m;
    BOOL r;
    int i, dn = lstrlenA(dir), abs = dn > 2 && dir[1] == ':' && lsep(dir[2]);
    if (abs && dn < (int)sizeof lc[0].dir && ln < (int)sizeof lc[0].lng)
        for (i = 0; i < LC_N; i++)
            if (lc[i].alias[0] && leq(lc[i].lng, lstrlenA(lc[i].lng), l, ln) && !lstrcmpiA(lc[i].dir, dir)) {
                lstrcpyA(o, lc[i].alias);
                return TRUE;
            }
    m = lread(dir);
    if (!m) return FALSE;
    r = lfind(m, l, ln, o);
    ufree(m);
    if (r && abs && dn < (int)sizeof lc[0].dir && ln < (int)sizeof lc[0].lng) {
        i = lcnext++ % LC_N;
        lstrcpyA(lc[i].dir, dir);
        memcpy(lc[i].lng, l, ln); lc[i].lng[ln] = 0;
        lstrcpyA(lc[i].alias, o);
    }
    return r;
}

/* the folder's map without the alias, and with alias = lng if lng is not NULL.
   Entries whose file is gone are dropped on the way. */
static void lstore(const char *dir, const char *alias, const char *lng)
{
    char f[MAX_PATH], t[MAX_PATH];
    LPSTR m = lread(dir), o;
    const char *p, *s, *l;
    int sn, ln, n, dn = lstrlenA(dir);
    HANDLE h;
    DWORD k;
    if (!m && !lng) return;
    n = (m ? lstrlenA(m) : 0) + 300 + (lng ? lstrlenA(lng) : 0);
    o = ualloc(n);
    if (!o) { if (m) ufree(m); return; }
    n = 0;
    lstrcpyA(t, dir);
    for (p = m; p && (p = lline(p, &s, &sn, &l, &ln)) != NULL; ) {
        if (leq(s, sn, alias, lstrlenA(alias))) continue;
        if (dn + sn < MAX_PATH) {
            memcpy(t + dn, s, sn); t[dn + sn] = 0;
            if (GetFileAttributesA(t) == (DWORD)-1) continue;
        }
        memcpy(o + n, s, sn); n += sn;
        o[n++] = '=';
        memcpy(o + n, l, ln); n += ln;
        o[n++] = '\r'; o[n++] = '\n';
    }
    if (lng) {
        lstrcpyA(o + n, alias); n += lstrlenA(alias);
        o[n++] = '=';
        lstrcpyA(o + n, lng); n += lstrlenA(lng);
        o[n++] = '\r'; o[n++] = '\n';
    }
    lstrcpyA(f, dir); lstrcatA(f, LMAP);
    if (m) SetFileAttributesA(f, FILE_ATTRIBUTE_NORMAL);
    if (!n) DeleteFileA(f);
    else {
        h = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            WriteFile(h, o, n, &k, NULL);
            CloseHandle(h);
            SetFileAttributesA(f, FILE_ATTRIBUTE_HIDDEN);
        }
    }
    ufree(o);
    if (m) ufree(m);
    lforget();
}

/* a new alias for a long name in a folder, VFAT's way: PROGRA~1.LNK */
static BOOL lmake(const char *dir, const char *l, int ln, char *o)
{
    static const char ok[] = "$%'-_@~`!(){}^#&";
    char b[8], e[4], t[MAX_PATH], num[12];
    int i, k, dot = -1, bn = 0, en = 0, q, n;
    for (i = ln - 1; i > 0; i--) if (l[i] == '.') { dot = i; break; }
    for (i = 0; i < ln; i++) {
        char c = lup(l[i]);
        if (i == dot || c == ' ' || c == '.') continue;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (unsigned char)c >= 128)) {
            for (k = 0; ok[k] && ok[k] != c; k++) ;
            if (!ok[k]) c = '_';
        }
        if (dot >= 0 && i > dot) { if (en < 3) e[en++] = c; }
        else if (bn < 6) b[bn++] = c;
    }
    if (!bn) b[bn++] = '_';
    if (lstrlenA(dir) + 14 > MAX_PATH) return FALSE;
    for (q = 1; q < 1000; q++) {
        n = wsprintfA(num, "~%d", q);
        k = bn + n > 8 ? 8 - n : bn;
        memcpy(o, b, k);
        lstrcpyA(o + k, num);
        k += n;
        if (en) { o[k++] = '.'; memcpy(o + k, e, en); k += en; o[k] = 0; }
        lstrcpyA(t, dir); lstrcatA(t, o);
        if (GetFileAttributesA(t) == (DWORD)-1) break;
    }
    return q < 1000;
}

/* what a call is about to make, for ldone */
static struct { char dir[MAX_PATH], alias[14], lng[MAX_PATH]; } lnew;

/* a wide path -> the ANSI path of 8.3 names (o: MAX_PATH bytes).
   mode 0: what is there; 1: the last name may be new (gets an alias, recorded
   by ldone(TRUE) once the call has made it); 2: the last name may hold
   wildcards (left as it is). FALSE, with the last error set: a long name in
   it does not exist. lch is set when a name was changed. */
static BOOL lch;
static BOOL lpath(LPCWSTR w, char *o, int mode)
{
    char in[MAX_PATH], alias[14];
    int i, j, k = 0, n;
    BOOL last;
    lch = FALSE;
    lnew.alias[0] = 0;
    if (!w) { o[0] = 0; return TRUE; }
    n = w2ab(w, -1, in, sizeof in);
    i = 0;
    if (in[0] == '\\' && in[1] == '\\') { lstrcpyA(o, in); return TRUE; }     /* a network path, a pipe ... */
    if (in[0] && in[1] == ':') { o[k++] = in[i++]; o[k++] = in[i++]; }
    while (in[i]) {
        if (lsep(in[i])) { if (k < MAX_PATH - 1) o[k++] = '\\'; i++; continue; }
        for (j = i; in[j] && !lsep(in[j]); j++) ;
        for (n = j; in[n] && lsep(in[n]); n++) ;
        last = !in[n];
        n = j - i;
        if (n > 1 && !(n == 2 && in[i] == '.' && in[i + 1] == '.'))            /* "name." is "name" */
            while (n > 1 && (in[i + n - 1] == '.' || in[i + n - 1] == ' ')) n--;
        if (k + n >= MAX_PATH - 1) { SetLastError(ERROR_INVALID_NAME); return FALSE; }
        if (n83(in + i, n) || haswild(in + i, n)) {
            if (haswild(in + i, n) && (mode != 2 || !last)) { SetLastError(ERROR_INVALID_NAME); return FALSE; }
            memcpy(o + k, in + i, n); k += n;
        } else {
            o[k] = 0;
            if (lalias(o, in + i, n, alias)) {
                lch = TRUE;
                lstrcpyA(o + k, alias); k += lstrlenA(alias);
            } else if (last && mode == 1 && lmake(o, in + i, n, alias)) {
                lch = TRUE;
                lstrcpyA(lnew.dir, o);
                lstrcpyA(lnew.alias, alias);
                memcpy(lnew.lng, in + i, n); lnew.lng[n] = 0;
                lstrcpyA(o + k, alias); k += lstrlenA(alias);
            } else {
                SetLastError(last ? ERROR_FILE_NOT_FOUND : ERROR_PATH_NOT_FOUND);
                return FALSE;
            }
        }
        i = j;
    }
    o[k] = 0;
    return TRUE;
}
/* the call made what lpath(, , 1) gave an alias for */
static void ldone(BOOL made)
{
    if (made && lnew.alias[0]) {
        char d[MAX_PATH], a[14], l[MAX_PATH];
        lstrcpyA(d, lnew.dir); lstrcpyA(a, lnew.alias); lstrcpyA(l, lnew.lng);
        lnew.alias[0] = 0;
        lstore(d, a, l);
    }
    lnew.alias[0] = 0;
}
/* a file or folder (its 8.3 path) is gone: its long name too */
static void lgone(const char *p)
{
    char d[MAX_PATH];
    int n = lstrlenA(p);
    LPSTR m;
    char l[MAX_PATH];
    while (n > 0 && lsep(p[n - 1])) n--;
    while (n > 0 && !lsep(p[n - 1]) && p[n - 1] != ':') n--;
    memcpy(d, p, n); d[n] = 0;
    m = lread(d);
    if (!m) return;
    if (lfindlong(m, p + n, l, sizeof l)) lstore(d, p + n, NULL);
    ufree(m);
}

/* a path parameter as a string to ufree: with its aliases if they exist, else
   as it is (for functions that may be given other things than paths) */
static LPSTR wpa(LPCWSTR w)
{
    char o[MAX_PATH];
    LPSTR a;
    LPCWSTR p;
    DWORD e;
    if (ISATOM(w)) return (LPSTR)w;
    for (p = w; *p && *p != '\\' && *p != '/'; p++) ;
    if (!*p || wlen(w) >= MAX_PATH) return wa(w);
    e = GetLastError();
    if (!lpath(w, o, 0) || !lch) { SetLastError(e); return wa(w); }
    a = ualloc(lstrlenA(o) + 1);
    if (a) lstrcpyA(a, o);
    return a;
}

/* the same for a file that may be made by the call (then ldone) */
static LPSTR wpac(LPCWSTR w)
{
    char o[MAX_PATH];
    LPSTR a;
    LPCWSTR p;
    lnew.alias[0] = 0;
    if (ISATOM(w)) return (LPSTR)w;
    for (p = w; *p && *p != '\\' && *p != '/'; p++) ;
    if (!*p || wlen(w) >= MAX_PATH || !lpath(w, o, 1) || !lch) { lnew.alias[0] = 0; return wa(w); }
    a = ualloc(lstrlenA(o) + 1);
    if (a) lstrcpyA(a, o);
    return a;
}

/* is it more than 8.3 names? (asked by W32SX before it comes here) */
DWORD UAPI H_LongPath(LPCWSTR w, LPSTR o, DWORD mode)
{
    return lpath(w, o, (int)mode) ? 1 : 0;
}
DWORD UAPI H_LongDone(DWORD made) { ldone(made != 0); return 0; }

/* a command line: every full path in it that exists only with aliases gets
   them (quoted: what is in the quotes; else the longest text that is a path) */
static LPSTR lcmd(LPCWSTR w)
{
    int n, i, j, k = 0;
    WCHAR t[MAX_PATH];
    char o[MAX_PATH];
    LPSTR a, r;
    BOOL q = FALSE, any = FALSE;
    DWORD e = GetLastError();
    if (!w) return NULL;
    n = wlen(w);
    a = wa(w);
    if (!a || lstrlenA(a) != n) return a;                  /* double-byte text: left alone */
    r = ualloc(n + 1 + 16 * 14);
    if (!r) return a;
    for (i = 0; i < n; ) {
        if (w[i] == '"') q = !q;
        if (i + 3 < n && w[i + 1] == ':' && w[i + 2] == '\\' && (i == 0 || w[i - 1] == '"' || w[i - 1] == ' ' || w[i - 1] == ',' || w[i - 1] == '=')) {
            for (j = i; j < n && w[j] != '"'; j++) ;
            for (; j > i + 3; j--) {
                if (j - i < MAX_PATH && (j == n || w[j] == '"' || (!q && (w[j] == ' ' || w[j] == ',')))) {
                    memcpy(t, w + i, 2 * (j - i)); t[j - i] = 0;
                    if (lpath(t, o, 0) && lch && GetFileAttributesA(o) != (DWORD)-1) {
                        lstrcpyA(r + k, o); k += lstrlenA(o);
                        i = j;
                        any = TRUE;
                        break;
                    }
                }
            }
            if (j == i) continue;
        }
        if (i < n) r[k++] = a[i++];
    }
    r[k] = 0;
    SetLastError(e);
    if (!any) { ufree(r); return a; }
    ufree(a);
    return r;
}

/* searches that go through a folder with a map, or for a long pattern */
#define LF_N 24
static struct { HANDLE h; DWORD pid; LPSTR map; char pat[MAX_PATH]; } lf[LF_N];
static int lfnext;
static int lfslot(HANDLE h)
{
    int i;
    DWORD pid = GetCurrentProcessId();
    for (i = 0; i < LF_N; i++) if (lf[i].h == h && lf[i].pid == pid) return i;
    return -1;
}
static void lfclear(int i)
{
    if (lf[i].map && lf[i].pid == GetCurrentProcessId()) ufree(lf[i].map);
    lf[i].map = NULL; lf[i].h = NULL; lf[i].pid = 0; lf[i].pat[0] = 0;
}
static BOOL lglob(const char *p, const char *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') {
            while (*p == '*') p++;
            if (!*p) return TRUE;
            if (p[0] == '.' && p[1] == '*' && !p[2]) return TRUE;        /* "x*.*": the dot need not be there */
            for (; *s; s++) if (lglob(p, s)) return TRUE;
            return FALSE;
        }
        if (!*s || (*p != '?' && lup(*p) != lup(*s))) return FALSE;
    }
    return !*s;
}
/* the found file's names; FALSE if the program is not to see it */
static BOOL lfound(LPSTR map, const char *pat, WIN32_FIND_DATAA *a)
{
    char l[MAX_PATH];
    if (map) {
        if (!lstrcmpiA(a->cFileName, LMAP)) return FALSE;
        if (lfindlong(map, a->cFileName, l, sizeof l)) {
            if (lstrlenA(a->cFileName) < 14) lstrcpyA(a->cAlternateFileName, a->cFileName);
            lstrcpyA(a->cFileName, l);
        }
    }
    return !pat[0] || lglob(pat, a->cFileName) || (a->cAlternateFileName[0] && lglob(pat, a->cAlternateFileName));
}
static HANDLE lfirst(LPCWSTR n, WIN32_FIND_DATAA *a)
{
    char p[MAX_PATH], pat[MAX_PATH], c;
    LPSTR map;
    HANDLE h;
    int i, k;
    pat[0] = 0;
    if (!lpath(n, p, 2)) return INVALID_HANDLE_VALUE;
    for (k = lstrlenA(p); k > 0 && !lsep(p[k - 1]) && p[k - 1] != ':'; k--) ;
    if (p[k] == '*' && !p[k + 1]) lstrcpyA(p + k, "*.*");               /* MS-DOS's "*" leaves out names with extensions */
    if (haswild(p + k, lstrlenA(p + k)) && lstrcmpA(p + k, "*.*") && k + 4 < MAX_PATH) {
        /* not an 8.3 pattern, or in a folder of long names: all files, matched here */
        int m = 0, x, dots = 0, ext = 0, base = 0;
        for (x = k; p[x]; x++) {
            if (p[x] == '.') dots++;
            else if (dots) ext++;
            else base++;
            if (p[x] == ' ' || p[x] == '+' || p[x] == ',' || p[x] == ';' || p[x] == '=' || p[x] == '[' || p[x] == ']') m = 1;
        }
        if (dots > 1 || base > 8 || ext > 3) m = 1;
        if (!m) {
            char s[MAX_PATH];
            lstrcpynA(s, p, k + 1);
            lstrcatA(s, LMAP);
            m = GetFileAttributesA(s) != (DWORD)-1;
        }
        if (m) { lstrcpyA(pat, p + k); lstrcpyA(p + k, "*.*"); }
    }
    h = FindFirstFileA(p, a);
    if (h == INVALID_HANDLE_VALUE) return h;
    c = p[k]; p[k] = 0;
    map = lread(p);
    p[k] = c;
    if ((i = lfslot(h)) >= 0) lfclear(i);
    while (!lfound(map, pat, a))
        if (!FindNextFileA(h, a)) {
            FindClose(h);
            if (map) ufree(map);
            SetLastError(ERROR_FILE_NOT_FOUND);
            return INVALID_HANDLE_VALUE;
        }
    if (!map && !pat[0]) return h;
    for (i = 0; i < LF_N && lf[i].h; i++) ;
    if (i == LF_N) { i = lfnext++ % LF_N; lfclear(i); }
    lf[i].h = h; lf[i].pid = GetCurrentProcessId(); lf[i].map = map;
    lstrcpyA(lf[i].pat, pat);
    return h;
}
static BOOL lnext(HANDLE h, WIN32_FIND_DATAA *a)
{
    int i = lfslot(h);
    for (;;) {
        if (!FindNextFileA(h, a)) {
            if (i >= 0) lfclear(i);
            return FALSE;
        }
        if (i < 0 || lfound(lf[i].map, lf[i].pat, a)) return TRUE;
    }
}
static void lf_freeproc(void)
{
    int i;
    DWORD pid = GetCurrentProcessId();
    for (i = 0; i < LF_N; i++) if (lf[i].pid == pid) { lf[i].map = NULL; lf[i].h = NULL; lf[i].pid = 0; lf[i].pat[0] = 0; }
}

/* a folder with nothing but its LONGNAME.W32 in it: that goes first */
static void lempty(const char *p)
{
    char s[MAX_PATH];
    WIN32_FIND_DATAA a;
    HANDLE h;
    int n = lstrlenA(p);
    BOOL other = FALSE, map = FALSE;
    if (n + 14 >= MAX_PATH) return;
    lstrcpyA(s, p); lstrcatA(s, "\\*.*");
    h = FindFirstFileA(s, &a);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!lstrcmpiA(a.cFileName, LMAP)) map = TRUE;
        else if (lstrcmpA(a.cFileName, ".") && lstrcmpA(a.cFileName, "..")) other = TRUE;
    } while (!other && FindNextFileA(h, &a));
    FindClose(h);
    if (other || !map) return;
    lstrcpyA(s + n + 1, LMAP);
    SetFileAttributesA(s, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(s);
    lforget();
}
