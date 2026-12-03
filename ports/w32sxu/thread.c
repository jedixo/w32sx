/* thread.c - threads for Win32s (included by w32sxu.c).

   Win32s gives each process one thread: CreateThread, the events, semaphores
   and the multiple-object waits are stubs; WaitForSingleObject always answers
   "signalled" and the critical section functions do nothing. Here a process
   can have as many threads as it likes, run cooperatively:

   - Each thread has its own 32-bit stack. Win32s calls window procedures and
     other callbacks on the stack of whichever thread called down into 16-bit
     Windows, so USER and GDI can be called from any thread. A thread switch
     exchanges the stack and the per-thread fields of the thread information
     block: exception list, stack limits, thread ID, last error and the 64 TLS
     slots (Win32s keeps them at fs:[3Ch]).
   - Threads change only where a Win32 thread could block: Sleep, the waits,
     GetMessage, PeekMessage, WaitMessage, a busy critical section, thread exit
     (W32SX sends those here for a process that has created a thread), and on
     a timer while the program sits in a modal loop of Windows' own (a dialog
     box, a menu). A thread that computes without calling any of them keeps the
     processor, as every Windows 3.1 program does.
   - The 16-bit stack is shared, so a thread that stopped inside a callback
     from 16-bit Windows (its exception list holds a Win32s thunk frame) must
     go on before any thread that stopped inside one earlier; threads that
     stopped outside any callback can always go on. ns[] is that order.
   - All threads of a process share its message queue, as Windows 3.1 has one
     per task: GetMessage on any thread may return a message for a window of
     another thread, and the window procedure runs on the thread that
     dispatches it. Messages posted to a thread (PostThreadMessage, and
     PostQuitMessage on any thread but the first) are kept per thread, and only
     the first thread receives WM_QUIT from the queue.

   Thread, event, semaphore and (wide-named) mutex handles are 0xC0E00000 +
   4 * index into objs[], which, like all data of a Win32s DLL, every process
   shares, so named events and semaphores work between processes too. */

#include "orig.h"           /* A_Name: Win32s's own functions, past W32SX's wrappers */
/* (called through variables: Open Watcom miscompiles a call to a constant address) */
static BOOL (WINAPI *O_PeekMessageA)(LPMSG, HWND, UINT, UINT, UINT) = (BOOL (WINAPI *)(LPMSG, HWND, UINT, UINT, UINT))A_PeekMessageA;
static BOOL (WINAPI *O_GetMessageA)(LPMSG, HWND, UINT, UINT) = (BOOL (WINAPI *)(LPMSG, HWND, UINT, UINT))A_GetMessageA;
static BOOL (WINAPI *O_WaitMessage)(VOID) = (BOOL (WINAPI *)(VOID))A_WaitMessage;
static VOID (WINAPI *O_Sleep)(DWORD) = (VOID (WINAPI *)(DWORD))A_Sleep;
static VOID (WINAPI *O_PostQuitMessage)(int) = (VOID (WINAPI *)(int))A_PostQuitMessage;
static BOOL (WINAPI *O_PostThreadMessageA)(DWORD, UINT, WPARAM, LPARAM) = (BOOL (WINAPI *)(DWORD, UINT, WPARAM, LPARAM))A_PostThreadMessageA;
static VOID (WINAPI *O_ExitThread)(DWORD) = (VOID (WINAPI *)(DWORD))A_ExitThread;
static BOOL (WINAPI *O_GetExitCodeThread)(HANDLE, LPDWORD) = (BOOL (WINAPI *)(HANDLE, LPDWORD))A_GetExitCodeThread;

#define THUNKSEH 0xB00235E0u        /* handler of the frame every Win32s thunk sets */
#define PM_NOYIELD_ 0x0002

enum { O_FREE, O_THREAD, O_EVENT, O_SEM, O_MUTEX, O_CHANGE };
typedef struct TH TH;
typedef struct {
    BYTE type, manual;
    WORD ref;
    DWORD pid;
    LONG cnt, max;                  /* event: state; semaphore: count, maximum;
                                       mutex: recursion, owner; thread: done, code */
    TH *t;
    char name[48];
} OBJ;
#define NOBJ 512
static OBJ objs[NOBJ];
#define OBJBASE 0xC0E00000u
#define ISOBJ(h) (((DWORD)(h) & 0xFFFFF000u) == OBJBASE)

enum { T_RUN, T_WAIT, T_DONE };
enum { W_NONE, W_OBJ, W_MSG, W_CS, W_SLEEP };
#define TQ 16
#define NWIN 160
struct TH {
    TH *next;                       /* ring of the process's threads */
    struct PR *p;
    OBJ *o;                         /* its handle object (none for the first thread) */
    DWORD esp;
    DWORD seh, top, lim, tid, err, tls[64];
    BYTE *stk;
    int st, susp, nested;
    int wk, timed, all, msgw;       /* what it waits for */
    DWORD dl, n, res;
    HANDLE hs[MAXIMUM_WAIT_OBJECTS];
    HWND fh; UINT fmin, fmax;
    CRITICAL_SECTION *cs;
    LPTHREAD_START_ROUTINE fn;
    LPVOID arg;
    MSG q[TQ];                      /* messages posted to this thread */
    int qn;
};
typedef struct PR {
    DWORD pid;
    TH *main, *cur;
    int alive;
    TH *ns[64];                     /* stopped inside a callback, oldest first */
    int nn;
    UINT timer;
    struct { HWND h; TH *t; } win[NWIN];    /* windows and the threads that made them */
} PR;
#define NPR 32
static PR *prs[NPR];

static DWORD *teb(void)
{
    DWORD *t = NULL;
    _asm {
        mov eax, fs:[18h]
        mov t, eax
    }
    return t;
}
static PR *pr_find(void)
{
    DWORD pid = teb()[8];
    int i;
    for (i = 0; i < NPR; i++) if (prs[i] && prs[i]->pid == pid) return prs[i];
    return NULL;
}
static PR *pr_get(void)
{
    PR *p = pr_find();
    TH *t;
    int i;
    if (p) return p;
    for (i = 0; i < NPR && prs[i]; i++) ;
    if (i == NPR) return NULL;
    p = ualloc(sizeof *p);
    t = ualloc(sizeof *t);
    if (!p || !t) return NULL;
    memset(p, 0, sizeof *p);
    memset(t, 0, sizeof *t);
    p->pid = teb()[8];
    t->p = p;
    t->next = t;
    t->tid = teb()[9];
    p->main = p->cur = t;
    p->alive = 1;
    prs[i] = p;
    return p;
}

