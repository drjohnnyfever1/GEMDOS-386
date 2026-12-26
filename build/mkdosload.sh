#!/bin/bash
# Build GEM386.EXE, the 16-bit real-mode DOS loader for GEMDOS 386.
# Pure 80386 code, assembled with GNU as (.code16/.code32), linked at 0,
# then a relocation-free MZ header is prepended.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$ROOT/port386/dosload
O=$ROOT/build/dosload
mkdir -p "$O"
gcc -m32 -march=i386 -c "$S/gem386.S" -o "$O/gem386.o"
ld -m elf_i386 -Ttext=0 --oformat binary "$O/gem386.o" -o "$O/gem386.bin"
python3 - "$O/gem386.bin" "$O/GEM386.EXE" <<'PY'
import sys, struct
code = open(sys.argv[1], 'rb').read()
# stack top is the end of the image (stack_top label = end)
hdr_size = 32
img_len = len(code)
sp = img_len
total = hdr_size + img_len
pages = (total + 511) // 512
last = total % 512
hdr = struct.pack('<2sHHHHHHHHHHHHH', b'MZ', last, pages, 0, hdr_size // 16,
                  0x0100, 0xFFFF, 0, sp, 0, 0, 0, 0x1C, 0)
hdr = hdr.ljust(hdr_size, b'\0')
open(sys.argv[2], 'wb').write(hdr + code)
print('GEM386.EXE: %d bytes (header %d + image %d), SS:SP=0000:%04X CS:IP=0000:0000'
      % (total, hdr_size, img_len, sp))
PY
