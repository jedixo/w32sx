.386
.model flat
.code
extrn u_st:dword
extrn _u_resolve@4:near
public _X_AddAtomW@4
_X_AddAtomW@4:
mov eax, 000040000h
jmp udisp
public _X_AddFontResourceW@4
_X_AddFontResourceW@4:
mov eax, 000040001h
jmp udisp
public _X_AdjustTokenPrivileges@24
_X_AdjustTokenPrivileges@24:
mov eax, 000180002h
jmp udisp
public _X_AllocConsole@0
_X_AllocConsole@0:
mov eax, 000000003h
jmp udisp
public _X_AppendMenuW@16
_X_AppendMenuW@16:
mov eax, 000100004h
jmp udisp
public _X_AttachThreadInput@12
_X_AttachThreadInput@12:
mov eax, 0000C0005h
jmp udisp
public _X_CallMsgFilterW@8
_X_CallMsgFilterW@8:
mov eax, 000080006h
jmp udisp
public _X_CallWindowProcW@20
_X_CallWindowProcW@20:
mov eax, 000140007h
jmp udisp
public _X_CascadeChildWindows@8
_X_CascadeChildWindows@8:
mov eax, 000080008h
jmp udisp
public _X_ChangeDisplaySettingsW@8
_X_ChangeDisplaySettingsW@8:
mov eax, 000080009h
jmp udisp
public _X_CharNextW@4
_X_CharNextW@4:
mov eax, 00004000Ah
jmp udisp
public _X_CharPrevW@8
_X_CharPrevW@8:
mov eax, 00008000Bh
jmp udisp
public _X_CharToOemBuffW@12
_X_CharToOemBuffW@12:
mov eax, 0000C000Ch
jmp udisp
public _X_CharToOemW@8
_X_CharToOemW@8:
mov eax, 00008000Dh
jmp udisp
public _X_CmdBatNotification@4
_X_CmdBatNotification@4:
mov eax, 000040010h
jmp udisp
public _X_CompareStringW@24
_X_CompareStringW@24:
mov eax, 000180011h
jmp udisp
public _X_CopyAcceleratorTableW@12
_X_CopyAcceleratorTableW@12:
mov eax, 0000C0012h
jmp udisp
public _X_CopyFileW@12
_X_CopyFileW@12:
mov eax, 0000C0013h
jmp udisp
public _X_CopyMetaFileW@8
_X_CopyMetaFileW@8:
mov eax, 000080014h
jmp udisp
public _X_CreateConsoleScreenBuffer@20
_X_CreateConsoleScreenBuffer@20:
mov eax, 000140015h
jmp udisp
public _X_CreateDCW@16
_X_CreateDCW@16:
mov eax, 000100016h
jmp udisp
public _X_CreateDialogIndirectParamAorW@24
_X_CreateDialogIndirectParamAorW@24:
mov eax, 000180017h
jmp udisp
public _X_CreateDialogIndirectParamW@20
_X_CreateDialogIndirectParamW@20:
mov eax, 000140018h
jmp udisp
public _X_CreateDialogParamW@20
_X_CreateDialogParamW@20:
mov eax, 000140019h
jmp udisp
public _X_CreateDirectoryExA@12
_X_CreateDirectoryExA@12:
mov eax, 0000C001Ah
jmp udisp
public _X_CreateDirectoryExW@12
_X_CreateDirectoryExW@12:
mov eax, 0000C001Bh
jmp udisp
public _X_CreateDirectoryW@8
_X_CreateDirectoryW@8:
mov eax, 00008001Ch
jmp udisp
public _X_CreateEventA@16
_X_CreateEventA@16:
mov eax, 00010001Dh
jmp udisp
public _X_CreateEventW@16
_X_CreateEventW@16:
mov eax, 00010001Eh
jmp udisp
public _X_CreateFileMappingW@24
_X_CreateFileMappingW@24:
mov eax, 00018001Fh
jmp udisp
public _X_CreateFontIndirectW@4
_X_CreateFontIndirectW@4:
mov eax, 000040020h
jmp udisp
public _X_CreateFontW@56
_X_CreateFontW@56:
mov eax, 000380021h
jmp udisp
public _X_CreateICW@16
_X_CreateICW@16:
mov eax, 000100022h
jmp udisp
public _X_CreateIconFromResource@16
_X_CreateIconFromResource@16:
mov eax, 000100023h
jmp udisp
public _X_CreateIconFromResourceEx@28
_X_CreateIconFromResourceEx@28:
mov eax, 0001C0024h
jmp udisp
public _X_CreateMDIWindowW@40
_X_CreateMDIWindowW@40:
mov eax, 000280025h
jmp udisp
public _X_CreateMetaFileW@4
_X_CreateMetaFileW@4:
mov eax, 000040026h
jmp udisp
public _X_CreateMutexW@12
_X_CreateMutexW@12:
mov eax, 0000C0027h
jmp udisp
public _X_CreateProcessW@40
_X_CreateProcessW@40:
mov eax, 000280028h
jmp udisp
public _X_CreateSemaphoreA@16
_X_CreateSemaphoreA@16:
mov eax, 000100029h
jmp udisp
public _X_CreateSemaphoreW@16
_X_CreateSemaphoreW@16:
mov eax, 00010002Ah
jmp udisp
public _X_CreateWindowExW@48
_X_CreateWindowExW@48:
mov eax, 00030002Bh
jmp udisp
public _X_DdeCreateStringHandleW@12
_X_DdeCreateStringHandleW@12:
mov eax, 0000C002Ch
jmp udisp
public _X_DdeInitializeW@16
_X_DdeInitializeW@16:
mov eax, 00010002Dh
jmp udisp
public _X_DdeQueryStringW@20
_X_DdeQueryStringW@20:
mov eax, 00014002Eh
jmp udisp
public _X_DefDlgProcW@16
_X_DefDlgProcW@16:
mov eax, 00010002Fh
jmp udisp
public _X_DefFrameProcW@20
_X_DefFrameProcW@20:
mov eax, 000140030h
jmp udisp
public _X_DefMDIChildProcW@16
_X_DefMDIChildProcW@16:
mov eax, 000100031h
jmp udisp
public _X_DefWindowProcW@16
_X_DefWindowProcW@16:
mov eax, 000100032h
jmp udisp
public _X_DeleteFileW@4
_X_DeleteFileW@4:
mov eax, 000040033h
jmp udisp
public _X_DialogBoxIndirectParamAorW@24
_X_DialogBoxIndirectParamAorW@24:
mov eax, 000180034h
jmp udisp
public _X_DialogBoxIndirectParamW@20
_X_DialogBoxIndirectParamW@20:
mov eax, 000140035h
jmp udisp
public _X_DialogBoxParamW@20
_X_DialogBoxParamW@20:
mov eax, 000140036h
jmp udisp
public _X_DisableThreadLibraryCalls@4
_X_DisableThreadLibraryCalls@4:
mov eax, 000040037h
jmp udisp
public _X_DispatchMessageW@4
_X_DispatchMessageW@4:
mov eax, 000040038h
jmp udisp
public _X_DlgDirListComboBoxW@20
_X_DlgDirListComboBoxW@20:
mov eax, 000140039h
jmp udisp
public _X_DlgDirListW@20
_X_DlgDirListW@20:
mov eax, 00014003Ah
jmp udisp
public _X_DlgDirSelectComboBoxExW@16
_X_DlgDirSelectComboBoxExW@16:
mov eax, 00010003Bh
jmp udisp
public _X_DlgDirSelectExW@16
_X_DlgDirSelectExW@16:
mov eax, 00010003Ch
jmp udisp
public _X_DrawStateW@40
_X_DrawStateW@40:
mov eax, 00028003Dh
jmp udisp
public _X_DrawTextExW@24
_X_DrawTextExW@24:
mov eax, 00018003Eh
jmp udisp
public _X_DrawTextW@20
_X_DrawTextW@20:
mov eax, 00014003Fh
jmp udisp
public _X_EnumDisplaySettingsW@12
_X_EnumDisplaySettingsW@12:
mov eax, 0000C0040h
jmp udisp
public _X_EnumFontFamiliesExW@20
_X_EnumFontFamiliesExW@20:
mov eax, 000140041h
jmp udisp
public _X_EnumFontFamiliesW@16
_X_EnumFontFamiliesW@16:
mov eax, 000100042h
jmp udisp
public _X_EnumFontsW@16
_X_EnumFontsW@16:
mov eax, 000100043h
jmp udisp
public _X_EnumResourceNamesW@16
_X_EnumResourceNamesW@16:
mov eax, 000100044h
jmp udisp
public _X_ExpandEnvironmentStringsA@12
_X_ExpandEnvironmentStringsA@12:
mov eax, 0000C0045h
jmp udisp
public _X_ExpandEnvironmentStringsW@12
_X_ExpandEnvironmentStringsW@12:
mov eax, 0000C0046h
jmp udisp
public _X_FatalAppExitW@8
_X_FatalAppExitW@8:
mov eax, 000080047h
jmp udisp
public _X_FillConsoleOutputAttribute@20
_X_FillConsoleOutputAttribute@20:
mov eax, 000140048h
jmp udisp
public _X_FillConsoleOutputCharacterA@20
_X_FillConsoleOutputCharacterA@20:
mov eax, 000140049h
jmp udisp
public _X_FillConsoleOutputCharacterW@20
_X_FillConsoleOutputCharacterW@20:
mov eax, 00014004Ah
jmp udisp
public _X_FindAtomW@4
_X_FindAtomW@4:
mov eax, 00004004Bh
jmp udisp
public _X_FindCloseChangeNotification@4
_X_FindCloseChangeNotification@4:
mov eax, 00004004Ch
jmp udisp
public _X_FindFirstChangeNotificationA@12
_X_FindFirstChangeNotificationA@12:
mov eax, 0000C004Dh
jmp udisp
public _X_FindFirstChangeNotificationW@12
_X_FindFirstChangeNotificationW@12:
mov eax, 0000C004Eh
jmp udisp
public _X_FindFirstFileW@8
_X_FindFirstFileW@8:
mov eax, 00008004Fh
jmp udisp
public _X_FindNextChangeNotification@4
_X_FindNextChangeNotification@4:
mov eax, 000040050h
jmp udisp
public _X_FindNextFileW@8
_X_FindNextFileW@8:
mov eax, 000080051h
jmp udisp
public _X_FindResourceExW@16
_X_FindResourceExW@16:
mov eax, 000100052h
jmp udisp
public _X_FindResourceW@12
_X_FindResourceW@12:
mov eax, 0000C0053h
jmp udisp
public _X_FindWindowExW@16
_X_FindWindowExW@16:
mov eax, 000100055h
jmp udisp
public _X_FindWindowW@8
_X_FindWindowW@8:
mov eax, 000080056h
jmp udisp
public _X_FlushConsoleInputBuffer@4
_X_FlushConsoleInputBuffer@4:
mov eax, 000040057h
jmp udisp
public _X_FoldStringW@20
_X_FoldStringW@20:
mov eax, 000140058h
jmp udisp
public _X_FormatMessageW@28
_X_FormatMessageW@28:
mov eax, 0001C0059h
jmp udisp
public _X_FreeConsole@0
_X_FreeConsole@0:
mov eax, 00000005Ah
jmp udisp
public _X_FreeEnvironmentStringsA@4
_X_FreeEnvironmentStringsA@4:
mov eax, 00004005Bh
jmp udisp
public _X_FreeEnvironmentStringsW@4
_X_FreeEnvironmentStringsW@4:
mov eax, 00004005Ch
jmp udisp
public _X_FreeLibraryAndExitThread@8
_X_FreeLibraryAndExitThread@8:
mov eax, 00008005Dh
jmp udisp
public _X_GenerateConsoleCtrlEvent@8
_X_GenerateConsoleCtrlEvent@8:
mov eax, 00008005Eh
jmp udisp
public _X_GetAtomNameW@12
_X_GetAtomNameW@12:
mov eax, 0000C005Fh
jmp udisp
public _X_GetBinaryTypeA@8
_X_GetBinaryTypeA@8:
mov eax, 000080060h
jmp udisp
public _X_GetBinaryTypeW@8
_X_GetBinaryTypeW@8:
mov eax, 000080061h
jmp udisp
public _X_GetCharWidth32A@16
_X_GetCharWidth32A@16:
mov eax, 000100062h
jmp udisp
public _X_GetCharWidth32W@16
_X_GetCharWidth32W@16:
mov eax, 000100063h
jmp udisp
public _X_GetClassInfoExW@12
_X_GetClassInfoExW@12:
mov eax, 0000C0064h
jmp udisp
public _X_GetClassInfoW@12
_X_GetClassInfoW@12:
mov eax, 0000C0065h
jmp udisp
public _X_GetClassLongW@8
_X_GetClassLongW@8:
mov eax, 000080066h
jmp udisp
public _X_GetClassNameW@12
_X_GetClassNameW@12:
mov eax, 0000C0067h
jmp udisp
public _X_GetClipboardFormatNameW@12
_X_GetClipboardFormatNameW@12:
mov eax, 0000C0068h
jmp udisp
public _X_GetCommandLineW@0
_X_GetCommandLineW@0:
mov eax, 000000069h
jmp udisp
public _X_GetCompressedFileSizeA@8
_X_GetCompressedFileSizeA@8:
mov eax, 00008006Ah
jmp udisp
public _X_GetCompressedFileSizeW@8
_X_GetCompressedFileSizeW@8:
mov eax, 00008006Bh
jmp udisp
public _X_GetComputerNameA@8
_X_GetComputerNameA@8:
mov eax, 00008006Ch
jmp udisp
public _X_GetComputerNameW@8
_X_GetComputerNameW@8:
mov eax, 00008006Dh
jmp udisp
public _X_GetConsoleCP@0
_X_GetConsoleCP@0:
mov eax, 00000006Eh
jmp udisp
public _X_GetConsoleCursorInfo@8
_X_GetConsoleCursorInfo@8:
mov eax, 00008006Fh
jmp udisp
public _X_GetConsoleMode@8
_X_GetConsoleMode@8:
mov eax, 000080070h
jmp udisp
public _X_GetConsoleOutputCP@0
_X_GetConsoleOutputCP@0:
mov eax, 000000071h
jmp udisp
public _X_GetConsoleScreenBufferInfo@8
_X_GetConsoleScreenBufferInfo@8:
mov eax, 000080072h
jmp udisp
public _X_GetConsoleTitleA@8
_X_GetConsoleTitleA@8:
mov eax, 000080073h
jmp udisp
public _X_GetConsoleTitleW@8
_X_GetConsoleTitleW@8:
mov eax, 000080074h
jmp udisp
public _X_GetCurrencyFormatW@24
_X_GetCurrencyFormatW@24:
mov eax, 000180075h
jmp udisp
public _X_GetCurrentDirectoryW@8
_X_GetCurrentDirectoryW@8:
mov eax, 000080076h
jmp udisp
public _X_GetDateFormatW@24
_X_GetDateFormatW@24:
mov eax, 000180077h
jmp udisp
public _X_GetDiskFreeSpaceW@20
_X_GetDiskFreeSpaceW@20:
mov eax, 000140078h
jmp udisp
public _X_GetDlgItemTextW@16
_X_GetDlgItemTextW@16:
mov eax, 000100079h
jmp udisp
public _X_GetDriveTypeW@4
_X_GetDriveTypeW@4:
mov eax, 00004007Ah
jmp udisp
public _X_GetEnvironmentStringsA@0
_X_GetEnvironmentStringsA@0:
mov eax, 00000007Bh
jmp udisp
public _X_GetEnvironmentStringsW@0
_X_GetEnvironmentStringsW@0:
mov eax, 00000007Ch
jmp udisp
public _X_GetEnvironmentVariableW@12
_X_GetEnvironmentVariableW@12:
mov eax, 0000C007Dh
jmp udisp
public _X_GetFullPathNameW@16
_X_GetFullPathNameW@16:
mov eax, 00010007Fh
jmp udisp
public _X_GetGlyphOutlineW@28
_X_GetGlyphOutlineW@28:
mov eax, 0001C0080h
jmp udisp
public _X_GetKerningPairsW@12
_X_GetKerningPairsW@12:
mov eax, 0000C0081h
jmp udisp
public _X_GetKeyNameTextW@12
_X_GetKeyNameTextW@12:
mov eax, 0000C0082h
jmp udisp
public _X_GetKeyboardLayoutNameW@4
_X_GetKeyboardLayoutNameW@4:
mov eax, 000040083h
jmp udisp
public _X_GetLargestConsoleWindowSize@4
_X_GetLargestConsoleWindowSize@4:
mov eax, 000040084h
jmp udisp
public _X_GetLocaleInfoW@16
_X_GetLocaleInfoW@16:
mov eax, 000100085h
jmp udisp
public _X_GetLogicalDriveStringsA@8
_X_GetLogicalDriveStringsA@8:
mov eax, 000080086h
jmp udisp
public _X_GetLogicalDriveStringsW@8
_X_GetLogicalDriveStringsW@8:
mov eax, 000080087h
jmp udisp
public _X_GetMenuItemInfoW@16
_X_GetMenuItemInfoW@16:
mov eax, 000100088h
jmp udisp
public _X_GetMenuStringW@20
_X_GetMenuStringW@20:
mov eax, 000140089h
jmp udisp
public _X_GetMessageW@16
_X_GetMessageW@16:
mov eax, 00010008Ah
jmp udisp
public _X_GetMetaFileW@4
_X_GetMetaFileW@4:
mov eax, 00004008Bh
jmp udisp
public _X_GetModuleFileNameW@12
_X_GetModuleFileNameW@12:
mov eax, 0000C008Ch
jmp udisp
public _X_GetModuleHandleW@4
_X_GetModuleHandleW@4:
mov eax, 00004008Dh
jmp udisp
public _X_GetNumberFormatW@24
_X_GetNumberFormatW@24:
mov eax, 00018008Eh
jmp udisp
public _X_GetNumberOfConsoleInputEvents@8
_X_GetNumberOfConsoleInputEvents@8:
mov eax, 00008008Fh
jmp udisp
public _X_GetNumberOfConsoleMouseButtons@4
_X_GetNumberOfConsoleMouseButtons@4:
mov eax, 000040090h
jmp udisp
public _X_GetObjectW@12
_X_GetObjectW@12:
mov eax, 0000C0091h
jmp udisp
public _X_GetPriorityClass@4
_X_GetPriorityClass@4:
mov eax, 000040093h
jmp udisp
public _X_GetPrivateProfileIntW@16
_X_GetPrivateProfileIntW@16:
mov eax, 000100094h
jmp udisp
public _X_GetPrivateProfileSectionW@16
_X_GetPrivateProfileSectionW@16:
mov eax, 000100095h
jmp udisp
public _X_GetPrivateProfileStringW@24
_X_GetPrivateProfileStringW@24:
mov eax, 000180096h
jmp udisp
public _X_GetPrivateProfileStructA@20
_X_GetPrivateProfileStructA@20:
mov eax, 000140097h
jmp udisp
public _X_GetPrivateProfileStructW@20
_X_GetPrivateProfileStructW@20:
mov eax, 000140098h
jmp udisp
public _X_GetProcessWindowStation@0
_X_GetProcessWindowStation@0:
mov eax, 000000099h
jmp udisp
public _X_GetProfileIntW@12
_X_GetProfileIntW@12:
mov eax, 0000C009Ah
jmp udisp
public _X_GetProfileSectionW@12
_X_GetProfileSectionW@12:
mov eax, 0000C009Bh
jmp udisp
public _X_GetProfileStringW@20
_X_GetProfileStringW@20:
mov eax, 00014009Ch
jmp udisp
public _X_GetPropW@8
_X_GetPropW@8:
mov eax, 00008009Dh
jmp udisp
public _X_GetShortPathNameW@12
_X_GetShortPathNameW@12:
mov eax, 0000C009Fh
jmp udisp
public _X_GetStartupInfoW@4
_X_GetStartupInfoW@4:
mov eax, 0000400A0h
jmp udisp
public _X_GetStringTypeExW@20
_X_GetStringTypeExW@20:
mov eax, 0001400A1h
jmp udisp
public _X_GetStringTypeW@16
_X_GetStringTypeW@16:
mov eax, 0001000A2h
jmp udisp
public _X_GetSystemDirectoryW@8
_X_GetSystemDirectoryW@8:
mov eax, 0000800A3h
jmp udisp
public _X_GetSystemTimeAsFileTime@4
_X_GetSystemTimeAsFileTime@4:
mov eax, 0000400A4h
jmp udisp
public _X_GetTabbedTextExtentW@20
_X_GetTabbedTextExtentW@20:
mov eax, 0001400A5h
jmp udisp
public _X_GetTempFileNameW@16
_X_GetTempFileNameW@16:
mov eax, 0001000A6h
jmp udisp
public _X_GetTempPathW@8
_X_GetTempPathW@8:
mov eax, 0000800A7h
jmp udisp
public _X_GetTextExtentExPointW@28
_X_GetTextExtentExPointW@28:
mov eax, 0001C00A8h
jmp udisp
public _X_GetThreadDesktop@4
_X_GetThreadDesktop@4:
mov eax, 0000400A9h
jmp udisp
public _X_GetThreadPriority@4
_X_GetThreadPriority@4:
mov eax, 0000400AAh
jmp udisp
public _X_GetTimeFormatW@24
_X_GetTimeFormatW@24:
mov eax, 0001800ABh
jmp udisp
public _X_GetUserNameA@8
_X_GetUserNameA@8:
mov eax, 0000800ACh
jmp udisp
public _X_GetUserNameW@8
_X_GetUserNameW@8:
mov eax, 0000800ADh
jmp udisp
public _X_GetUserObjectInformationW@20
_X_GetUserObjectInformationW@20:
mov eax, 0001400AEh
jmp udisp
public _X_GetVDMCurrentDirectories@8
_X_GetVDMCurrentDirectories@8:
mov eax, 0000800AFh
jmp udisp
public _X_GetVersionExW@4
_X_GetVersionExW@4:
mov eax, 0000400B0h
jmp udisp
public _X_GetVolumeInformationW@32
_X_GetVolumeInformationW@32:
mov eax, 0002000B1h
jmp udisp
public _X_GetWindowLongW@8
_X_GetWindowLongW@8:
mov eax, 0000800B2h
jmp udisp
public _X_GetWindowTextLengthW@4
_X_GetWindowTextLengthW@4:
mov eax, 0000400B3h
jmp udisp
public _X_GetWindowsDirectoryW@8
_X_GetWindowsDirectoryW@8:
mov eax, 0000800B4h
jmp udisp
public _X_GlobalAddAtomW@4
_X_GlobalAddAtomW@4:
mov eax, 0000400B5h
jmp udisp
public _X_GlobalFindAtomW@4
_X_GlobalFindAtomW@4:
mov eax, 0000400B6h
jmp udisp
public _X_GlobalGetAtomNameW@12
_X_GlobalGetAtomNameW@12:
mov eax, 0000C00B7h
jmp udisp
public _X_GrayStringW@36
_X_GrayStringW@36:
mov eax, 0002400B8h
jmp udisp
public _X_InsertMenuItemW@16
_X_InsertMenuItemW@16:
mov eax, 0001000DEh
jmp udisp
public _X_InsertMenuW@20
_X_InsertMenuW@20:
mov eax, 0001400DFh
jmp udisp
public _X_InternalGetWindowText@12
_X_InternalGetWindowText@12:
mov eax, 0000C00E0h
jmp udisp
public _X_IsCharLowerW@4
_X_IsCharLowerW@4:
mov eax, 0000400E1h
jmp udisp
public _X_IsCharUpperW@4
_X_IsCharUpperW@4:
mov eax, 0000400E2h
jmp udisp
public _X_IsDebuggerPresent@0
_X_IsDebuggerPresent@0:
mov eax, 0000000E3h
jmp udisp
public _X_IsDialogMessageW@8
_X_IsDialogMessageW@8:
mov eax, 0000800E4h
jmp udisp
public _X_IsTextUnicode@12
_X_IsTextUnicode@12:
mov eax, 0000C00E5h
jmp udisp
public _X_LCMapStringW@24
_X_LCMapStringW@24:
mov eax, 0001800E6h
jmp udisp
public _X_LoadAcceleratorsW@8
_X_LoadAcceleratorsW@8:
mov eax, 0000800E7h
jmp udisp
public _X_LoadBitmapW@8
_X_LoadBitmapW@8:
mov eax, 0000800E8h
jmp udisp
public _X_LoadCursorW@8
_X_LoadCursorW@8:
mov eax, 0000800E9h
jmp udisp
public _X_LoadIconW@8
_X_LoadIconW@8:
mov eax, 0000800EAh
jmp udisp
public _X_LoadImageW@24
_X_LoadImageW@24:
mov eax, 0001800EBh
jmp udisp
public _X_LoadLibraryExW@12
_X_LoadLibraryExW@12:
mov eax, 0000C00ECh
jmp udisp
public _X_LoadLibraryW@4
_X_LoadLibraryW@4:
mov eax, 0000400EDh
jmp udisp
public _X_LoadMenuIndirectW@4
_X_LoadMenuIndirectW@4:
mov eax, 0000400EEh
jmp udisp
public _X_LoadMenuW@8
_X_LoadMenuW@8:
mov eax, 0000800EFh
jmp udisp
public _X_LookupIconIdFromDirectory@8
_X_LookupIconIdFromDirectory@8:
mov eax, 0000800F0h
jmp udisp
public _X_LookupIconIdFromDirectoryEx@20
_X_LookupIconIdFromDirectoryEx@20:
mov eax, 0001400F1h
jmp udisp
public _X_LookupPrivilegeValueA@12
_X_LookupPrivilegeValueA@12:
mov eax, 0000C00F2h
jmp udisp
public _X_LookupPrivilegeValueW@12
_X_LookupPrivilegeValueW@12:
mov eax, 0000C00F3h
jmp udisp
public _X_MapVirtualKeyExW@12
_X_MapVirtualKeyExW@12:
mov eax, 0000C00F4h
jmp udisp
public _X_MapVirtualKeyW@8
_X_MapVirtualKeyW@8:
mov eax, 0000800F5h
jmp udisp
public _X_MessageBoxExW@20
_X_MessageBoxExW@20:
mov eax, 0001400F6h
jmp udisp
public _X_MessageBoxIndirectW@4
_X_MessageBoxIndirectW@4:
mov eax, 0000400F7h
jmp udisp
public _X_MessageBoxW@16
_X_MessageBoxW@16:
mov eax, 0001000F8h
jmp udisp
public _X_ModifyMenuW@20
_X_ModifyMenuW@20:
mov eax, 0001400F9h
jmp udisp
public _X_MoveFileExA@12
_X_MoveFileExA@12:
mov eax, 0000C00FAh
jmp udisp
public _X_MoveFileExW@12
_X_MoveFileExW@12:
mov eax, 0000C00FBh
jmp udisp
public _X_MoveFileW@8
_X_MoveFileW@8:
mov eax, 0000800FCh
jmp udisp
public _X_MsgWaitForMultipleObjects@20
_X_MsgWaitForMultipleObjects@20:
mov eax, 0001400FDh
jmp udisp
public _X_OemToCharBuffW@12
_X_OemToCharBuffW@12:
mov eax, 0000C00FEh
jmp udisp
public _X_OemToCharW@8
_X_OemToCharW@8:
mov eax, 0000800FFh
jmp udisp
public _X_OpenEventA@12
_X_OpenEventA@12:
mov eax, 0000C0100h
jmp udisp
public _X_OpenEventW@12
_X_OpenEventW@12:
mov eax, 0000C0101h
jmp udisp
public _X_OpenFileMappingW@12
_X_OpenFileMappingW@12:
mov eax, 0000C0102h
jmp udisp
public _X_OpenProcessToken@12
_X_OpenProcessToken@12:
mov eax, 0000C0103h
jmp udisp
public _X_OpenSemaphoreA@12
_X_OpenSemaphoreA@12:
mov eax, 0000C0104h
jmp udisp
public _X_OpenSemaphoreW@12
_X_OpenSemaphoreW@12:
mov eax, 0000C0105h
jmp udisp
public _X_OpenThreadToken@16
_X_OpenThreadToken@16:
mov eax, 000100106h
jmp udisp
public _X_OutputDebugStringW@4
_X_OutputDebugStringW@4:
mov eax, 000040107h
jmp udisp
public _X_PeekConsoleInputA@16
_X_PeekConsoleInputA@16:
mov eax, 000100109h
jmp udisp
public _X_PeekConsoleInputW@16
_X_PeekConsoleInputW@16:
mov eax, 00010010Ah
jmp udisp
public _X_PeekMessageW@20
_X_PeekMessageW@20:
mov eax, 00014010Bh
jmp udisp
public _X_PostMessageW@16
_X_PostMessageW@16:
mov eax, 00010010Ch
jmp udisp
public _X_PostThreadMessageW@16
_X_PostThreadMessageW@16:
mov eax, 00010010Dh
jmp udisp
public _X_PulseEvent@4
_X_PulseEvent@4:
mov eax, 00004010Fh
jmp udisp
public _X_ReadConsoleA@20
_X_ReadConsoleA@20:
mov eax, 000140110h
jmp udisp
public _X_ReadConsoleInputA@16
_X_ReadConsoleInputA@16:
mov eax, 000100111h
jmp udisp
public _X_ReadConsoleInputW@16
_X_ReadConsoleInputW@16:
mov eax, 000100112h
jmp udisp
public _X_ReadConsoleOutputA@20
_X_ReadConsoleOutputA@20:
mov eax, 000140113h
jmp udisp
public _X_ReadConsoleOutputAttribute@20
_X_ReadConsoleOutputAttribute@20:
mov eax, 000140114h
jmp udisp
public _X_ReadConsoleOutputCharacterA@20
_X_ReadConsoleOutputCharacterA@20:
mov eax, 000140115h
jmp udisp
public _X_ReadConsoleOutputW@20
_X_ReadConsoleOutputW@20:
mov eax, 000140116h
jmp udisp
public _X_ReadConsoleW@20
_X_ReadConsoleW@20:
mov eax, 000140117h
jmp udisp
public _X_RegCreateKeyExW@36
_X_RegCreateKeyExW@36:
mov eax, 000240118h
jmp udisp
public _X_RegCreateKeyW@12
_X_RegCreateKeyW@12:
mov eax, 0000C0119h
jmp udisp
public _X_RegDeleteKeyW@8
_X_RegDeleteKeyW@8:
mov eax, 00008011Ah
jmp udisp
public _X_RegDeleteValueA@8
_X_RegDeleteValueA@8:
mov eax, 00008011Bh
jmp udisp
public _X_RegDeleteValueW@8
_X_RegDeleteValueW@8:
mov eax, 00008011Ch
jmp udisp
public _X_RegEnumKeyExA@32
_X_RegEnumKeyExA@32:
mov eax, 00020011Dh
jmp udisp
public _X_RegEnumKeyExW@32
_X_RegEnumKeyExW@32:
mov eax, 00020011Eh
jmp udisp
public _X_RegEnumKeyW@16
_X_RegEnumKeyW@16:
mov eax, 00010011Fh
jmp udisp
public _X_RegEnumValueA@32
_X_RegEnumValueA@32:
mov eax, 000200120h
jmp udisp
public _X_RegEnumValueW@32
_X_RegEnumValueW@32:
mov eax, 000200121h
jmp udisp
public _X_RegFlushKey@4
_X_RegFlushKey@4:
mov eax, 000040122h
jmp udisp
public _X_RegNotifyChangeKeyValue@20
_X_RegNotifyChangeKeyValue@20:
mov eax, 000140123h
jmp udisp
public _X_RegOpenKeyExW@20
_X_RegOpenKeyExW@20:
mov eax, 000140124h
jmp udisp
public _X_RegOpenKeyW@12
_X_RegOpenKeyW@12:
mov eax, 0000C0125h
jmp udisp
public _X_RegQueryInfoKeyA@48
_X_RegQueryInfoKeyA@48:
mov eax, 000300126h
jmp udisp
public _X_RegQueryInfoKeyW@48
_X_RegQueryInfoKeyW@48:
mov eax, 000300127h
jmp udisp
public _X_RegQueryValueExW@24
_X_RegQueryValueExW@24:
mov eax, 000180128h
jmp udisp
public _X_RegQueryValueW@16
_X_RegQueryValueW@16:
mov eax, 000100129h
jmp udisp
public _X_RegSetKeySecurity@12
_X_RegSetKeySecurity@12:
mov eax, 0000C012Ah
jmp udisp
public _X_RegSetValueExW@24
_X_RegSetValueExW@24:
mov eax, 00018012Bh
jmp udisp
public _X_RegSetValueW@20
_X_RegSetValueW@20:
mov eax, 00014012Ch
jmp udisp
public _X_RegisterClassExW@4
_X_RegisterClassExW@4:
mov eax, 00004012Dh
jmp udisp
public _X_RegisterClassW@4
_X_RegisterClassW@4:
mov eax, 00004012Eh
jmp udisp
public _X_RegisterClipboardFormatW@4
_X_RegisterClipboardFormatW@4:
mov eax, 00004012Fh
jmp udisp
public _X_RegisterWindowMessageW@4
_X_RegisterWindowMessageW@4:
mov eax, 000040130h
jmp udisp
public _X_ReleaseSemaphore@12
_X_ReleaseSemaphore@12:
mov eax, 0000C0131h
jmp udisp
public _X_RemoveDirectoryW@4
_X_RemoveDirectoryW@4:
mov eax, 000040132h
jmp udisp
public _X_RemoveFontResourceW@4
_X_RemoveFontResourceW@4:
mov eax, 000040133h
jmp udisp
public _X_RemovePropW@8
_X_RemovePropW@8:
mov eax, 000080134h
jmp udisp
public _X_ResetDCW@8
_X_ResetDCW@8:
mov eax, 000080136h
jmp udisp
public _X_ResetEvent@4
_X_ResetEvent@4:
mov eax, 000040137h
jmp udisp
public _X_ResumeThread@4
_X_ResumeThread@4:
mov eax, 000040138h
jmp udisp
public _X_ScrollConsoleScreenBufferA@20
_X_ScrollConsoleScreenBufferA@20:
mov eax, 000140139h
jmp udisp
public _X_ScrollConsoleScreenBufferW@20
_X_ScrollConsoleScreenBufferW@20:
mov eax, 00014013Ah
jmp udisp
public _X_SearchPathW@24
_X_SearchPathW@24:
mov eax, 00018013Bh
jmp udisp
public _X_SendDlgItemMessageW@20
_X_SendDlgItemMessageW@20:
mov eax, 00014013Ch
jmp udisp
public _X_SendMessageCallbackW@24
_X_SendMessageCallbackW@24:
mov eax, 00018013Dh
jmp udisp
public _X_SendMessageTimeoutW@28
_X_SendMessageTimeoutW@28:
mov eax, 0001C013Eh
jmp udisp
public _X_SendMessageW@16
_X_SendMessageW@16:
mov eax, 00010013Fh
jmp udisp
public _X_SendNotifyMessageW@16
_X_SendNotifyMessageW@16:
mov eax, 000100140h
jmp udisp
public _X_SetClassLongW@12
_X_SetClassLongW@12:
mov eax, 0000C0141h
jmp udisp
public _X_SetConsoleActiveScreenBuffer@4
_X_SetConsoleActiveScreenBuffer@4:
mov eax, 000040142h
jmp udisp
public _X_SetConsoleCP@4
_X_SetConsoleCP@4:
mov eax, 000040143h
jmp udisp
public _X_SetConsoleCtrlHandler@8
_X_SetConsoleCtrlHandler@8:
mov eax, 000080144h
jmp udisp
public _X_SetConsoleCursorInfo@8
_X_SetConsoleCursorInfo@8:
mov eax, 000080145h
jmp udisp
public _X_SetConsoleCursorPosition@8
_X_SetConsoleCursorPosition@8:
mov eax, 000080146h
jmp udisp
public _X_SetConsoleMode@8
_X_SetConsoleMode@8:
mov eax, 000080147h
jmp udisp
public _X_SetConsoleOutputCP@4
_X_SetConsoleOutputCP@4:
mov eax, 000040148h
jmp udisp
public _X_SetConsoleScreenBufferSize@8
_X_SetConsoleScreenBufferSize@8:
mov eax, 000080149h
jmp udisp
public _X_SetConsoleTextAttribute@8
_X_SetConsoleTextAttribute@8:
mov eax, 00008014Ah
jmp udisp
public _X_SetConsoleTitleA@4
_X_SetConsoleTitleA@4:
mov eax, 00004014Bh
jmp udisp
public _X_SetConsoleTitleW@4
_X_SetConsoleTitleW@4:
mov eax, 00004014Ch
jmp udisp
public _X_SetConsoleWindowInfo@12
_X_SetConsoleWindowInfo@12:
mov eax, 0000C014Dh
jmp udisp
public _X_SetCurrentDirectoryW@4
_X_SetCurrentDirectoryW@4:
mov eax, 00004014Eh
jmp udisp
public _X_SetDlgItemTextW@12
_X_SetDlgItemTextW@12:
mov eax, 0000C014Fh
jmp udisp
public _X_SetEnvironmentVariableW@8
_X_SetEnvironmentVariableW@8:
mov eax, 000080150h
jmp udisp
public _X_SetEvent@4
_X_SetEvent@4:
mov eax, 000040151h
jmp udisp
public _X_SetFileAttributesW@8
_X_SetFileAttributesW@8:
mov eax, 000080152h
jmp udisp
public _X_SetMenuItemInfoW@16
_X_SetMenuItemInfoW@16:
mov eax, 000100153h
jmp udisp
public _X_SetPriorityClass@8
_X_SetPriorityClass@8:
mov eax, 000080154h
jmp udisp
public _X_SetPropW@12
_X_SetPropW@12:
mov eax, 0000C0155h
jmp udisp
public _X_SetThreadPriority@8
_X_SetThreadPriority@8:
mov eax, 000080156h
jmp udisp
public _X_SetWindowLongW@12
_X_SetWindowLongW@12:
mov eax, 0000C0157h
jmp udisp
public _X_SetWindowsHookExW@16
_X_SetWindowsHookExW@16:
mov eax, 000100158h
jmp udisp
public _X_SetWindowsHookW@8
_X_SetWindowsHookW@8:
mov eax, 000080159h
jmp udisp
public _X_SleepEx@8
_X_SleepEx@8:
mov eax, 00008015Ah
jmp udisp
public _X_StartDocW@8
_X_StartDocW@8:
mov eax, 00008015Bh
jmp udisp
public _X_SuspendThread@4
_X_SuspendThread@4:
mov eax, 00004015Ch
jmp udisp
public _X_SystemParametersInfoW@16
_X_SystemParametersInfoW@16:
mov eax, 00010015Dh
jmp udisp
public _X_TabbedTextOutW@32
_X_TabbedTextOutW@32:
mov eax, 00020015Eh
jmp udisp
public _X_TerminateProcess@8
_X_TerminateProcess@8:
mov eax, 00008015Fh
jmp udisp
public _X_TerminateThread@8
_X_TerminateThread@8:
mov eax, 000080160h
jmp udisp
public _X_TileChildWindows@8
_X_TileChildWindows@8:
mov eax, 000080161h
jmp udisp
public _X_TranslateAcceleratorW@12
_X_TranslateAcceleratorW@12:
mov eax, 0000C0162h
jmp udisp
public _X_UnregisterClassW@8
_X_UnregisterClassW@8:
mov eax, 000080163h
jmp udisp
public _X_VkKeyScanExW@8
_X_VkKeyScanExW@8:
mov eax, 000080164h
jmp udisp
public _X_VkKeyScanW@4
_X_VkKeyScanW@4:
mov eax, 000040165h
jmp udisp
public _X_WNetCloseEnum@4
_X_WNetCloseEnum@4:
mov eax, 000040166h
jmp udisp
public _X_WNetConnectionDialog@8
_X_WNetConnectionDialog@8:
mov eax, 000080167h
jmp udisp
public _X_WNetConnectionDialog2@16
_X_WNetConnectionDialog2@16:
mov eax, 000100168h
jmp udisp
public _X_WNetDisconnectDialog@8
_X_WNetDisconnectDialog@8:
mov eax, 000080169h
jmp udisp
public _X_WNetDisconnectDialog2@16
_X_WNetDisconnectDialog2@16:
mov eax, 00010016Ah
jmp udisp
public _X_WNetEnumResourceW@16
_X_WNetEnumResourceW@16:
mov eax, 00010016Bh
jmp udisp
public _X_WNetFormatNetworkNameW@24
_X_WNetFormatNetworkNameW@24:
mov eax, 00018016Ch
jmp udisp
public _X_WNetGetConnection2W@12
_X_WNetGetConnection2W@12:
mov eax, 0000C016Dh
jmp udisp
public _X_WNetGetConnectionW@12
_X_WNetGetConnectionW@12:
mov eax, 0000C016Eh
jmp udisp
public _X_WNetGetDirectoryTypeW@12
_X_WNetGetDirectoryTypeW@12:
mov eax, 0000C016Fh
jmp udisp
public _X_WNetGetLastErrorW@20
_X_WNetGetLastErrorW@20:
mov eax, 000140170h
jmp udisp
public _X_WNetGetPropertyTextW@24
_X_WNetGetPropertyTextW@24:
mov eax, 000180171h
jmp udisp
public _X_WNetOpenEnumW@20
_X_WNetOpenEnumW@20:
mov eax, 000140172h
jmp udisp
public _X_WNetPropertyDialogW@20
_X_WNetPropertyDialogW@20:
mov eax, 000140173h
jmp udisp
public _X_WNetRestoreConnection@8
_X_WNetRestoreConnection@8:
mov eax, 000080174h
jmp udisp
public _X_WaitForMultipleObjects@16
_X_WaitForMultipleObjects@16:
mov eax, 000100175h
jmp udisp
public _X_WaitForMultipleObjectsEx@20
_X_WaitForMultipleObjectsEx@20:
mov eax, 000140176h
jmp udisp
public _X_WaitForSingleObjectEx@12
_X_WaitForSingleObjectEx@12:
mov eax, 0000C0177h
jmp udisp
public _X_WinHelpW@16
_X_WinHelpW@16:
mov eax, 000100178h
jmp udisp
public _X_WriteConsoleA@20
_X_WriteConsoleA@20:
mov eax, 000140179h
jmp udisp
public _X_WriteConsoleOutputA@20
_X_WriteConsoleOutputA@20:
mov eax, 00014017Ah
jmp udisp
public _X_WriteConsoleOutputAttribute@20
_X_WriteConsoleOutputAttribute@20:
mov eax, 00014017Bh
jmp udisp
public _X_WriteConsoleOutputCharacterA@20
_X_WriteConsoleOutputCharacterA@20:
mov eax, 00014017Ch
jmp udisp
public _X_WriteConsoleOutputCharacterW@20
_X_WriteConsoleOutputCharacterW@20:
mov eax, 00014017Dh
jmp udisp
public _X_WriteConsoleOutputW@20
_X_WriteConsoleOutputW@20:
mov eax, 00014017Eh
jmp udisp
public _X_WriteConsoleW@20
_X_WriteConsoleW@20:
mov eax, 00014017Fh
jmp udisp
public _X_WritePrivateProfileSectionW@12
_X_WritePrivateProfileSectionW@12:
mov eax, 0000C0180h
jmp udisp
public _X_WritePrivateProfileStringW@16
_X_WritePrivateProfileStringW@16:
mov eax, 000100181h
jmp udisp
public _X_WritePrivateProfileStructA@20
_X_WritePrivateProfileStructA@20:
mov eax, 000140182h
jmp udisp
public _X_WritePrivateProfileStructW@20
_X_WritePrivateProfileStructW@20:
mov eax, 000140183h
jmp udisp
public _X_WriteProfileSectionW@8
_X_WriteProfileSectionW@8:
mov eax, 000080184h
jmp udisp
public _X_WriteProfileStringW@12
_X_WriteProfileStringW@12:
mov eax, 0000C0185h
jmp udisp
public _X_lstrcpynW@12
_X_lstrcpynW@12:
mov eax, 0000C0186h
jmp udisp
public _X_wsprintfW@0
_X_wsprintfW@0:
mov eax, 000000187h
jmp udisp
public _X_wvsprintfW@12
_X_wvsprintfW@12:
mov eax, 0000C0188h
jmp udisp
public _H_CSWait@4
_H_CSWait@4:
mov eax, 0000400B9h
jmp udisp
public _H_Close@4
_H_Close@4:
mov eax, 0000400BAh
jmp udisp
public _H_ConAttach@4
_H_ConAttach@4:
mov eax, 0000400BBh
jmp udisp
public _H_ConExit@4
_H_ConExit@4:
mov eax, 0000400BCh
jmp udisp
public _H_ConRead@16
_H_ConRead@16:
mov eax, 0001000BDh
jmp udisp
public _H_ConStd@4
_H_ConStd@4:
mov eax, 0000400BEh
jmp udisp
public _H_ConWrite@16
_H_ConWrite@16:
mov eax, 0001000BFh
jmp udisp
public _H_CreateThread@24
_H_CreateThread@24:
mov eax, 0001800C0h
jmp udisp
public _H_DlgEx@24
_H_DlgEx@24:
mov eax, 0001800C1h
jmp udisp
public _H_ExitCode@8
_H_ExitCode@8:
mov eax, 0000800C2h
jmp udisp
public _H_ExitThread@4
_H_ExitThread@4:
mov eax, 0000400C3h
jmp udisp
public _H_ExitWin@4
_H_ExitWin@4:
mov eax, 0000400C4h
jmp udisp
public _H_GetMsg@16
_H_GetMsg@16:
mov eax, 0001000C5h
jmp udisp
public _H_LongDone@4
_H_LongDone@4:
mov eax, 0000400C6h
jmp udisp
public _H_LongPath@12
_H_LongPath@12:
mov eax, 0000C00C7h
jmp udisp
public _H_MenuData@16
_H_MenuData@16:
mov eax, 0001000C8h
jmp udisp
public _H_MenuEx@4
_H_MenuEx@4:
mov eax, 0000400C9h
jmp udisp
public _H_PeekMsg@20
_H_PeekMsg@20:
mov eax, 0001400CAh
jmp udisp
public _H_PostQuit@4
_H_PostQuit@4:
mov eax, 0000400CBh
jmp udisp
public _H_PostTM@16
_H_PostTM@16:
mov eax, 0001000CCh
jmp udisp
public _H_RButton@4
_H_RButton@4:
mov eax, 0000400CDh
jmp udisp
public _H_RegCloseKey@4
_H_RegCloseKey@4:
mov eax, 0000400CEh
jmp udisp
public _H_RegCreateKeyA@12
_H_RegCreateKeyA@12:
mov eax, 0000C00CFh
jmp udisp
public _H_RegCreateKeyExA@16
_H_RegCreateKeyExA@16:
mov eax, 0001000D0h
jmp udisp
public _H_RegDeleteKeyA@8
_H_RegDeleteKeyA@8:
mov eax, 0000800D1h
jmp udisp
public _H_RegDrop@8
_H_RegDrop@8:
mov eax, 0000800D2h
jmp udisp
public _H_RegEnumKeyA@16
_H_RegEnumKeyA@16:
mov eax, 0001000D3h
jmp udisp
public _H_RegNote@12
_H_RegNote@12:
mov eax, 0000C00D4h
jmp udisp
public _H_RegOpenKeyA@12
_H_RegOpenKeyA@12:
mov eax, 0000C00D5h
jmp udisp
public _H_RegQueryValueA@16
_H_RegQueryValueA@16:
mov eax, 0001000D6h
jmp udisp
public _H_RegQueryValueExA@20
_H_RegQueryValueExA@20:
mov eax, 0001400D7h
jmp udisp
public _H_RegSetValueA@20
_H_RegSetValueA@20:
mov eax, 0001400D8h
jmp udisp
public _H_RegSetValueExA@20
_H_RegSetValueExA@20:
mov eax, 0001400D9h
jmp udisp
public _H_Sleep@4
_H_Sleep@4:
mov eax, 0000400DAh
jmp udisp
public _H_Wait@8
_H_Wait@8:
mov eax, 0000800DBh
jmp udisp
public _H_WaitMsg@0
_H_WaitMsg@0:
mov eax, 0000000DCh
jmp udisp
public _H_WinOwn@4
_H_WinOwn@4:
mov eax, 0000400DDh
jmp udisp
udisp:
mov edx, dword ptr fs:[18h]
mov edx, [edx+20h]
cmp edx, u_st
jne uslow
mov ecx, u_st+4
movzx eax, ax
jmp dword ptr [ecx+eax*4]
uslow:
push eax
push eax
call _u_resolve@4
pop edx
test eax, eax
jz ufail
movzx edx, dx
jmp dword ptr [eax+edx*4]
ufailx:
mov edx, eax
ufail:
shr edx, 16
pop ecx
add esp, edx
push ecx
xor eax, eax
ret
end
