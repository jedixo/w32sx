/* RT.EXE - the registry on Win32s (W32SXU reg.c / vreg.c, W32SX wrappers).
   Results in C:\RT.TXT, one line per check, "ok" or "BAD", and the number of
   failures at the end. */
#include <windows.h>

static int bad;
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
static void lg(const char *fmt, DWORD a, DWORD b)
{
    char s[300]; DWORD n;
    HANDLE f;
    wsprintfA(s, fmt, a, b); lstrcatA(s, "\r\n");
    f = CreateFileA("C:\\RT.TXT", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, s, lstrlenA(s), &n, NULL);
    CloseHandle(f);
}
static void ck(int ok, const char *what, DWORD a, DWORD b)
{
    char s[200];
    wsprintfA(s, "%s %s", (LPSTR)(ok ? "ok " : "BAD"), (LPSTR)what);
    lg(s, a, b);
    if (!ok) bad++;
}
static int weq(LPCWSTR a, LPCWSTR b) { while (*a && *a == *b) a++, b++; return *a == *b; }

void __stdcall start(void)
{
    HKEY k, k2, k3;
    LONG e;
    DWORD t, cb, disp, n, i, nsub, nval, ms, mv, md;
    char s[260], v[260];
    BYTE bin[300];
    WCHAR w[260], wv[260];
    static const WCHAR wsub[] = L"Software\\RTest\\Wide", wname[] = L"Greeting", wval[] = L"Hello W";

    DeleteFileA("C:\\RT.TXT");
    /* tidy from an earlier run */
    RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RTest\\Wide");
    RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RTest\\Sub2");
    RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RTest");

    /* ANSI */
    e = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\RTest", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp);
    ck(e == 0 && disp == REG_CREATED_NEW_KEY, "CreateKeyExA new e=%ld disp=%lu", e, disp);
    e = RegSetValueExA(k, "Name", 0, REG_SZ, (CONST BYTE *)"Value one", 10);
    ck(e == 0, "SetValueExA sz e=%ld", e, 0);
    for (i = 0; i < 300; i++) bin[i] = (BYTE)(i * 7);
    e = RegSetValueExA(k, "Blob", 0, REG_BINARY, bin, 300);
    ck(e == 0, "SetValueExA binary e=%ld", e, 0);
    n = 0x12345678;
    e = RegSetValueExA(k, "Num", 0, REG_DWORD, (CONST BYTE *)&n, 4);
    ck(e == 0, "SetValueExA dword e=%ld", e, 0);
    cb = sizeof v; v[0] = 0;
    e = RegQueryValueExA(k, "Name", NULL, &t, (LPBYTE)v, &cb);
    ck(e == 0 && t == REG_SZ && cb == 10 && !lstrcmpA(v, "Value one"), "QueryValueExA sz e=%ld cb=%lu", e, cb);
    cb = 0;
    e = RegQueryValueExA(k, "Blob", NULL, &t, NULL, &cb);
    ck(e == 0 && cb == 300 && t == REG_BINARY, "QueryValueExA size e=%ld cb=%lu", e, cb);
    cb = 10;
    e = RegQueryValueExA(k, "Blob", NULL, &t, bin, &cb);
    ck(e == ERROR_MORE_DATA && cb == 300, "QueryValueExA small e=%ld cb=%lu", e, cb);
    for (i = 0; i < 300; i++) bin[i] = 0;
    cb = 300;
    e = RegQueryValueExA(k, "Blob", NULL, &t, bin, &cb);
    for (i = 0; i < 300 && bin[i] == (BYTE)(i * 7); i++) ;
    ck(e == 0 && i == 300, "QueryValueExA binary e=%ld at %lu", e, i);
    cb = 4; n = 0;
    e = RegQueryValueExA(k, "Num", NULL, &t, (LPBYTE)&n, &cb);
    ck(e == 0 && t == REG_DWORD && n == 0x12345678, "QueryValueExA dword e=%ld n=%lx", e, n);
    cb = sizeof v;
    e = RegQueryValueExA(k, "Missing", NULL, &t, (LPBYTE)v, &cb);
    ck(e == ERROR_FILE_NOT_FOUND, "QueryValueExA missing e=%ld", e, 0);
    e = RegCreateKeyA(k, "Sub2", &k2);
    ck(e == 0, "CreateKeyA sub e=%ld", e, 0);
    RegCloseKey(k2);
    e = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\RTest", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k3, &disp);
    ck(e == 0 && disp == REG_OPENED_EXISTING_KEY, "CreateKeyExA existing e=%ld disp=%lu", e, disp);
    RegCloseKey(k3);

    /* enumeration */
    for (i = 0; (e = RegEnumKeyA(k, i, s, sizeof s)) == 0; i++) ;
    ck(e == ERROR_NO_MORE_ITEMS && i == 1, "EnumKeyA end e=%ld n=%lu", e, i);
    s[0] = 0; RegEnumKeyA(k, 0, s, sizeof s);
    ck(!lstrcmpA(s, "Sub2"), "EnumKeyA name", 0, 0);
    for (i = 0; ; i++) {
        n = sizeof s; cb = sizeof bin;
        e = RegEnumValueA(k, i, s, &n, NULL, &t, bin, &cb);
        if (e) break;
    }
    ck(e == ERROR_NO_MORE_ITEMS && i == 3, "EnumValueA e=%ld n=%lu", e, i);
    e = RegQueryInfoKeyA(k, NULL, NULL, NULL, &nsub, &ms, NULL, &nval, &mv, &md, NULL, NULL);
    ck(e == 0 && nsub == 1 && nval == 3 && md == 300 && mv == 4, "QueryInfoKeyA sub=%lu val=%lu", nsub, nval);
    e = RegDeleteValueA(k, "Num");
    ck(e == 0, "DeleteValueA e=%ld", e, 0);
    cb = 4;
    e = RegQueryValueExA(k, "Num", NULL, &t, (LPBYTE)&n, &cb);
    ck(e == ERROR_FILE_NOT_FOUND, "deleted value gone e=%ld", e, 0);
    RegCloseKey(k);

    /* Windows 3.1 forms on HKCU */
    e = RegSetValueA(HKEY_CURRENT_USER, "Software\\RTest\\Sub2", REG_SZ, "sub value", 9);
    ck(e == 0, "SetValueA e=%ld", e, 0);
    n = sizeof v; v[0] = 0;
    e = RegQueryValueA(HKEY_CURRENT_USER, "Software\\RTest\\Sub2", v, (PLONG)&n);
    ck(e == 0 && !lstrcmpA(v, "sub value"), "QueryValueA e=%ld n=%lu", e, n);
    e = RegOpenKeyA(HKEY_CURRENT_USER, "Software\\RTest\\Nope", &k2);
    ck(e == ERROR_FILE_NOT_FOUND, "OpenKeyA missing e=%ld", e, 0);
    e = RegOpenKeyExA(HKEY_CURRENT_USER, "software\\rtest", 0, KEY_READ, &k2);
    ck(e == 0, "OpenKeyExA any case e=%ld", e, 0);
    e = RegDeleteKeyA(k2, "Sub2");
    ck(e == 0, "DeleteKeyA e=%ld", e, 0);
    e = RegEnumKeyA(k2, 0, s, sizeof s);
    ck(e == ERROR_NO_MORE_ITEMS, "subkey list empty e=%ld", e, 0);
    RegCloseKey(k2);

    /* Unicode */
    e = RegCreateKeyExW(HKEY_CURRENT_USER, wsub, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, &disp);
    ck(e == 0 && disp == REG_CREATED_NEW_KEY, "CreateKeyExW e=%ld disp=%lu", e, disp);
    e = RegSetValueExW(k, wname, 0, REG_SZ, (CONST BYTE *)wval, sizeof wval);
    ck(e == 0, "SetValueExW e=%ld", e, 0);
    cb = sizeof wv; wv[0] = 0;
    e = RegQueryValueExW(k, wname, NULL, &t, (LPBYTE)wv, &cb);
    ck(e == 0 && t == REG_SZ && cb == sizeof wval && weq(wv, wval), "QueryValueExW e=%ld cb=%lu", e, cb);
    cb = sizeof v;
    e = RegQueryValueExA(k, "Greeting", NULL, &t, (LPBYTE)v, &cb);
    ck(e == 0 && !lstrcmpA(v, "Hello W"), "wide value read ANSI e=%ld cb=%lu", e, cb);
    n = 260; cb = sizeof wv;
    e = RegEnumValueW(k, 0, w, &n, NULL, &t, (LPBYTE)wv, &cb);
    ck(e == 0 && n == 8 && weq(w, wname) && weq(wv, wval), "EnumValueW e=%ld n=%lu", e, n);
    RegCloseKey(k);
    e = RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\RTest", 0, KEY_READ, &k);
    ck(e == 0, "OpenKeyExW e=%ld", e, 0);
    n = 260;
    e = RegEnumKeyExW(k, 0, w, &n, NULL, NULL, NULL, NULL);
    ck(e == 0 && n == 4 && weq(w, L"Wide"), "EnumKeyExW e=%ld n=%lu", e, n);
    e = RegEnumKeyExW(k, 1, w, &n, NULL, NULL, NULL, NULL);
    ck(e == ERROR_NO_MORE_ITEMS, "EnumKeyExW end e=%ld", e, 0);
    RegCloseKey(k);

    /* HKLM separate from HKCU; HKCR still REG.DAT */
    e = RegOpenKeyA(HKEY_LOCAL_MACHINE, "Software\\RTest", &k);
    ck(e == ERROR_FILE_NOT_FOUND, "HKLM separate e=%ld", e, 0);
    n = sizeof v; v[0] = 0;
    e = RegQueryValueA(HKEY_CLASSES_ROOT, ".txt", v, (PLONG)&n);
    ck(e == 0 && v[0], "HKCR .txt e=%ld", e, 0);
    lg(v, 0, 0);
    e = RegOpenKeyA(HKEY_CLASSES_ROOT, "HKEY_CURRENT_USER", &k);
    if (e == 0) { lg("note: old HKCR\\HKEY_CURRENT_USER key present", 0, 0); RegCloseKey(k); }

    /* a large value (kept in a side file) */
    {
        static BYTE big[20000], back[20000];
        for (i = 0; i < sizeof big; i++) big[i] = (BYTE)(i * 13 + (i >> 8));
        e = RegCreateKeyA(HKEY_CURRENT_USER, "Software\\RTest\\Big", &k);
        e |= RegSetValueExA(k, "Data", 0, REG_BINARY, big, sizeof big);
        ck(e == 0, "SetValueExA 20000 bytes e=%ld", e, 0);
        cb = 0;
        e = RegQueryValueExA(k, "Data", NULL, &t, NULL, &cb);
        ck(e == 0 && cb == sizeof big && t == REG_BINARY, "large size e=%ld cb=%lu", e, cb);
        cb = sizeof back;
        e = RegQueryValueExA(k, "Data", NULL, &t, back, &cb);
        for (i = 0; i < sizeof big && back[i] == big[i]; i++) ;
        ck(e == 0 && i == sizeof big, "large data e=%ld same to %lu", e, i);
        e = RegSetValueExA(k, "Data", 0, REG_BINARY, big, 600);
        cb = sizeof back;
        e |= RegQueryValueExA(k, "Data", NULL, &t, back, &cb);
        ck(e == 0 && cb == 600, "large value replaced e=%ld cb=%lu", e, cb);
        e = RegDeleteValueA(k, "Data");
        cb = sizeof back;
        ck(e == 0 && RegQueryValueExA(k, "Data", NULL, &t, back, &cb) == ERROR_FILE_NOT_FOUND, "large deleted e=%ld", e, 0);
        RegSetValueExA(k, "Data2", 0, REG_BINARY, big, 5000);
        RegCloseKey(k);
        e = RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\RTest\\Big");
        ck(e == 0, "key with large value deleted e=%ld", e, 0);
    }

    /* HKEY_CLASSES_ROOT: named values (W32SXU's WIN32CR.INI beside REG.DAT) */
    {
        HKEY k2;
        WCHAR wb[40];
        char nm[40];
        DWORD d, cn;
        RegDeleteKeyA(HKEY_CLASSES_ROOT, "RTestCls");
        e = RegCreateKeyA(HKEY_CLASSES_ROOT, "RTestCls\\Sub", &k);
        e |= RegSetValueExA(k, "Thread", 0, REG_SZ, (CONST BYTE *)"Apartment", 10);
        ck(e == 0, "HKCR named value set e=%ld", e, 0);
        d = 0x12345678;
        e = RegSetValueExW(k, L"Flags", 0, REG_DWORD, (CONST BYTE *)&d, 4);
        ck(e == 0, "HKCR named DWORD set (W) e=%ld", e, 0);
        e = RegSetValueA(HKEY_CLASSES_ROOT, "RTestCls\\Sub", REG_SZ, "default", 7);
        ck(e == 0, "HKCR default set e=%ld", e, 0);
        RegCloseKey(k);
        e = RegOpenKeyA(HKEY_CLASSES_ROOT, "RTestCls", &k2);
        e |= RegOpenKeyExW(k2, L"Sub", 0, KEY_READ, &k);      /* through its parent */
        cb = sizeof wb;
        e |= RegQueryValueExW(k, L"Thread", NULL, &t, (LPBYTE)wb, &cb);
        ck(e == 0 && t == REG_SZ && cb == 20 && wb[0] == 'A' && wb[8] == 't', "HKCR named back e=%ld cb=%lu", e, cb);
        cb = 4; d = 0;
        e = RegQueryValueExA(k, "Flags", NULL, &t, (LPBYTE)&d, &cb);
        ck(e == 0 && t == REG_DWORD && d == 0x12345678, "HKCR named DWORD back e=%ld %08lX", e, d);
        cb = 4;
        e = RegQueryValueExA(k, "None", NULL, &t, (LPBYTE)&d, &cb);
        ck(e == ERROR_FILE_NOT_FOUND, "HKCR absent value e=%ld", e, 0);
        for (i = 0; i < 8; i++) {
            cn = sizeof nm;
            if (RegEnumValueA(k, i, nm, &cn, NULL, &t, NULL, NULL) != ERROR_SUCCESS) break;
            lg(nm[0] ? nm : "(default)", 0, 0);
        }
        ck(i == 3, "HKCR 3 values enumerated (%lu)", i, 0);
        cb = 0;
        e = RegQueryInfoKeyA(k, NULL, NULL, NULL, NULL, NULL, NULL, &cb, NULL, NULL, NULL, NULL);
        ck(e == 0 && cb == 3, "HKCR QueryInfoKey e=%ld values %lu", e, cb);
        cb = 1;
        e = RegDeleteValueA(k, "Thread");
        ck(e == 0 && RegQueryValueExA(k, "Thread", NULL, &t, NULL, &cb) == ERROR_FILE_NOT_FOUND, "HKCR named deleted e=%ld", e, 0);
        RegCloseKey(k);
        RegCloseKey(k2);
        e = RegDeleteKeyA(HKEY_CLASSES_ROOT, "RTestCls");
        e |= RegCreateKeyA(HKEY_CLASSES_ROOT, "RTestCls\\Sub", &k);
        ck(e == 0 && RegQueryValueExA(k, "Flags", NULL, &t, NULL, &cb) == ERROR_FILE_NOT_FOUND, "HKCR key deleted with its values e=%ld", e, 0);
        RegCloseKey(k);
        RegDeleteKeyA(HKEY_CLASSES_ROOT, "RTestCls");
    }

    /* handles are released */
    for (i = 0; i < 200; i++) {
        if (RegOpenKeyA(HKEY_CURRENT_USER, "Software\\RTest", &k)) break;
        RegCloseKey(k);
    }
    ck(i == 200, "open/close 200 times (%lu)", i, 0);

    lg("%d BAD", bad, 0);
    ExitProcess(0);
}
