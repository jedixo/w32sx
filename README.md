# W32SX — Windows 95/NT extensions for Win32s 1.30c

Win32s 1.30c lets Windows 3.1 and Windows for Workgroups 3.11 run 32-bit programs. But 1,239 of the 2,177 Win32 functions it lists are only stubs: they fail with `ERROR_CALL_NOT_IMPLEMENTED`. Programs written for Windows 95 or NT call many of them as a matter of course, then draw wrongly, lose their menus, or stop. Among these programs are NT 4.0 Minesweeper and File Manager, the Windows 95 accessories, OpenGL screen savers, and the Explorer from the NT 3.51 Shell Technology Preview.

This project fills in those stubs. It has two parts:

| Part | What it is |
|---|---|
| **W32SX** | Code added to Win32s's own `W32SCOMB.DLL`, as one extra section. It implements stubbed functions and wraps a few working ones (see `ports/w32sx/README.TXT`). |
| **W32SXU** (`W32SXU.DLL`) | The Unicode (wide-character) half: about 230 `...W` functions implemented on top of the ANSI ones. Strings and window messages are converted both ways, as Windows NT does for ANSI programs. Also a registry (HKCU/HKLM/HKU in an INI file), cooperative threads, a console window for console programs, and more. See `ports/w32sxu/README.TXT`. |

`W32SXCD.DLL` is Win32s's `COMDLG32.DLL` with its wide stubs pointed at W32SXU.

The `test` folders hold the test programs the work was checked with: DIB sections, menus, Unicode, registry, threads, consoles, wParam and more.

## No Microsoft files here

This repository holds only the source code, build scripts and notes.
- **The build:** it patches *your own copy* of Win32s 1.30c. Put the original `W32SCOMB.DLL` (236,544 bytes) and `COMDLG32.DLL` (54,784 bytes) from Win32s 1.30c into `inputs/w32sx/`.
- **The output:** `W32SX.DLL`, `W32SXU.DLL`, `W32SXCD.DLL` and `W32SX16.DLL` land in `inputs/extras/`.
- **What is never in this repository:** Win32s, and anything built from it (`W32SX.DLL` and `W32SXCD.DLL` contain Microsoft's code).

## Building

You need:
- Open Watcom v2 (`WATCOM`/`WATCOM_DIR`, default `C:\WATCOM`);
- Python 3 with `pefile`;
- Git Bash on Windows.

```sh
python ports/buildw32.py           # all four DLLs, in dependency order
```

`buildw32.py` does, in order:
1. `ports/w32sxu/build.py`: W32SXU.DLL and its function list (`ulist.txt`).
2. `ports/w32sx/build.py`: W32SX.DLL, i.e. W32SCOMB.DLL plus the `.w32sx` section with W32SX's functions and the thunks to W32SXU. Each function it takes over must be a stub in the original (checked).
3. `ports/w32sxu/build.py` again, against that W32SX.DLL.
4. `ports/w32sxu/comdlg.py`: W32SXCD.DLL.
5. `ports/w32sx/build16.sh`: W32SX16.DLL, the 16-bit helper W32SXU reaches by Universal Thunk.

The layout (`ports/…` next to `inputs/…`) is the one these sources have in the "ultimate Windows for Workgroups 3.11" CD remaster they were written for.

## Installing (by hand)

With Windows not running:

```bat
attrib -r C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL
copy C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.ORG
copy W32SX.DLL C:\WINDOWS\SYSTEM\WIN32S\W32SCOMB.DLL
copy C:\WINDOWS\SYSTEM\WIN32S\COMDLG32.DLL C:\WINDOWS\SYSTEM\WIN32S\COMDLG32.ORG
copy W32SXCD.DLL C:\WINDOWS\SYSTEM\WIN32S\COMDLG32.DLL
copy W32SXU.DLL C:\WINDOWS\SYSTEM
copy W32SX16.DLL C:\WINDOWS\SYSTEM
```

To remove it, copy the `.ORG` files back. Use it only with Win32s 1.30c: the build checks the originals, but an installed W32SX.DLL assumes exactly that W32SCOMB.DLL.

## Status

- It runs:
  - NT 4.0 Calculator, Character Map, Clock, Minesweeper and File Manager;
  - NT 3.51 Program Manager and CMD.EXE with pipes;
  - Windows 95 CD Player and Media Player;
  - the five Windows 95 OpenGL screen savers, with the patched Mesa OpenGL from [opengl-wfw311](https://github.com/jedixo/opengl-wfw311);
  - NT 3.51 NewShell Explorer (browsing; slow).
- Tested in QEMU on WfW 3.11.
- Known gaps are listed at the end of each README.TXT.

## Windows version per program

W32SX answers `GetVersion` and `GetVersionExA` per program from `WINDOWS\COMPAT.INI` (`ports/w32sx/verlie.c`). W32SXU's `GetVersionExW` is built on the latter. So a chosen program can be told, for example, that it runs on Windows XP SP3 (NT 5.1.2600), including the `OSVERSIONINFOEX` fields: service pack, suite and product type.
- **Format:** `[Programs] PROG.EXE=name|major.minor.build|platform|sp|CSD|suite|type|win16|dos`, and `[Defaults] Win32=`.
- **Everything else:** programs not listed get Win32s's own answer, unchanged.
- **The rest of the tool:** [compat-wfw311](https://github.com/jedixo/compat-wfw311)'s `COMPAT.CPL` (Control Panel) writes this file, and its `COMPATHK.EXE` does the same for 16-bit programs.
- **Registry:** W32SXU's registry answers `...\Windows NT\CurrentVersion` and `...\Windows\CurrentVersion` from the same profile.
- **Functions Win32s lacks:** Win32s refuses to load a program that imports one. If `W32SKRNL.DLL` from Win32s 1.30c is in `inputs/w32sx/` too, the build also writes `W32SXK.DLL`. That is W32SKRNL with its import resolver's failure turned into a jump to W32SX, which binds the function to a thunk; a call to it then names the missing function and ends the program. Install it over `WIN32S\W32SKRNL.DLL`; it contains Microsoft's code, so it is never in this repository. `[Defaults] Missing32=0` turns it off.

## OpenGL

W32SX supplies the calls OpenGL needs on Win32s (DIB sections, the pixel-format functions and `SwapBuffers`, `GetCurrentObject`, `WindowFromDC`), but not OpenGL itself. Microsoft's `OPENGL32.DLL` cannot run on Win32s. The OpenGL 1.5 implementation (Mesa 6.3.2, patched for Win32s), `WGLFONT.DLL` and the screen-saver patches are in a separate repository: [jedixo/opengl-wfw311](https://github.com/jedixo/opengl-wfw311).

## License

MIT, see `LICENSE`. This covers the code in this repository, not Win32s.
