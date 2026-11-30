"""Build W32SXU.DLL, the Unicode window functions for Win32s.

usage: python build.py W32SX.DLL OUT.DLL [WATCOM dir]

W32SX.DLL is the W32SCOMB.DLL with W32SX (ports\\w32sx); it is only read, to
check that W32SXU imports no function Win32s stubs.

1. compiles w32sxu.c (with user.c, gdi.c, comdlg.c) with Open Watcom C, no C
   run-time library;
2. writes utab.asm: UTab, the table of every U_Name function, in name order;
3. links the DLL (exports UInit);
4. checks its imports and writes ulist.txt (index, name, argument bytes, DLL)
   for ports\\w32sx\\build.py and ports\\w32sxu\\comdlg.py, which point the stubs at
   the table entries.
"""
import os, re, subprocess, sys
import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
comb, out = sys.argv[1], sys.argv[2]
wat = sys.argv[3] if len(sys.argv) > 3 else os.environ.get('WATCOM', r'C:\WATCOM')
env = dict(os.environ, WATCOM=wat, INCLUDE=wat + r'\h;' + wat + r'\h\nt',
           PATH=wat + r'\binnt64;' + wat + r'\binnt;' + os.environ['PATH'])

def run(tool, *a):
    exe = next(os.path.join(wat, b, tool + '.exe') for b in ('binnt64', 'binnt')
               if os.path.exists(os.path.join(wat, b, tool + '.exe')))
    subprocess.run((exe,) + a, cwd=HERE, env=env, check=True)

def isstub(p, rva, b):
    # Win32s stubs: push 78h (ERROR_CALL_NOT_IMPLEMENTED) / call SetLastError ...
    # In W32SCOMB.DLL that is the function at 0xB0001024; other DLLs import it.
    # The registry ones are mov eax,78h / ret n (they return the error).
    if len(b) >= 6 and b[:5] == b'\xb8\x78\x00\x00\x00' and b[5] in (0xC2, 0xC3): return True
    if len(b) < 7 or b[0] != 0x6A or b[1] != 0x78 or b[2] != 0xE8: return False
    t = rva + 7 + int.from_bytes(b[3:7], 'little', signed=True)
    return p.OPTIONAL_HEADER.ImageBase != 0xB0000000 or t == 0x1024

def stubs_of(path):
    p = pefile.PE(path)
    img = p.get_memory_mapped_image()
    st, ex = set(), set()
    for e in p.DIRECTORY_ENTRY_EXPORT.symbols:
        if not e.name: continue
        n = e.name.decode()
        ex.add(n)
        b = img[e.address:e.address + 7]
        if isstub(p, e.address, b): st.add(n)
    return st, ex

W = pefile.PE(comb)
cstubs, cexp = stubs_of(comb)
# the functions W32SX already put in its section are not stubs any more
sect = next(s for s in W.sections if s.Name.rstrip(b'\0') == b'.w32sx')
# (but the Unicode thunks, mov eax,n / jmp, do still stand for stubs)
wimg = W.get_memory_mapped_image()
for e in W.DIRECTORY_ENTRY_EXPORT.symbols:
    if e.name and e.address >= sect.VirtualAddress:
        b = wimg[e.address:e.address + 6]
        if b[0] == 0xB8 and b[5] in (0xE9, 0xEB): cstubs.add(e.name.decode())
        else: cstubs.discard(e.name.decode())
W32S = os.path.join(HERE, '..', '..', 'inputs', 'w32sx')

