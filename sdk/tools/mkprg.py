#!/usr/bin/env python3
"""Convert a 32-bit ELF linked at 0 into a GEMDOS 386 .PRG.

The .PRG starts with a 28-byte little-endian header:
  WORD  magic   0x6038 (bytes 38 60)
  LONG  tlen    text + read-only data
  LONG  dlen    initialised data
  LONG  blen    bss
  LONG  slen    symbol table (0)
  LONG  res1    0
  LONG  flags   0
  WORD  abs     0 = relocate
followed by text+data and a GEMDOS relocation table:
  LONG  offset of the first fixup (0 if there are none)
  BYTE  deltas; 1 skips 254 bytes, 0 ends the table
Each fixup is an absolute 32-bit address (ELF R_386_32).
"""
import struct
import sys

R_386_32 = 1
R_386_PC32 = 2


def die(msg):
    sys.exit("mkprg: " + msg)


def convert(elf_path, out_path, verbose=True):
    d = open(elf_path, "rb").read()
    if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
        die("%s is not a 32-bit little-endian ELF" % elf_path)
    e_machine, = struct.unpack_from("<H", d, 18)
    if e_machine != 3:
        die("%s is not an i386 ELF" % elf_path)

    shoff, = struct.unpack_from("<I", d, 32)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 46)
    secs = []
    for i in range(shnum):
        o = shoff + i * shentsize
        name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack_from("<10I", d, o)
        secs.append(dict(name=name, typ=typ, flags=flags, addr=addr, off=off,
                         size=size, link=link, info=info))
    shstr = secs[shstrndx]

    def sname(s):
        p = shstr["off"] + s["name"]
        return d[p:d.index(b"\0", p)].decode()

    for s in secs:
        s["n"] = sname(s)

    SHF_WRITE, SHF_ALLOC, SHT_NOBITS = 1, 2, 8
    alloc = [s for s in secs if (s["flags"] & SHF_ALLOC) and s["size"]]
    if not alloc:
        die("no allocatable sections")
    base = min(s["addr"] for s in alloc)
    if base != 0:
        die("program is linked at 0x%x, expected 0 (use tools/prg.ld)" % base)

    text_secs = [s for s in alloc if not (s["flags"] & SHF_WRITE)]
    data_secs = [s for s in alloc if (s["flags"] & SHF_WRITE) and s["typ"] != SHT_NOBITS]
    bss_secs = [s for s in alloc if s["typ"] == SHT_NOBITS]

    tend = max([s["addr"] + s["size"] for s in text_secs] or [base])
    dstart = min([s["addr"] for s in data_secs] or [tend])
    dend = max([s["addr"] + s["size"] for s in data_secs] or [dstart])
    bend = max([s["addr"] + s["size"] for s in bss_secs] or [dend])
    if dstart < tend:
        die("writable data overlaps text/rodata")
    for s in bss_secs:
        if s["addr"] < dend:
            die("bss overlaps initialised data")

    img = bytearray(dend - base)
    for s in text_secs + data_secs:
        img[s["addr"] - base:s["addr"] - base + s["size"]] = d[s["off"]:s["off"] + s["size"]]

    relocs = []
    for s in secs:
        if s["typ"] not in (4, 9):  # SHT_RELA, SHT_REL
            continue
        tgt = secs[s["info"]]
        if not (tgt["flags"] & SHF_ALLOC):
            continue
        if s["typ"] == 4:
            die("RELA relocations are not supported")
        for k in range(s["size"] // 8):
            off, info = struct.unpack_from("<II", d, s["off"] + k * 8)
            typ = info & 0xff
            if typ == R_386_PC32:
                continue
            if typ != R_386_32:
                die("unsupported relocation type %d in %s" % (typ, tgt["n"]))
            relocs.append(off - base)
    relocs = sorted(set(relocs))
    for r in relocs:
        if r < 0 or r + 4 > len(img):
            die("relocation at 0x%x is outside text+data" % r)

    if relocs:
        rel = struct.pack("<I", relocs[0])
        prev = relocs[0]
        for r in relocs[1:]:
            delta = r - prev
            while delta > 255:
                rel += b"\x01"
                delta -= 254
            if delta == 0:
                die("duplicate relocation")
            rel += bytes([delta])
            prev = r
        rel += b"\x00"
    else:
        rel = struct.pack("<I", 0)

    tlen = dstart - base
    dlen = dend - dstart
    blen = bend - dend
    hdr = struct.pack("<HLLLLLLH", 0x6038, tlen, dlen, blen, 0, 0, 0, 0)
    open(out_path, "wb").write(hdr + bytes(img) + rel)
    if verbose:
        print("%s: text %d data %d bss %d relocs %d size %d"
              % (out_path, tlen, dlen, blen, len(relocs), 28 + len(img) + len(rel)))
    return 0


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: mkprg.py program.elf program.prg")
    convert(sys.argv[1], sys.argv[2])


if __name__ == "__main__":
    main()
