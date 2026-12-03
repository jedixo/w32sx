/* net.c: the network (MPR) functions NT 4.0 File Manager uses, on Windows for
   Workgroups' network. Win32s takes MPR.DLL as one of W32SCOMB.DLL's names
   and of its WNet functions has only WNetAddConnectionA, WNetCancelConnectionA
   and WNetGetConnectionA; the others are stubs.

   - The Connect / Disconnect Network Drive dialogs are WfW's own (16-bit
     USER's WNetConnectDialog / WNetDisconnectDialog, which its network driver
     answers), called through W32SX16.DLL (x16(), kernel.c).
   - Connections (WNetGetConnection2W/W, WNetOpenEnumW/EnumResourceW for the
     connected drives) come from Win32s's WNetGetConnectionA.
   - NT File Manager offers its network commands only when the registry names
     a network provider (HKLM\System\CurrentControlSet\Control\NetworkProvider
     \Order, ProviderOrder): netprovider() puts it in W32SXU's registry when
     WfW's network is there (WNetGetCaps(WNNC_NET_TYPE) not 0), and takes it
     away when it is not. */

typedef struct { LPWSTR lpRemoteName, lpProvider; } WNETCONNINFO;   /* NT's WNET_CONNECTIONINFO */
static const WCHAR provider[] = { 'M','i','c','r','o','s','o','f','t',' ','W','i','n','d','o','w','s',' ',
                                  'N','e','t','w','o','r','k',0 };



/* is WfW's network there (16-bit WNetGetCaps(WNNC_NET_TYPE))? */
static BOOL wfwnet(void)
{
    memset(&x16b, 0, sizeof x16b);
    x16b.ax = 2;                                        /* WNNC_NET_TYPE */
    return x16(4) && (x16b.ax & 0xFF00) != 0;
}

/* NT File Manager's test: the provider order in HKLM */
static const char netorder[] = "System\\CurrentControlSet\\Control\\NetworkProvider\\Order";
/* NT File Manager offers Share As / Stop Sharing only when this key exists
   (NT's Server service): W32SXU adds it when WfW's network runs with file
   sharing on (SYSTEM.INI [network] FileSharing=Yes); the commands come from
   NTSX (ShareCreate / ShareStop: WfW's own sharing dialogs) */
static const char netserver[] = "System\\CurrentControlSet\\Services\\LanmanServer";
static void netprovider(HKEY h, LPCSTR sub)
{
    static DWORD done[8];
    DWORD me = GetCurrentProcessId();
    HKEY k;
    char yes[8];
    int i;
    if (h != HKEY_LOCAL_MACHINE || !sub || (lstrcmpiA(sub, netorder) && lstrcmpiA(sub, netserver))) return;
    for (i = 0; i < 8; i++) if (done[i] == me) return;     /* once per process */
    for (i = 0; i < 8 && done[i]; i++) ;
    done[i & 7] = me;
    if (wfwnet()) {
        if (vcreatekey(h, netorder, &k, NULL) == ERROR_SUCCESS) {
            vsetvalue(k, "ProviderOrder", REG_SZ, (CONST BYTE *)"LanmanWorkstation", 18);
            vclose(k);
        }
        GetPrivateProfileStringA("network", "FileSharing", "No", yes, sizeof yes, "SYSTEM.INI");
        if (!lstrcmpiA(yes, "Yes") || !lstrcmpiA(yes, "1") || !lstrcmpiA(yes, "True")) {
            if (vcreatekey(h, netserver, &k, NULL) == ERROR_SUCCESS) vclose(k);
        } else
            vdelete(h, netserver);
    } else {
        vdelete(h, netorder);
        vdelete(h, netserver);
    }
}

