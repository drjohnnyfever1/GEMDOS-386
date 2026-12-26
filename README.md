# GEMDOS 386 - test disks

GEMDOS 386 is a port of EmuTOS/GEMDOS to the 32-bit x86 PC, running in
protected mode. This archive has two bootable hard-disk images and scripts
to start them in QEMU.

License: GNU General Public License version 2 (see `LICENSE`).

| File | What it is |
| --- | --- |
| `gemdos386-desktop.img` | Regular kernel: 16-colour 640x480 VGA desktop (EmuDesk), the EmuCON2 command line, and a `<T>` option for an 80x25 text-mode CLI. |
| `gemdos386-cli.img` | Dedicated CLI kernel: boots straight into EmuCON2 on the 80x25 VGA text screen. No GEM desktop. |
| `run-desktop.sh`, `run-cli.sh` | Start the matching image in `qemu-system-i386`. Extra arguments are passed on to QEMU. |
| `LICENSE` | GNU GPL v2 license text. |

## CPU compatibility

Both kernels use only 80386 instructions (zero 486, Pentium or 686
instructions such as CMOV, BSWAP, CMPXCHG, XADD, INVLPG, CPUID, RDTSC or
UD2), and so does the `CTEST.PRG` on the images.

At boot the kernel probes for an x87 FPU. If no FPU is present it sets
CR0.EM, so a program that executes an x87 instruction raises the
"no coprocessor" exception instead of hanging, and the kernel skips its own
FPU save and restore.

Verified on:

- 86Box 6.0: DataExpert 386WB, i386DX 40 MHz without FPU, interpreter mode,
  8 MB RAM, Tseng ET4000AX VGA, IDE ISA hard disk, AT keyboard, Microsoft
  serial mouse on COM1. Both images boot; `CTEST.PRG` runs in ring 3 and
  returns to the prompt.
- Bochs 3.0: Pentium and 486DX4 models, PS/2 mouse.
- QEMU `qemu-system-i386`: PS/2 mouse and Microsoft serial mouse on COM1.

Mouse: a PS/2 mouse is used if the 8042 auxiliary port is present and
responds; otherwise the kernel looks for a Microsoft serial mouse on COM1.
Without a mouse the system still boots and works from the keyboard.

## Requirements

QEMU for x86 (`qemu-system-i386`). On Debian/Ubuntu: `sudo apt install qemu-system-x86`.
To copy files onto the images from Linux, install `mtools` (`sudo apt install mtools`).

## Boot in QEMU

```sh
tar xzf gemdos386-qemu-test.tar.gz
cd gemdos386-qemu-test

# Desktop (EmuDesk)
./run-desktop.sh
# same as:
qemu-system-i386 -m 64 -boot c -hda gemdos386-desktop.img

# Text-mode CLI (EmuCON2)
./run-cli.sh
# same as:
qemu-system-i386 -m 64 -boot c -hda gemdos386-cli.img
```

Keys on the boot welcome screen of the desktop image:

- no key: boots to the 16-colour EmuDesk desktop.
- `<T>`: switches to the 80x25 text screen and starts EmuCON2 as the main shell instead of the desktop.
- `<Esc>`: opens the early EmuCON2 console on the graphics screen before the desktop starts; `exit` continues to EmuDesk.

In EmuDesk, `Ctrl-Z` (File -> Execute EmuCON) starts EmuCON2, and `exit` returns to the desktop.

Optional extra drives (either image):

```sh
qemu-system-i386 -m 64 -boot c -hda gemdos386-desktop.img -hdb other-disk.img
qemu-system-i386 -m 64 -boot c -hda gemdos386-desktop.img -fda floppy.img
```

A second hard disk is another PC disk image with a FAT partition. A floppy
image is a FAT12 1.44 MB or 720 KB image and appears as drive `A:`.

The images are ordinary raw disk images, so they can also be written to a
USB stick or used with another PC emulator. They boot from their own MBR.

## Boot in 86Box

Create a machine and attach the image as the first IDE hard disk. The
configuration used for the 86Box 6.0 verification:

```ini
[Machine]
machine = dataexpert386wb
cpu_family = i386dx
cpu_speed = 40000000
cpu_use_dynarec = 0
mem_size = 8192

[Video]
gfxcard = et4000ax

[Input devices]
keyboard_type = keyboard_at
mouse_type = msserial

[Storage controllers]
hdc_1 = ide_isa

[Hard disks]
hdd_01_fn = gemdos386-desktop.img
hdd_01_ide_channel = 0:0
hdd_01_parameters = 63, 16, 10, 0, ide

[Floppy and CD-ROM drives]
fdd_01_type = none
fdd_02_type = none
```

Use `gemdos386-cli.img` as `hdd_01_fn` for the CLI image. A PS/2 mouse can
be used instead of the serial mouse on machines that have one.

The images are 4,735,488 bytes. If you want the file size to match the
63 sectors x 16 heads x 10 cylinders geometry exactly (5,160,960 bytes),
pad a copy with zeros; the partition table and file system are unchanged:

```sh
cp gemdos386-desktop.img desk.img
truncate -s 5160960 desk.img
```

## What is on C:

Both images:

| File | What it does |
| --- | --- |
| `AUTO\` | Empty folder for programs that should run at boot. |
| `CTEST.PRG` | Kernel/GEMDOS syscall test program, built with only 386 instructions. |

Trying it:

- CLI image: at `C:\>` type `dir`, then `ctest.prg`. It prints `CTEST says hello on the console` and returns to `C:\>`.
- Desktop: double-click the `C` drive icon (or press Alt-C) to open `C:\`, then double-click `CTEST.PRG`; or press `Ctrl-Z` and type `ctest.prg` at the EmuCON2 prompt.

The SDK examples (`HELLO.PRG`, `GEMDEMO.PRG`, `HEXDUMP.PRG`, `LIBCTEST.PRG`,
`PURECTEST.PRG`, and the assembly `ASMHELLO.PRG`) are in the GEMDOS 386
Linux SDK (`gemdos386-linux-sdk.tar.gz`). Build them there and copy them
onto an image as shown below.

## Copy your own programs onto an image

The FAT16 partition mounted as `C:` starts at sector 960, byte offset
`960 * 512 = 491520`. With `mtools`:

```sh
mcopy -i gemdos386-desktop.img@@491520 MYAPP.PRG ::/
mdir  -i gemdos386-desktop.img@@491520 ::/
```

Use `gemdos386-cli.img` for the CLI image. Shut the emulator down before
changing an image. Keep file names within 8.3 (at most 8 characters before
the dot).

To build your own `.PRG` from C or assembly on Linux, use the GEMDOS 386
Linux SDK (`gemdos386-linux-sdk.tar.gz`).

## Boot from DOS with GEM386.EXE

`GEM386.EXE` is a real-mode DOS program that starts GEMDOS 386 from MS-DOS or
FreeDOS on a shared FAT16 partition. Copy `GEM386.EXE` and the kernel files onto
the DOS drive. No repartitioning is needed.

- `GEM386` loads `GEM386.SYS` (desktop) from the current directory.
- `GEM386 GEMCLI.SYS` loads the CLI kernel. Any path is accepted.

The default kernel name is `GEM386.SYS` so it does not overwrite FreeDOS's
`C:\KERNEL.SYS`. Boot DOS without EMM386 or another V86 memory manager;
`GEM386` refuses to run in V86 mode and returns to DOS.


---

Made with the assistance of Grok AI.
