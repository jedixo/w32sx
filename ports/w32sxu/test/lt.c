/* LT.EXE - long file names for Unicode programs (W32SXU's lfn.c): makes, finds,
   renames, copies and deletes long-named files and folders in C:\LT.TST;
   the results go to C:\LT.TXT ("0 BAD"). */
#define UNICODE
#include <windows.h>

static HANDLE out;
static int bad;
static void lg(const char *s)
{
    DWORD k;
    WriteFile(out, s, lstrlenA(s), &k, NULL);
    WriteFile(out, "\r\n", 2, &k, NULL);
}
static void ck(BOOL c, const char *what)
{
    char b[200];
    wsprintfA(b, "%s %s (%lu)", c ? "ok " : "BAD", what, c ? 0 : GetLastError());
    if (!c) bad++;
    lg(b);
}
static int same(LPCWSTR a, LPCWSTR b) { return !lstrcmpiW(a, b); }
static int count(LPCWSTR pat, LPWSTR last)
{
    WIN32_FIND_DATA d;
    HANDLE h = FindFirstFile(pat, &d);
    int n = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do { if (d.cFileName[0] != '.') { n++; if (last) lstrcpyW(last, d.cFileName); } } while (FindNextFile(h, &d));
    FindClose(h);
    return n;
}
static BOOL mk(LPCWSTR n, const char *s)
{
    HANDLE f = CreateFile(n, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD k;
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    WriteFile(f, s, lstrlenA(s), &k, NULL);
    CloseHandle(f);
    return TRUE;
}
static DWORD size(LPCWSTR n)
{
    HANDLE f = CreateFile(n, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD s;
    if (f == INVALID_HANDLE_VALUE) return (DWORD)-1;
    s = GetFileSize(f, NULL);
    CloseHandle(f);
    return s;
}
#define T L"C:\\LT.TST"
void __stdcall start(void)
{
    WCHAR b[MAX_PATH], *p;
    WIN32_FIND_DATA d;
    HANDLE h;
    DWORD m = 0, i;
    char num[40];
    out = CreateFileA("C:\\LT.TXT", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    ck(GetVolumeInformation(L"C:\\", NULL, 0, NULL, &m, NULL, NULL, 0) && m == 255, "255 characters");
    ck(CreateDirectory(T, NULL), "folder");
    ck(CreateDirectory(T L"\\A Long Folder Name", NULL), "long folder");
    ck(GetFileAttributes(T L"\\a long folder name") == FILE_ATTRIBUTE_DIRECTORY, "its attributes");
    ck(!CreateDirectory(T L"\\A LONG FOLDER NAME", NULL), "not made twice");
    ck(mk(T L"\\A Long Folder Name\\The first file.text", "12345"), "long file");
    ck(mk(T L"\\A Long Folder Name\\The first file.text", "1234567"), "written again");
    ck(size(T L"\\A Long Folder Name\\THE FIRST FILE.TEXT") == 7, "its size");
    ck(mk(T L"\\A Long Folder Name\\The first file two.text", "1"), "another");
    ck(mk(T L"\\A Long Folder Name\\PLAIN.TXT", "1"), "an 8.3 file");
    ck(GetFileAttributesA("C:\\LT.TST\\ALONGF~1\\THEFIR~2.TEX") != (DWORD)-1, "its alias");
    ck(count(T L"\\A Long Folder Name\\*.*", NULL) == 3, "3 files found");
    ck(count(T L"\\A Long Folder Name\\*", NULL) == 3, "3 files found with *");
    ck(count(T L"\\A Long Folder Name\\The first*", NULL) == 2, "2 with a long pattern");
    h = FindFirstFile(T L"\\A Long Folder Name\\the first FILE.text", &d);
    ck(h != INVALID_HANDLE_VALUE && same(d.cFileName, L"The first file.text") && same(d.cAlternateFileName, L"THEFIR~1.TEX"), "both names");
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    ck(GetFileAttributes(T L"\\A Long Folder Name\\No such file.text") == (DWORD)-1 && GetLastError() == ERROR_FILE_NOT_FOUND, "a file that is not there");
    ck(GetFileAttributes(T L"\\No such folder\\x") == (DWORD)-1 && GetLastError() == ERROR_PATH_NOT_FOUND, "a folder that is not there");
    ck(CopyFile(T L"\\A Long Folder Name\\The first file.text", T L"\\A Copy Of It.text", TRUE) && size(T L"\\A Copy Of It.text") == 7, "copy");
    ck(MoveFile(T L"\\A Copy Of It.text", T L"\\Renamed, With Comma.text") && size(T L"\\Renamed, With Comma.text") == 7, "rename");
    ck(GetFileAttributes(T L"\\A Copy Of It.text") == (DWORD)-1, "the old name is gone");
    ck(MoveFile(T L"\\Renamed, With Comma.text", T L"\\SHORT.TXT") && GetFileAttributesA("C:\\LT.TST\\LONGNAME.W32") != (DWORD)-1, "rename to 8.3");
    ck(GetShortPathName(T L"\\A Long Folder Name\\The first file.text", b, MAX_PATH) && same(b, T L"\\ALONGF~1\\THEFIR~1.TEX"), "GetShortPathName");
    ck(GetFullPathName(T L"\\A Long Folder Name\\.\\x\\..\\The first file.text", MAX_PATH, b, &p) && same(b, T L"\\A Long Folder Name\\The first file.text") && same(p, L"The first file.text"), "GetFullPathName");
    ck(SetCurrentDirectory(T L"\\A Long Folder Name") && size(L"The first file.text") == 7, "a relative path");
    ck(WritePrivateProfileString(L"S", L"K", L"value", T L"\\A Long Folder Name\\Some settings.ini"), "profile written");
    GetPrivateProfileString(L"S", L"K", L"", b, MAX_PATH, T L"\\A Long Folder Name\\Some settings.ini");
    ck(same(b, L"value"), "profile read");
    for (i = 0; i < 12; i++) {
        wsprintf(b, T L"\\Many files number %d.dat", i);
        if (!mk(b, "x")) break;
    }
    ck(i == 12 && count(T L"\\Many files*.dat", NULL) == 12, "12 more");
    ck(GetFileAttributesA("C:\\LT.TST\\MANYF~10.DAT") != (DWORD)-1, "alias ~10");
    for (i = 0; i < 12; i++) {
        wsprintf(b, T L"\\Many files number %d.dat", i);
        if (!DeleteFile(b)) break;
    }
    ck(i == 12 && count(T L"\\Many*", NULL) == 0, "deleted");
    SetCurrentDirectory(L"C:\\");
    ck(MoveFile(T L"\\A Long Folder Name", T L"\\Another Folder Name"), "folder renamed");
    ck(count(T L"\\Another Folder Name\\The first*", NULL) == 2, "its files kept their names");
    DeleteFile(T L"\\Another Folder Name\\Some settings.ini");
    ck(!RemoveDirectory(T L"\\Another Folder Name"), "not removed while it has files");
    ck(size(T L"\\Another Folder Name\\The first file.text") == 7, "and its names are still there");
    ck(DeleteFile(T L"\\Another Folder Name\\The first file.text") && DeleteFile(T L"\\Another Folder Name\\The first file two.text") &&
       DeleteFile(T L"\\Another Folder Name\\PLAIN.TXT"), "files deleted");
    ck(RemoveDirectory(T L"\\Another Folder Name"), "folder removed");
    ck(DeleteFile(T L"\\SHORT.TXT") && RemoveDirectory(T), "all gone");
    wsprintfA(num, "%d BAD", bad);
    lg(num);
    CloseHandle(out);
    ExitProcess(bad);
}
