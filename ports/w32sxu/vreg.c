/* vreg.c - HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE and HKEY_USERS for Win32s
   (included by reg.c).

   Win32s has one registry tree, Windows 3.1's REG.DAT (HKEY_CLASSES_ROOT),
   whose keys hold one unnamed string each. Win32 programs keep their settings
   in the other trees, in named values of several types (NT 4.0 Program
   Manager its groups, as binary values). These three trees live here, in
   WIN32REG.INI in the Windows directory:

     [HKCU\Software\Microsoft\Some Program]   one section per key
     *=1                                       the key exists
     *sub=Settings|Recent                      its subkeys (Windows 3.1's
                                               profile functions cannot list
                                               sections)
     @=1:4F6E6500                              the unnamed value
     Size=4:40010000                           named values: type, then the
                                               data in hexadecimal
     Groups=3:*R0001A2F.DAT                    more than VBIG bytes: in that
                                               file, in WIN32REG beside the INI

   Keys of these trees have handles VK_BASE + n; the predefined handles are
   their roots. HKEY_CLASSES_ROOT stays in REG.DAT. Strings are kept as ANSI;
   the Unicode functions convert.

   REG.DAT's keys hold one unnamed string each, but Win32 programs also keep
   named values under HKEY_CLASSES_ROOT (EditFlags, NeverShowExt,
   ThreadingModel ...). Those live in WIN32CR.INI, in sections [HKCR\key], as
   above but without * and *sub (the keys themselves are REG.DAT's). REG.DAT
   gives its keys' handles; which key a handle is, is noted when it is opened
   (crnote, from W32SX's wrappers). */

#define VK_BASE 0xC1E00000u
#define VK_MAX  64
#define VPATH   512
static char *vk[VK_MAX];
static char vfile[MAX_PATH], vfilec[MAX_PATH];

/* the key of a REG.DAT handle, as noted when it was opened. Windows 3.1 gives
   a key the same handle however often it is opened, so the last note counts;
   the oldest is dropped when the table is full. */
#define CR_N 96
static struct { HKEY h; DWORD used; char p[180]; } cr[CR_N];
static DWORD crclock;
static const char *crpath(HKEY h)
{
    int i;
    if ((DWORD)h == 0x80000000u || (DWORD)h == 1) return "HKCR";
    if (!h) return NULL;
    for (i = 0; i < CR_N; i++)
        if (cr[i].h == h) { cr[i].used = ++crclock; return cr[i].p; }
    return NULL;
}
static BOOL vjoin(char *d, const char *base, const char *sub);
static void crnote(HKEY parent, LPCSTR sub, HKEY h)
{
    char p[VPATH];
    const char *b = crpath(parent);
    int i, o = 0;
    if (!h || (DWORD)h == 1 || (DWORD)h >= 0x80000000u) return;
    if (!b || !vjoin(p, b, sub) || lstrlenA(p) >= (int)sizeof cr[0].p) p[0] = 0;
    for (i = 0; i < CR_N; i++) {
        if (cr[i].h == h) { o = i; break; }
        if (cr[i].used < cr[o].used) o = i;
    }
    if (!p[0]) {                                    /* unknown: forget the old note */
        if (i < CR_N) { cr[i].h = NULL; cr[i].used = 0; }
        return;
    }
    cr[o].h = h;
    cr[o].used = ++crclock;
    lstrcpyA(cr[o].p, p);
}

