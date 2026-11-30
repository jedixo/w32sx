#!/bin/sh
# builds W32SXT.EXE (Open Watcom, no C run-time library)
W=$(cygpath -u "${WATCOM_DIR:-/c/WATCOM}")
export WATCOM=$(cygpath -w $W)
export PATH="$W/binnt64:$W/binnt:$PATH"
export INCLUDE="$WATCOM\h;$WATCOM\h\nt"
cd "$(dirname "$0")"
wcc386 -q -bt=nt -6s -ox -s -zl -zls w32sxt.c || exit 1
{
  echo "system nt_win"
  echo "name w32sxt.exe"
  echo "file w32sxt.obj"
  echo "option quiet, nodefaultlibs, start='_start@0'"
  for l in kernel32 user32 gdi32; do echo "library '$WATCOM\lib386\nt\$l.lib'"; done
} > w32sxt.lnk
wlink @w32sxt.lnk
