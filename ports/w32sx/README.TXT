W32SX - Windows 95 extensions for Win32s 1.30c
==============================================

Win32s 1.30c lists 2177 Win32 functions, but 1239 of them are only stubs: they
fail with ERROR_CALL_NOT_IMPLEMENTED (push 78h / call SetLastError, then
mov eax,0 or sub eax,eax). Programs written for Windows 95 call some of them as
a matter of course, then draw wrongly, lose their menus or stop ("There is not
enough memory or resources..." from Windows 95 Paint, for one).

W32SX implements 65 of those stubs on top of what Win32s and Windows 3.11 do
provide, and wraps 15 working functions (12 for DIB sections, 3 for the
clipboard). It lives inside Win32s's own W32SCOMB.DLL, as one added section;
nothing else in Win32s changes. The same section holds the thunks that send
211 more stubs, the wide-character (Unicode) functions, to W32SXU.DLL (UNICODE
folder).

Installing
----------
Windows for Workgroups Setup installs it with Win32s. At the first start after
Setup, POSTSET.BAT copies it over WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL, only if
that is Win32s 1.30c's (236,544 bytes), and keeps the original as W32SCOMB.ORG;
likewise W32SXCD.DLL over COMDLG32.DLL (54,784 bytes). W32SXU.DLL goes to
WINDOWS\SYSTEM.

By hand: exit Windows, then
    attrib -r C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL
    copy C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.ORG
    copy W32SX.DLL C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL
    (and the same for W32SXCD.DLL / COMDLG32.DLL; W32SXU.DLL to C:\WINDOWS\SYSTEM)
    smartdrv /r     (if SMARTDRV is loaded: else Windows may see the old file)
To remove it, copy the .ORG files back.

What it adds
------------
DIB sections   CreateDIBSection (1, 4, 8, 16, 24 and 32 bits per pixel, bit
               fields, top-down), Get/SetDIBColorTable, GetObject with
               DIBSECTION. Windows 3.1 has no DIB sections, so each one is a
               bitmap for GDI plus the pixel memory the program gets; the two
               are brought into step when the bitmap is selected into or out of
               a DC, around BitBlt, StretchBlt, PatBlt, StretchDIBits and
               SetDIBitsToDevice, and at GdiFlush, GetObject, Get/SetDIBits and
               DeleteDC. Changes by the program and by GDI between those points
               are merged. A program that reads the pixels right after drawing
               on them with other GDI calls (lines, text) without one of those
               calls in between sees them only at the next one.
SetDIBitsToDevice  A band of a taller DIB (NT programs draw tiles so) is passed
               as a DIB of just the band; into a memory DC, where Windows 3.1
               (with VBESVGA) draws nothing for SetDIBitsToDevice, the DIB
               is drawn with StretchDIBits at 1:1 (NT 4.0 Minesweeper's field).
Menus          GetMenuItemInfoA, SetMenuItemInfoA, InsertMenuItemA,
               CheckMenuRadioItem, TrackPopupMenuEx (including TPM_RETURNCMD),
               Get/SetMenuDefaultItem: Windows 3.1 menus have no default
               item, so W32SX keeps one per menu (SetMenuDefaultItem,
               MFS_DEFAULT; GetMenuItemInfo reports it; not drawn in bold) -
               NewShell's Explorer runs a context menu's default item on
               Enter and double-click. LoadMenuA / LoadMenuIndirectA with an
               extended template (MENUEX, which Win32s cannot read): W32SXU
               builds the menu (H_MenuEx). IDs of items that open a popup
               (extended templates, InsertMenuItem, SetMenuItemInfo), which
               Windows 3.1 menus do not have, are kept here; GetMenuItemInfo,
               InsertMenu, DeleteMenu, RemoveMenu, EnableMenuItem and
               GetMenuState find the items by them (NewShell's Explorer fills
               its File menu so). The data of items (dwItemData, owner-drawn
               items) is kept by W32SXU (H_MenuData); Windows 3.1 has no call
               to read it. TrackPopupMenu takes TPM_RETURNCMD, as NT's does
Control IDs    GetDlgCtrlID and GetWindowLongA(GWL_ID) give the 16-bit ID
               zero-extended, as NT gives a dialog template's IDs; Win32s
               sign-extended IDs of 8000h and up (NewShell's tree view, A003h,
               notified as FFFFA003h and was ignored)
Windows of threads  CreateWindowExA (and through it CreateWindowExW) tells
               W32SXU's thread scheduler which thread made a window, for
               processes with threads, so that its messages go to that thread
CreateProcessA  a program name in quotes ("C:\WINDOWS\CLOCK.EXE" args, as
               NewShell's file types run programs) loses the quotes, which
               Windows 3.1's WinExec does not understand
Text           GetTextExtentPoint32A/W, GetTextExtentExPointA, GetTextExtentPointW,
               TextOutW, ExtTextOutW, GetTextFaceW, GetTextMetricsW,
               GetCharWidthW, GetCharABCWidthsW, DrawTextExA, DrawStateA,
               EnumFontFamiliesExA, TranslateCharsetInfo, GetTextCharset(Info)
GDI            GetObjectType, GetCurrentObject, WindowFromDC, PolyBezier,
               PolyBezierTo, PolylineTo, ExtCreatePen, CreateDIBPatternBrushPt,
               GdiSetBatchLimit, EnumDisplaySettingsA, ChangeDisplaySettingsA
               (the current mode only), Choose/Describe/Get/SetPixelFormat and
               SwapBuffers (passed to OPENGL32.DLL, as on Windows 95;
               ChoosePixelFormat takes any nVersion, as Windows does, and
               DescribePixelFormat reports a 24-bit display's depth for the
               patched Mesa's 32-bit formats: 3D Maze compares the two)
wParam         a message from a 32-bit program to a 32-bit window procedure
               goes through 16-bit USER, and Win32s gave the procedure only
               wParam's low word (-1 arrived as 65535: Common Controls 4.70's
               RB_INSERTBAND(-1) failed). SendMessageA, SendDlgItemMessageA,
               CallWindowProcA and W32SX's SendMessageTimeout/Notify/Callback
               keep the full value while the message is out, and Win32s's
               dispatcher to 32-bit window procedures (W32SCOMB 0x25C9A, the
               one code patch build.py makes) puts it back when window,
               message and low word match. Posted messages: PostMessageA
               notes each one with a high word (window, message, wParam,
               lParam); GetMessage / PeekMessage put the full value back into
               the MSG and the dispatcher into the window procedure's
               arguments (test\wpt.c: 25 of 25, sent and posted).
VirtualQuery   of a stack page Win32s has reserved but not committed never
               returns (its ring-0 side faults on the page for ever); for the
               current thread's stack below ESP W32SX answers itself: one
               reserved region up to ESP's page (NT 3.51 CMD.EXE)
SetFilePointer with a high part that is only the sign of the low one (Win32s
               fails any high part)
DuplicateHandle  of a console handle or pipe end gives the same handle (CMD
               redirection)
Pipes and standard handles  (NT 3.51 CMD.EXE's "a | b", "prog > file")
               CreatePipe / PeekNamedPipe (stubs in Win32s): a pipe is a 2 KB
               buffer in W32SX's data (shared by all processes) with counts of
               its read and write ends, which are pseudo-handles; ReadFile
               waits, yielding, for data or the last writer's end (then
               ERROR_BROKEN_PIPE: end of file), WriteFile while it is full.
               SetStdHandle / GetStdHandle: W32SX keeps a process's own (Win32s
               dropped CMD's). CreateProcessA notes the standard handles a
               Win32 program inherits (STARTUPINFO's or the caller's): pipe
               ends as they are, a file by its path, access, share mode and
               position, the caller's handle closed first (MS-DOS keeps one
               size per open of a file and the last close writes it). The new
               program's GetStdHandle takes them, opening the file again. A
               console program started by a console program shares its
               console window (W32SXU's H_ConAttach); its ctrl handlers go
               when it ends. WaitForSingleObject on a process from a console
               program polls GetExitCodeProcess and dispatches messages
               (Win32s's cannot wait with a 0 time-out). "CONIN$" / "CONOUT$"
               always open the console, never a redirected handle.
W32SX16.DLL    W32SX's 16-bit helper (w32sx16.c, build16.sh; in SYSTEM), which
               32-bit code reaches with Win32s's Universal Thunk (UTRegister):
               MS-DOS calls in real mode (DPMI 0300h, a buffer in conventional
               memory: generic IOCTL, FCB calls), Windows for Workgroups'
               network dialogs (USER's WNetConnectDialog / WNetDisconnectDialog
               / WNetGetCaps) and Windows 3.1's drag messages to 16-bit windows.
               Users: GetVolumeInformationW's serial number (Win32s reports 0;
               the media ID instead: CMD's DIR and VOL), NT File Manager's
               FMIFS.DLL (Format / Copy / Label Disk) and the network
               functions, NTSX's DragObject onto WfW's Program Manager.
               One registration serves all processes: Win32s allows a DLL
               one, whichever process made it, and keeps it after that
               process ends although its thunk then no longer works, so the
               owner unregisters at its DLL detach and the next caller
               registers again. Registered by name, then by its path in
               SYSTEM (UTRegister does not find it there by name alone).
Network        WNetConnectionDialog(2), WNetDisconnectDialog(2) (WfW's own
               dialogs), WNetGetConnectionW / 2W, WNetOpenEnumW /
               EnumResourceW / CloseEnum (the connected drives), and what NT
               File Manager asks besides (W32SXU net.c); Win32s takes MPR.DLL
               for W32SCOMB.DLL and stubs all but three WNet functions
LoadLibraryW   a module whose handle is under 10000h is checked by its file
               (Win32s's 32-bit modules have small handles too: NT File Manager
               found no FMIFS.DLL)
GetOutlineTextMetricsA  Win32s's writes the whole structure and the font
               names after it whatever the buffer size (over the caller's
               stack: the 3D Text screen saver lost its return address); it is
               fetched whole and only the size asked for is copied
Windows        WaitForInputIdle, SendMessageTimeoutA,
               SendNotifyMessageA, SendMessageCallbackA, BroadcastSystemMessage,
               MessageBoxIndirectA, FindWindowExA, SwitchToThisWindow,
               GetShellWindow, SetWindowRgn (accepted; windows stay rectangular),
               DrawAnimatedRects, keyboard layouts (one, from the Control Panel
               country), SetLastErrorEx
Unicode        CreateFileW, GetFileAttributesW, LoadStringW, SetWindowTextW,
               GetWindowTextW (through the ANSI code page); the other wide
               functions are in W32SXU.DLL (UNICODE folder)
Threads        CreateThread; Sleep, WaitForSingleObject, Get/PeekMessageA,
               WaitMessage, PostQuitMessage, PostThreadMessageA, ExitThread,
               GetExitCodeThread and CloseHandle pass to W32SXU's scheduler
               (UNICODE\THREAD.C) for a process that has threads; critical
               sections keep owner and count (Win32s's do nothing)
Dialogs        DialogBoxParamA, CreateDialogParamA and the indirect forms with
               an extended (DIALOGEX) template: W32SXU converts it
Context menus  DefWindowProcA makes WM_CONTEXTMENU from a right-click or
               Shift+F10 and passes it to the parent; edit controls get the
               Windows 95 edit menu (W32SXU)
Clipboard      SetClipboardData(CF_UNICODETEXT) also sets CF_TEXT (Windows 3.1
               has no Unicode text, and Win32s refuses the format); GetClipboard-
               Data / IsClipboardFormatAvailable make CF_UNICODETEXT from CF_TEXT
Memory         GlobalReAlloc keeps a moveable block's handle, as NT does: Win32s
               gives a block over 64 KB a new one (W32SX keeps the program's
               handle and maps it to the block that holds the data; GlobalLock,
               Unlock, Size, Flags, Free and Handle follow the map) and cannot
               grow a locked block in place (W32SX moves it)
Registry       RegOpenKey, RegCreateKey(Ex), RegQueryValue(Ex), RegSetValue(Ex),
               RegEnumKey, RegDeleteKey and RegCloseKey on HKEY_CURRENT_USER,
               HKEY_LOCAL_MACHINE and HKEY_USERS go to W32SXU's registry
               (WINDOWS\WIN32REG.INI); HKEY_CLASSES_ROOT stays Win32s's
Taskbars       (what NewShell's Explorer needs as the shell, ports\newshell)
               GetSystemMetrics 43 and up (Windows 3.1 gives 0): small icons,
               edges, minimized size and the like; SystemParametersInfo
               SPI_GETWORKAREA (the screen less Shell_TrayWnd); pictures on
               buttons (BM_SETIMAGE, BM_GETIMAGE: a subclass draws the bitmap
               or icon, and sends BM_SETSTATE on clicks) and on statics
               (STM_SETIMAGE, STM_GETIMAGE: the taskbar's Properties preview);
               system colours 21-24 (GetSysColor, GetSysColorBrush: 3D dark
               shadow and light, tooltip text and background; WIN.INI [colors]
               ButtonDkShadow, ButtonLight, InfoText, InfoWindow);
               sunken edges of child windows (WS_EX_STATICEDGE, WS_EX_CLIENTEDGE:
               a subclass's WM_NCCALCSIZE and WM_NCPAINT);
               ExitWindowsEx(EWX_REBOOT) restarts the computer (Win32s's ends
               Windows for any flags): ExitWindows(EW_REBOOTSYSTEM) through
               W32SXU and W32SX16.DLL (function 9); TrackPopupMenu(Ex)
               with TPM_BOTTOMALIGN, TPM_VCENTERALIGN and TPMPARAMS' rcExclude
               with TPM_VERTICAL (the menu's height from WM_MEASUREITEM of its
               owner-drawn items; a popup item's GetMenuState has its item
               count over MF_OWNERDRAW); owner-drawn separators (Windows 3.1
               draws every separator itself, across the Start menu's banner)
               become owner-drawn disabled items, reported as separators

Not possible this way
---------------------
- OpenGL: Windows 95's OPENGL32.DLL refuses to start unless the system says it
  is Windows 95 or NT, and it reaches its per-thread data straight through the
  Windows 95 thread information block (some 1200 places); Win32s keeps that
  data elsewhere. An OpenGL built for Win32s (Mesa's DIB-section driver, say)
  could use what W32SX now provides: DIB sections and the pixel-format calls.
- DirectX: DirectDraw and DirectSound need Windows 95 display and sound
  drivers (DDHAL, VxDs); WinG is Windows 3.1's fast-graphics library.
- Pre-emptive threads: W32SXU's threads take turns at the points where a
  thread waits (Windows 3.1 multitasks the same way).

How it is built
---------------
W32SCOMB.DLL is always loaded at 0xB0000000 and has no relocations. build.py
compiles w32sx.c (with dibsect.c) with Open Watcom C without its run-time
library, resolves every Win32 call it makes to the absolute address of that
export in the original W32SCOMB.DLL, links and rebases the result to start at
RVA 0x3D000, appends it as section .w32sx and points the stubs' export entries
at it. The image is 0x4F000 bytes; up to 0xA0000 fit (W32SKRNL.DLL
is next), tested to 0x92000. Each W32SXU function costs a 10-byte thunk here
(uthunks.asm, generated from UNICODE\ulist.txt).

    python BUILD.PY W32SCOMB.DLL(original) W32SX.DLL [WATCOM directory]

or, for W32SX, W32SXU and W32SXCD together: python UNICODE\BUILDW32.PY

W32SXT.EXE (W32SXT.C, W32SXT.SH) exercises the functions and logs the results
to C:\W32SXT.TXT; it ends with a popup menu answered from the keyboard.

Window icons (DefWindowProcA): WM_SETICON keeps a Win32 program's big and
small icon in window properties (W32SXIcB, W32SXIcS) and WM_GETICON answers
them; Windows 3.1's DefWindowProc knows neither message. NewShell's taskbar
and GRADCAP's title bar icon use them.

Hot keys: RegisterHotKey / UnregisterHotKey keep each key as two properties of
the desktop window, NsHK<modifiers>_<key> (the window) and NsHI<modifiers>_<key>
(its id + 1); NewShell's NSHOOK.DLL watches the keyboard and posts WM_HOTKEY.
A key whose window is gone can be registered again.

GetProcAddress: asked for OLE32's DoDragDrop, RegisterDragDrop or
RevokeDragDrop, it gives W32SXU's (see its README).

GetDIBits (dibsect.c): Win32s's gives the bits of a device bitmap but leaves
the colour table it used empty for 1 and 4 bits per pixel; W32SX fills in
Windows 3.1's (black and white; the 16 VGA colours). NewShell's icon cache
(ImageList_Write) had saved every icon black.

Static controls of a Win32 program in a window that is not a dialog box get the
face colour from the default WM_CTLCOLORSTATIC answer (Windows 95 / NT 4.0's;
NewShell's pane titles were white).