static DWORD wn16(DWORD r)                  /* a 16-bit WN_ code as a Win32 error */
{
    switch (r) {
    case 0x0000: return NO_ERROR;
    case 0x000C: return ERROR_CANCELLED;    /* WN_CANCELLED */
    case 0x0001: return ERROR_NOT_SUPPORTED;
    default: return ERROR_NO_NETWORK;
    }
}
static DWORD netdlg(HWND hw, DWORD type, int fn)
{
    memset(&x16b, 0, sizeof x16b);
    x16b.ax = (WORD)(DWORD)hw;
    x16b.bx = (WORD)(type == RESOURCETYPE_PRINT ? 3 : 1);   /* WNTYPE_PRINTER / WNTYPE_DRIVE */
    if (!x16(fn)) return ERROR_NO_NETWORK;
    return wn16(x16b.ax);
}
DWORD UAPI U_WNetConnectionDialog(HWND hw, DWORD type) { return netdlg(hw, type, 2); }
DWORD UAPI U_WNetDisconnectDialog(HWND hw, DWORD type) { return netdlg(hw, type, 3); }
DWORD UAPI U_WNetConnectionDialog2(HWND hw, DWORD type, LPWSTR help, UINT id)
{
    (void)help; (void)id;
    return netdlg(hw, type, 2);
}
DWORD UAPI U_WNetDisconnectDialog2(HWND hw, UINT type, LPWSTR help, UINT id)
{
    (void)help; (void)id;
    return netdlg(hw, type, 3);
}

/* the network path a drive ("X:") is connected to (ANSI), or FALSE */
static DWORD (WINAPI *getconn)(LPCSTR, LPSTR, LPDWORD);
static BOOL conn_of(LPCWSTR local, char *remote, DWORD n)
{
    char a[8];
    DWORD k = n;
    if (!local || !local[0] || local[1] != ':') return FALSE;
    a[0] = (char)local[0]; a[1] = ':'; a[2] = 0;
    if (!getconn) getconn = (DWORD (WINAPI *)(LPCSTR, LPSTR, LPDWORD))
                            GetProcAddress(GetModuleHandleA("KERNEL32"), "WNetGetConnectionA");   /* W32SCOMB */
    return getconn && getconn(a, remote, &k) == NO_ERROR && remote[0];
}
DWORD UAPI U_WNetGetConnectionW(LPCWSTR local, LPWSTR remote, LPDWORD n)
{
    char r[MAX_PATH];
    int k;
    if (!n) return ERROR_INVALID_PARAMETER;
    if (!conn_of(local, r, sizeof r)) return ERROR_NOT_CONNECTED;
    k = lstrlenA(r) + 1;
    if (!remote || *n < (DWORD)k) { *n = k; return ERROR_MORE_DATA; }
    a2wb(r, -1, remote, *n);
    return NO_ERROR;
}
DWORD UAPI U_WNetGetConnection2W(LPWSTR local, LPVOID buf, LPDWORD n)
{
    char r[MAX_PATH];
    DWORD need;
    WNETCONNINFO *ci = (WNETCONNINFO *)buf;
    LPWSTR p;
    int k;
    if (!n) return ERROR_INVALID_PARAMETER;
    if (!conn_of(local, r, sizeof r)) return ERROR_NOT_CONNECTED;
    k = lstrlenA(r) + 1;
    need = sizeof *ci + 2 * (k + wlen(provider) + 1);
    if (!buf || *n < need) { *n = need; return ERROR_MORE_DATA; }
    p = (LPWSTR)(ci + 1);
    ci->lpRemoteName = p; a2wb(r, -1, p, k); p += k;
    ci->lpProvider = p; memcpy(p, provider, sizeof provider);
    return NO_ERROR;
}
DWORD UAPI U_WNetGetDirectoryTypeW(LPWSTR path, LPDWORD type, BOOL flush)
{
    (void)path; (void)flush;
    if (type) *type = 0;                                /* WNDT_NORMAL */
    return NO_ERROR;
}
DWORD UAPI U_WNetGetLastErrorW(LPDWORD err, LPWSTR buf, DWORD n, LPWSTR name, DWORD nn)
{
    if (err) *err = 0;
    if (buf && n) buf[0] = 0;
    if (name && nn) { DWORD i; for (i = 0; i + 1 < nn && provider[i]; i++) name[i] = provider[i]; name[i] = 0; }
    return NO_ERROR;
}
DWORD UAPI U_WNetGetPropertyTextW(WORD a, WORD b, LPWSTR c, LPWSTR d, WORD e, WORD f)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
    return ERROR_NOT_SUPPORTED;
}
DWORD UAPI U_WNetPropertyDialogW(HWND hw, WORD a, WORD b, LPWSTR c, WORD d)
{
    (void)hw; (void)a; (void)b; (void)c; (void)d;
    return ERROR_NOT_SUPPORTED;
}
DWORD UAPI U_WNetFormatNetworkNameW(LPCWSTR prov, LPCWSTR remote, LPWSTR buf, LPDWORD n, DWORD fl, DWORD avg)
{
    int k = wlen(remote) + 1;
    (void)prov; (void)fl; (void)avg;
    if (!n) return ERROR_INVALID_PARAMETER;
    if (!buf || *n < (DWORD)k) { *n = k; return ERROR_MORE_DATA; }
    memcpy(buf, remote, 2 * k);
    return NO_ERROR;
}
/* (NT's WNetRestoreConnectionW: winfile.py points NT File Manager's import at
   this W32SCOMB name.) WfW restores its connections at its own start. */
