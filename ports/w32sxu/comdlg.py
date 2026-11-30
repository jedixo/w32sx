"""Point the wide-character stubs of Win32s's COMDLG32.DLL at W32SXU.DLL.

usage: python comdlg.py COMDLG32.DLL(original, Win32s 1.30c) W32SX.DLL OUT.DLL

W32SX.DLL is the W32SCOMB.DLL that ports\\w32sx\\build.py made; its Unicode
thunks end in a dispatcher (udisp) that loads W32SXU.DLL and jumps to its
table. COMDLG32.DLL gets a section of thunks of its own, one per COMDLG32
function in ulist.txt (made by build.py here):
    mov eax, bytes << 16 | index / push udisp / ret
W32SCOMB.DLL is always at 0xB0000000, so the address needs no relocation and
the section is position-independent (COMDLG32.DLL itself is relocated).
Only stubs are replaced (checked); the original stays as it was otherwise.
"""
import os, struct, sys
import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
src, comb, out = sys.argv[1:4]

# udisp: the jmp target of any W32SCOMB Unicode thunk (mov eax, n / jmp udisp)
W = pefile.PE(comb)
wimg = W.get_memory_mapped_image()
udisp = None
for e in W.DIRECTORY_ENTRY_EXPORT.symbols:
    if e.name == b'CreateWindowExW':
        b = wimg[e.address:e.address + 10]
        assert b[0] == 0xB8, 'CreateWindowExW is not a W32SXU thunk in ' + comb
        if b[5] == 0xE9: udisp = e.address + 10 + struct.unpack('<i', b[6:10])[0]
        elif b[5] == 0xEB: udisp = e.address + 7 + struct.unpack('<b', b[6:7])[0]
assert udisp, 'no dispatcher found'
udisp += W.OPTIONAL_HEADER.ImageBase

P = pefile.PE(src)
img = P.get_memory_mapped_image()
exp = {e.name.decode(): e for e in P.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
def isstub(e):
    b = img[e.address:e.address + 3]
    return b == bytes([0x6A, 0x78, 0xE8])

funcs = []
for ln in open(os.path.join(HERE, 'ulist.txt')):
    i, n, nb, dll = ln.split()
    if dll != 'COMDLG32': continue
    assert n in exp, 'COMDLG32 does not export ' + n
    assert isstub(exp[n]), n + ' is not a stub in COMDLG32'
    funcs.append((int(i), n, int(nb)))
assert funcs

code = b''
where = {}
for i, n, nb in funcs:
    where[n] = len(code)
    code += b'\xB8' + struct.pack('<I', nb << 16 | i) + b'\x68' + struct.pack('<I', udisp) + b'\xC3'
fa, sa = P.OPTIONAL_HEADER.FileAlignment, P.OPTIONAL_HEADER.SectionAlignment
raw = code + b'\0' * (-len(code) % fa)
last = P.sections[-1]
rva = last.VirtualAddress + max(last.Misc_VirtualSize, last.SizeOfRawData)
rva += -rva % sa
d = bytearray(P.__data__)
off = len(d) + (-len(d) % fa)
d += b'\0' * (off - len(d)) + raw
sh = last.get_file_offset() + 40
assert sh + 40 <= P.OPTIONAL_HEADER.SizeOfHeaders and not any(d[sh:sh + 40]), 'no room for a section header'
d[sh:sh + 40] = struct.pack('<8sIIIIIIHHI', b'.w32sxu', len(code), rva, len(raw), off, 0, 0, 0, 0,
                            0x60000020)  # code, execute, read
fh = P.DOS_HEADER.e_lfanew + 4
struct.pack_into('<H', d, fh + 2, P.FILE_HEADER.NumberOfSections + 1)
oh = fh + 20
struct.pack_into('<I', d, oh + 56, rva + len(code) + (-(rva + len(code)) % sa))   # SizeOfImage
eat = P.DIRECTORY_ENTRY_EXPORT.struct.AddressOfFunctions
base = P.DIRECTORY_ENTRY_EXPORT.struct.Base
for i, n, nb in funcs:
    struct.pack_into('<I', d, P.get_offset_from_rva(eat + 4 * (exp[n].ordinal - base)), rva + where[n])
Q = pefile.PE(data=bytes(d))
struct.pack_into('<I', d, oh + 64, Q.generate_checksum())
open(out, 'wb').write(d)
print('COMDLG32: %d functions to W32SXU (udisp %08X): %s' % (len(funcs), udisp, ' '.join(f[1] for f in funcs)))
