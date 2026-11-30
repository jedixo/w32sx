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

/* enumeration: the connected drives only (RESOURCE_CONNECTED) */
#define ENUMH 0xC0E60000u
static struct { DWORD pid; int next; } en[4];
DWORD UAPI U_WNetOpenEnumW(DWORD scope, DWORD type, DWORD usage, LPNETRESOURCEW nr, LPHANDLE h)
{
    int i;
    (void)type; (void)usage; (void)nr;
    if (!h) return ERROR_INVALID_PARAMETER;
    if (scope != RESOURCE_CONNECTED) return ERROR_NOT_SUPPORTED;
    for (i = 0; i < 4 && en[i].pid; i++) ;
    if (i == 4) return ERROR_NOT_ENOUGH_MEMORY;
    en[i].pid = GetCurrentProcessId(); en[i].next = 0;
    *h = (HANDLE)(ENUMH + i);
    return NO_ERROR;
}
DWORD UAPI U_WNetEnumResourceW(HANDLE h, LPDWORD count, LPVOID buf, LPDWORD size)
{
    DWORD i = (DWORD)h - ENUMH, got = 0, end, need;
    LPNETRESOURCEW r = (LPNETRESOURCEW)buf;
    LPBYTE top;
    WCHAR local[3];
    char rem[MAX_PATH];
    int k;
    if (i >= 4 || !en[i].pid || !count || !size) return ERROR_INVALID_HANDLE;
    end = *size;
    top = (LPBYTE)buf + end;
    while (en[i].next < 26 && got < *count) {
        local[0] = (WCHAR)('A' + en[i].next); local[1] = ':'; local[2] = 0;
        if (!conn_of(local, rem, sizeof rem)) { en[i].next++; continue; }
        k = lstrlenA(rem) + 1;
        need = sizeof *r + 2 * (3 + k + wlen(provider) + 1);
        if ((LPBYTE)(r + got + 1) + 2 * (3 + k + wlen(provider) + 1) > top) {
            if (!got) { *size = need; return ERROR_MORE_DATA; }
            break;
        }
        memset(&r[got], 0, sizeof *r);
        r[got].dwScope = RESOURCE_CONNECTED; r[got].dwType = RESOURCETYPE_DISK;
        r[got].dwDisplayType = RESOURCEDISPLAYTYPE_SHARE; r[got].dwUsage = RESOURCEUSAGE_CONNECTABLE;
        top -= 2 * (wlen(provider) + 1); memcpy(top, provider, sizeof provider); r[got].lpProvider = (LPWSTR)top;
        top -= 2 * k; a2wb(rem, -1, (LPWSTR)top, k); r[got].lpRemoteName = (LPWSTR)top;
        top -= 2 * 3; memcpy(top, local, sizeof local); r[got].lpLocalName = (LPWSTR)top;
        got++; en[i].next++;
    }
    *count = got;
    return got ? NO_ERROR : ERROR_NO_MORE_ITEMS;
}
DWORD UAPI U_WNetCloseEnum(HANDLE h)
{
    DWORD i = (DWORD)h - ENUMH;
    if (i < 4) en[i].pid = 0;
    return NO_ERROR;
}
