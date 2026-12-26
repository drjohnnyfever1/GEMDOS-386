#!/bin/bash
# Build build/fat_cli.img: boot sector + dedicated CLI text-mode kernel +
# the clean FAT16 partition at LBA 960 (AUTO + CTEST.PRG only), with a
# standard PC MBR partition table.
# usage: mkimg_cli.sh [outfile] [NAME.EXT=hostfile ...]
# The kernel sector count is stored at offset 436, outside the partition
# table (offsets 446..509).
cd "$(dirname "$0")/.."
out=${1:-build/fat_cli.img}
shift || true
python3 build/mkfatimg.py "$out" unused link_cli/kernel.bin "$@"
