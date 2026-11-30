#!/bin/sh
# builds a test program: build.sh name [extra .asm files] (Open Watcom, no C run-time library)
W=$(cygpath -u "${WATCOM_DIR:-/c/WATCOM}")
export WATCOM=$(cygpath -w $W)
export PATH="$W/binnt64:$W/binnt:$PATH"
export INCLUDE="$WATCOM\h;$WATCOM\h\nt"
cd "$(dirname "$0")"
n=$1; shift
wcc386 -q -bt=nt -6s -ox -s -zl -zls $n.c || exit 1
objs="$n.obj"
for a in "$@"; do wasm -q $a.asm || exit 1; objs="$objs,$a.obj"; done
{
  echo "system nt_win"
  echo "name $n.exe"
  echo "file $objs"
  echo "option quiet, nodefaultlibs, start='_start@0'"
  for l in kernel32 user32 gdi32; do echo "library '$WATCOM\lib386\nt\$l.lib'"; done
} > $n.lnk
wlink @$n.lnk
