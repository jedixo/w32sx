"""Build W32SX into Win32s's W32SCOMB.DLL.

usage: python build.py W32SCOMB.DLL(original, Win32s 1.30c) OUT.DLL [WATCOM dir]

1. compiles w32sx.c with Open Watcom (no C run-time library);
2. writes imps.asm: every Win32 function w32sx.c calls becomes the absolute
   address of that export in W32SCOMB.DLL (it has no relocations and always
   loads at 0xB0000000), so no import table is needed;
3. links w32sx.c and rebases the image so that its first section starts at
   the first free page after W32SCOMB.DLL (RVA 0x3D000);
4. appends that image to W32SCOMB.DLL as section .w32sx and points the export
   of every function w32sx.c implements (X_Name -> Name) at it. Each of those
   must be a stub in the original (checked), so nothing that works is replaced;
   the few it wraps (W_Name, for DIB sections) must be real functions and are
   still called at their original addresses.
"""
import os, re, struct, subprocess, sys
import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
src, out = sys.argv[1], sys.argv[2]
wat = sys.argv[3] if len(sys.argv) > 3 else os.environ.get('WATCOM', r'C:\WATCOM')
env = dict(os.environ, WATCOM=wat, INCLUDE=wat + r'\h;' + wat + r'\h\nt',
           PATH=wat + r'\binnt64;' + wat + r'\binnt;' + os.environ['PATH'])
NEW_RVA = 0x3D000      # first page after .rsrc (where the stripped .reloc was)
MAX_IMAGE = int(os.environ.get('W32SX_MAXIMAGE', '0x50000'), 16)
                       # An early build failed at 0x45000 (GPF in KRNL386 at
                       # 0001:003B) and 0x44000 was enforced. Retested
                       # 2026-11-26: 0x45000, 0x46000 and 0x47000 (code and
                       # 12 KB of zero data past the old limit, with and
                       # without the zero tail in the file) all start and pass
                       # TT.EXE, so that limit was not Win32s's. 0x50000 stays
                       # below 0xB0050000 (W32S.386 has constants there) and far
                       # below W32SKRNL.DLL at 0xB00A0000.
SECT = 0x1000

def run(tool, *a):
    exe = next(os.path.join(wat, b, tool + '.exe') for b in ('binnt64', 'binnt')
               if os.path.exists(os.path.join(wat, b, tool + '.exe')))
    subprocess.run((exe,) + a, cwd=HERE, env=env, check=True)

W = pefile.PE(src)
assert W.OPTIONAL_HEADER.ImageBase == 0xB0000000 and W.OPTIONAL_HEADER.DATA_DIRECTORY[5].Size == 0
assert W.FILE_HEADER.NumberOfSections == 5
end = max(s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData) for s in W.sections)
assert end <= NEW_RVA
img = W.get_memory_mapped_image()
exp = {}
stubs = set()
for e in W.DIRECTORY_ENTRY_EXPORT.symbols:
    if not e.name: continue
    n = e.name.decode()
    exp[n] = e
    b = img[e.address:e.address + 7]
    # push 78h (ERROR_CALL_NOT_IMPLEMENTED) / call SetLastError (0xB0001024) /
    # then mov eax,0 or sub eax,eax (or int3): 1239 of the exports
    if b[0] == 0x6A and b[1] == 0x78 and b[2] == 0xE8 and        e.address + 7 + int.from_bytes(b[3:7], 'little', signed=True) == 0x1024:
        stubs.add(n)
    # the registry stubs return the error: mov eax,78h / ret n (36 of them)
    elif b[:5] == b'\xb8\x78\x00\x00\x00' and img[e.address + 5] in (0xC2, 0xC3):
        stubs.add(n)

# 1. compile
run('wcc386', '-q', '-bt=nt', '-6s', '-ox', '-s', '-zl', '-zls', '-wx', '-we', *os.environ.get('W32SX_DEFS', '').split(), 'w32sx.c')
obj = open(os.path.join(HERE, 'w32sx.obj'), 'rb').read()
def omfnames(pat):
    # OMF names are length-prefixed; the byte after a name may be a digit
    r = set()
    for m in re.finditer(pat, obj):
        n = obj[m.start() - 1]
        r.add(obj[m.start():m.start() + n].decode())
    return r
imps = sorted(n[len('__imp__'):] for n in omfnames(rb'__imp__[A-Za-z0-9_]+@\d+'))
mine = sorted(n[1:] for n in omfnames(rb'_[XW]_[A-Za-z0-9]+@\d+'))
for n in imps + mine: assert re.fullmatch(r'[A-Za-z0-9_]+@\d+', n), n

