/* TT.EXE - threads on Win32s (W32SXU thread.c). Results in C:\TT.TXT, one
   line per check, "ok" or "BAD", and the number of failures at the end. */
#include <windows.h>

static HANDLE logf;
static int bad;
static HWND hw;
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
static void lg(const char *fmt, DWORD a, DWORD b)
{
    char s[200]; DWORD n;
    wsprintfA(s, fmt, a, b); lstrcatA(s, "\r\n");
    logf = CreateFileA("C:\\TT.TXT", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    SetFilePointer(logf, 0, NULL, FILE_END);
    WriteFile(logf, s, lstrlenA(s), &n, NULL);
    CloseHandle(logf);
}
static void ck(int ok, const char *what, DWORD a, DWORD b)
{
    char s[160];
    wsprintfA(s, "%s %s", (LPSTR)(ok ? "ok " : "BAD"), (LPSTR)what);
    lg(s, a, b);
    if (!ok) bad++;
}
static void pump(void)
{
    MSG m;
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
}

/* 1. two workers interleaving with Sleep */
static char order[64];
static int on;
static DWORD WINAPI w_sleep(LPVOID a)
{
    int i;
    for (i = 0; i < 4; i++) { order[on++] = (char)(DWORD)a; Sleep(60); }
    return 40 + (DWORD)a - 'a';
}

/* 2. critical section held across Sleep */
static CRITICAL_SECTION cs;
static int shared, maxin, inside;
static DWORD WINAPI w_cs(LPVOID a)
{
    int i;
    (void)a;
    for (i = 0; i < 5; i++) {
        EnterCriticalSection(&cs);
        inside++; if (inside > maxin) maxin = inside;
        shared++;
        Sleep(10);
        inside--;
        LeaveCriticalSection(&cs);
        Sleep(0);
    }
    return 0;
}

/* 3. semaphore producer / consumer */
static HANDLE sem, done_ev;
static int consumed;
static DWORD WINAPI w_cons(LPVOID a)
{
    (void)a;
    while (WaitForSingleObject(sem, 2000) == WAIT_OBJECT_0) if (++consumed == 6) break;
    SetEvent(done_ev);
    return 0;
}

/* 4. TLS, LastError and thread IDs */
static DWORD tlsi, tid2;
static int tlsok, errok;
static DWORD WINAPI w_tls(LPVOID a)
{
    TlsSetValue(tlsi, (LPVOID)0x2222);
    SetLastError(2222);
    tid2 = GetCurrentThreadId();
    Sleep(50);
    errok = GetLastError() == 2222;
    tlsok = TlsGetValue(tlsi) == (LPVOID)0x2222;
    (void)a;
    return 0;
}

/* 5. a thread with its own window and message loop */
static DWORD wtid;
static int wgot, wquit;
static HWND wwin;
static LRESULT CALLBACK wwp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_USER + 5) { wgot += (int)w; return 0; }
    return DefWindowProcA(h, m, w, l);
}
static DWORD WINAPI w_loop(LPVOID a)
{
    MSG m;
    (void)a;
    wwin = CreateWindowA("TTW", "worker", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, GetModuleHandleA(NULL), NULL);
    while (GetMessageA(&m, NULL, 0, 0)) {
        if (!m.hwnd && m.message == WM_USER + 6) { wgot += 100; if (wgot >= 103) PostQuitMessage(7); continue; }
        DispatchMessageA(&m);
    }
    wquit = (int)m.wParam;
    DestroyWindow(wwin);
    return 0;
}

/* 6. main waits inside its window procedure while the worker sends to it */
static int sent, done6, nest6;
static HANDLE t6;
static DWORD r6;
static int ctx; static HWND ctxw; static LPARAM ctxl;
static LRESULT CALLBACK mwp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_CONTEXTMENU) { ctx++; ctxw = (HWND)w; ctxl = l; return 0; }
    if (m == WM_USER + 1) { sent++; return 77; }
    if (m == WM_USER + 2) { nest6 = 1; r6 = WaitForSingleObject(t6, 3000); done6 = 1; return 0; }
    return DefWindowProcA(h, m, w, l);
}
static LRESULT res6;
static DWORD WINAPI w_send(LPVOID a)
{
    (void)a;
    Sleep(30);
    res6 = SendMessageA(hw, WM_USER + 1, 0, 0);
    return 5;
}