DWORD UAPI U_WNetRestoreConnection(HWND hw, LPCWSTR dev)
{
    (void)hw; (void)dev;
    return NO_ERROR;
}

/* Enumeration (WNetOpenEnumW / WNetEnumResourceW / WNetCloseEnum): NT's
   hierarchy on WfW's network, which NewShell's Network Neighborhood browses:
     RESOURCE_CONNECTED   the connected drives (Win32s's WNetGetConnectionA);
     RESOURCE_CONTEXT     the computers of this computer's workgroup;
     RESOURCE_GLOBALNET   from the top: the network (Microsoft Windows Network),
                          its workgroups, a workgroup's computers ("\\NAME"),
                          a computer's shares ("\\NAME\SHARE", disks and
                          printers; not IPC$ and the hidden ones).
   The workgroups, computers and shares come from WfW's LAN Manager API
   (NETAPI.DLL: NetServerEnum2, NetShareEnum) through W32SX16.DLL (10, 11).
   The whole list is made at WNetOpenEnumW and handed out by
   WNetEnumResourceW. */
#pragma pack(1)
typedef struct { WORD intno, ax, bx, cx, dx, si, di, flags, len; BYTE data[8192]; } NETBLK;
#pragma pack()
static NETBLK nblk;
static BOOL x16n(DWORD fn)
{
    if (!x16ut) { memset(&x16b, 0, sizeof x16b); x16(0); }    /* registers the thunk */
    return x16ut && x16ut(&nblk, fn, NULL);
}
typedef struct { DWORD scope, type, disp, usage; WCHAR local[3], remote[80], comment[50]; } NENT;
#define ENUMH 0xC0E60000u
#define NEN 4
#define NMAX 160
static struct { DWORD pid; int next, n; NENT *e; } en[NEN];

