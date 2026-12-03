/* W32SX16.DLL: the 16-bit helper of W32SX, reached through Win32s's
   Universal Thunk (UTRegister) by 32-bit code: NT File Manager's FMIFS.DLL
   stand-in (ports\nttools\fmifs.c) and W32SXU (volume serial numbers, the
   network connection dialogs). A Win32s program cannot make MS-DOS calls or
   reach Windows for Workgroups' 16-bit network functions; this DLL makes them
   for it. MS-DOS calls run in real mode through DPMI (function 0300h,
   simulate real-mode interrupt) with a buffer in conventional memory, so
   that no protected-mode translation of the call is needed: generic IOCTL
   (get/set device parameters, read/write/format track, media ID, lock) and
   the FCB calls that set a volume label.

   UTProc(block, 0): the real-mode segment of the buffer.
   UTProc(block, 1): copy block->len bytes of block->data to the buffer, set
   the registers from the block (DS = ES = the buffer's segment), run
   interrupt block->intno, copy the registers, flags and the buffer back.
   UTProc(block, 2): WNetConnectDialog(block->ax = window, block->bx = type)
   UTProc(block, 3): WNetDisconnectDialog(window, type)
   UTProc(block, 4): WNetGetCaps(block->ax = index)
   (USER.525, 526, 513: Windows for Workgroups' network driver answers them);
   the result is in block->ax.
   UTProc(block, 5): a 16-bit drag message (Windows 3.1's DragObject protocol:
   WM_QUERYDROPOBJECT, WM_DRAGSELECT, WM_DRAGMOVE, WM_DROPOBJECT) to window
   block->ax from block->bx: message block->cx, wParam block->dx, format
   block->si; block->data: the point (2 words, client co-ordinates) and the
   ANSI file list; the DROPSTRUCT and the list are in this DLL's data, so the
   window gets 16:16 pointers. The result is in block->ax (low), block->dx.
   UTProc(block, 6): block->ax = 1 if window block->ax is a 16-bit program's
   (its module file is not a PE file).
   UTProc(block, 7 / 8): the network driver's Share As / Stop Sharing dialog
   for window block->ax and the ANSI path in block->data (none: the dialog
   asks / lists the shares); the result (WN_SUCCESS 0) is in block->ax. */
#include <windows.h>
#include <string.h>

DWORD WINAPI GlobalDOSAlloc(DWORD);         /* KERNEL.184 / 185 */
UINT WINAPI GlobalDOSFree(UINT);

#define BUFSZ 20480

#pragma pack(1)
typedef struct {
    WORD intno, ax, bx, cx, dx, si, di, flags, len;
    BYTE data[BUFSZ];
} BLOCK;

typedef struct {                        /* DPMI real-mode call structure */
    DWORD edi, esi, ebp, res, ebx, edx, ecx, eax;
    WORD flags, es, ds, fs, gs, ip, cs, sp, ss;
} RMCS;
#pragma pack()

static WORD dossel, dosseg;

typedef struct {                        /* Windows 3.1's DROPSTRUCT */
    HWND hwndSource, hwndSink;
    WORD wFmt;
    DWORD dwData;
    POINT ptDrop;
    DWORD dwControlData;
} DROP16;
static DROP16 drop;
static char droplist[2048];

/* is window w a 16-bit program's (its module is not a PE file)? */
static BOOL is16(HWND w)
{
    char path[260];
    BYTE h[64];
    HFILE f;
    DWORD off;
    BOOL r = TRUE;
    if (!IsWindow(w) || !GetModuleFileName((HINSTANCE)GetWindowWord(w, GWW_HINSTANCE), path, sizeof path)) return FALSE;
    f = _lopen(path, OF_READ | OF_SHARE_DENY_NONE);
    if (f == HFILE_ERROR) return TRUE;
    if (_lread(f, h, 64) == 64 && h[0] == 'M' && h[1] == 'Z') {
        off = *(DWORD *)(h + 60);
        if (_llseek(f, off, 0) == (LONG)off && _lread(f, h, 2) == 2 && h[0] == 'P' && h[1] == 'E') r = FALSE;
    }
    _lclose(f);
    return r;
}
static RMCS rm;