# 1b. Unicode thunks: every W32SCOMB function W32SXU.DLL implements (its
# ulist.txt: index, name, argument bytes, DLL) gets a thunk that loads W32SXU
# and jumps to its table entry (see u_resolve in w32sx.c). eax carries the
# index and, for the case W32SXU cannot be loaded, the bytes to pop.
ulist = os.environ.get('W32SXU_LIST', os.path.join(HERE, '..', 'w32sxu', 'ulist.txt'))
uth = []
hid = {}                        # H_Name: W32SXU entry points w32sx.c calls (no export)
for ln in open(ulist):
    i, n, nb, dll = ln.split()
    if dll == 'HIDDEN': hid['%s@%s' % (n, nb)] = int(i)
    if dll != 'W32SCOMB': continue
    assert n in stubs, n + ' (W32SXU) is not a stub in W32SCOMB'
    assert 'X_%s@%s' % (n, nb) not in mine, n + ' is in both W32SX and W32SXU'
    uth.append((int(i), n, int(nb)))
lines = ['.386', '.model flat', '.code', 'extrn u_st:dword', 'extrn _u_resolve@4:near']
for i, n, nb in uth:
    lines += ['public _X_%s@%d' % (n, nb), '_X_%s@%d:' % (n, nb),
              'mov eax, 0%08Xh' % (nb << 16 | i), 'jmp udisp']
# H_ entry points w32sx.c calls; one not in W32SXU (yet) fails as a stub does
for h in sorted(omfnames(rb'_H_[A-Za-z0-9]+@\d+')):
    nm = h[1:]
    nb = int(nm.split('@')[1])
    i = hid.get(nm, 0xFFFF)
    if i == 0xFFFF: print('W32SX: %s is not in W32SXU' % nm)
    lines += ['public _%s' % nm, '_%s:' % nm, 'mov eax, 0%08Xh' % (nb << 16 | i),
              'jmp udisp' if i != 0xFFFF else 'jmp ufailx']
lines += ['udisp:',
          'mov edx, dword ptr fs:[18h]',    # thread information block
          'mov edx, [edx+20h]',             # process id
          'cmp edx, u_st',                  # u_st.pid
          'jne uslow',
          'mov ecx, u_st+4',                # u_st.tab
          'movzx eax, ax',
          'jmp dword ptr [ecx+eax*4]',
          'uslow:', 'push eax', 'push eax', 'call _u_resolve@4', 'pop edx',
          'test eax, eax', 'jz ufail', 'movzx edx, dx', 'jmp dword ptr [eax+edx*4]',
          'ufailx:', 'mov edx, eax',
          'ufail:', 'shr edx, 16', 'pop ecx', 'add esp, edx', 'push ecx', 'xor eax, eax', 'ret',
          'end', '']
open(os.path.join(HERE, 'uthunks.asm'), 'w').write('\n'.join(lines))
run('wasm', '-q', 'uthunks.asm')
mine += ['X_%s@%d' % (n, nb) for i, n, nb in uth]

# 2. imports at absolute addresses
lines = ['.386', '.model flat', '.data']
for i in imps:
    name = i.split('@')[0]
    assert name in exp, 'W32SCOMB does not export ' + name
    assert name not in stubs, name + ' is a stub in W32SCOMB'
    lines += ['public __imp__%s' % i, '__imp__%s dd 0%08Xh' % (i, 0xB0000000 + exp[name].address)]
open(os.path.join(HERE, 'imps.asm'), 'w').write('\n'.join(lines + ['end', '']))
run('wasm', '-q', 'imps.asm')

# 3. link
# wlink only bases images on 64K boundaries: link at 0x10000000 and apply the
# base relocations here to move the image to where it ends up.
base = 0xB0000000 + NEW_RVA - SECT
lnk = ['system nt_dll', 'name w32sx.dll', 'file w32sx.obj', 'file imps.obj', 'file uthunks.obj',
       'option offset=0x10000000', "option quiet, nodefaultlibs, start='_DllMain@12'"]
for m in mine:
    lnk.append("export '%s'='_%s'" % (m.split('@')[0], m))
# P_Name: code W32SCOMB's own code is patched to call (PATCHES below)
for n in sorted(omfnames(rb'_P_[A-Za-z0-9]+')):
    lnk.append("export '%s'='%s'" % (n[1:], n))
open(os.path.join(HERE, 'w32sx.lnk'), 'w').write('\n'.join(lnk) + '\n')
run('wlink', '@w32sx.lnk')
X = pefile.PE(os.path.join(HERE, 'w32sx.dll'))
assert X.OPTIONAL_HEADER.ImageBase == 0x10000000 and X.OPTIONAL_HEADER.DATA_DIRECTORY[5].Size
X.relocate_image(base)
assert not X.OPTIONAL_HEADER.DATA_DIRECTORY[1].Size, 'w32sx.dll must not import anything'
assert min(s.VirtualAddress for s in X.sections) == SECT
xi = X.get_memory_mapped_image()
top = max(s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData) for s in X.sections
          if s.Name.rstrip(b'\0') not in (b'.reloc', b'.edata'))   # the exports are only read here
assert all(s.VirtualAddress < top or s.Name.rstrip(b'\0') in (b'.reloc', b'.edata') for s in X.sections)
body = xi[SECT:top]
vsize = len(body)
raw = body if os.environ.get('W32SX_NOSTRIP') else body.rstrip(b'\0')
raw += b'\0' * (-len(raw) % 0x200)