static NENT *nadd(int i, DWORD scope, DWORD type, DWORD disp, DWORD usage, LPCSTR remote, LPCSTR comment)
{
    NENT *x;
    if (en[i].n >= NMAX) return NULL;
    x = &en[i].e[en[i].n++];
    memset(x, 0, sizeof *x);
    x->scope = scope; x->type = type; x->disp = disp; x->usage = usage;
    a2wb(remote, -1, x->remote, 80);
    if (comment && *comment) a2wb(comment, -1, x->comment, 50);
    return x;
}
/* the computers of workgroup dom (NULL: this computer's), or the workgroups (types 80000000h) */
static void nservers(int i, DWORD scope, LPCSTR dom, DWORD types)
{
    WORD k;
    char r[24];
    memset(&nblk, 0, sizeof nblk);
    if (dom) lstrcpynA((LPSTR)nblk.data, dom, 17);
    nblk.cx = HIWORD(types); nblk.dx = LOWORD(types);
    nblk.len = sizeof nblk.data;
    if (!x16n(10)) return;
    for (k = 0; k < nblk.bx; k++) {
        LPCSTR s = (LPCSTR)nblk.data + k * 68;
        if (types & 0x80000000u)
            nadd(i, scope, RESOURCETYPE_ANY, RESOURCEDISPLAYTYPE_DOMAIN, RESOURCEUSAGE_CONTAINER, s, NULL);
        else {
            r[0] = r[1] = '\\';
            lstrcpynA(r + 2, s, 17);
            nadd(i, scope, RESOURCETYPE_ANY, RESOURCEDISPLAYTYPE_SERVER, RESOURCEUSAGE_CONTAINER, r, s + 20);
        }
    }
}
static void nshares(int i, DWORD scope, LPCWSTR server, DWORD type)
{
    WORD k;
    char srv[64], r[96];
    w2ab(server, -1, srv, sizeof srv);
    memset(&nblk, 0, sizeof nblk);
    {   /* this computer: no name (WfW's NetShareEnum answers 2106, remote only, to its own) */
        char me[24];
        GetPrivateProfileStringA("network", "ComputerName", "", me, sizeof me, "SYSTEM.INI");
        if (!me[0] || lstrcmpiA(srv + 2, me)) lstrcpynA((LPSTR)nblk.data, srv, 63);
    }
    nblk.len = sizeof nblk.data;
    if (!x16n(11)) return;
    for (k = 0; k < nblk.bx; k++) {
        LPCSTR s = (LPCSTR)nblk.data + k * 64;
        WORD st = *(WORD *)(s + 14);
        DWORD rt = st == 0 ? RESOURCETYPE_DISK : st == 1 ? RESOURCETYPE_PRINT : 0;
        int n = lstrlenA(s);
        if (!rt || (n && s[n - 1] == '$')) continue;          /* IPC$, devices, hidden shares */
        if (type != RESOURCETYPE_ANY && type != rt) continue;
        wsprintfA(r, "%s\\%s", (LPSTR)srv, (LPSTR)s);
        nadd(i, scope, rt, RESOURCEDISPLAYTYPE_SHARE, RESOURCEUSAGE_CONNECTABLE, r, s + 16);
    }
}