static const char *vroot(HKEY h)
{
    DWORD i;
    switch ((DWORD)h) {
    case 0x80000001u: return "HKCU";
    case 0x80000002u: return "HKLM";
    case 0x80000003u: return "HKU";
    }
    i = (DWORD)h - VK_BASE;
    return i < VK_MAX ? vk[i] : NULL;
}
static BOOL isvkey(HKEY h) { return vroot(h) != NULL; }
/* the key's section: one of the three trees', or HKEY_CLASSES_ROOT's */
static const char *vsec(HKEY h)
{
    const char *p = vroot(h);
    return p ? p : crpath(h);
}
static const char *vini(void)
{
    if (!vfile[0]) {
        GetWindowsDirectoryA(vfile, MAX_PATH - 16);
        lstrcatA(vfile, "\\WIN32REG.INI");
    }
    return vfile;
}
static const char *vinis(const char *sec)           /* the file a section is in */
{
    if (sec[0] != 'H' || sec[1] != 'K' || sec[2] != 'C' || sec[3] != 'R') return vini();
    if (!vfilec[0]) {
        GetWindowsDirectoryA(vfilec, MAX_PATH - 16);
        lstrcatA(vfilec, "\\WIN32CR.INI");
    }
    return vfilec;
}

/* base + "\" + sub, without doubled or trailing backslashes */
static BOOL vjoin(char *d, const char *base, const char *sub)
{
    int n = lstrlenA(base), m;
    if (n >= VPATH) return FALSE;
    lstrcpyA(d, base);
    if (sub) {
        while (*sub == '\\') sub++;
        m = lstrlenA(sub);
        if (m) {
            if (n + 1 + m >= VPATH) return FALSE;
            d[n++] = '\\';
            lstrcpyA(d + n, sub);
            n += m;
        }
    }
    while (n > 0 && d[n - 1] == '\\') d[--n] = 0;
    return TRUE;
}
static int vgets(const char *sec, const char *ent, char *b, int n);
static int vgeti(const char *sec, const char *ent);
static BOOL vputs(const char *sec, const char *ent, const char *val);
static BOOL isroot(const char *p) { return !lstrcmpiA(p, "HKCU") || !lstrcmpiA(p, "HKLM") || !lstrcmpiA(p, "HKU"); }
static BOOL vexists(const char *p) { return isroot(p) || vgeti(p, "*") == 1; }

/* the subkey list "a|b|c" of a key */
static int vsubs(const char *p, char *b, int n)
{
    return vgets(p, "*sub", b, n);
}
static char up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
/* A read cache of WIN32REG.INI, shared by all processes (as W32SXU's data is):
   Windows 3.1 keeps only the last INI file it read in memory, so a program
   that reads WIN.INI between registry calls (NewShell's Explorer does, all
   the time) had the file parsed or read from disk again for every value.
   Section + entry -> value (up to 255 characters; absent ones too, which
   most of Explorer's queries are); any write through here empties it. */
#define VC_N 256
static struct { DWORD gen; int len; char sec[128]; char ent[48]; char val[256]; } vc[VC_N];
static DWORD vgen = 1;
static unsigned vhash(const char *a, const char *b)
{
    unsigned h = 5381;
    for (; *a; a++) h = h * 33 + (unsigned char)up(*a);
    h = h * 33 + 1;
    for (; *b; b++) h = h * 33 + (unsigned char)up(*b);
    return h % VC_N;
}
static int vgets(const char *sec, const char *ent, char *b, int n)
{
    int k;
    unsigned h;
    if (!ent || n < 2 || lstrlenA(sec) >= (int)sizeof vc[0].sec || lstrlenA(ent) >= (int)sizeof vc[0].ent)
        return GetPrivateProfileStringA(sec, ent, "", b, n, vinis(sec));
    h = vhash(sec, ent);
    if (vc[h].gen == vgen && !lstrcmpiA(vc[h].sec, sec) && !lstrcmpiA(vc[h].ent, ent) && vc[h].len < n) {
        memcpy(b, vc[h].val, vc[h].len + 1);
        return vc[h].len;
    }
    k = GetPrivateProfileStringA(sec, ent, "", b, n, vinis(sec));
    if (k < n - 1 && k < (int)sizeof vc[0].val) {
        vc[h].gen = vgen; vc[h].len = k;
        lstrcpyA(vc[h].sec, sec); lstrcpyA(vc[h].ent, ent);
        memcpy(vc[h].val, b, k + 1);
    }
    return k;
}
static int vgeti(const char *sec, const char *ent)
{
    char t[16];
    int v = 0, i;
    if (!vgets(sec, ent, t, sizeof t)) return 0;
    for (i = 0; t[i] >= '0' && t[i] <= '9'; i++) v = v * 10 + t[i] - '0';
    return v;
}
static BOOL vputs(const char *sec, const char *ent, const char *val)
{
    vgen++;
    return WritePrivateProfileStringA(sec, ent, val, vinis(sec));
}

