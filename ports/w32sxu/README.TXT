W32SXU - Unicode for Win32s 1.30c
=================================

Win32s implements the ANSI Win32 functions but only stubs the wide-character
(Unicode) ones: CreateWindowExW, RegisterClassW, GetMessageW, SendMessageW,
DialogBoxParamW, LoadIconW, GetModuleFileNameW, GetPrivateProfileStringW,
GetLocaleInfoW, wsprintfW, GetOpenFileNameW and many more fail with
ERROR_CALL_NOT_IMPLEMENTED. Programs built for Windows NT in Unicode (the NT
accessories, for one) stop at the first of them.

W32SXU.DLL implements about 230 of them on top of the ANSI functions, the way
Windows NT runs ANSI programs, the other way round:

- Strings are converted through the ANSI code page.
- Every window and dialog procedure a program registers or sets is given to
  Windows as an ANSI procedure: a 12-byte thunk that converts each message
  (character codes, WM_SETTEXT, WM_GETTEXT, WM_CREATE, list and combo box
  strings, EM_GETLINE, WM_MDICREATE ...) to its wide form and calls the
  program's procedure. A procedure Windows hands back (GetWindowLongW,
  GetClassInfoW ...) is given to the program as a wide procedure that converts
  the other way, so subclassing works in both directions.
- Messages the program sends or posts are converted to ANSI.
- EM_SETHANDLE / EM_GETHANDLE: a Windows 3.1 edit control keeps its text in
  16-bit memory; the program's local memory block is filled from it and back
  (Windows NT Notepad loads and searches its files that way).
- FindTextW / ReplaceTextW: the program gets its own wide FINDREPLACE structure
  with the FINDMSGSTRING message.
- wParam: Win32s keeps only its low 16 bits when a message goes from a 32-bit
  program to a 32-bit window procedure through 16-bit USER (-1 arrives as
  65535). While a message sent with SendMessageW (or SendDlgItemMessageW,
  SendNotifyMessageW, SendMessageTimeoutW) is out, its window, message and
  full wParam are noted, and the way into the wide window procedure puts the
  full value back when window, message and low word match.
- WM_DROPFILES posted or sent with NT's DROPFILES block (NT 4.0 File Manager
  drops files on other programs so) gets a block in Windows 3.1's format
  instead, which Windows 3.1 programs and Win32s's DragQueryFile read.
- Status bars (COMCTL32): SB_SETTEXTW, SB_GETTEXTW and SB_GETTEXTLENGTHW go
  to the status bar as the ANSI messages.

What it covers: windows and classes, messages, dialog boxes, menus, resources,
fonts and text drawing, device contexts and printing (DEVMODE, DOCINFO),
metafiles, keyboard, clipboard formats, properties, atoms, DDE strings, files
and directories, profiles (.INI files), environment, command line, locale
(GetLocaleInfoW, GetDateFormatW, GetTimeFormatW, GetNumberFormatW,
CompareStringW, LCMapStringW, GetStringTypeW), FormatMessageW, wsprintfW, and
the common dialogs (open/save, font, colour, print, page setup, find/replace).
W32SX itself adds CF_TEXT for CF_UNICODETEXT on the clipboard (Windows 3.1 has
no Unicode text format) and the converse.

Console programs
----------------
Win32s starts console (text-mode) programs but gives them no console: no
standard handles, and the console functions are stubs. CONSOLE.C makes each
console program a window that is its console: 80 columns, 300 lines kept,
the OEM code page, the 16 console colours. It implements the console
functions (Read/WriteConsole, the screen buffer and cursor functions,
ReadConsoleInput/PeekConsoleInput with key and mouse events, modes, titles,
Ctrl+C/Ctrl+Break handlers ...). W32SX gives a console program (subsystem 3
in its header) pseudo-handles for its standard input, output and error, and
sends ReadFile/WriteFile/GetFileType/CloseHandle on them here, so C run-time
programs work unchanged; Windows programs still get no standard handles.
Line input runs the message loop until Enter. When the program ends, the
window stays until a key is pressed.

