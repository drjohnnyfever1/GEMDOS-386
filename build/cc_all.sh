#!/bin/bash
# compile every EmuTOS C source for 386 and record result
cd /workspace/gemdos386
DEF="${DEF:--DPORT386 -DTARGET_PRG}"
EXTRA="$EXTRA -DUSE_STATIC_INLINES=0 -Wno-int-conversion -Wno-incompatible-pointer-types -DCONF_WITH_BLITTER=0 -DWITH_AES=1 -DWITH_CLI=0 -DCONF_WITH_ICDRTC=0 -DCONF_WITH_MEGARTC=0 -DCONF_WITH_NVRAM=0 -DCONF_WITH_SCC=0 -DCONF_WITH_ACSI=0 -DCONF_WITH_IKBD_ACIA=0 -DCONF_WITH_MIDI_ACIA=0 -DCONF_WITH_CARTRIDGE=0 -DCONF_WITH_BLITTER=0"
out=build/compile_results.txt
: > $out
for f in bios/*.c bdos/*.c util/*.c aes/*.c vdi/*.c desk/*.c cli/*.c; do
  if gcc -m32 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -O2 $DEF -Iport386 -Iinclude -Iaes -Ivdi -Ibios -Ibdos -Idesk $EXTRA -c $f -o build/emu/$(basename $f .c).o 2> build/emu/err.txt; then
    echo "OK    $f" >> $out
  else
    echo "FAIL  $f :: $(grep -m1 'error' build/emu/err.txt | sed 's#.*/##')" >> $out
  fi
done
