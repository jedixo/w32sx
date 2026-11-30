"""Build W32SX.DLL, W32SXU.DLL and W32SXCD.DLL (Win32s's COMDLG32.DLL patched)
into inputs\\extras, in the order they depend on each other.

usage: python buildw32.py [WATCOM dir]

  1. w32sxu\\build.py   W32SXU.DLL and its function list (ulist.txt); it checks
                       its imports against the W32SX.DLL already built
  2. w32sx\\build.py    W32SX.DLL: W32SX's own functions plus a thunk for each
                       W32SCOMB function in ulist.txt
  3. w32sxu\\build.py   again, against that W32SX.DLL; ulist.txt must not change
  4. w32sxu\\comdlg.py  W32SXCD.DLL: COMDLG32.DLL's wide stubs to W32SXU, through
                       the dispatcher in W32SX.DLL (whose address step 2 fixed)
  5. w32sx\\build16.sh  W32SX16.DLL, the 16-bit helper W32SXU and NTTOOLS'
                       FMIFS.DLL reach by Universal Thunk (MS-DOS, WfW network)
Inputs: inputs\\w32sx\\W32SCOMB.DLL and COMDLG32.DLL, the originals of Win32s 1.30c.
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
orig = os.path.join(ROOT, 'inputs', 'w32sx')
out = os.path.join(ROOT, 'inputs', 'extras')
wat = sys.argv[1:2]

def py(d, *a):
    subprocess.run([sys.executable, os.path.join(HERE, d, a[0])] + list(a[1:]) + wat * (a[0] == 'build.py'),
                   cwd=os.path.join(HERE, d), check=True)

W32SX = os.path.join(out, 'W32SX.DLL')
if not os.path.exists(W32SX):     # first build: W32SX without Unicode thunks
    open(os.path.join(HERE, 'w32sxu', 'ulist.txt'), 'w').close()
    py('w32sx', 'build.py', os.path.join(orig, 'W32SCOMB.DLL'), W32SX)
py('w32sxu', 'build.py', W32SX, os.path.join(out, 'W32SXU.DLL'))
ul = open(os.path.join(HERE, 'w32sxu', 'ulist.txt')).read()
py('w32sx', 'build.py', os.path.join(orig, 'W32SCOMB.DLL'), W32SX)
py('w32sxu', 'build.py', W32SX, os.path.join(out, 'W32SXU.DLL'))
assert open(os.path.join(HERE, 'w32sxu', 'ulist.txt')).read() == ul, 'ulist.txt changed: run again'
py('w32sxu', 'comdlg.py', os.path.join(orig, 'COMDLG32.DLL'), W32SX, os.path.join(out, 'W32SXCD.DLL'))
# W32SX16.DLL (16-bit; W32SXU and NTTOOLS' FMIFS.DLL call it by Universal Thunk)
subprocess.run(['sh', os.path.join(HERE, 'w32sx', 'build16.sh'), os.path.join(out, 'W32SX16.DLL')], check=True)
