#!/bin/bash
cd /workspace/gemdos386
mkdir -p build/link && rm -f build/link/*.o
C="gcc -m32 -march=i386 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -O2 -DPORT386 -DTARGET_PRG -DUSE_STATIC_INLINES=0 -DCONF_WITH_BLITTER=0 -DWITH_AES=1 -DWITH_CLI=1 -DCONF_WITH_ICDRTC=0 -DCONF_WITH_MEGARTC=0 -DCONF_WITH_NVRAM=0 -DCONF_WITH_SCC=0 -DCONF_WITH_ACSI=0 -DCONF_WITH_IKBD_ACIA=0 -DCONF_WITH_MIDI_ACIA=0 -DCONF_WITH_CARTRIDGE=0 -DCONF_WITH_BLITTER=0 -DCONF_WITH_FDC=0 -DCONF_WITH_FORMAT=1 -Wno-int-conversion -Iport386 -Iinclude -Iaes -Ivdi -Ibios -Ibdos -Idesk"
for f in $(grep '^OK' build/compile_results.txt | awk '{print $2}'); do
  d=$(dirname $f); b=$(basename $f .c)
  $C -c $f -o build/link/$d_$b.o || echo fail $f
done
for f in port386/*.c port386/*.S; do
  case $f in *stubs386*|*boot.S) continue;; esac
  b=$(basename $f .c); b=$(basename $b .S)
  gcc -m32 -march=i386 -DPORT386 -DWITH_AES=1 -Iport386 -Iinclude -Ibios -Iaes -Ibdos -ffreestanding -fno-pic -fno-builtin -c $f -o build/link/port_$b.o || echo fail $f
done
rm -f build/link/icons.o
ls build/link | wc -l
ld -m elf_i386 -nostdlib -T port386/kernel386.ld build/link/*.o -o build/link/k.elf > build/link/ld.err 2>&1
grep -o 'undefined reference to .*' build/link/ld.err | sed 's/undefined reference to //' | sort -u > build/link/undef.txt
wc -l build/link/undef.txt
tr '\n' ' ' < build/link/undef.txt; echo
grep -i 'multiple\|error' build/link/ld.err | grep -v undefined | head