/* 7. an exception on a worker, handled there */
static int handled;
static int __cdecl h7(EXCEPTION_RECORD *er, void *frame, CONTEXT *c, void *dc)
{
    (void)frame; (void)dc; (void)er;
    handled++;
    c->Eip += 2;
    return 0;
}
static DWORD WINAPI w_seh(LPVOID a)
{
    DWORD rec[2];
    (void)a;
    rec[1] = (DWORD)h7;
    _asm {
        mov eax, fs:[0]
        mov rec, eax
        lea eax, rec
        mov fs:[0], eax
    }
    Sleep(20);                      /* switch away and back with the frame set */
    _asm {
        xor eax, eax
        mov eax, [eax]
        mov eax, rec
        mov fs:[0], eax
    }
    return 9;
}

void __stdcall start(void)
{
    WNDCLASSA wc; HANDLE t[4]; DWORD id[4], code, r, t0; int i; MSG m;
    HINSTANCE hi = GetModuleHandleA(NULL);
    DeleteFileA("C:\\TT.TXT");
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = mwp; wc.hInstance = hi; wc.lpszClassName = "TTM";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassA(&wc);
    wc.lpfnWndProc = wwp; wc.lpszClassName = "TTW";
    RegisterClassA(&wc);
    hw = CreateWindowA("TTM", "TT threads", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 300, 120, NULL, NULL, hi, NULL);
    lg("main thread %08lX", GetCurrentThreadId(), 0);

    /* 1 */
    t[0] = CreateThread(NULL, 0, w_sleep, (LPVOID)'a', 0, &id[0]);
    t[1] = CreateThread(NULL, 0, w_sleep, (LPVOID)'b', 0, &id[1]);
    ck(t[0] && t[1] && id[0] != id[1], "1 CreateThread %08lX %08lX", (DWORD)t[0], (DWORD)t[1]);
    r = WaitForMultipleObjects(2, t, TRUE, 5000);
    order[on] = 0;
    ck(r == WAIT_OBJECT_0, "1 WaitForMultipleObjects(all) %lu", r, 0);
    ck(on == 8 && order[0] != order[1], "1 interleaved: %s", (DWORD)order, 0);
    ck(GetExitCodeThread(t[0], &code) && code == 40, "1 exit code a %lu", code, 0);
    ck(GetExitCodeThread(t[1], &code) && code == 41, "1 exit code b %lu", code, 0);
    CloseHandle(t[0]); CloseHandle(t[1]);

    /* 2 */
    InitializeCriticalSection(&cs);
    t[0] = CreateThread(NULL, 0, w_cs, NULL, 0, &id[0]);
    t[1] = CreateThread(NULL, 0, w_cs, NULL, 0, &id[1]);
    t[2] = CreateThread(NULL, 0, w_cs, NULL, 0, &id[2]);
    r = WaitForMultipleObjects(3, t, TRUE, 5000);
    ck(r == WAIT_OBJECT_0 && shared == 15 && maxin == 1, "2 critical section: count %d, most inside %d", shared, maxin);
    for (i = 0; i < 3; i++) CloseHandle(t[i]);

    /* 3 */
    sem = CreateSemaphoreA(NULL, 0, 10, NULL);
    done_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
    ck(sem && done_ev, "3 semaphore %08lX event %08lX", (DWORD)sem, (DWORD)done_ev);
    t[0] = CreateThread(NULL, 0, w_cons, NULL, 0, &id[0]);
    for (i = 0; i < 6; i++) { ReleaseSemaphore(sem, 1, NULL); Sleep(15); }
    t0 = GetTickCount();
    r = MsgWaitForMultipleObjects(1, &done_ev, FALSE, 3000, QS_ALLINPUT);
    while (r == WAIT_OBJECT_0 + 1 && GetTickCount() - t0 < 3000) {
        pump();
        r = MsgWaitForMultipleObjects(1, &done_ev, FALSE, 3000, QS_ALLINPUT);
    }
    ck(r == WAIT_OBJECT_0 && consumed == 6, "3 consumed %d (wait %lu)", consumed, r);
    ck(WaitForSingleObject(done_ev, 0) == WAIT_OBJECT_0, "3 manual-reset event stays set", 0, 0);
    ResetEvent(done_ev);
    ck(WaitForSingleObject(done_ev, 0) == WAIT_TIMEOUT, "3 reset", 0, 0);
    r = WaitForSingleObject(done_ev, 100);
    ck(r == WAIT_TIMEOUT, "3 timed wait times out %lu", r, 0);
    CloseHandle(t[0]);

    /* 4 */
    tlsi = TlsAlloc();
    TlsSetValue(tlsi, (LPVOID)0x1111);
    t[0] = CreateThread(NULL, 0, w_tls, NULL, 0, &id[0]);
    SetLastError(1111);
    WaitForSingleObject(t[0], 3000);
    code = GetLastError();
    ck(TlsGetValue(tlsi) == (LPVOID)0x1111 && tlsok, "4 TLS per thread (main %08lX, worker ok %d)", (DWORD)TlsGetValue(tlsi), tlsok);
    ck(code == 1111 && errok, "4 last error per thread %lu, worker ok %d", code, errok);
    ck(tid2 == id[0] && tid2 != GetCurrentThreadId(), "4 thread ID %08lX", tid2, 0);
    CloseHandle(t[0]);

    /* 5 */
    t[0] = CreateThread(NULL, 0, w_loop, NULL, 0, &wtid);
    Sleep(50);
    ck(wwin != NULL, "5 worker window %08lX", (DWORD)wwin, 0);
    SendMessageA(wwin, WM_USER + 5, 3, 0);
    ck(PostThreadMessageA(wtid, WM_USER + 6, 0, 0), "5 PostThreadMessage", 0, 0);
    r = MsgWaitForMultipleObjects(1, &t[0], FALSE, 3000, QS_ALLINPUT);
    while (r == WAIT_OBJECT_0 + 1) { pump(); r = MsgWaitForMultipleObjects(1, &t[0], FALSE, 3000, QS_ALLINPUT); }
    ck(r == WAIT_OBJECT_0 && wgot == 103 && wquit == 7, "5 worker loop ended: got %d, quit code %d", wgot, wquit);
    ck(!PeekMessageA(&m, NULL, WM_QUIT, WM_QUIT, PM_NOREMOVE), "5 no WM_QUIT for the main thread", 0, 0);
    CloseHandle(t[0]);

    /* 6 */
    t6 = CreateThread(NULL, 0, w_send, NULL, 0, &id[0]);
    PostMessageA(hw, WM_USER + 2, 0, 0);
    t0 = GetTickCount();
    while (!done6 && GetTickCount() - t0 < 4000) { pump(); Sleep(10); }
    ck(nest6 && r6 == WAIT_OBJECT_0 && sent == 1 && res6 == 77, "6 wait in a window procedure, worker sends: sent %d, result %d", sent, (DWORD)res6);
    CloseHandle(t6);

    /* 7 */
    t[0] = CreateThread(NULL, 0, w_seh, NULL, 0, &id[0]);
    r = WaitForSingleObject(t[0], 3000);
    GetExitCodeThread(t[0], &code);
    ck(r == WAIT_OBJECT_0 && handled == 1 && code == 9, "7 exception on a worker handled %d, exit %lu", handled, code);
    CloseHandle(t[0]);

    /* 8: suspended start, resume */
    on = 0;
    t[0] = CreateThread(NULL, 0, w_sleep, (LPVOID)'s', CREATE_SUSPENDED, &id[0]);
    Sleep(100);
    ck(on == 0, "8 suspended thread has not run (%d)", on, 0);
    ResumeThread(t[0]);
    r = WaitForSingleObject(t[0], 3000);
    ck(r == WAIT_OBJECT_0 && on == 4, "8 resumed thread ran (%d)", on, 0);
    CloseHandle(t[0]);

    /* 9: WM_CONTEXTMENU from DefWindowProc, passed up from a child */
    {
        HWND c = CreateWindowA("TTW", "child", WS_CHILD | WS_VISIBLE, 10, 10, 50, 30, hw, NULL, hi, NULL);
        POINT pt = { 5, 6 };
        ClientToScreen(c, &pt);
        SendMessageA(c, WM_RBUTTONUP, 0, MAKELPARAM(5, 6));
        ck(ctx == 1 && ctxw == c && (short)LOWORD(ctxl) == pt.x && (short)HIWORD(ctxl) == pt.y,
           "9 WM_CONTEXTMENU from a child's right-click: %d, at %08lX", ctx, (DWORD)ctxl);
        DestroyWindow(c);
    }

    pump();
    lg("done, %d bad", bad, 0);
    DestroyWindow(hw);
    ExitProcess(bad);
}
