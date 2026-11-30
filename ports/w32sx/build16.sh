#!/bin/sh
# build16.sh OUT.DLL: W32SX16.DLL, W32SX's 16-bit helper (w32sx16.c; Open Watcom,
# 16-bit Windows DLL), reached from 32-bit code by Win32s's Universal Thunk
W=$(cygpath -u "${WATCOM_DIR:-/c/WATCOM}")
export WATCOM=$(cygpath -w $W)
export PATH="$W/binnt64:$W/binnt:$PATH"
export INCLUDE="$WATCOM\\h;$WATCOM\\h\\win"
OUT=$(cygpath -w "$1")
cd "$(dirname "$0")"
wcc -q -bt=windows -ms -zW -zu -s -ox -wx -we w32sx16.c || exit 1
cat > w32sx16.lnk <<EOF
system windows_dll
name '$OUT'
file w32sx16.obj
option quiet, modname=W32SX16, description 'W32SX 16-bit helper (MS-DOS and network calls for Win32s programs)'
segment type code preload fixed
EOF
wlink @w32sx16.lnk || exit 1
