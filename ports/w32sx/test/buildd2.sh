#!/bin/sh
# builds W32SXT.EXE (Open Watcom, no C run-time library)
W=$(cygpath -u "${WATCOM_DIR:-/c/WATCOM}")
export WATCOM=$(cygpath -w $W)
export PATH="$W/binnt64:$W/binnt:$PATH"
export INCLUDE="$WATCOM\h;$WATCOM\h\nt"
cd "$(dirname "$0")"
wcc386 -q -bt=nt -6s -ox -s -zl -zls dibt2.c || exit 1
{
  echo "system nt_win"
  echo "name dibt2.exe"
  echo "file dibt2.obj"
  echo "option quiet, nodefaultlibs, start='_start@0'"
  for l in kernel32 user32 gdi32; do echo "library '$WATCOM\lib386\nt\$l.lib'"; done
} > dibt2.lnk
wlink @dibt2.lnk