# orig.h: the addresses of Win32s's own functions that W32SX wraps, for
# thread.c, which must call them without going through the wrappers again
O = pefile.PE(os.path.join(W32S, 'W32SCOMB.DLL'))
oexp = {e.name.decode(): e.address for e in O.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
with open(os.path.join(HERE, 'orig.h'), 'w') as f:
    for n in ('PeekMessageA', 'GetMessageA', 'WaitMessage', 'Sleep', 'PostQuitMessage', 'PostThreadMessageA',
              'ExitThread', 'GetExitCodeThread', 'WaitForSingleObject', 'TlsGetValue'):
        f.write('#define A_%s 0x%08Xu\n' % (n, 0xB0000000 + oexp[n]))
run('wcc386', '-q', '-bt=nt', '-6s', '-ox', '-s', '-zl', '-zls', '-wx', '-we', *os.environ.get('W32SX_DEFS', '').split(), 'w32sxu.c')
obj = open(os.path.join(HERE, 'w32sxu.obj'), 'rb').read()
names = set()
for m in re.finditer(rb'_[UH]_[A-Za-z0-9_]+', obj):
    n = obj[m.start() - 1]
    names.add(obj[m.start():m.start() + n].decode())
# stdcall: _U_Name@bytes; C calling convention (wsprintfW): _U_Name, nothing to pop.
# U_Name implements the Win32 function Name; H_Name is an entry point for W32SX
# itself (a thunk there, no export), listed under its full name H_Name.
funcs = sorted(((n[3:] if n[1] == 'U' else n[1:]).split('@')[0], int(n.split('@')[1]) if '@' in n else 0, n)
               for n in names)

# the DLL each function belongs to
def dll_of(name):
    if name.startswith('H_'): return 'HIDDEN'
    if name in cexp: return 'W32SCOMB'
    return 'COMDLG32'
lines = ['.386', '.model flat', '.data', 'public UTab', 'public ULogTab', 'public UNames']
lines += ['extrn %s:near' % f[2] for f in funcs]
lines.append('UTab label dword')
lines += ['dd %s' % f[2] for f in funcs]
# the logging table (C:\W32SXU.LOG, see UInit): ulogN pushes N and goes to
# ulog_common, which logs the call and jumps to UTab[N]
lines.append('ULogTab label dword')
lines += ['dd ulog%d' % i for i in range(len(funcs))]
lines.append('UNames label dword')
lines += ['dd uname%d' % i for i in range(len(funcs))]
lines += ["uname%d db '%s', 0" % (i, f[0]) for i, f in enumerate(funcs)]
lines += ['.code', 'extrn _ulog_entry@8:near']
for i in range(len(funcs)):
    lines += ['ulog%d:' % i, 'push %d' % i, 'jmp ulog_common']
lines += ['ulog_common:',
          'pushad',                          # 32 bytes, then the index, the return address, the arguments
          'lea eax, [esp+40]',
          'push eax',
          'push dword ptr [esp+36]',
          'call _ulog_entry@8',
          'popad',
          'pop eax',
          'jmp dword ptr [UTab+eax*4]']
open(os.path.join(HERE, 'utab.asm'), 'w').write('\n'.join(lines + ['end', '']))
run('wasm', '-q', 'utab.asm')

lnk = ['system nt_dll', 'name w32sxu.dll', 'file w32sxu.obj', 'file utab.obj',
       'libpath %s\\lib386\\nt' % wat, 'library kernel32, user32, gdi32, comdlg32',
       "option quiet, nodefaultlibs, start='_DllMain@12'", "export UInit='_UInit@4'"]
open(os.path.join(HERE, 'w32sxu.lnk'), 'w').write('\n'.join(lnk) + '\n')
run('wlink', '@w32sxu.lnk')

X = pefile.PE(os.path.join(HERE, 'w32sxu.dll'))
assert X.OPTIONAL_HEADER.DATA_DIRECTORY[5].Size, 'W32SXU.DLL needs relocations'
mine = {f[0] for f in funcs}
bad = []
for d in X.DIRECTORY_ENTRY_IMPORT:
    dll = d.dll.decode().upper().split('.')[0]
    for i in d.imports:
        n = i.name.decode()
        if n in mine: bad.append('%s!%s imports itself' % (dll, n))
        elif dll in ('KERNEL32', 'USER32', 'GDI32', 'ADVAPI32'):
            if n not in cexp: bad.append('%s!%s is not in Win32s' % (dll, n))
            elif n in cstubs: bad.append('%s!%s is a stub in Win32s' % (dll, n))
        else:
            st, ex = stubs_of(os.path.join(W32S, dll + '.DLL'))
            if n not in ex: bad.append('%s!%s is not in Win32s' % (dll, n))
            elif n in st: bad.append('%s!%s is a stub in Win32s' % (dll, n))
if bad: sys.exit('\n'.join(bad))
for f in funcs:
    if dll_of(f[0]) == 'W32SCOMB' and f[0] not in cstubs:
        sys.exit('%s is not a stub in W32SCOMB.DLL' % f[0])

with open(os.path.join(HERE, 'ulist.txt'), 'w') as fo:
    for i, f in enumerate(funcs):
        fo.write('%d %s %d %s\n' % (i, f[0], f[1], dll_of(f[0])))
data = open(os.path.join(HERE, 'w32sxu.dll'), 'rb').read()
open(out, 'wb').write(data)
print('W32SXU: %d functions (%d W32SCOMB, %d COMDLG32, %d for W32SX), %d bytes' %
      (len(funcs), sum(dll_of(f[0]) == 'W32SCOMB' for f in funcs),
       sum(dll_of(f[0]) == 'COMDLG32' for f in funcs), sum(dll_of(f[0]) == 'HIDDEN' for f in funcs), len(data)))
