#!/bin/bash
# Dedicated GEMDOS CLI text-mode kernel: BIOS + BDOS + EmuCON2 + port386,
# no AES, no EmuDesk, no VDI.  Output: build/link_cli/k.elf, kernel.bin
cd /workspace/gemdos386
mkdir -p build/link_cli && rm -f build/link_cli/*.o
C="gcc -m32 -march=i386 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -O2 -DPORT386 -DPORT386_TEXT_ONLY=1 -DTARGET_PRG -DUSE_STATIC_INLINES=0 -DCONF_WITH_BLITTER=0 -DWITH_AES=0 -DWITH_CLI=1 -DCONF_WITH_ICDRTC=0 -DCONF_WITH_MEGARTC=0 -DCONF_WITH_NVRAM=0 -DCONF_WITH_SCC=0 -DCONF_WITH_ACSI=0 -DCONF_WITH_IKBD_ACIA=0 -DCONF_WITH_MIDI_ACIA=0 -DCONF_WITH_CARTRIDGE=0 -DCONF_WITH_BLITTER=0 -DCONF_WITH_FDC=0 -DCONF_WITH_FORMAT=1 -Wno-int-conversion -Iport386 -Iinclude -Iaes -Ivdi -Ibios -Ibdos -Idesk"
for f in $(grep '^OK' build/compile_results.txt | awk '{print $2}'); do
  case $f in aes/*|desk/*|vdi/*) continue;; esac
  d=$(dirname $f); b=$(basename $f .c)
  $C -c $f -o build/link_cli/$d_$b.o || echo fail $f
done
for f in port386/*.c port386/*.S; do
  case $f in *stubs386*|*boot.S|*aes386*|*aestrap386*|*ui_start386*|*deskstart386*) continue;; esac
  b=$(basename $f .c); b=$(basename $b .S)
  gcc -m32 -march=i386 -DPORT386 -DPORT386_TEXT_ONLY=1 -DWITH_AES=0 -DWITH_CLI=1 -Iport386 -Iinclude -Ibios -Iaes -Ibdos -ffreestanding -fno-pic -fno-builtin -c $f -o build/link_cli/port_$b.o || echo fail $f
done
gcc -m32 -march=i386 -DPORT386 -DPORT386_TEXT_ONLY=1 -DWITH_AES=0 -Iport386 -Iinclude -Ibios -Iaes -Ibdos -ffreestanding -fno-pic -fno-builtin -c port386/clistubs386.c -o build/link_cli/port_clistubs386.o || echo fail clistubs
ls build/link_cli | wc -l
ld -m elf_i386 -nostdlib -T port386/kernel386.ld build/link_cli/*.o -o build/link_cli/k.elf > build/link_cli/ld.err 2>&1
grep -o 'undefined reference to .*' build/link_cli/ld.err | sed 's/undefined reference to //' | sort -u > build/link_cli/undef.txt
wc -l build/link_cli/undef.txt
tr '\n' ' ' < build/link_cli/undef.txt; echo
grep -i 'multiple\|error' build/link_cli/ld.err | grep -v undefined | head
[ -f build/link_cli/k.elf ] && objcopy -O binary build/link_cli/k.elf build/link_cli/kernel.bin && ls -l build/link_cli/kernel.bin