static BOOL inlist(const char *l, const char *name)
{
    int k = lstrlenA(name);
    while (*l) {
        const char *e = l;
        while (*e && *e != '|') e++;
        if (e - l == k) {
            int i;
            for (i = 0; i < k && up(l[i]) == up(name[i]); i++) ;
            if (i == k) return TRUE;
        }
        l = *e ? e + 1 : e;
    }
    return FALSE;
}
static void vaddsub(const char *parent, const char *name)
{
    char *b = ualloc(4200);
    int n;
    if (!b) return;
    n = vsubs(parent, b, 4096);
    if (!inlist(b, name) && n + lstrlenA(name) + 2 < 4096) {
        if (n) b[n++] = '|';
        lstrcpyA(b + n, name);
        vputs(parent, "*sub", b);
    }
    ufree(b);
}
static void vdelsub(const char *parent, const char *name)
{
    char *b = ualloc(4200), *o, *l;
    int k = lstrlenA(name);
    if (!b) return;
    vsubs(parent, b, 4096);
    o = l = b;
    while (*l) {
        char *e = l;
        int i;
        while (*e && *e != '|') e++;
        for (i = 0; e - l == k && i < k && up(l[i]) == up(name[i]); i++) ;
        if (!(e - l == k && i == k)) {
            if (o != b) *o++ = '|';
            while (l < e) *o++ = *l++;
        }
        l = *e ? e + 1 : e;
    }
    *o = 0;
    vputs(parent, "*sub", b[0] ? b : NULL);
    ufree(b);
}
/* makes every missing key of the path, listing each in its parent */
static void vcreate(const char *p)
{
    char q[VPATH], par[VPATH];
    int i, j;
    for (i = 0; ; i++) {
        if (p[i] == '\\' || !p[i]) {
            lstrcpynA(q, p, i + 1);                 /* the path up to here */
            if (!isroot(q) && !vexists(q)) {
                for (j = i; j > 0 && q[j - 1] != '\\'; j--) ;
                lstrcpynA(par, q, j);               /* its parent, without the backslash */
                vputs(q, "*", "1");
                vaddsub(par, q + j);
            }
        }
        if (!p[i]) break;
    }
}
static LONG vhandle(const char *p, PHKEY r)
{
    int i;
    for (i = 0; i < VK_MAX && vk[i]; i++) ;
    if (i == VK_MAX) return ERROR_TOO_MANY_OPEN_FILES;
    vk[i] = ualloc(lstrlenA(p) + 1);
    if (!vk[i]) return ERROR_NOT_ENOUGH_MEMORY;
    lstrcpyA(vk[i], p);
    *r = (HKEY)(VK_BASE + i);
    return ERROR_SUCCESS;
}

/* ---- the version a program is told (COMPAT.INI, see W32SX's verlie.c), also in the
   registry: HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion for an NT profile
   (CurrentVersion, CurrentBuildNumber, CurrentBuild, CSDVersion, ProductName) and
   ...\Windows\CurrentVersion for a Windows 9x one (VersionNumber, Version,
   SubVersionNumber, ProductName). Other values come from WIN32REG.INI as before. ---- */
