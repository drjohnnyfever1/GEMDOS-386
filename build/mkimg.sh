#!/bin/bash
# Build the regular kernel disk image build/fat.img:
# boot sector + kernel (LBA 1..959) + clean FAT16 partition at LBA 960
# (AUTO + CTEST.PRG only), with a standard PC MBR partition table.
# usage: mkimg.sh [outfile] [NAME.EXT=hostfile ...]
# The kernel sector count is stored at offset 436, outside the partition
# table (offsets 446..509).
cd "$(dirname "$0")/.."
out=${1:-build/fat.img}
shift || true
objcopy -O binary build/link/k.elf build/link/kernel.bin
python3 build/mkfatimg.py "$out" unused link/kernel.bin "$@"