DWORD UAPI U_WNetOpenEnumW(DWORD scope, DWORD type, DWORD usage, LPNETRESOURCEW nr, LPHANDLE h)
{
    int i, d;
    char rn[80], pv[40];
    (void)usage;
    if (!h) return ERROR_INVALID_PARAMETER;
    if (scope != RESOURCE_CONNECTED && scope != RESOURCE_GLOBALNET && scope != 5 /* RESOURCE_CONTEXT */)
        return ERROR_NOT_SUPPORTED;
    if (scope != RESOURCE_CONNECTED && !wfwnet()) return ERROR_NO_NETWORK;
    for (i = 0; i < NEN && en[i].pid; i++) ;
    if (i == NEN) return ERROR_NOT_ENOUGH_MEMORY;
    if (!en[i].e && !(en[i].e = (NENT *)ualloc(NMAX * sizeof(NENT)))) return ERROR_NOT_ENOUGH_MEMORY;
    en[i].pid = GetCurrentProcessId(); en[i].next = en[i].n = 0;
    if (scope == RESOURCE_CONNECTED) {
        char rem[MAX_PATH];
        WCHAR local[3];
        for (d = 0; d < 26; d++) {
            NENT *x;
            local[0] = (WCHAR)('A' + d); local[1] = ':'; local[2] = 0;
            if (!conn_of(local, rem, sizeof rem)) continue;
            if ((x = nadd(i, RESOURCE_CONNECTED, RESOURCETYPE_DISK, RESOURCEDISPLAYTYPE_SHARE, RESOURCEUSAGE_CONNECTABLE, rem, NULL)) != NULL)
                memcpy(x->local, local, sizeof local);
        }
    } else if (scope == 5) {
        nservers(i, 5, NULL, 0xFFFFFFFFu & ~0x80000000u);
        if (!en[i].n) {
            /* no list yet (6118: no computer of the workgroup keeps one yet, the
               first minutes after the network starts): this computer, as WfW's
               own browse dialog shows it */
            char me[24];
            me[0] = me[1] = '\\';
            GetPrivateProfileStringA("network", "ComputerName", "", me + 2, sizeof me - 2, "SYSTEM.INI");
            if (me[2]) nadd(i, 5, RESOURCETYPE_ANY, RESOURCEDISPLAYTYPE_SERVER, RESOURCEUSAGE_CONTAINER, me, NULL);
        }
    } else if (!nr || !nr->lpRemoteName || !nr->lpRemoteName[0]) {    /* the top: the network */
        char pn[40];
        w2ab(provider, -1, pn, sizeof pn);
        nadd(i, RESOURCE_GLOBALNET, RESOURCETYPE_ANY, 6 /* RESOURCEDISPLAYTYPE_NETWORK */, RESOURCEUSAGE_CONTAINER, pn, NULL);
    } else if (nr->dwDisplayType == 6 || (w2ab(nr->lpRemoteName, -1, rn, sizeof rn), w2ab(provider, -1, pv, sizeof pv), !lstrcmpiA(rn, pv))) {
        nservers(i, RESOURCE_GLOBALNET, NULL, 0x80000000u);            /* the workgroups */
    } else if (nr->lpRemoteName[0] == '\\' && nr->lpRemoteName[1] == '\\') {
        nshares(i, RESOURCE_GLOBALNET, nr->lpRemoteName, type);         /* a computer's shares */
    } else {
        char dom[20];
        w2ab(nr->lpRemoteName, -1, dom, sizeof dom);
        nservers(i, RESOURCE_GLOBALNET, dom, 0xFFFFFFFFu & ~0x80000000u);   /* a workgroup's computers */
    }
    {   /* debugging: C:\NETENUM.LOG */
        HANDLE f = CreateFileA("C:\\NETENUM.LOG", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) {
            char s[200], rr[80];
            DWORD n;
            rr[0] = 0;
            if (nr && nr->lpRemoteName) w2ab(nr->lpRemoteName, -1, rr, sizeof rr);
            n = wsprintfA(s, "open scope %lu type %lu disp %lu remote '%s' -> %d entries, x16ut %d, net ax %u bx %u\r\n",
                          scope, type, nr ? nr->dwDisplayType : 99, (LPSTR)rr, en[i].n, x16ut != NULL, nblk.ax, nblk.bx);
            SetFilePointer(f, 0, NULL, FILE_END); WriteFile(f, s, n, &n, NULL); CloseHandle(f);
        }
    }
    *h = (HANDLE)(ENUMH + i);
    return NO_ERROR;
}
DWORD UAPI U_WNetEnumResourceW(HANDLE h, LPDWORD count, LPVOID buf, LPDWORD size)
{
    DWORD i = (DWORD)h - ENUMH, got = 0, need, want;
    LPNETRESOURCEW r = (LPNETRESOURCEW)buf;
    LPBYTE top;
    if (i >= NEN || !en[i].pid || !count || !size) return ERROR_INVALID_HANDLE;
    if (en[i].next >= en[i].n) { *count = 0; return ERROR_NO_MORE_ITEMS; }
    want = *count;                                           /* (DWORD)-1: as many as fit */
    top = (LPBYTE)buf + *size;
    while (en[i].next < en[i].n && got < want) {
        NENT *x = &en[i].e[en[i].next];
        int lr = wlen(x->remote) + 1, lc = wlen(x->comment) + 1, ll = x->local[0] ? 3 : 0, lp = wlen(provider) + 1;
        need = sizeof *r + 2 * (lr + lc + ll + lp);
        if (!buf || (LPBYTE)(r + got + 1) + 2 * (lr + lc + ll + lp) > top) {
            if (!got) { *size = need; return ERROR_MORE_DATA; }
            break;
        }
        memset(&r[got], 0, sizeof *r);
        r[got].dwScope = x->scope; r[got].dwType = x->type;
        r[got].dwDisplayType = x->disp; r[got].dwUsage = x->usage;
        top -= 2 * lp; memcpy(top, provider, 2 * lp); r[got].lpProvider = (LPWSTR)top;
        top -= 2 * lr; memcpy(top, x->remote, 2 * lr); r[got].lpRemoteName = (LPWSTR)top;
        if (x->comment[0]) { top -= 2 * lc; memcpy(top, x->comment, 2 * lc); r[got].lpComment = (LPWSTR)top; }
        if (ll) { top -= 2 * 3; memcpy(top, x->local, 6); r[got].lpLocalName = (LPWSTR)top; }
        got++; en[i].next++;
    }
    *count = got;
    return NO_ERROR;
}
DWORD UAPI U_WNetCloseEnum(HANDLE h)
{
    DWORD i = (DWORD)h - ENUMH;
    if (i < NEN) en[i].pid = 0;
    return NO_ERROR;
}