static int vverkey(const char *p)
{
    if (!lstrcmpiA(p, "HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion")) return 2;
    if (!lstrcmpiA(p, "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion")) return 1;
    return 0;
}
static void vfield(const char *s, int k, char *o, int n)
{
    int i = 0;
    for (; k && *s; s++) if (*s == '|') k--;
    while (*s && *s != '|' && i < n - 1) o[i++] = *s++;
    o[i] = 0;
}
/* the program's profile when its platform is that of key kind k (1 9x, 2 NT) */
static BOOL vprof(int k, char *prof, int n)
{
    char path[MAX_PATH], ini[MAX_PATH], f[8];
    const char *b, *s;
    int m;
    prof[0] = 0;
    if (!GetModuleFileNameA(NULL, path, sizeof path)) path[0] = 0;
    for (b = s = path; *s; s++) if (*s == '\\' || *s == ':') b = s + 1;
    m = GetWindowsDirectoryA(ini, MAX_PATH - 12);
    if (m > 0 && ini[m - 1] != '\\') ini[m++] = '\\';
    lstrcpyA(ini + m, "COMPAT.INI");
    if (path[0]) GetPrivateProfileStringA("Programs", path, "", prof, n, ini);
    if (!prof[0] && *b) GetPrivateProfileStringA("Programs", b, "", prof, n, ini);
    if (!prof[0]) GetPrivateProfileStringA("Defaults", "Win32", "", prof, n, ini);
    vfield(prof, 2, f, sizeof f);
    return f[0] == (k == 2 ? '2' : '1');
}
/* the product name: the profile's name without its service pack ("Windows XP SP3" ->
   "Microsoft Windows XP"); without "Microsoft " for the 9x Version value */
static void vprodname(const char *prof, char *o, int ms)
{
    char nm[80];
    int i;
    vfield(prof, 0, nm, sizeof nm);
    for (i = lstrlenA(nm); i > 3; i--)
        if (nm[i - 1] == ' ' && (nm[i] == 'S' && nm[i + 1] == 'P' || !lstrcmpiA(nm + i, "Second Edition") ||
                                 !lstrcmpiA(nm + i, "OSR2"))) { nm[i - 1] = 0; i = lstrlenA(nm) + 1; }
    lstrcpyA(o, ms ? "Microsoft " : "");
    lstrcatA(o, nm);
}
static BOOL vverval(const char *key, LPCSTR name, LPDWORD type, LPBYTE d, LPDWORD cb, LONG *r)
{
    char prof[300], v[96], ver[40];
    int k = vverkey(key);
    DWORD n;
    if (!k || !name || !vprof(k, prof, sizeof prof)) return FALSE;
    vfield(prof, 1, ver, sizeof ver);                   /* major.minor.build */
    v[0] = 0;
    if (k == 2) {
        if (!lstrcmpiA(name, "CurrentVersion")) {
            int i, dots = 0;
            for (i = 0; ver[i] && i < 40; i++) { if (ver[i] == '.' && ++dots == 2) break; v[i] = ver[i]; }
            v[i] = 0;
        } else if (!lstrcmpiA(name, "CurrentBuildNumber") || !lstrcmpiA(name, "CurrentBuild")) {
            const char *s = ver;
            int dots = 0;
            for (; *s && dots < 2; s++) if (*s == '.') dots++;
            lstrcpyA(v, s);
        } else if (!lstrcmpiA(name, "CSDVersion")) vfield(prof, 4, v, sizeof v);
        else if (!lstrcmpiA(name, "ProductName")) vprodname(prof, v, 1);
        else return FALSE;
    } else {
        if (!lstrcmpiA(name, "VersionNumber")) {       /* 4.10.2222: the minor in two digits */
            const char *s = ver;
            int i = 0;
            while (*s && *s != '.') v[i++] = *s++;
            if (*s == '.') { v[i++] = *s++; if (s[0] && s[1] == '.') v[i++] = '0'; }
            while (*s && i < 40) v[i++] = *s++;
            v[i] = 0;
        } else if (!lstrcmpiA(name, "Version")) vprodname(prof, v, 0);
        else if (!lstrcmpiA(name, "SubVersionNumber")) vfield(prof, 4, v, sizeof v);
        else if (!lstrcmpiA(name, "ProductName")) vprodname(prof, v, 1);
        else return FALSE;
    }
    if (!v[0] && lstrcmpiA(name, "SubVersionNumber")) { *r = ERROR_FILE_NOT_FOUND; return TRUE; }
    n = (DWORD)lstrlenA(v) + 1;
    if (type) *type = REG_SZ;
    if (!d) *r = ERROR_SUCCESS;
    else if (!cb || *cb < n) *r = ERROR_MORE_DATA;
    else { memcpy(d, v, n); *r = ERROR_SUCCESS; }
    if (cb) *cb = n;
    return TRUE;
}