static int simint(int n)
{
    int r = 0;
    _asm {
        push es
        push di
        mov ax, ds
        mov es, ax
        mov di, offset rm
        mov ax, 0300h
        mov bl, byte ptr n
        xor bh, bh
        xor cx, cx
        int 31h
        jnc ok
        mov r, 1
    ok:
        pop di
        pop es
    }
    return r;
}

DWORD FAR PASCAL __loadds __export UTInit(DWORD cb, LPVOID buf)
{
    (void)cb; (void)buf;
    return dossel ? 1 : 0;
}

DWORD FAR PASCAL __loadds __export UTProc(BLOCK FAR *b, DWORD fn)
{
    BYTE FAR *dos;
    if (!dossel) return 0;
    if (fn == 0) return dosseg;
    if (fn >= 2 && fn <= 4) {
        static const WORD ord[3] = { 525, 526, 513 };
        FARPROC p = GetProcAddress(GetModuleHandle("USER"), MAKEINTRESOURCE(ord[fn - 2]));
        if (!p) return 0;
        if (fn == 4) b->ax = ((WORD (FAR PASCAL *)(WORD))p)(b->ax);
        else b->ax = ((WORD (FAR PASCAL *)(HWND, WORD))p)((HWND)b->ax, b->bx);
        return 1;
    }
    if (fn == 5) {
        LRESULT r;
        WORD n = b->len > 4 ? b->len - 4 : 0;
        if (n >= sizeof droplist) n = sizeof droplist - 1;
        _fmemcpy(droplist, b->data + 4, n);
        droplist[n] = 0;
        drop.hwndSource = (HWND)b->bx; drop.hwndSink = (HWND)b->ax;
        drop.wFmt = b->si; drop.dwData = (DWORD)(LPSTR)droplist;
        drop.ptDrop.x = *(short FAR *)b->data; drop.ptDrop.y = *(short FAR *)(b->data + 2);
        drop.dwControlData = 0;
        r = SendMessage((HWND)b->ax, b->cx, b->dx, (LPARAM)(DROP16 FAR *)&drop);
        b->ax = LOWORD(r); b->dx = HIWORD(r);
        return 1;
    }
    if (fn == 6) { b->ax = (WORD)is16((HWND)b->ax); return 1; }
    /* 9: ExitWindows(AX): EW_REBOOTSYSTEM 43h, EW_RESTARTWINDOWS 42h (Win32s's
       ExitWindowsEx only ends Windows); returns only if a program said no */
    if (fn == 9) { b->ax = (WORD)ExitWindows((DWORD)b->ax, 0); return 1; }
    if (fn == 7 || fn == 8) {
        /* the network driver's Share As / Stop Sharing dialogs (WFWNET.DRV
           141 WNetShareAsDialog, 142 WNetStopShareDialog: window, type
           WNTYPE_DRIVE, path or NULL); WNetGetCaps(0FFFFh) is the driver */
        static char path[260];
        FARPROC caps = GetProcAddress(GetModuleHandle("USER"), MAKEINTRESOURCE(513)), p;
        HINSTANCE net;
        WORD n = b->len < sizeof path ? b->len : sizeof path - 1;
        if (!caps) return 0;
        net = (HINSTANCE)((WORD (FAR PASCAL *)(WORD))caps)(0xFFFF);
        if (!net || !(p = GetProcAddress(net, MAKEINTRESOURCE(fn == 7 ? 141 : 142)))) return 0;
        _fmemcpy(path, b->data, n);
        path[n] = 0;
        b->ax = ((WORD (FAR PASCAL *)(HWND, WORD, LPSTR))p)((HWND)b->ax, 1, path[0] ? path : NULL);
        return 1;
    }
    /* 10: the computers (or, type 80000000h, the workgroups) of a workgroup:
       NetServerEnum2 (NETAPI.DLL, level 1); in: block->data the workgroup (none:
       this computer's), block->cx:dx the server types, block->len the room;
       out: records of 68 bytes (name 16, type 4, comment 48), their count in
       block->bx, NetServerEnum2's result in block->ax.
       11: a computer's shares: NetShareEnum (level 1); in: block->data
       "\\NAME"; out: records of 64 bytes (name 13, pad 1, type 2, remark 48). */
    if (fn == 10 || fn == 11) {
        static HINSTANCE net;
        static char buf[8192];
        static char name[64];
        unsigned short got = 0, total = 0, i, n = 0, rec = fn == 10 ? 68 : 64;
        unsigned r;
        FARPROC p;
        if (!net) {
            UINT em = SetErrorMode(SEM_NOOPENFILEERRORBOX);
            net = LoadLibrary("NETAPI.DLL");
            SetErrorMode(em);
            if ((UINT)net < 32) { net = 0; return 0; }
        }
        _fmemcpy(name, b->data, sizeof name - 1);
        name[sizeof name - 1] = 0;
        if (fn == 10) {
            if (!(p = GetProcAddress(net, "NETSERVERENUM2"))) return 0;
            r = ((unsigned (FAR PASCAL *)(LPSTR, short, LPSTR, unsigned short, unsigned short FAR *, unsigned short FAR *,
                                          unsigned long, LPSTR))p)(NULL, 1, buf, sizeof buf, &got, &total,
                                                                  MAKELONG(b->dx, b->cx), name[0] ? name : NULL);
        } else {
            if (!(p = GetProcAddress(net, "NETSHAREENUM"))) return 0;
            r = ((unsigned (FAR PASCAL *)(LPSTR, short, LPSTR, unsigned short, unsigned short FAR *, unsigned short FAR *))p)
                (name[0] ? name : NULL, 1, buf, sizeof buf, &got, &total);       /* none: this computer's */
        }
        b->ax = (WORD)r;
        if (r == 0 || r == 234) {                       /* NERR_Success, ERROR_MORE_DATA */
            for (i = 0; i < got && (unsigned)(n + 1) * rec <= b->len && (unsigned)(n + 1) * rec <= BUFSZ; i++, n++) {
                BYTE FAR *o = b->data + n * rec;
                LPSTR cm;
                _fmemset(o, 0, rec);
                if (fn == 10) {                         /* server_info_1: name[16], major, minor, type, comment */
                    BYTE *s = (BYTE *)buf + i * 26;
                    _fmemcpy(o, s, 16); o[15] = 0;
                    _fmemcpy(o + 16, s + 18, 4);
                    cm = *(LPSTR FAR *)(s + 22);
                    if (cm) _fstrncpy((LPSTR)o + 20, cm, 47);
                } else {                                /* share_info_1: name[13], pad, type, remark */
                    BYTE *s = (BYTE *)buf + i * 20;
                    _fmemcpy(o, s, 13); o[12] = 0;
                    _fmemcpy(o + 14, s + 14, 2);
                    cm = *(LPSTR FAR *)(s + 16);
                    if (cm) _fstrncpy((LPSTR)o + 16, cm, 47);
                }
            }
        }
        b->bx = n;
        return 1;
    }
    if (fn != 1 || b->len > BUFSZ) return 0;
    dos = (BYTE FAR *)MAKELP(dossel, 0);
    if (b->len) _fmemcpy(dos, b->data, b->len);
    memset(&rm, 0, sizeof rm);
    rm.eax = b->ax; rm.ebx = b->bx; rm.ecx = b->cx; rm.edx = b->dx;
    rm.esi = b->si; rm.edi = b->di;
    rm.ds = rm.es = dosseg;
    rm.flags = 0x0202;
    if (simint(b->intno)) return 0;
    b->ax = (WORD)rm.eax; b->bx = (WORD)rm.ebx; b->cx = (WORD)rm.ecx; b->dx = (WORD)rm.edx;
    b->si = (WORD)rm.esi; b->di = (WORD)rm.edi; b->flags = rm.flags;
    if (b->len) _fmemcpy(b->data, dos, b->len);
    return 1;
}

int FAR PASCAL LibMain(HINSTANCE hi, WORD ds, WORD heap, LPSTR cmd)
{
    DWORD r;
    (void)hi; (void)ds; (void)heap; (void)cmd;
    r = GlobalDOSAlloc(BUFSZ);
    if (r) { dossel = LOWORD(r); dosseg = HIWORD(r); }
    return 1;
}

int FAR PASCAL __export WEP(int n)
{
    (void)n;
    if (dossel) GlobalDOSFree(dossel);
    dossel = 0;
    return 1;
}
