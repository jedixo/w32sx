/* verlie.c (included by w32sx.c): the Windows version a Win32 program is told.

   COMPAT.CPL (ports\compat) keeps, in WINDOWS\COMPAT.INI, the version each program is
   to see; W32SX answers GetVersion and GetVersionExA (W32SXU's GetVersionExW is built
   on the latter) from it, for every caller in that program's process:

   [Programs]   C:\PATH\PROG.EXE=profile   or   PROG.EXE=profile   (full path first)
   [Defaults]   Win32=profile              (every other Win32 program; empty: the truth)

   profile = "name|major.minor.build|platform|spmajor.spminor|CSD|suite|producttype|
              win16 major.minor|dos major.minor"  (platform 0 Win32s, 1 Windows 9x, 2 NT;
   the last two fields are for Win16 programs, COMPATHK.EXE). An empty profile, or
   "real", is the truth. Looked up once per process (process ID and program path). */

typedef struct {                /* OSVERSIONINFOEXA */
    DWORD size, major, minor, build, platform;
    CHAR csd[128];
    WORD spmajor, spminor, suite;
    BYTE ptype, rsv;
} VLEX;

typedef struct {
    DWORD pid, hash;            /* process and a hash of its program path */
    int lie;                    /* 0: the truth */
    DWORD major, minor, build, platform, spmajor, spminor, suite, ptype;
    CHAR csd[128];
} VLENT;
static VLENT vlc[16];
static int vlnext;

static DWORD vl_num(LPCSTR *p)
{
    DWORD n = 0;
    LPCSTR s = *p;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        for (s += 2; ; s++) {
            int c = *s;
            if (c >= '0' && c <= '9') n = n * 16 + (c - '0');
            else if ((c | 32) >= 'a' && (c | 32) <= 'f') n = n * 16 + ((c | 32) - 'a' + 10);
            else break;
        }
    } else for (; *s >= '0' && *s <= '9'; s++) n = n * 10 + (*s - '0');
    *p = s;
    return n;
}
static LPCSTR vl_field(LPCSTR s) { while (*s && *s != '|') s++; return *s ? s + 1 : s; }

static int vl_parse(LPCSTR s, VLENT *e)
{
    LPCSTR p;
    int k;
    if (!*s || !lstrcmpiA(s, "real")) return 0;
    p = vl_field(s);                            /* past the name */
    if (!*p) return 0;
    e->major = vl_num(&p); if (*p == '.') p++;
    e->minor = vl_num(&p); if (*p == '.') p++;
    e->build = vl_num(&p);
    p = vl_field(p); e->platform = vl_num(&p);
    p = vl_field(p); e->spmajor = vl_num(&p); if (*p == '.') p++; e->spminor = vl_num(&p);
    p = vl_field(p);
    for (k = 0; k < 127 && p[k] && p[k] != '|'; k++) e->csd[k] = p[k];
    e->csd[k] = 0;
    p = vl_field(p); e->suite = vl_num(&p);
    p = vl_field(p); e->ptype = vl_num(&p);
    return 1;
}

/* [Defaults] Missing32= (default 1), read here (never inside Win32s's loader, where a call
   into Win32s waits for the loader itself), at most every 2 seconds */
static int miss_on = 1;
static DWORD miss_t;
static void miss_refresh(void)
{
    CHAR ini[MAX_PATH];
    DWORD now = GetTickCount();
    int n;
    if (miss_t && now - miss_t < 2000) return;
    miss_t = now | 1;
    n = GetWindowsDirectoryA(ini, sizeof ini - 12);
    if (n > 0 && ini[n - 1] != '\\') ini[n++] = '\\';
    lstrcpyA(ini + n, "COMPAT.INI");
    miss_on = GetPrivateProfileIntA("Defaults", "Missing32", 1, ini) != 0;
}

static VLENT *vl_get(void)
{
    CHAR path[MAX_PATH], prof[300], ini[MAX_PATH];
    DWORD pid = GetCurrentProcessId(), h = 2166136261u;
    LPCSTR base, s;
    VLENT *e;
    int i, n;
    miss_refresh();
    n = GetModuleFileNameA(NULL, path, sizeof path);
    if (n <= 0) path[0] = 0;
    for (s = path; *s; s++) h = (h ^ (BYTE)(*s | 32)) * 16777619u;
    for (i = 0; i < 16; i++) if (vlc[i].pid == pid && vlc[i].hash == h) return &vlc[i];
    e = &vlc[vlnext];
    vlnext = (vlnext + 1) % 16;
    memset(e, 0, sizeof *e);
    e->pid = pid; e->hash = h;
    for (base = s = path; *s; s++) if (*s == '\\' || *s == '/' || *s == ':') base = s + 1;
    n = GetWindowsDirectoryA(ini, sizeof ini - 12);
    if (n > 0 && ini[n - 1] != '\\') ini[n++] = '\\';
    lstrcpyA(ini + n, "COMPAT.INI");
    prof[0] = 0;
    if (path[0]) GetPrivateProfileStringA("Programs", path, "", prof, sizeof prof, ini);
    if (!prof[0] && *base) GetPrivateProfileStringA("Programs", base, "", prof, sizeof prof, ini);
    if (!prof[0]) GetPrivateProfileStringA("Defaults", "Win32", "", prof, sizeof prof, ini);
    e->lie = vl_parse(prof, e);
    return e;
}