# 4. patch W32SCOMB.DLL
d = bytearray(W.__data__)
fa = W.OPTIONAL_HEADER.FileAlignment
off = len(d) + (-len(d) % fa)
d += b'\0' * (off - len(d)) + raw
sh = W.sections[-1].get_file_offset() + 40
assert sh + 40 <= W.OPTIONAL_HEADER.SizeOfHeaders
d[sh:sh + 40] = struct.pack('<8sIIIIIIHHI', b'.w32sx', vsize, NEW_RVA, len(raw), off, 0, 0, 0, 0,
                            0xE0000060)  # code, initialised data, execute/read/write
fh = W.DOS_HEADER.e_lfanew + 4
struct.pack_into('<H', d, fh + 2, 6)
oh = fh + 20
size_image = NEW_RVA + vsize + (-(NEW_RVA + vsize) % 0x1000)
assert size_image <= MAX_IMAGE, 'W32SCOMB.DLL image 0x%X is larger than Win32s accepts' % size_image
struct.pack_into('<I', d, oh + 56, size_image)   # SizeOfImage
eat = W.DIRECTORY_ENTRY_EXPORT.struct.AddressOfFunctions
base_ord = W.DIRECTORY_ENTRY_EXPORT.struct.Base
done = []
for e in X.DIRECTORY_ENTRY_EXPORT.symbols:
    n = e.name.decode()
    if n[:2] not in ('X_', 'W_'): continue
    target = n[2:]
    if n[0] == 'X': assert target in stubs, target + ' is not a stub in W32SCOMB'
    else: assert target in exp and target not in stubs, target + ' is not implemented in W32SCOMB'
    rva = NEW_RVA - SECT + e.address
    struct.pack_into('<I', d, W.get_offset_from_rva(eat + 4 * (exp[target].ordinal - base_ord)), rva)
    done.append(target)
# code patches: (RVA in W32SCOMB, its original bytes, P_ function it calls):
# the bytes become "call P_Name" (padded with nops), checked first.
#   0x25C9A  add esi, ebx / add esi, 4: Win32s's dispatcher to 32-bit window
#            procedures, about to push the message packet; P_WpDisp does the
#            same and puts wParam's high word back (w32sx.c, wps)
PATCHES = [(0x25C9A, bytes.fromhex('03f383c604'), 'P_WpDisp')]
xexp = {e.name.decode(): e.address for e in X.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
for rva, orig, name in PATCHES:
    o = W.get_offset_from_rva(rva)
    assert d[o:o + len(orig)] == orig, 'W32SCOMB at %#x is not the code expected' % rva
    tgt = NEW_RVA - SECT + xexp[name]
    call = bytes([0xE8]) + struct.pack('<i', tgt - (rva + 5))
    d[o:o + len(orig)] = call + bytes([0x90]) * (len(orig) - 5)
    done.append(name)
P = pefile.PE(data=bytes(d))
struct.pack_into('<I', d, oh + 64, P.generate_checksum())
open(out, 'wb').write(d)
# 5. W32SXK.DLL: Win32s's W32SKRNL.DLL (next to the W32SCOMB.DLL given; base 0xB00A0000, no
#    relocations) with the failure of its import resolver (RVA 0x5134: sub eax,eax / pop esi /
#    pop edi / leave / ret 14h) turned into a jump to P_MissingImport (verlie.c), which may
#    bind the missing function to a thunk instead (COMPAT.INI)
krnl = os.path.join(os.path.dirname(src), 'W32SKRNL.DLL')
if os.path.exists(krnl):
    K = pefile.PE(krnl)
    assert K.OPTIONAL_HEADER.ImageBase == 0xB00A0000 and not K.OPTIONAL_HEADER.DATA_DIRECTORY[5].Size
    kd = bytearray(K.__data__)
    o = K.get_offset_from_rva(0x5134)
    assert kd[o:o + 8] == bytes.fromhex('2bc05e5fc9c21400'), 'W32SKRNL.DLL is not Win32s 1.30c\'s'
    tgt = 0xB0000000 + NEW_RVA - SECT + xexp['P_MissingImport']
    kd[o:o + 5] = bytes([0xE9]) + struct.pack('<i', tgt - (0xB00A0000 + 0x5134 + 5))
    struct.pack_into('<I', kd, K.OPTIONAL_HEADER.get_file_offset() + 64, pefile.PE(data=bytes(kd)).generate_checksum())
    open(os.path.join(os.path.dirname(out), 'W32SXK.DLL'), 'wb').write(kd)
    print('W32SXK: W32SKRNL.DLL with missing imports to P_MissingImport (%08X)' % tgt)
print('W32SX: %d functions (%d through W32SXU), %d bytes of code and data; %d imports; image 0x%X of 0x%X' %
      (len(done), len(uth), vsize, len(imps), size_image, MAX_IMAGE))
print(' '.join(sorted(done)))