static LONG vopen(HKEY h, LPCSTR sub, PHKEY r)
{
    char p[VPATH];
    if (!r) return ERROR_INVALID_PARAMETER;
    if (!vjoin(p, vroot(h), sub)) return ERROR_INVALID_PARAMETER;
    if (!vexists(p)) {
        char prof[300];
        int k = vverkey(p);
        if (!k || !vprof(k, prof, sizeof prof)) return ERROR_FILE_NOT_FOUND;   /* told it is there */
    }
    return vhandle(p, r);
}
static LONG vcreatekey(HKEY h, LPCSTR sub, PHKEY r, LPDWORD disp)
{
    char p[VPATH];
    if (!r) return ERROR_INVALID_PARAMETER;
    if (!vjoin(p, vroot(h), sub)) return ERROR_INVALID_PARAMETER;
    if (disp) *disp = vexists(p) ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
    vcreate(p);
    return vhandle(p, r);
}
static LONG vclose(HKEY h)
{
    DWORD i = (DWORD)h - VK_BASE;
    if (i < VK_MAX && vk[i]) { ufree(vk[i]); vk[i] = NULL; }
    return ERROR_SUCCESS;
}
/* Values of more than VBIG bytes (NT 4.0 Program Manager's groups: tens of
   KB) live in files of their own: Windows 3.1's profile functions are not
   made for lines that long. */
#define VBIG 512
static void vfpath(char *d, const char *f)       /* WIN32REG.INI -> WIN32REG\f */
{
    lstrcpyA(d, vini());
    d[lstrlenA(d) - 4] = 0;
    if (f) { lstrcatA(d, "\\"); lstrcatA(d, f); }
}
/* the side file an entry names, if any (into f) */
static BOOL vsidefile(const char *sec, const char *ent, char *f)
{
    char b[64], *q;
    if (!vgets(sec, ent, b, sizeof b)) return FALSE;
    for (q = b; *q >= '0' && *q <= '9'; q++) ;
    if (q[0] != ':' || q[1] != '*') return FALSE;
    vfpath(f, q + 2);
    return TRUE;
}
static void vdropfile(const char *sec, const char *ent)
{
    char f[MAX_PATH];
    if (vsidefile(sec, ent, f)) DeleteFileA(f);
}
static void vdropall(const char *sec)
{
    char *b = ualloc(16400), *l;
    if (!b) return;
    GetPrivateProfileStringA(sec, NULL, "", b, 16384, vinis(sec));
    for (l = b; *l; l += lstrlenA(l) + 1) if (*l != '*') vdropfile(sec, l);
    ufree(b);
}
static LONG vdelete(HKEY h, LPCSTR sub)
{
    char p[VPATH], b[8];
    int j;
    if (!sub || !*sub || !vjoin(p, vroot(h), sub)) return ERROR_ACCESS_DENIED;
    if (!vexists(p)) return ERROR_FILE_NOT_FOUND;
    if (vsubs(p, b, sizeof b)) return ERROR_ACCESS_DENIED;          /* has subkeys (as NT) */
    vdropall(p);
    vputs(p, NULL, NULL);
    for (j = lstrlenA(p); j > 0 && p[j - 1] != '\\'; j--) ;
    if (j > 0) {
        p[j - 1] = 0;
        vdelsub(p, p + j);
    }
    return ERROR_SUCCESS;
}
static LONG venumkey(HKEY h, DWORD i, LPSTR name, DWORD cch, DWORD *len)
{
    char *b = ualloc(4200), *l, *e;
    LONG r = ERROR_NO_MORE_ITEMS;
    if (!b) return ERROR_NOT_ENOUGH_MEMORY;
    vsubs(vroot(h), b, 4096);
    for (l = b; *l; l = *e ? e + 1 : e) {
        for (e = l; *e && *e != '|'; e++) ;
        if (i-- == 0) {
            DWORD n = (DWORD)(e - l);
            if (len) *len = n;
            if (!name || cch <= n) r = ERROR_MORE_DATA;
            else { lstrcpynA(name, l, n + 1); r = ERROR_SUCCESS; }
            break;
        }
    }
    ufree(b);
    return r;
}