The window has the controls of the Windows 95 and NT 4.0 consoles (Windows
95's own console window, WINOA386.MOD with VCOND.VXD, needs the Windows 95
kernel; NT's is part of CSRSS):
- toolbar (Windows 95 style): font size, Mark, Copy, Paste, Find, Properties;
- system menu: Edit (Mark, Copy, Paste, Select All, Scroll, Find...),
  Toolbar, Properties; a right-click opens the Edit menu;
- selection: Mark, then the arrow keys with Shift or the mouse; in QuickEdit
  mode the mouse selects at once, a right-click copies the selection or, with
  nothing selected, pastes. Enter copies, Esc cancels. While something is
  selected the program's output waits, as on NT;
- the window can be sized (scroll bars both ways) and maximised;
- fonts: the Terminal sizes Windows has for DOS windows (DOSAPP.FON, 4x6 to
  12x16) and Courier New TrueType sizes;
- NT's line editing and command history (DOSKEY): Left/Right, Ctrl+Left/
  Right, Home/End, Ctrl+Home/End, Insert (overwrite gets the large cursor),
  Delete, Backspace, Esc, Up/Down, PgUp/PgDn, F1, F3, F7 (a menu of the
  history), F8 (search), Alt+F7 (clear);
- Properties: font size, window size, cursor size, history size and
  duplicates, QuickEdit, insert mode, screen colours (with a preview),
  toolbar; "Save for future console windows" keeps them in WIN.INI
  [Console].
Output also lets the message loop run every 100 ms, so the window (and the
rest of Windows) answers during long output, and Ctrl+C stops it.
Tested: CTC.EXE (CTC.C: printf, colours, line input) and Windows NT 4.0
FINDSTR.EXE. NT tools built on ULIB.DLL/NTDLL.DLL (SORT, FIND, XCOPY ...)
cannot load on Win32s.

Threads
-------
Win32s gives each process one thread: CreateThread, the events, semaphores
and multiple-object waits are stubs, WaitForSingleObject always answers
"signalled" and the critical section functions do nothing. THREAD.C gives a
process as many threads as it starts, run cooperatively:
A thread other than the first takes the first message its filter allows,
then that one by number (Win32s's PeekMessage with a range from WM_QUIT + 1
to the top returns no keyboard or mouse messages: a dialog on a second thread
never got its input). A thread that only works gives the others time every
50 ms in FindFirst/NextFileW and InsertMenuW. Debugging: with C:\THREADS.LOG
present, the threads' states while all wait, every 2 s.

- Each thread has its own 32-bit stack (256 KB or what CreateThread asks
  for). Win32s calls window procedures and other callbacks on the stack of
  the thread that called into 16-bit Windows, so any thread can use USER and
  GDI. A thread switch exchanges the stack and the per-thread fields of the
  thread information block: exception list, stack limits, thread ID, last
  error and the 64 TLS slots.
- Threads change where a Win32 thread could block: Sleep, the waits,
  GetMessage, PeekMessage, WaitMessage, a taken critical section, thread exit,
  and on a timer while the program is in a modal loop of Windows itself (a
  dialog box, a menu). A thread that computes without calling any of them
  keeps the processor, as every Windows 3.1 program does.
- The 16-bit stack is shared: a thread that stopped inside a callback from
  16-bit Windows (recognised by Win32s's thunk frame in its exception list)
  goes on before any that stopped inside one earlier.
- All threads share the process's message queue (Windows 3.1 has one per
  task); messages posted to a thread (PostThreadMessage, PostQuitMessage on a
  thread other than the first) are kept per thread. NT gives each thread
  its own queue, and the messages for a window go to the thread that made
  it: W32SX's CreateWindowExA notes that thread (windows made before the
  first CreateThread are the first thread's), and a thread asking for any
  message leaves one for another thread's window (or a child or owned window
  of it) to that thread while it runs or waits for messages. (NewShell's
  Explorer: its main thread took the button-up a list view's drag loop, on
  the window's thread, waited for, and the loop never ended.)
- Events, semaphores, threads: handles 0xC0E00000 + 4n, shared by all
  processes as Win32s DLL data is, so named events and semaphores work between
  programs. W32SX keeps the owner and count of critical sections and sends
  Sleep, WaitForSingleObject, GetMessageA, PeekMessageA, WaitMessage,
  PostQuitMessage, PostThreadMessageA, ExitThread, GetExitCodeThread and
  CloseHandle here for the processes (and handles) that need it.

Tested (QEMU): TT.EXE (TT.C: 23 checks: interleaving, exit codes, critical
section held across Sleep, semaphore producer/consumer, events, timed waits,
per-thread TLS and last error, a thread with its own window and message
loop, PostThreadMessage, a wait inside a window procedure while a thread
sends to it, exceptions on a thread, suspended start); Windows 95 CD Player
and Media Player; Windows NT 4.0 Calculator (its arithmetic runs on a
thread).

Dialog boxes and context menus
------------------------------
Win32s cannot make a dialog box from an extended template (DIALOGEX), which
Windows 95 and NT 4.0 programs use as a matter of course: USER.C converts one
to a standard template (help IDs and the font's weight, italic and character
set are lost) for the wide functions, and W32SX sends DialogBoxParamA,
CreateDialogParamA and the indirect forms here when the template is
extended. W32SX's DefWindowProcA makes WM_CONTEXTMENU from a right-click or
Shift+F10 and passes it from a child window to its parent, as Windows 95 and
NT do, and a right-click on an edit control gets the Windows 95 edit menu
(Undo, Cut, Copy, Paste, Delete, Select All).

The registry
------------
Win32s's registry is Windows 3.1's REG.DAT: HKEY_CLASSES_ROOT only, one
unnamed string per key. Its Unicode and most Win32 registry functions are
stubs. REG.C supplies them (Unicode, Ex, enumeration of keys and values,
RegQueryInfoKey, RegDeleteValue, RegFlushKey) and VREG.C adds the trees NT
programs keep their settings in - HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE and
HKEY_USERS - in WINDOWS\WIN32REG.INI:
    [HKCU\Software\Microsoft\Some Program]   a key
    *=1                                       it exists
    *sub=Settings|Recent                      its subkeys
    @=1:4F6E6500                              the unnamed value (type:hex)
    Size=4:40010000                           a named value
    Groups=3:*R0001A2F.DAT                    over 512 bytes: in WIN32REG\
Keys of these trees have handles 0xC1E00000 + n; W32SX's wrappers of the
ANSI functions send them here. HKEY_CLASSES_ROOT stays in REG.DAT; the named
values it cannot hold (EditFlags, NeverShowExt, ThreadingModel ...) are in
WINDOWS\WIN32CR.INI, sections [HKCR\key]: W32SX's wrappers note which key a
REG.DAT handle is, and a deleted key's values go with it. Security is accepted
and ignored; registry change notification is never signalled. Test: TEST\RT.C (51
checks).
The access tokens (OpenProcessToken, OpenThreadToken, LookupPrivilegeValue,
AdjustTokenPrivileges) answer as for an administrator: a shell asks for the
shutdown privilege before it ends Windows.
TileWindows and CascadeWindows (NT 4.0) and TileChildWindows and
CascadeChildWindows (NT 3.51) arrange an MDI client's windows through it, and
the desktop's - Windows 3.1 has no call for that - here: the shown, not
minimized, unowned top-level windows with a caption, in the work area
(NewShell's taskbar: Cascade, Tile Horizontally, Tile Vertically).
IsDialogMessageW passes only keyboard messages to Windows 3.1's
IsDialogMessage (the program dispatches the rest itself, to the same effect):
given a mouse message in a property sheet, a dialog with dialogs in it,
Windows 3.1's asked every window on the screen for WM_GETDLGCODE at each
message after a click on OK, which never got it (Explorer's View Options).
FindFirstFileW for one file (no wildcards) gives Win32s's search handle back
at once and returns a stand-in that FindNextFileW ends and W32SX's FindClose
takes: Win32s has few search handles, and NewShell's Control Panel folder
leaves one open per applet (every folder failed after it, "not enough memory").
GetDateFormatW without a format formats the date itself where Win32s's
GetDateFormatA fails (DATE_LONGDATE): WIN.INI [intl] sLongDate/sShortDate.

Long file names
---------------
The disk has 8.3 names, Unicode programs long ones (LFN.C): a file or folder
whose name is not 8.3 gets an 8.3 alias as VFAT would give it (PROGRA~1.LNK),
and its long name a line in a hidden LONGNAME.W32 in the same folder. The wide
file functions (CreateFileW, FindFirstFileW ..., also the profile functions,
LoadLibraryW and CreateProcessW's command line) turn long paths into aliases
and back; paths of 8.3 names only go straight to Windows. GetVolumeInformationW
says 255 characters (not for network drives and CDs). ANSI, 16-bit and MS-DOS
programs see the aliases. Test: TEST\LT.C.

Icons and windows: CreateIconFromResource(Ex) and LookupIconIdFromDirectory
(Ex) (ICON.C), TileChildWindows and CascadeChildWindows. LoadLibraryW/ExW
refuse a file that is no PE image, as NT does: Win32s would load a Windows
3.1 module and give its 16-bit handle, which no Win32 function can use.

How it is reached
-----------------
W32SCOMB.DLL (Win32s's core, with W32SX; see ..\README.TXT) points each of
these stubs at a 10-byte thunk: mov eax, (argument bytes << 16) | index /
jmp udisp. The dispatcher compares the current process (from the thread
information block, as Win32s's GetCurrentProcessId does) with the last one;
the first time a process gets there, it loads W32SXU.DLL (LoadLibrary, so the
DLL stays loaded while any process uses it) and calls UInit, which returns the
function table. Then it jumps to the table entry. If W32SXU.DLL cannot be
loaded the call fails as the stub did.

Win32s's COMDLG32.DLL gets a section of thunks of its own (comdlg.py), which
push the dispatcher's address (W32SCOMB.DLL is always at 0xB0000000) and
return to it; POSTSET.BAT installs that file (W32SXCD.DLL on the CD) over
COMDLG32.DLL when it is Win32s 1.30c's (54,784 bytes), keeping COMDLG32.ORG.

Debugging: while C:\W32SXU.LOG exists, every call through W32SXU is appended
to it (process, GetTickCount, function, first four arguments, and the text of
those that point to wide Latin text, as 0"..." 1"..."). Each call then
opens and closes the file: some 40 ms under QEMU, so programs become slow
while it is there.

NT behaviour the wide functions keep (found with NewShell, the NT 3.51 Shell
Technology Preview, ports\newshell): lstrcpynW with a negative count copies
the whole string (NT counts it down); SystemParametersInfoW
(SPI_GETNONCLIENTMETRICS) converts each font to LOGFONTW; DefWindowProcW,
DefDlgProcW, DefFrameProcW and DefMDIChildProcW answer WM_NOTIFYFORMAT
(NF_QUERY) with NFR_UNICODE, so common controls send wide notifications to
wide windows (Windows 3.1's DefWindowProc answers 0); extended menu
templates (MENUEX) are built here for W32SX's LoadMenuA (H_MenuEx).

Tested (QEMU): Windows NT 4.0 Clock, Character Map and Notepad (open, save,
find, the common dialogs, copy to the clipboard) and NT 3.51 Cardfile run;
UT.EXE checks about 60 functions. NT 4.0 Calculator runs with THREAD.C.

Building
--------
    python ..\BUILDW32.PY [WATCOM directory]

builds W32SX.DLL, W32SXU.DLL and W32SXCD.DLL in the order they depend on each
other (Open Watcom 2.0, no C run-time library). build.py collects every U_Name
function of w32sxu.c (with user.c, gdi.c, kernel.c, comdlg.c), writes the
table (utab.asm) and ulist.txt, links the DLL and checks that it imports no
function Win32s stubs; the W32SX build makes the thunks from ulist.txt.
Test programs: UT.C (UT.SH builds it), results in C:\UT.TXT; TT.C (threads,
the same way), results in C:\TT.TXT.

Directory change notification (FindFirstChangeNotification, thread.c): Win32s
has none and MS-DOS tells nobody, so the handle keeps a signature of the
directory (names, sizes, times, attributes), taken again at most every 2 s
while a thread waits for it; when it differs the handle is signalled until
FindNextChangeNotification, as on NT. NewShell's Explorer refreshes a window
when another program changes its folder. Only the directory itself counts.

Drag and drop (dragdrop.c): DoDragDrop, RegisterDragDrop and RevokeDragDrop
for one process, which W32SX's GetProcAddress gives a program that asks OLE32
for them (Win32s's go through 16-bit OLE 2 and moved nothing in Explorer). A
hidden window of the dragging thread has the mouse; the window under the
pointer, or its nearest parent with a drop target of this process, gets
DragEnter / DragOver / DragLeave / Drop; the drop source's QueryContinueDrag
and GiveFeedback decide when to drop and which pointer to show (Windows 95's
move, copy, link and no-entry pointers, drawn here: Windows 3.1 has none).

Network enumeration (net.c): WNetOpenEnumW / WNetEnumResourceW have NT's
hierarchy on WfW's LAN Manager API (NETAPI.DLL: NetServerEnum2, NetShareEnum,
through W32SX16.DLL functions 10 and 11): RESOURCE_CONTEXT (this workgroup's
computers; this computer alone while the workgroup has no browse list yet),
RESOURCE_GLOBALNET (the network, its workgroups, a workgroup's computers, a
computer's disk and printer shares), RESOURCE_CONNECTED (the connected
drives). While C:\NETENUM.LOG exists, each WNetOpenEnumW is logged there.
