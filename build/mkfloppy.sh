#!/bin/bash
# Build the four bootable 1.44 MB FAT12 GEMDOS 386 installer floppies.
#
#   build/floppy.img               desktop kernel, INSTALL.PRG for hardware 387 (FPU=1)
#   build/floppy_cli.img           CLI kernel,     INSTALL.PRG for hardware 387 (FPU=1)
#   build/floppy_softfloat.img     desktop kernel, INSTALL.PRG built with FPU=0
#   build/floppy_cli_softfloat.img CLI kernel,     INSTALL.PRG built with FPU=0
#
# Floppy layout:
#   sector 0            FAT12 boot sector (port386/floppy/floppy_boot.S), BPB reserved=4
#   sectors 1..3        stage-2 loader (port386/floppy/floppy_stage2.S)
#   FAT12 filesystem    A:\KERNEL.SYS, A:\HDDBOOT.BIN, A:\INSTALL.PRG,
#                       A:\CTEST.PRG, A:\AUTO\
# HDDBOOT.BIN is the hard-disk boot sector (build/boot.bin, BIOS INT 13h CHS).
set -e
cd /workspace/gemdos386
B=build/floppy
mkdir -p $B
SDK=sdk
INST=sdk/examples/installer

# boot sector + stage 2
gcc -m32 -march=i386 -c port386/floppy/floppy_boot.S -o $B/floppy_boot.o
ld -m elf_i386 -T port386/boot.ld $B/floppy_boot.o -o $B/floppy_boot.bin
gcc -m32 -march=i386 -c port386/floppy/floppy_stage2.S -o $B/stage2.o
ld -m elf_i386 -T $B/stage2.ld $B/stage2.o -o $B/stage2.bin

# hard disk boot sector (BIOS INT 13h CHS loader)
gcc -m32 -march=i386 -c port386/boot.S -o build/boot.o
ld -m elf_i386 -T port386/boot.ld build/boot.o -o build/boot.bin

# kernels
objcopy -O binary build/link/k.elf build/link/kernel.bin
objcopy -O binary build/link_cli/k.elf build/link_cli/kernel.bin

# installer, both FPU variants
make -C $INST clean >/dev/null
make -C $INST ARCH=i386 FPU=1 >/dev/null
cp $INST/INSTALL.PRG $INST/INSTALL_FPU.PRG
make -C $INST clean >/dev/null
make -C $INST ARCH=i386 FPU=0 >/dev/null
cp $INST/INSTALL.PRG $INST/INSTALL_SF.PRG

RESERVED=4

mk() {  # outfile kernel installer
    local out=$1 ker=$2 inst=$3
    rm -f "$out"
    mformat -C -f 1440 -R $RESERVED -v GEMDOS386 -i "$out" ::
    python3 - "$out" "$B/floppy_boot.bin" "$B/stage2.bin" $RESERVED <<'PY'
import sys
out, bsp, s2p, res = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
img = bytearray(open(out, 'rb').read())
bs = open(bsp, 'rb').read()
s2 = open(s2p, 'rb').read()
assert len(img) == 1474560
assert len(s2) <= (res - 1) * 512, 'stage 2 too big'
img[0:512] = bs
img[14:16] = res.to_bytes(2, 'little')
img[512:512 + len(s2)] = s2
open(out, 'wb').write(img)
PY
    mcopy -o -i "$out" "$ker" ::/KERNEL.SYS
    mcopy -o -i "$out" build/boot.bin ::/HDDBOOT.BIN
    mcopy -o -i "$out" "$inst" ::/INSTALL.PRG
    mcopy -o -i "$out" build/ctest/CTEST.PRG ::/CTEST.PRG
    mmd -i "$out" ::/AUTO
    echo "== $out"
    mdir -i "$out" ::
}

mk build/floppy.img               build/link/kernel.bin     $INST/INSTALL_FPU.PRG
mk build/floppy_cli.img           build/link_cli/kernel.bin $INST/INSTALL_FPU.PRG
mk build/floppy_softfloat.img     build/link/kernel.bin     $INST/INSTALL_SF.PRG
mk build/floppy_cli_softfloat.img build/link_cli/kernel.bin $INST/INSTALL_SF.PRG