/* values */
static const char *ventry(LPCSTR n) { return n && *n ? n : "@"; }
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static LONG vsetvalue(HKEY h, LPCSTR name, DWORD type, CONST BYTE *d, DWORD cb)
{
    static const char hx[] = "0123456789ABCDEF";
    const char *sec = vsec(h);
    char *b;
    DWORD i, o;
    if (!sec) return ERROR_ACCESS_DENIED;
    vdropfile(sec, ventry(name));
    if (cb > VBIG) {
        static DWORD seq;
        char f[MAX_PATH], e[48];
        HANDLE fh = INVALID_HANDLE_VALUE;
        int k;
        vfpath(f, NULL);
        CreateDirectoryA(f, NULL);
        if (!seq) seq = GetTickCount();
        for (k = 0; k < 100 && fh == INVALID_HANDLE_VALUE; k++) {
            wsprintfA(e, "R%07lX.DAT", ++seq & 0xFFFFFFF);
            vfpath(f, e);
            fh = CreateFileA(f, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        }
        if (fh == INVALID_HANDLE_VALUE) return ERROR_ACCESS_DENIED;
        i = 0;
        WriteFile(fh, d, cb, &i, NULL);
        CloseHandle(fh);
        if (i != cb) { DeleteFileA(f); return ERROR_WRITE_FAULT; }
        wsprintfA(f, "%lu:*%s", type, (LPSTR)e);
        vputs(sec, ventry(name), f);
        return ERROR_SUCCESS;
    }
    b = ualloc(cb * 2 + 16);
    if (!b) return ERROR_NOT_ENOUGH_MEMORY;
    o = wsprintfA(b, "%lu:", type);
    for (i = 0; i < cb; i++) { b[o++] = hx[d[i] >> 4]; b[o++] = hx[d[i] & 15]; }
    b[o] = 0;
    vputs(sec, ventry(name), b);
    ufree(b);
    return ERROR_SUCCESS;
}
static LONG vqueryvalue(HKEY h, LPCSTR name, LPDWORD type, LPBYTE d, LPDWORD cb)
{
    const char *sec = vsec(h);
    char *b, *p;
    DWORD t = 0, n = 0, i;
    LONG r;
    if (!sec) return ERROR_FILE_NOT_FOUND;
    if (vverval(sec, name, type, d, cb, &r)) return r;
    b = ualloc(32800);
    if (!b) return ERROR_NOT_ENOUGH_MEMORY;
    if (!vgets(sec, ventry(name), b, 32768) || !b[0]) {
        ufree(b);
        return ERROR_FILE_NOT_FOUND;
    }
    for (p = b; *p >= '0' && *p <= '9'; p++) t = t * 10 + (DWORD)(*p - '0');
    if (*p == ':') p++;
    if (type) *type = t;
    if (*p == '*') {                                   /* in a side file */
        char f[MAX_PATH];
        HANDLE fh;
        vfpath(f, p + 1);
        fh = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        ufree(b);
        if (fh == INVALID_HANDLE_VALUE) return ERROR_FILE_NOT_FOUND;
        n = GetFileSize(fh, NULL);
        if (!d) r = ERROR_SUCCESS;
        else if (!cb || *cb < n) r = ERROR_MORE_DATA;
        else {
            i = 0;
            ReadFile(fh, d, n, &i, NULL);
            r = i == n ? ERROR_SUCCESS : ERROR_READ_FAULT;
        }
        CloseHandle(fh);
        if (cb) *cb = n;
        return r;
    }
    n = (DWORD)lstrlenA(p) / 2;
    if (!d) r = ERROR_SUCCESS;
    else if (!cb || *cb < n) r = ERROR_MORE_DATA;
    else {
        for (i = 0; i < n; i++) d[i] = (BYTE)(hexv(p[2 * i]) * 16 + hexv(p[2 * i + 1]));
        r = ERROR_SUCCESS;
    }
    if (cb) *cb = n;
    ufree(b);
    return r;
}
static LONG vdelvalue(HKEY h, LPCSTR name)
{
    DWORD t;
    if (vqueryvalue(h, name, &t, NULL, NULL) != ERROR_SUCCESS) return ERROR_FILE_NOT_FOUND;
    vdropfile(vsec(h), ventry(name));
    vputs(vsec(h), ventry(name), NULL);
    return ERROR_SUCCESS;
}
/* the i-th value name ("" for the unnamed one); entries starting with * are ours */
static LONG venumname(HKEY h, DWORD i, char *name, DWORD cch, DWORD *len)
{
    const char *sec = vsec(h);
    char *b = ualloc(16400), *l;
    LONG r = ERROR_NO_MORE_ITEMS;
    if (!b) return ERROR_NOT_ENOUGH_MEMORY;
    if (!sec) { ufree(b); return r; }
    GetPrivateProfileStringA(sec, NULL, "", b, 16384, vinis(sec));
    for (l = b; *l; l += lstrlenA(l) + 1) {
        const char *n;
        DWORD k;
        if (*l == '*') continue;
        if (i-- != 0) continue;
        n = lstrcmpA(l, "@") ? l : "";
        k = (DWORD)lstrlenA(n);
        if (len) *len = k;
        if (!name || cch <= k) r = ERROR_MORE_DATA;
        else { lstrcpyA(name, n); r = ERROR_SUCCESS; }
        break;
    }
    ufree(b);
    return r;
}
static void vvalinfo(HKEY h, DWORD *nval, DWORD *maxval, DWORD *maxdata)
{
    char n[VPATH];
    DWORD i, k, cb;
    *nval = *maxval = *maxdata = 0;
    for (i = 0; venumname(h, i, n, sizeof n, &k) == ERROR_SUCCESS; i++) {
        (*nval)++;
        if (k > *maxval) *maxval = k;
        if (vqueryvalue(h, n, NULL, NULL, &cb) == ERROR_SUCCESS && cb > *maxdata) *maxdata = cb;
    }
}
static LONG vinfo(HKEY h, LPDWORD nsub, LPDWORD maxsub, LPDWORD nval, LPDWORD maxval, LPDWORD maxdata)
{
    DWORD i, k, ms = 0, mv, md, nv;
    for (i = 0; venumkey(h, i, NULL, 0, &k) != ERROR_NO_MORE_ITEMS; i++) if (k > ms) ms = k;
    if (nsub) *nsub = i;
    if (maxsub) *maxsub = ms;
    vvalinfo(h, &nv, &mv, &md);
    if (nval) *nval = nv;
    if (maxval) *maxval = mv;
    if (maxdata) *maxdata = md;
    return ERROR_SUCCESS;
}

/* ---------------------------------------- ANSI entry points for W32SX's
   wrappers of Win32s's registry functions (handles of these three trees) */
LONG UAPI H_RegOpenKeyA(HKEY h, LPCSTR s, PHKEY r) { return vopen(h, s, r); }
LONG UAPI H_RegCreateKeyA(HKEY h, LPCSTR s, PHKEY r) { return vcreatekey(h, s, r, NULL); }
LONG UAPI H_RegCreateKeyExA(HKEY h, LPCSTR s, LPDWORD disp, PHKEY r) { return vcreatekey(h, s, r, disp); }
LONG UAPI H_RegDeleteKeyA(HKEY h, LPCSTR s) { return vdelete(h, s); }
LONG UAPI H_RegCloseKey(HKEY h) { return vclose(h); }
LONG UAPI H_RegEnumKeyA(HKEY h, DWORD i, LPSTR n, DWORD c) { return venumkey(h, i, n, c, NULL); }
LONG UAPI H_RegQueryValueExA(HKEY h, LPCSTR n, LPDWORD t, LPBYTE d, LPDWORD c) { return vqueryvalue(h, n, t, d, c); }
LONG UAPI H_RegSetValueExA(HKEY h, LPCSTR n, DWORD t, CONST BYTE *d, DWORD c) { return vsetvalue(h, n, t, d, c); }
/* HKEY_CLASSES_ROOT: W32SX's wrappers of the open functions note the handle;
   before a key is deleted (with its subkeys, as Windows 3.1 does), the named
   values of all of them go */
LONG UAPI H_RegNote(HKEY h, LPCSTR s, HKEY r) { crnote(h, s, r); return 0; }
static void crdrop(HKEY h, const char *path, int depth)
{
    char n[128], p[VPATH], b[4];
    HKEY k;
    DWORD i;
    if (GetPrivateProfileStringA(path, NULL, "", b, sizeof b, vinis(path))) {
        vdropall(path);
        vputs(path, NULL, NULL);
    }
    if (depth > 12) return;
    for (i = 0; RegEnumKeyA(h, i, n, sizeof n) == ERROR_SUCCESS; i++) {
        if (!vjoin(p, path, n) || RegOpenKeyA(h, n, &k) != ERROR_SUCCESS) continue;
        crdrop(k, p, depth + 1);
        RegCloseKey(k);
    }
}
LONG UAPI H_RegDrop(HKEY h, LPCSTR s)
{
    char p[VPATH];
    const char *b = crpath(h);
    HKEY k;
    if (!s || !*s || !b || !vjoin(p, b, s)) return 0;
    if (GetFileAttributesA(vinis("HKCR")) == (DWORD)-1) return 0;
    if (RegOpenKeyA(h, s, &k) != ERROR_SUCCESS) return 0;
    crdrop(k, p, 0);
    RegCloseKey(k);
    return 0;
}
/* the Windows 3.1 forms: the unnamed string value of a subkey */
LONG UAPI H_RegQueryValueA(HKEY h, LPCSTR s, LPSTR v, PLONG n)
{
    HKEY k;
    DWORD t, c = n ? (DWORD)*n : 0;
    LONG r = vopen(h, s, &k);
    if (r != ERROR_SUCCESS) return r;
    r = vqueryvalue(k, NULL, &t, (LPBYTE)v, n ? &c : NULL);
    if (r == ERROR_FILE_NOT_FOUND) {                     /* no value: "" */
        r = ERROR_SUCCESS;
        c = 1;
        if (v && n && *n > 0) v[0] = 0;
    }
    if (n) *n = (LONG)c;
    vclose(k);
    return r;
}
LONG UAPI H_RegSetValueA(HKEY h, LPCSTR s, DWORD t, LPCSTR v, DWORD n)
{
    HKEY k;
    LONG r = vcreatekey(h, s, &k, NULL);
    (void)t; (void)n;
    if (r != ERROR_SUCCESS) return r;
    r = vsetvalue(k, NULL, REG_SZ, (CONST BYTE *)(v ? v : ""), (DWORD)lstrlenA(v ? v : "") + 1);
    vclose(k);
    return r;
}