/* ---- functions the program imports that Win32s does not have ----
   Win32s refuses to load a program (or DLL) whose imports name a function the DLL lacks
   ("The procedure entry point ... could not be located"), often one the program only calls
   on newer Windows. W32SXK.DLL (Win32s's W32SKRNL.DLL, patched by build.py) jumps from the
   failure of its import resolver to P_MissingImport; unless COMPAT.INI has [Defaults]
   Missing32=0 (as last read by miss_refresh: nothing may be called into Win32s from the
   loader), the import is bound to a small thunk instead, and loading goes on. A call through that thunk says which
   function is missing and ends the program (its arguments, and so how to return, are
   unknown). */
#define NMISS 96
static BYTE misscode[NMISS][12];
static CHAR missname[NMISS][32];
static int nmiss;

static void WINAPI vl_called(LPCSTR name)
{
    CHAR m[300], prog[MAX_PATH];
    LPCSTR b, s;
    if (!GetModuleFileNameA(NULL, prog, sizeof prog)) prog[0] = 0;
    for (b = s = prog; *s; s++) if (*s == '\\' || *s == ':') b = s + 1;
    lstrcpyA(m, b);
    lstrcatA(m, " called ");
    lstrcatA(m, name);
    lstrcatA(m, ", which Windows for Workgroups (Win32s) does not have.\n\nThe program will now end. "
                "Choose an older Windows version for it in Control Panel's Compatibility.");
    MessageBoxA(NULL, m, "Compatibility", MB_OK | MB_ICONSTOP | MB_TASKMODAL);
    ExitProcess(255);
}

DWORD WINAPI vl_missing(DWORD base, DWORD thunk)
{
    CHAR name[32];
    BYTE *c;
    int i;
    if (!miss_on) return 0;
    if (thunk & 0x80000000u) {
        UINT v = thunk & 0xFFFF, k = 13;
        lstrcpyA(name, "ordinal      ");
        do name[--k] = (CHAR)('0' + v % 10); while ((v /= 10) && k > 8);
        lstrcpyA(name + 8, name + k);
    }
    else lstrcpynA(name, (LPCSTR)(base + thunk + 2), sizeof name);
    for (i = 0; i < nmiss; i++) if (!lstrcmpA(missname[i], name)) return (DWORD)misscode[i];
    if (nmiss >= NMISS) return 0;
    lstrcpyA(missname[nmiss], name);
    c = misscode[nmiss];
    c[0] = 0x68;                                        /* push offset name */
    *(DWORD *)(c + 1) = (DWORD)missname[nmiss];
    c[5] = 0xE8;                                        /* call vl_called (never returns) */
    *(DWORD *)(c + 6) = (DWORD)vl_called - (DWORD)(c + 10);
    return (DWORD)misscode[nmiss++];
}

/* entered by a jump from W32SKRNL's import resolver, in its frame: [ebp+10h] the
   importing image's base, [ebp+14h] the thunk (hint/name RVA or ordinal | 80000000h),
   [ebp+18h] where the address goes; esi and edi still pushed. Returns as it would. */
void __declspec(naked) __cdecl P_MissingImport(void)
{
    _asm {
        push dword ptr [ebp+14h]
        push dword ptr [ebp+10h]
        call vl_missing
        or eax, eax
        jz fail
        mov ecx, [ebp+18h]
        mov [ecx], eax
        mov eax, 1
        jmp done
    fail:
        xor eax, eax
    done:
        pop esi
        pop edi
        leave
        ret 14h
    }
}

DWORD XAPI W_GetVersion(VOID)
{
    VLENT *e = vl_get();
    if (!e->lie || e->platform == 0) return GetVersion();
    if (e->platform == 2) return (e->build & 0x7FFF) << 16 | e->minor << 8 | e->major;
    return 0xC0000000u | e->minor << 8 | e->major;  /* Windows 9x: no build number here */
}

BOOL XAPI W_GetVersionExA(LPOSVERSIONINFOA vi)
{
    VLEX *v = (VLEX *)vi;
    VLENT *e = vl_get();
    if (!e->lie) return GetVersionExA(vi);         /* the truth, exactly as Win32s gives it */
    if (!v || (v->size != sizeof(OSVERSIONINFOA) && v->size != sizeof(VLEX))) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    /* Windows 9x and Win32s know only OSVERSIONINFOA (programs then ask again) */
    if (v->size == sizeof(VLEX) && e->platform != 2) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    v->major = e->major;
    v->minor = e->minor;
    v->platform = e->platform;
    v->build = e->platform == 2 ? e->build : (e->major << 24 | e->minor << 16 | (e->build & 0xFFFF));
    lstrcpynA(v->csd, e->csd, sizeof v->csd);
    if (v->size == sizeof(VLEX)) {
        v->spmajor = (WORD)e->spmajor;
        v->spminor = (WORD)e->spminor;
        v->suite = (WORD)e->suite;
        v->ptype = (BYTE)e->ptype;
        v->rsv = 0;
    }
    return TRUE;
}
