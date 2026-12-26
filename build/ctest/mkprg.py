import struct, sys
elf = sys.argv[1]; out = sys.argv[2]
d = open(elf,'rb').read()
shoff, = struct.unpack_from('<I', d, 32)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 46)
secs = []
for i in range(shnum):
    o = shoff + i*shentsize
    name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack_from('<10I', d, o)
    secs.append(dict(name=name, typ=typ, flags=flags, addr=addr, off=off, size=size, link=link, info=info))
shstr = secs[shstrndx]
def sname(s):
    p = shstr['off'] + s['name']; return d[p:d.index(b'\0', p)].decode()
for s in secs: s['n'] = sname(s)
alloc = [s for s in secs if s['flags'] & 2 and s['size']]
base = min(s['addr'] for s in alloc)
text_secs = [s for s in alloc if not (s['flags'] & 1)]
data_secs = [s for s in alloc if (s['flags'] & 1) and s['typ'] != 8]
bss_secs = [s for s in alloc if s['typ'] == 8]
tend = max([s['addr']+s['size'] for s in text_secs] or [base])
dstart = min([s['addr'] for s in data_secs] or [tend])
dend = max([s['addr']+s['size'] for s in data_secs] or [dstart])
bend = max([s['addr']+s['size'] for s in bss_secs] or [dend])
img = bytearray(dend - base)
for s in text_secs + data_secs:
    img[s['addr']-base:s['addr']-base+s['size']] = d[s['off']:s['off']+s['size']]
relocs = []
for s in secs:
    if s['typ'] in (4, 9):
        tgt = secs[s['info']]
        if not (tgt['flags'] & 2): continue
        esz = 12 if s['typ'] == 4 else 8
        for k in range(s['size'] // esz):
            off, info = struct.unpack_from('<II', d, s['off'] + k*esz)
            typ = info & 0xff
            if typ == 2:
                continue
            if typ != 1:
                sys.exit('unsupported reloc type %d in %s' % (typ, tgt['n']))
            relocs.append(off - base)
relocs.sort()
tlen = dstart - base; dlen = dend - dstart; blen = bend - dend
if relocs:
    rel = struct.pack('<I', relocs[0])
    prev = relocs[0]
    for r in relocs[1:]:
        delta = r - prev
        while delta > 255:
            rel += b'\x01'; delta -= 254
        rel += bytes([delta]); prev = r
    rel += b'\x00'
else:
    rel = struct.pack('<I', 0)
hdr = struct.pack('<HLLLLLLH', 0x6038, tlen, dlen, blen, 0, 0, 0, 0)
open(out, 'wb').write(hdr + img + rel)
print('text', tlen, 'data', dlen, 'bss', blen, 'relocs', len(relocs))