/* ------------------------------------------------------------ switching */

static void __declspec(naked) __cdecl swctx(DWORD *save, DWORD to)
{
    (void)save; (void)to;
    _asm {
        mov eax, [esp+4]
        mov edx, [esp+8]
        push ebp
        push ebx
        push esi
        push edi
        mov [eax], esp
        mov esp, edx
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
static int sehnested(void)
{
    DWORD *r = NULL;
    int k;
    _asm {
        mov eax, fs:[0]
        mov r, eax
    }
    for (k = 0; k < 4096 && r && (DWORD)r != 0xFFFFFFFFu; k++, r = (DWORD *)r[0])
        if (r[1] == THUNKSEH) return 1;
    return 0;
}
static void tsave(TH *t)
{
    DWORD *b = teb();
    t->seh = b[0]; t->top = b[1]; t->lim = b[2]; t->tid = b[9]; t->err = b[13];
    memcpy(t->tls, b + 15, sizeof t->tls);
}
static void tload(TH *t)
{
    DWORD *b = teb();
    b[0] = t->seh; b[1] = t->top; b[2] = t->lim; b[9] = t->tid; b[13] = t->err;
    memcpy(b + 15, t->tls, sizeof t->tls);
}

static int chgpoll(OBJ *o);
static int sig(OBJ *o, TH *t)
{
    switch (o->type) {
    case O_EVENT: return o->cnt != 0;
    case O_CHANGE: return chgpoll(o);
    case O_SEM: return o->cnt > 0;
    case O_MUTEX: return o->cnt == 0 || (DWORD)o->max == t->tid;
    case O_THREAD: return o->cnt != 0;
    }
    return 1;
}
static void take(OBJ *o, TH *t)
{
    switch (o->type) {
    case O_EVENT: if (!o->manual) o->cnt = 0; break;
    case O_SEM: o->cnt--; break;
    case O_MUTEX: o->cnt++; o->max = (LONG)t->tid; break;
    }
}
static OBJ *obj(HANDLE h)
{
    DWORD i = ((DWORD)h - OBJBASE) >> 2;
    if (!ISOBJ(h) || i >= NOBJ || objs[i].type == O_FREE) return NULL;
    return &objs[i];
}

/* the thread that made window h (or the nearest parent or owner it knows);
   NULL: unknown, or one that has ended */
static TH *wowner(PR *p, HWND h)
{
    int i, k;
    for (k = 0; h && k < 32; k++, h = GetParent(h))
        for (i = 0; i < NWIN; i++)
            if (p->win[i].h == h) return p->win[i].t && p->win[i].t->st != T_DONE ? p->win[i].t : NULL;
    return NULL;
}
static void wown(PR *p, HWND h, TH *t)
{
    int i, f = -1;
    for (i = 0; i < NWIN; i++) {
        if (p->win[i].h == h) { p->win[i].t = t; return; }
        if (f < 0 && (!p->win[i].h || !IsWindow(p->win[i].h))) f = i;
    }
    if (f >= 0) { p->win[f].h = h; p->win[f].t = t; }
}
/* W32SX's CreateWindowExA, for a process with threads: the window is the
   current thread's */
VOID UAPI H_WinOwn(HWND h)
{
    PR *p = pr_find();
    if (p && h) wown(p, h, p->cur);
}
static BOOL CALLBACK wown_main(HWND h, LPARAM l)
{
    PR *p = (PR *)l;
    wown(p, h, p->main);
    return TRUE;
}

static BOOL tpeek1(TH *t, MSG *m, HWND h, UINT a, UINT b, UINT fl);
/* a waiting thread's message: its own queue first; threads other than the
   first never take WM_QUIT from the process's queue. Windows 3.1 has one
   queue per task; NT one per thread: a message for a window another thread
   made is left to that thread while it can take it (runs, or waits for
   messages) - Explorer's main thread took the button-up a list view's drag
   loop on the window's own thread was waiting for, and the loop never ended. */
static BOOL tpeek(TH *t, MSG *m, HWND h, UINT a, UINT b, UINT fl)
{
    int i;
    for (i = 0; i < t->qn; i++)
        if ((!a && !b) || (t->q[i].message >= a && t->q[i].message <= b)) {
            *m = t->q[i];
            if (fl & PM_REMOVE) { t->qn--; memmove(t->q + i, t->q + i + 1, (t->qn - i) * sizeof *m); }
            return TRUE;
        }
    if (!h && t->p->alive > 1) {
        MSG k;
        TH *u;
        if (!tpeek1(t, &k, NULL, a, b, PM_NOREMOVE | (fl & PM_NOYIELD_))) return FALSE;
        if (k.hwnd && (u = wowner(t->p, k.hwnd)) != NULL && u != t && !u->susp &&
            (u->st == T_RUN || (u->st == T_WAIT && (u->wk == W_MSG || u->msgw))))
            return FALSE;
    }
    return tpeek1(t, m, h, a, b, fl);
}
static BOOL tpeek1(TH *t, MSG *m, HWND h, UINT a, UINT b, UINT fl)
{
    if (t == t->p->main) return O_PeekMessageA(m, h, a, b, fl);
    /* the first message the filter takes, then that one by its own number: a
       range from WM_QUIT + 1 up to the top took no keyboard or mouse messages
       (Win32s), so a dialog on a second thread (the taskbar's Properties) drew
       itself but never got its input */
    if (((!a && !b) || (a <= WM_QUIT && b >= WM_QUIT)) && O_PeekMessageA(m, h, a, b, (fl & ~PM_REMOVE) | PM_NOYIELD_)) {
        if (m->message != WM_QUIT) return !(fl & PM_REMOVE) || O_PeekMessageA(m, h, m->message, m->message, fl);
    }
    if (!a && !b) b = 0xFFFFFFFFu;
    if (a <= WM_QUIT && b >= WM_QUIT) {
        if (a < WM_QUIT && O_PeekMessageA(m, h, a, WM_QUIT - 1, fl)) return TRUE;
        return b > WM_QUIT && O_PeekMessageA(m, h, WM_QUIT + 1, b, fl);
    }
    return O_PeekMessageA(m, h, a, b, fl);
}

/* can t go on? (takes what it waited for if so) */
static int ready(TH *t)
{
    DWORD i, k;
    MSG m;
    if (t->st == T_DONE || t->susp) return 0;
    if (t->st == T_RUN) return 1;
    switch (t->wk) {
    case W_OBJ:
        for (i = k = 0; i < t->n; i++) {
            OBJ *o = obj(t->hs[i]);
            if (!o || sig(o, t)) { if (!t->all) break; k++; }
        }
        if (t->all ? k == t->n : i < t->n) {
            if (t->all) { for (i = 0; i < t->n; i++) if (obj(t->hs[i])) take(obj(t->hs[i]), t); t->res = WAIT_OBJECT_0; }
            else { if (obj(t->hs[i])) take(obj(t->hs[i]), t); t->res = WAIT_OBJECT_0 + i; }
            goto go;
        }
        if (t->msgw && tpeek(t, &m, NULL, 0, 0, PM_NOREMOVE | PM_NOYIELD_)) { t->res = WAIT_OBJECT_0 + t->n; goto go; }
        break;
    case W_MSG:
        if (tpeek(t, &m, t->fh, t->fmin, t->fmax, PM_NOREMOVE | PM_NOYIELD_)) goto go;
        break;
    case W_CS:
        if (t->cs->RecursionCount <= 0) goto go;
        break;
    }
    if (t->timed && (LONG)(GetTickCount() - t->dl) >= 0) { t->res = WAIT_TIMEOUT; goto go; }
    return 0;
go:
    t->st = T_RUN;
    t->wk = W_NONE;
    return 1;
}

static void reap(PR *p);
static VOID CALLBACK tproc(HWND h, UINT m, UINT id, DWORD tm);

/* debugging: while C:\THREADS.LOG exists, the threads' states, every 2 s
   while all wait (thread, state, why, objects, window filter, queue) */
static DWORD tdump_at;
static void tdump(PR *p)
{
    char s[200];
    DWORD n, now = GetTickCount();
    HANDLE f;
    TH *u = p->main;
    MSG m;
    if (now - tdump_at < 2000) return;
    tdump_at = now;
    f = CreateFileA("C:\\THREADS.LOG", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    SetFilePointer(f, 0, NULL, FILE_END);
    n = O_PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE | PM_NOYIELD_);
    {
        TH *o = n && m.hwnd ? wowner(p, m.hwnd) : NULL;
        n = wsprintfA(s, "%lu pid %08lX head %s %04X msg %04X owner %08lX\r\n", now, p->pid, n ? "yes" : "no",
                      n ? (UINT)m.hwnd : 0, n ? m.message : 0, o ? o->tid : 0);
    }
    WriteFile(f, s, n, &n, NULL);
    do {
        n = wsprintfA(s, "  t %08lX%s st %d wk %d susp %d nested %d n %lu h0 %08lX msgw %d fh %04X %X-%X qn %d\r\n",
                      u->tid, u == p->cur ? "*" : " ", u->st, u->wk, u->susp, u->nested, u->n, u->n ? (DWORD)u->hs[0] : 0,
                      u->msgw, (UINT)u->fh, u->fmin, u->fmax, u->qn);
        WriteFile(f, s, n, &n, NULL);
        u = u->next;
    } while (u != p->main);
    CloseHandle(f);
}

/* nothing can go on: let the other programs run until something may have
   changed (a message, or the timer, which keeps ticking while threads wait) */
static void idle(PR *p)
{
    TH *u = p->main;
    int msgw = 0;
    MSG m;
    tdump(p);
    if (!p->timer) p->timer = SetTimer(NULL, 0, 55, (TIMERPROC)tproc);
    do {
        if (u->st == T_WAIT && !u->susp && (u->wk == W_MSG || u->msgw)) msgw = 1;
        u = u->next;
    } while (u != p->main);
    if (msgw) {
        /* our own WM_TIMER would keep WaitMessage from waiting */
        if (O_PeekMessageA(&m, NULL, WM_TIMER, WM_TIMER, PM_NOREMOVE | PM_NOYIELD_) &&
            !m.hwnd && m.wParam == p->timer)
            O_PeekMessageA(&m, NULL, WM_TIMER, WM_TIMER, PM_REMOVE | PM_NOYIELD_);
        /* a message no waiting thread may take yet (its window's thread is
           busy elsewhere): WaitMessage would return at once */
        if (O_PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE | PM_NOYIELD_)) O_Sleep(20);
        else O_WaitMessage();
    } else
        O_Sleep(20);
}

/* the current thread stops here until it can go on (its st/wk say why) */
static void sched(PR *p)
{
    TH *t = p->cur, *u, *top;
    DWORD err;
    t->nested = sehnested();
    for (;;) {
        top = p->nn ? p->ns[p->nn - 1] : NULL;
        u = t->next;
        do {
            if (u == t || !u->nested || (!t->nested && u == top)) {
                if (ready(u)) {
                    if (u != t) {
                        if (t->nested && t->st != T_DONE) p->ns[p->nn++] = t;
                        if (u->nested) p->nn--;
                        tsave(t);
                        tload(u);
                        p->cur = u;
                        swctx(&t->esp, u->esp);
                        /* back on t: whoever switched here did the rest */
                    }
                    err = teb()[13];        /* the thread's last error, past reap */
                    reap(p);
                    teb()[13] = err;
                    return;
                }
            }
            u = u->next;
        } while (u != t->next);
        idle(p);
    }
}

static void yield(PR *p) { p->cur->st = T_RUN; sched(p); }

/* A time slice: threads change only where one waits, or on the 55 ms timer,
   whose callback runs only where a thread takes messages. A thread that only
   works never lets the others run: Explorer's Start menu filler (folders,
   shortcuts, menu items) kept the taskbar's Properties sheet, which runs in a
   thread of its own, from ever taking its input. The functions such work calls
   often (FindFirst/NextFileW, InsertMenuW) let the others run every 50 ms. */
static DWORD slice_at;
static void tslice(void)
{
    DWORD now = GetTickCount();
    PR *p;
    if (now - slice_at < 50) return;
    slice_at = now;
    p = pr_find();
    if (p && p->alive > 1) yield(p);
}
static void block(PR *p) { p->cur->st = T_WAIT; sched(p); }

static VOID CALLBACK tproc(HWND h, UINT m, UINT id, DWORD tm)
{
    PR *p = pr_find();
    (void)h; (void)m; (void)id; (void)tm;
    if (p && p->alive > 1) yield(p);
}

/* threads that have ended: free their stacks (never the running one's) */
static void reap(PR *p)
{
    TH *u = p->cur, *n;
    while ((n = u->next) != p->cur) {
        if (n->st == T_DONE) {
            int i;
            for (i = 0; i < NWIN; i++) if (p->win[i].t == n) p->win[i].h = NULL, p->win[i].t = NULL;
            u->next = n->next;
            if (n->o) { n->o->t = NULL; if (!n->o->ref) n->o->type = O_FREE; }
            if (n == p->main) p->main = n->next;
            if (n->stk) VirtualFree(n->stk, 0, MEM_RELEASE);
            LocalFree(n);
        } else
            u = n;
    }
}

static void texit(DWORD code)
{
    PR *p = pr_find();
    TH *t = p->cur;
    t->st = T_DONE;
    if (t->o) { t->o->cnt = 1; t->o->max = (LONG)code; }
    if (--p->alive == 0) ExitProcess(code);         /* the last thread */
    sched(p);                                       /* never comes back */
}

static int __cdecl tfault(EXCEPTION_RECORD *er, void *frame, CONTEXT *c, void *dc)
{
    char s[600];
    DWORD *sp = (DWORD *)c->Esp, n;
    HANDLE f;
    int k;
    (void)frame; (void)dc;
    k = wsprintfA(s, "Unhandled exception %08lX at %08lX in thread %08lX.\r\n"
                  "eax %08lX ebx %08lX ecx %08lX edx %08lX\r\nesi %08lX edi %08lX ebp %08lX esp %08lX\r\n"
                  "tfault %08lX, sched %08lX\r\n",
                  er->ExceptionCode, (DWORD)er->ExceptionAddress, teb()[9],
                  c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp,
                  (DWORD)tfault, (DWORD)sched);
    k += wsprintfA(s + k, "stack %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX\r\n",
                   sp[0], sp[1], sp[2], sp[3], sp[4], sp[5], sp[6], sp[7]);
    k += wsprintfA(s + k, "stack %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX\r\n",
                   sp[8], sp[9], sp[10], sp[11], sp[12], sp[13], sp[14], sp[15]);
    k += wsprintfA(s + k, "code %08lX %08lX %08lX %08lX\r\n",
                   ((DWORD *)c->Eip)[-2], ((DWORD *)c->Eip)[-1], ((DWORD *)c->Eip)[0], ((DWORD *)c->Eip)[1]);
    f = CreateFileA("C:\\THREAD.LOG", GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { SetFilePointer(f, 0, NULL, FILE_END); WriteFile(f, s, k, &n, NULL); CloseHandle(f); }
    MessageBoxA(NULL, s, "Win32s", MB_OK | MB_ICONSTOP | MB_SYSTEMMODAL);
    ExitProcess(er->ExceptionCode);
    return 1;
}

static void tstart(void)
{
    PR *p = pr_find();
    TH *t = p->cur;
    reap(p);
    texit(t->fn(t->arg));
}

static OBJ *newobj(int type, LPCSTR name, int *existed)
{
    int i, f = -1;
    if (existed) *existed = 0;
    for (i = 0; i < NOBJ; i++) {
        if (objs[i].type == O_FREE) { if (f < 0) f = i; continue; }
        if (name && *name && !lstrcmpA(objs[i].name, name)) {
            if (objs[i].type != type) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
            objs[i].ref++;
            if (existed) *existed = 1;
            SetLastError(ERROR_ALREADY_EXISTS);
            return &objs[i];
        }
    }
    if (f < 0) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    memset(&objs[f], 0, sizeof objs[f]);
    objs[f].type = (BYTE)type;
    objs[f].ref = 1;
    objs[f].pid = teb()[8];
    if (name) lstrcpynA(objs[f].name, name, sizeof objs[f].name);
    SetLastError(0);
    return &objs[f];
}
#define HOF(o) ((HANDLE)(OBJBASE + 4 * ((o) - objs)))
static HANDLE openobj(int type, LPCSTR name)
{
    int i;
    if (name && *name)
        for (i = 0; i < NOBJ; i++)
            if (objs[i].type == type && !lstrcmpA(objs[i].name, name)) { objs[i].ref++; return HOF(&objs[i]); }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;
}

/* ------------------------------------------------------------ W32SX entry points */

/* The C run-time libraries made for Win32s (MSVCRT20, MSVCRT40 and MSVCRT 4.1)
   keep their per-process data in a TLS slot, since a Win32s process has one
   thread: a getter "mov eax, [slot variable] / push eax / call [TlsGetValue] /
   ret" fetches it, and their thread start routine needs it at once. A thread
   that starts in such a module gets that slot from the thread that creates it;
   every other slot starts empty, as in Windows NT (MFC keeps its per-thread
   state in one). */
static struct { BYTE *base; DWORD slot; } pslots[16];
/* The module (by its export name) the code at a lies in, if any */
static LPCSTR modname(LPCVOID a)
{
    MEMORY_BASIC_INFORMATION mi;
    BYTE *b;
    IMAGE_NT_HEADERS *nt;
    DWORD e;
    if (!VirtualQuery(a, &mi, sizeof mi) || !mi.AllocationBase) return "";
    b = mi.AllocationBase;
    if (*(WORD *)b != IMAGE_DOS_SIGNATURE) return "";
    nt = (IMAGE_NT_HEADERS *)(b + *(DWORD *)(b + 0x3C));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return "";
    e = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
    return e ? (LPCSTR)(b + ((IMAGE_EXPORT_DIRECTORY *)(b + e))->Name) : "";
}
static void tinherit(TH *t, LPTHREAD_START_ROUTINE fn)
{
    MEMORY_BASIC_INFORMATION mi;
    BYTE *b, *p, *e;
    IMAGE_NT_HEADERS *nt;
    DWORD slot = 0xFFFFFFFFu, var, iat;
    int i;
    if (!VirtualQuery((LPCVOID)fn, &mi, sizeof mi) || !mi.AllocationBase) return;
    b = mi.AllocationBase;
    for (i = 0; i < 16 && pslots[i].base; i++)
        if (pslots[i].base == b) { slot = pslots[i].slot; goto have; }
    if (*(WORD *)b != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS *)(b + *(DWORD *)(b + 0x3C));
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    p = b + nt->OptionalHeader.BaseOfCode;
    e = p + nt->OptionalHeader.SizeOfCode - 13;
    for (; p < e; p++) {
        if (p[0] != 0xA1 || p[5] != 0x50 || p[6] != 0xFF || p[7] != 0x15 || p[12] != 0xC3) continue;
        var = *(DWORD *)(p + 1);
        iat = *(DWORD *)(p + 8);
        if (iat - (DWORD)b >= nt->OptionalHeader.SizeOfImage || var - (DWORD)b >= nt->OptionalHeader.SizeOfImage) continue;
        if (*(DWORD *)iat != A_TlsGetValue) continue;
        slot = *(DWORD *)var;
        break;
    }
    for (i = 0; i < 16 && pslots[i].base; i++) ;
    if (i < 16) { pslots[i].base = b; pslots[i].slot = slot; }
have:
    if (slot < 64) t->tls[slot] = teb()[15 + slot];
}

HANDLE UAPI H_CreateThread(LPSECURITY_ATTRIBUTES sa, DWORD ss, LPTHREAD_START_ROUTINE fn, LPVOID arg,
                           DWORD fl, LPDWORD id)
{
    PR *p = pr_get();
    TH *t;
    OBJ *o;
    DWORD *sp;
    (void)sa;
    if (!p) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    /* MFC 3.0 (MFC30/MFC32, with MSVCRT20) keeps per-process state in TLS
       slots it reads in ways tinherit cannot see; programs built with it were
       made for Win32s and do without threads, as they always have here */
    if (!lstrcmpiA(modname((LPCVOID)fn), "MSVCRT20.dll")) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
    ss = ss < 0x40000 ? 0x40000 : ss > 0x400000 ? 0x400000 : (ss + 0xFFFF) & ~0xFFFFu;
    t = ualloc(sizeof *t);
    o = newobj(O_THREAD, NULL, NULL);
    if (!t || !o) { if (t) LocalFree(t); if (o) o->type = O_FREE; return NULL; }
    memset(t, 0, sizeof *t);
    t->stk = VirtualAlloc(NULL, ss, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!t->stk) { LocalFree(t); o->type = O_FREE; SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    t->p = p;
    t->o = o;
    o->t = t;
    o->ref = 1;
    t->fn = fn;
    t->arg = arg;
    t->tid = (DWORD)t;
    t->susp = (fl & CREATE_SUSPENDED) ? 1 : 0;
    sp = (DWORD *)(t->stk + ss);
    *--sp = (DWORD)tfault;          /* the thread's last exception handler */
    *--sp = 0xFFFFFFFFu;
    t->seh = (DWORD)sp;
    t->top = (DWORD)(t->stk + ss);
    t->lim = (DWORD)t->stk;
    *--sp = 0;                      /* tstart's return address: it never returns */
    *--sp = (DWORD)tstart;          /* where swctx returns to */
    *--sp = 0; *--sp = 0; *--sp = 0; *--sp = 0;     /* ebp ebx esi edi */
    t->esp = (DWORD)sp;
    tinherit(t, fn);
    if (p->alive == 1) EnumThreadWindows(p->main->tid, wown_main, (LPARAM)p);    /* made before any thread */
    t->st = T_RUN;
    t->next = p->cur->next;
    p->cur->next = t;
    p->alive++;
    if (id) *id = t->tid;
    SetLastError(0);
    return HOF(o);
}

DWORD UAPI H_Wait(HANDLE h, DWORD ms);
static DWORD waitn(DWORD n, CONST HANDLE *hs, BOOL all, DWORD ms, int msgw)
{
    PR *p = pr_get();
    TH *t;
    DWORD i, err;
    if (n > MAXIMUM_WAIT_OBJECTS || (!n && !msgw)) { SetLastError(ERROR_INVALID_PARAMETER); return WAIT_FAILED; }
    if (!p) return n ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
    t = p->cur;
    err = GetLastError();
    for (i = 0; i < n; i++) t->hs[i] = hs[i];
    t->n = n;
    t->all = all;
    t->msgw = msgw;
    t->timed = ms != INFINITE;
    t->dl = GetTickCount() + ms;
    t->wk = W_OBJ;
    t->st = T_WAIT;
    if (!ready(t)) {
        if (!ms) { t->st = T_RUN; t->wk = W_NONE; t->res = WAIT_TIMEOUT; }
        else sched(p);
    }
    t->msgw = 0;
    SetLastError(err);
    return t->res;
}
DWORD UAPI H_Wait(HANDLE h, DWORD ms) { return waitn(1, &h, FALSE, ms, 0); }

VOID UAPI H_Sleep(DWORD ms)
{
    PR *p = pr_find();
    TH *t;
    if (!p) { O_Sleep(ms); return; }
    t = p->cur;
    if (!ms) { yield(p); return; }
    t->wk = W_SLEEP;
    t->timed = ms != INFINITE;
    t->dl = GetTickCount() + ms;
    block(p);
}

BOOL UAPI H_GetMsg(LPMSG m, HWND h, UINT a, UINT b)
{
    PR *p = pr_find();
    TH *t;
    if (!p) return O_GetMessageA(m, h, a, b);
    yield(p);
    t = p->cur;
    while (!tpeek(t, m, h, a, b, PM_REMOVE)) {
        t->wk = W_MSG; t->fh = h; t->fmin = a; t->fmax = b; t->timed = 0;
        block(p);
    }
    return m->message != WM_QUIT;
}
BOOL UAPI H_PeekMsg(LPMSG m, HWND h, UINT a, UINT b, UINT fl)
{
    PR *p = pr_find();
    if (!p) return O_PeekMessageA(m, h, a, b, fl);
    yield(p);
    return tpeek(p->cur, m, h, a, b, fl);
}
BOOL UAPI H_WaitMsg(VOID)
{
    PR *p = pr_find();
    TH *t;
    MSG m;
    if (!p) return O_WaitMessage();
    t = p->cur;
    if (!tpeek(t, &m, NULL, 0, 0, PM_NOREMOVE)) {
        t->wk = W_MSG; t->fh = NULL; t->fmin = t->fmax = 0; t->timed = 0;
        block(p);
    }
    return TRUE;
}
VOID UAPI H_CSWait(LPCRITICAL_SECTION c)
{
    PR *p = pr_find();
    TH *t;
    if (!p || p->alive < 2) { c->RecursionCount = 0; return; }   /* stale or never initialised */
    t = p->cur;
    t->wk = W_CS; t->cs = c; t->timed = 0;
    block(p);
}
VOID UAPI H_ExitThread(DWORD code)
{
    PR *p = pr_find();
    if (!p) O_ExitThread(code);
    texit(code);
}
BOOL UAPI H_ExitCode(HANDLE h, LPDWORD c)
{
    OBJ *o = obj(h);
    if (!o || o->type != O_THREAD) return O_GetExitCodeThread(h, c);
    *c = o->cnt ? (DWORD)o->max : STILL_ACTIVE;
    return TRUE;
}
BOOL UAPI H_Close(HANDLE h)
{
    OBJ *o = obj(h);
    if (!o) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (o->ref && !--o->ref && !(o->type == O_THREAD && o->t)) o->type = O_FREE;
    return TRUE;
}
static TH *tbyid(DWORD tid)
{
    int i;
    TH *u;
    for (i = 0; i < NPR; i++) {
        if (!prs[i]) continue;
        u = prs[i]->main;
        do { if (u->tid == tid && u->st != T_DONE) return u; u = u->next; } while (u != prs[i]->main);
    }
    return NULL;
}
static BOOL tpost(TH *t, UINT m, WPARAM w, LPARAM l)
{
    MSG *q;
    if (t->qn == TQ) return FALSE;
    q = &t->q[t->qn++];
    q->hwnd = NULL; q->message = m; q->wParam = w; q->lParam = l;
    q->time = GetTickCount(); q->pt.x = q->pt.y = 0;
    return TRUE;
}
BOOL UAPI H_PostTM(DWORD tid, UINT m, WPARAM w, LPARAM l)
{
    TH *t = tbyid(tid);
    if (!t || t == t->p->main) return O_PostThreadMessageA(tid, m, w, l);
    return tpost(t, m, w, l);
}
VOID UAPI H_PostQuit(int code)
{
    PR *p = pr_find();
    if (!p || p->cur == p->main) O_PostQuitMessage(code);
    else tpost(p->cur, WM_QUIT, (WPARAM)code, 0);
}

/* ------------------------------------------------------------ Win32 functions */

DWORD UAPI U_ResumeThread(HANDLE h)
{
    OBJ *o = obj(h);
    DWORD r;
    if (!o || o->type != O_THREAD) { SetLastError(ERROR_INVALID_HANDLE); return (DWORD)-1; }
    if (!o->t) return 0;
    r = (DWORD)o->t->susp;
    if (r) o->t->susp--;
    return r;
}
DWORD UAPI U_SuspendThread(HANDLE h)
{
    OBJ *o = obj(h);
    PR *p = pr_find();
    DWORD r;
    if (!o || o->type != O_THREAD) { SetLastError(ERROR_INVALID_HANDLE); return (DWORD)-1; }
    if (!o->t) return 0;
    r = (DWORD)o->t->susp++;
    if (p && o->t == p->cur) yield(p);
    return r;
}
BOOL UAPI U_TerminateThread(HANDLE h, DWORD code)
{
    OBJ *o = obj(h);
    PR *p = pr_find();
    int i;
    if (!o || o->type != O_THREAD || !p) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (!o->t || o->t->st == T_DONE) return TRUE;
    if (o->t == p->cur) texit(code);
    o->t->st = T_DONE;
    o->cnt = 1; o->max = (LONG)code;
    for (i = 0; i < p->nn; i++)
        if (p->ns[i] == o->t) { p->nn--; memmove(p->ns + i, p->ns + i + 1, (p->nn - i) * sizeof p->ns[0]); break; }
    p->alive--;
    reap(p);
    return TRUE;
}
BOOL UAPI U_AttachThreadInput(DWORD a, DWORD b, BOOL f) { (void)a; (void)b; (void)f; return TRUE; }
VOID UAPI U_FreeLibraryAndExitThread(HMODULE h, DWORD code) { FreeLibrary(h); ExitThread(code); }

HANDLE UAPI U_CreateEventA(LPSECURITY_ATTRIBUTES sa, BOOL manual, BOOL init, LPCSTR name)
{
    int ex;
    OBJ *o = newobj(O_EVENT, name, &ex);
    (void)sa;
    if (!o) return NULL;
    if (!ex) { o->manual = (BYTE)(manual != 0); o->cnt = init != 0; }
    return HOF(o);
}
HANDLE UAPI U_CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL manual, BOOL init, LPCWSTR name)
{
    LPSTR n = wa(name);
    HANDLE h = U_CreateEventA(sa, manual, init, n);
    DWORD e = GetLastError();
    ufree(n);
    SetLastError(e);
    return h;
}
/* Directory change notification: Win32s has none, and DOS tells nobody. The
   directory is looked at instead: a signature of its entries (names, sizes,
   times, attributes), taken again at most every 2 s while a thread waits for
   the handle; when it differs the handle is signalled, and stays so until
   FindNextChangeNotification (as on NT). NewShell's Explorer refreshes a
   folder window or the desktop when a program (the Create Shortcut wizard,
   File Manager, MS-DOS) changes it. Only the directory itself is looked at,
   not its subdirectories. A directory that does not exist fails as on NT. */
#define NCHG 32
#define CHGPOLL 2000
static struct { OBJ *o; DWORD sig, at; char path[MAX_PATH]; } chg[NCHG];
static DWORD dirsig(LPCSTR path)
{
    char pat[MAX_PATH + 8];
    WIN32_FIND_DATAA fd;
    HANDLE f;
    DWORD s = 5381, n = 0;
    int k = lstrlenA(path);
    const char *c;
    if (k <= 0 || k > MAX_PATH - 5) return 0;
    lstrcpyA(pat, path);
    if (pat[k - 1] != '\\') pat[k++] = '\\';
    lstrcpyA(pat + k, "*.*");
    f = FindFirstFileA(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return 1;
    do {
        for (c = fd.cFileName; *c; c++) s = s * 33 + (BYTE)*c;
        s = s * 33 ^ fd.nFileSizeLow;
        s = s * 33 ^ fd.ftLastWriteTime.dwLowDateTime;
        s = s * 33 ^ fd.ftLastWriteTime.dwHighDateTime;
        s = s * 33 ^ fd.dwFileAttributes;
        n++;
    } while (FindNextFileA(f, &fd));
    FindClose(f);
    return s + n;
}
static int chgslot(OBJ *o)
{
    DWORD i = (DWORD)o->max;
    return i < NCHG && chg[i].o == o ? (int)i : -1;
}
static int chgpoll(OBJ *o)
{
    int i = chgslot(o);
    DWORD now, s;
    if (o->cnt || i < 0) return o->cnt != 0;
    now = GetTickCount();
    if (now - chg[i].at < CHGPOLL) return 0;
    s = dirsig(chg[i].path);
    chg[i].at = GetTickCount();
    if (s != chg[i].sig) { chg[i].sig = s; o->cnt = 1; }
    return o->cnt != 0;
}
static HANDLE changeobj(LPCSTR path)
{
    DWORD a = path ? GetFileAttributesA(path) : (DWORD)-1;
    OBJ *o;
    int i;
    if (a == (DWORD)-1 || !(a & FILE_ATTRIBUTE_DIRECTORY)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    for (i = 0; i < NCHG; i++)                      /* a free slot: none, or its object gone or reused */
        if (!chg[i].o || chg[i].o->type != O_CHANGE || (DWORD)chg[i].o->max != (DWORD)i) break;
    if (i == NCHG) return U_CreateEventA(NULL, TRUE, FALSE, NULL);     /* as before: never signalled */
    if ((o = newobj(O_CHANGE, NULL, NULL)) == NULL) return INVALID_HANDLE_VALUE;
    o->manual = 1;
    o->max = i;
    chg[i].o = o;
    lstrcpynA(chg[i].path, path, MAX_PATH);
    chg[i].sig = dirsig(path);
    chg[i].at = GetTickCount();
    SetLastError(0);
    return HOF(o);
}
HANDLE UAPI U_FindFirstChangeNotificationA(LPCSTR path, BOOL sub, DWORD filter)
{
    (void)sub; (void)filter;
    return changeobj(path);
}
HANDLE UAPI U_FindFirstChangeNotificationW(LPCWSTR path, BOOL sub, DWORD filter)
{
    LPSTR a = wa(path);
    HANDLE h = changeobj(a);
    DWORD e = GetLastError();
    (void)sub; (void)filter;
    ufree(a);
    SetLastError(e);
    return h;
}
BOOL UAPI U_FindNextChangeNotification(HANDLE h)
{
    OBJ *o = obj(h);
    if (o && o->type == O_CHANGE) o->cnt = 0;       /* waits for the next change */
    return TRUE;
}
BOOL UAPI U_FindCloseChangeNotification(HANDLE h) { return H_Close(h); }

HANDLE UAPI U_OpenEventA(DWORD acc, BOOL inh, LPCSTR name) { (void)acc; (void)inh; return openobj(O_EVENT, name); }
HANDLE UAPI U_OpenEventW(DWORD acc, BOOL inh, LPCWSTR name)
{
    LPSTR n = wa(name);
    HANDLE h = U_OpenEventA(acc, inh, n);
    ufree(n);
    return h;
}
static BOOL evset(HANDLE h, int v)
{
    OBJ *o = obj(h);
    if (!o || o->type != O_EVENT) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    o->cnt = v;
    return TRUE;
}
BOOL UAPI U_SetEvent(HANDLE h) { return evset(h, 1); }
BOOL UAPI U_ResetEvent(HANDLE h) { return evset(h, 0); }
BOOL UAPI U_PulseEvent(HANDLE h)
{
    /* release whoever waits for it now, then reset it */
    int i;
    TH *u;
    if (!evset(h, 1)) return FALSE;
    for (i = 0; i < NPR; i++) {
        if (!prs[i]) continue;
        u = prs[i]->main;
        do { if (u->st == T_WAIT && u->wk == W_OBJ) ready(u); u = u->next; } while (u != prs[i]->main);
    }
    return evset(h, 0);
}

HANDLE UAPI U_CreateSemaphoreA(LPSECURITY_ATTRIBUTES sa, LONG init, LONG max, LPCSTR name)
{
    int ex;
    OBJ *o;
    (void)sa;
    if (max <= 0 || init < 0 || init > max) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    o = newobj(O_SEM, name, &ex);
    if (!o) return NULL;
    if (!ex) { o->cnt = init; o->max = max; }
    return HOF(o);
}
HANDLE UAPI U_CreateSemaphoreW(LPSECURITY_ATTRIBUTES sa, LONG init, LONG max, LPCWSTR name)
{
    LPSTR n = wa(name);
    HANDLE h = U_CreateSemaphoreA(sa, init, max, n);
    DWORD e = GetLastError();
    ufree(n);
    SetLastError(e);
    return h;
}
HANDLE UAPI U_OpenSemaphoreA(DWORD acc, BOOL inh, LPCSTR name) { (void)acc; (void)inh; return openobj(O_SEM, name); }
HANDLE UAPI U_OpenSemaphoreW(DWORD acc, BOOL inh, LPCWSTR name)
{
    LPSTR n = wa(name);
    HANDLE h = U_OpenSemaphoreA(acc, inh, n);
    ufree(n);
    return h;
}
BOOL UAPI U_ReleaseSemaphore(HANDLE h, LONG n, LPLONG prev)
{
    OBJ *o = obj(h);
    if (!o || o->type != O_SEM) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (n <= 0 || o->cnt + n > o->max) { SetLastError(ERROR_TOO_MANY_POSTS); return FALSE; }
    if (prev) *prev = o->cnt;
    o->cnt += n;
    return TRUE;
}
/* Win32s has CreateMutexA (one thread: its waits always succeed); the wide one
   makes the same kind of mutex */
HANDLE UAPI U_CreateMutexW(LPSECURITY_ATTRIBUTES sa, BOOL own, LPCWSTR name)
{
    LPSTR n = wa(name);
    HANDLE h = CreateMutexA(sa, own, n);
    DWORD e = GetLastError();
    ufree(n);
    SetLastError(e);
    return h;
}

DWORD UAPI U_WaitForMultipleObjects(DWORD n, CONST HANDLE *h, BOOL all, DWORD ms)
{
    return waitn(n, h, all, ms, 0);
}
DWORD UAPI U_WaitForMultipleObjectsEx(DWORD n, CONST HANDLE *h, BOOL all, DWORD ms, BOOL alert)
{
    (void)alert;
    return waitn(n, h, all, ms, 0);
}
DWORD UAPI U_WaitForSingleObjectEx(HANDLE h, DWORD ms, BOOL alert)
{
    (void)alert;
    return WaitForSingleObject(h, ms);
}
DWORD UAPI U_SleepEx(DWORD ms, BOOL alert)
{
    (void)alert;
    Sleep(ms);
    return 0;
}
DWORD UAPI U_MsgWaitForMultipleObjects(DWORD n, CONST HANDLE *h, BOOL all, DWORD ms, DWORD mask)
{
    (void)mask;
    return waitn(n, h, all, ms, 1);
}

static void th_freeproc(void)           /* DllMain, process detach */
{
    DWORD pid = teb()[8];
    PR *p = NULL;
    TH *u, *n;
    int i;
    for (i = 0; i < NOBJ; i++) if (objs[i].type != O_FREE && objs[i].pid == pid) objs[i].type = O_FREE;
    for (i = 0; i < NPR; i++) if (prs[i] && prs[i]->pid == pid) { p = prs[i]; prs[i] = NULL; }
    if (!p) return;
    if (p->timer) KillTimer(NULL, p->timer);
    u = p->main;
    do {
        n = u->next;
        if (u != p->cur) { if (u->stk) VirtualFree(u->stk, 0, MEM_RELEASE); LocalFree(u); }
        u = n;
    } while (u != p->main);
    /* the running thread's stack and the process memory go with the process */
}

/* ------------------------------------------------------------ context menus */

/* W32SX: a right-click on an edit control (a 16-bit one, which has no menu of
   its own in Windows 3.1) gets the Windows 95 / NT edit menu. */
VOID UAPI H_RButton(LPMSG m)
{
    char cls[16];
    HMENU mn;
    DWORD a, b, st;
    POINT pt;
    int c, ro, sel, len;
    if (!GetClassNameA(m->hwnd, cls, sizeof cls) || lstrcmpiA(cls, "Edit")) return;
    st = (DWORD)GetWindowLongA(m->hwnd, GWL_STYLE);
    ro = (st & ES_READONLY) != 0;
    SetFocus(m->hwnd);
    a = (DWORD)SendMessageA(m->hwnd, EM_GETSEL, 0, 0);
    b = HIWORD(a);
    a = LOWORD(a);
    sel = b > a;
    len = GetWindowTextLengthA(m->hwnd);
    mn = CreatePopupMenu();
    AppendMenuA(mn, MF_STRING | (!ro && SendMessageA(m->hwnd, EM_CANUNDO, 0, 0) ? 0 : MF_GRAYED), WM_UNDO, "&Undo");
    AppendMenuA(mn, MF_SEPARATOR, 0, NULL);
    AppendMenuA(mn, MF_STRING | (sel && !ro && !(st & ES_PASSWORD) ? 0 : MF_GRAYED), WM_CUT, "Cu&t");
    AppendMenuA(mn, MF_STRING | (sel && !(st & ES_PASSWORD) ? 0 : MF_GRAYED), WM_COPY, "&Copy");
    AppendMenuA(mn, MF_STRING | (!ro && IsClipboardFormatAvailable(CF_TEXT) ? 0 : MF_GRAYED), WM_PASTE, "&Paste");
    AppendMenuA(mn, MF_STRING | (sel && !ro ? 0 : MF_GRAYED), WM_CLEAR, "&Delete");
    AppendMenuA(mn, MF_SEPARATOR, 0, NULL);
    AppendMenuA(mn, MF_STRING | (len && (a || (int)b < len) ? 0 : MF_GRAYED), EM_SETSEL, "Select &All");
    pt.x = (short)LOWORD(m->lParam); pt.y = (short)HIWORD(m->lParam);
    ClientToScreen(m->hwnd, &pt);
    c = (int)TrackPopupMenuEx(mn, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, m->hwnd, NULL);
    DestroyMenu(mn);
    if (c == EM_SETSEL) SendMessageA(m->hwnd, EM_SETSEL, 0, -1);
    else if (c) SendMessageA(m->hwnd, (UINT)c, 0, 0);
}
