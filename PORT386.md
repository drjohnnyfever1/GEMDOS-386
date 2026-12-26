# GEMDOS 386 port (PC, protected mode) - status

This directory is a copy of /workspace/emutos plus the new port. The original /workspace/emutos is unchanged.
Nothing has been packaged into a zip.

Note: the earlier part of the design conversation could not be read from this session.
The port was rebuilt from the code quoted in the later turns (gouser/termuser, proc_go, TSS,
osif argument reassembly, ui_start, set_aestrap, IDE notes, PIC/PIT/PS/2 drivers), the settled
decisions, and the EmuTOS sources. Where earlier delivered code was not available, the
implementation follows those decisions and is marked below.

## Files added (port386/)

| File | Purpose |
|---|---|
| boot.S, boot.ld | 512-byte boot sector. Reads the kernel from the primary IDE master with ATA PIO (no BIOS calls), enables A20 via port 0x92, loads a flat GDT, sets CR0.PE, jumps to 0x10000. Kernel sector count is patched at offset 500. |
| start386.S | 32-bit entry at 0x10000: stack, clear bss, call kernel_main. Exception stubs, page fault entry, IRQ stubs, timer IRQ0 handler. |
| kernel386.c | kernel_main: probes RAM by write/read-back, sets up descriptors, paging, PIC, PIT, PS/2, ATA, then calls biosmain() and halts. |
| desc386.c | GDT with kernel and ring 3 segments and the TSS (esp0 = kernel stack, no I/O bitmap); IDT with exceptions, IRQs at 0x20-0x2F, and DPL3 gates for 0x30-0x33. |
| paging386.c | Identity map built once, page 0 and the kernel supervisor-only, VGA user accessible. |
| fault386.c | Page fault: ring 3 goes to the program's vector 2 handler if installed (fault address and eip pushed on its stack), otherwise ends the program. Other ring 3 exceptions end the program. Kernel faults halt and print. |
| entry386.S | gemdos_int30, Super (0x20), gouser/termuser, bios_int31, xbios_int32. |
| proc386.c | save_for()/save_release() side table of per-process save areas, and proc_go386(). |
| aes386.S | gem_int33 with the copy to the AES process supervisor stack, dsptch, switchto, psetup, gotopgm. |
| ui_start386.S | AES startup ui_start for the 386. |
| aestrap386.c | set_aestrap, unset_aestrap, retake_trap386. |
| dispatch386.c | BIOS/XBIOS dispatch with packed-word argument reassembly. |
| drivers386.c | PIC, PIT 200 Hz, PS/2 keyboard and mouse, ATA PIO read/write/identify, VGA text output. |
| bind386.c | User-side trap1/trap13/trap14 bindings that repack 32-bit cdecl arguments into the packed 16-bit buffer, and trap2_gem for int 0x33. |
| string386.c | Freestanding memset/memcpy/memmove. |
| stubs386.c | Weak placeholders for EmuTOS symbols, only for the standalone link. |
| port386.h, kernel386.ld, Makefile | Shared definitions, linker script, build rules. |

## EmuTOS files changed (copies only, guarded by #ifdef PORT386)

- bdos/bdosmain.c: arg_w/arg_l helpers; osif() dispatch rebuilt by real argument types; Cconout low byte at offset 0; huge-read and one-character checks use arg_l(pw, 2). Console functions with arguments (0x02, 0x04, 0x05, 0x06, 0x09, 0x0A) were added to the delivered switch, because they reach it when not redirected.
- bdos/kpgmld.c: accepts magic 0x6038; relocation fixups use memcpy; odd relocation addresses allowed. On a little-endian 386 the header fields are read natively.
- bdos/proc.c: proc_go is redirected to proc_go386.
- bios/ide.c was NOT changed. It contains 68000 assembly in its transfer macros, and port386/drivers386.c provides a separate ATA PIO driver instead.

## Build and results

make is not preinstalled; it was installed with apt, as was qemu-system-x86.

    cd /workspace/gemdos386/port386 && make        # builds ../build/disk.img
    cd /workspace/gemdos386/port386 && make check  # compiles each file with gcc -m32 -ffreestanding -c

Compile: every port386 C and assembly file compiles, including bind386.c and boot.S.
bdos/kpgmld.c compiles. bdos/bdosmain.c and bdos/proc.c fail only because include/biosbind.h
contains 68000 inline assembly (register names d0, a0, ...). With biosbind.h replaced by a
shim of C prototypes (build/m68kshim/biosbind.h, syntax check only), both pass -fsyntax-only.
The BIOS bindings therefore still need 386 versions (bind386.c is a start).

Link: the standalone kernel links (port files plus stubs386.c) and build/disk.img is produced:
boot sector plus 15 kernel sectors.

Boot test in qemu-system-i386 (qemu-system-i386 -drive file=build/disk.img,format=raw,if=ide):
- First run found a boot loader bug: rep insw already advances di by 512, and the loader added
  512 again, so every other sector was skipped. Fixed; afterwards all 7332 kernel bytes in
  memory matched kernel.bin.
- After the fix the kernel reached kernel_main, printed on the VGA text screen:
  "GEMDOS 386: protected mode entry", "memory top 0x04000000", "biosmain stub: EmuTOS startup not ported yet",
  and halted in the idle loop. GDT, IDT, TSS (selector 0x28) and paging (CR0 = 0x80000011) were set.
  Page 0 and the kernel pages are supervisor-only; VGA at 0xA0000 is user accessible.
- Not tested: system calls, ring 3 programs, Super, faults, keyboard, mouse, disk reads from the kernel.

## int size

Host gcc -m32 has a 32-bit int, Atari gcc has a 16-bit int. EmuTOS mostly uses WORD/LONG, but
plain int parameters and locals exist (for example in fs.h prototypes). Any code that assumes
sizeof(int) == 2, or lays out structures with int, will differ. A 386 compiler with 16-bit int
(or auditing every int) is needed before the EmuTOS C code can be trusted.

## Remaining gaps

- EmuTOS startup (biosmain), GEMDOS file system, memory manager and the rest of the C sources
  are not yet compiled for the 386; the image uses stubs.
- 68000 assembly remains in biosbind.h, rwa.S, vectors.S, the AES assembly files and others.
  The 386 replacements exist only for the entry paths listed above.
- (Stale, corrected later: the 68000-style bus error frame is built; see "Page fault delivery
  to a ring 3 handler" below and the recheck at the end.)
- BIOS/XBIOS signature tables cover the common functions only; others are called with no arguments.
- The GEM 0x33 convention (eax = opcode, edx = parameter block) is a choice made here.
- The save area table holds 64 processes.
- Screen driver for VGA mode 12h, floppy, RTC clock, serial: not implemented.
- IDE: the EmuTOS ide.c access macros are not yet switched to ports.

## Update: fault after blkdev_boot(), and progress into the AES and desktop

### Cause of "kernel page fault cr2/eip/err 0xFFFFFFFF 0x00193364"

A qemu execution trace showed the path: biosmain -> Dsetdrv -> trap1 -> int 0x30 -> osif -> setjmp,
and the next executed block after setjmp was 0x19335c, inside the boot stack.
setjmp() was written in C with inline assembly that assumed the jmp_buf pointer
was still in the register gcc chose and that (%esp) was the return address.
Neither was true: gcc kept the jmp_buf pointer in eax, the asm loaded esp+4 into eax,
and `movl %eax, 16(%1)` therefore wrote to the stack. With gcc's frame, that slot was
setjmp's own return address, so setjmp returned into the stack, which was then
executed until it read 0xFFFFFFFF.
Fix: setjmp/longjmp are now in port386/setjmp386.S (plain assembly).

blkdev_boot() was not the cause: the trace shows it read the floppy boot sector and
returned without executing it. It could still execute it if the sector checksum is
valid, so under PORT386 blkdev_hdv_boot() in bios/blkdev.c now never calls the boot
sector (PC boot sectors are x86 real-mode code).

Also fixed: do_int() in bind386.c kept the saved esp in eax across the interrupt,
and the system call result overwrites eax. It was harmless only because leave
restored esp afterwards. do_int() is now assembly in port386/doint386.S and keeps
the caller's esp in ebp.

### Later faults found and fixed

- The built-in AES (ui_start) is linked into the kernel, whose pages are
  supervisor-only, so starting it in ring 3 faulted on the first instruction fetch
  (cr2 = ui_start). proc_go386() now starts programs whose text is inside the kernel
  in ring 0 and loaded programs in ring 3.
- The AES startup stack gemusp was 256 bytes, as on the 68000. 386 C code needs more,
  and the stack ran down into the BIOS character vectors: bconout_vec[2] became a
  pointer to pmd, and Bconout caused a general protection fault. gemusp is now 16 KiB.
- getrez() read the Atari shifter register 0xffff8260 (page fault). Under PORT386 it
  returns sshiftmod.
- The VDI dispatcher GSX_ENTRY was a stub, so v_opnvwk never filled gl_ws and
  gsx_start() divided by zero. gsx_entry_386() in port386/rest386.c now implements
  the dispatcher (copies the parameter block, copies ptsin to a local array, calls
  screen()).
- setcolor() read/wrote the ST palette at 0xffff8240 (page fault). Under PORT386 it
  uses a 16-entry software palette.
- vsync() waits for frclock to change, and nothing incremented frclock. The 200 Hz
  timer interrupt now increments frclock, and vsync() enables interrupts first.
- deskstart (desk/deskstart.S) was a stub. port386/deskstart386.S implements it.
- lowlevel386.c defined `UBYTE cache_exists`, but cache_exists is a function.
  deskmain called the variable in bss and faulted. It is now a function returning 0.

### Boot evidence (qemu-system-i386, timeout, killed afterwards)

VGA text screen:
```
GEMDOS 386: protected mode entry
memory top 0x04000000
after clock_init
after bios_init()
after blkdev_boot()
Dsetdrv enter
Dsetdrv done
after Dsetdrv(bootdev)
after init_default_environment()
after autoexec()
Dsetdrv enter
Dsetdrv done
Dsetdrv enter
Dsetdrv done
```
No fault or halt message. The CPU is halted with interrupts enabled at
stop_until_interrupt (EIP in that routine), which is the AES dispatcher waiting
for events. The execution trace shows ui_start, gem_main, set_aestrap, the AES
starting the desktop (deskstart, deskmain, appl_init), and the AES event loop
(ev_multi, mwait, dsptch) polling the keyboard through the VDI.
The desktop draws into the 640x400 monochrome shadow buffer (vga_shadow),
not to the VGA text screen. A dump of that buffer shows a menu bar with text at
the top and a bordered desktop area below. The buffer is not displayed on VGA.

### Build

`bash build/link_all.sh` rebuilds build/link/k.elf with no undefined symbols.
All port386 files compile, including the new setjmp386.S, doint386.S and
deskstart386.S.

### Remaining gaps

- The screen is still VGA text mode for kernel messages; the VDI output goes to a
  shadow buffer that is not copied to VGA graphics memory. VGA mode 12h is not done.
- Keyboard and mouse input have not been tested; the idle loop waits for events.
- Ring 3 programs: no program loaded from disk has been run in ring 3 yet. The
  built-in AES and desktop run in ring 0 because they are linked into the kernel.
- The disk image has no FAT file system with files; GEMDOS could not open files.
- 32-bit int vs 16-bit int differences are still not audited.
- (Stale, corrected later: the bus error frame is built; see the recheck at the end.)
- Floppy, RTC, serial: not implemented.

## Update: keyboard, interrupt freeze after menu click, ring 3 evidence, cleanup

### Keyboard

The keyboard path works. IRQ1 fires, irq1_keyboard() passes set-1 scancodes to
kbd_int(), and the records are stored in ikbdiorec in the 68000 numeric layout
(bits 24-31 shift state, 16-23 scancode, 0-15 ASCII), which the PORT386 change in
bios/ikbd.c builds explicitly for little endian. Observed records:

- 'a': 0x001e0061
- Ctrl-A: 0x041e0001
- Alt-F: 0x08210000
- Return: 0x001c000d
- F1: 0x003b0000
- Esc: 0x0001001b

The AES consumes them (iorec head catches up with tail). Alt-F opens a dialog on
the desktop, so keys reach the AES and the desktop. Ctrl-A, Esc and F1 do not
change the desktop picture when no icons are selected, which is why earlier
screenshots looked unchanged. No 68000/386 flag bug was found in the keyboard path.

Remaining display issue: the dialog opened by Alt-F shows no message text, and its
Cancel label only appeared after a later redraw. Esc and Return did not close it.

### Interrupt freeze after opening the File menu

The earlier observation was real, not a paused VM: with the File menu opened by a
mouse press that stays down, frclock stopped, EFL had IF clear, and the PIC had
IRQ0 and IRQ12 pending. The desktop polls the keyboard through VDI inside that
loop, so it keeps running, but it never reaches stop_until_interrupt(), which is
the only place that would re-enable interrupts. Button release and key presses
cannot be delivered while IF is clear.

Cause: psetup() prepares a new AES process stack but never initialises the saved
flags (UDA u_regs[4], offset 0x10). The memory is zero. The first switchto() of
that process restores the flags with popfl, and 0 clears IF. A trace of dsptch()
and switchto() showed the File menu click restoring eflags 0x00000002 into the
screen manager process. If that process then busy-polls, interrupts stay off.

Fix: psetup() in port386/aes386.S now stores 0x00000202 in the saved flags of the
new process. After the fix, holding the button on File leaves IF set and frclock
increasing, and releasing the button is seen (button state returns to 0).

### Ring 3 evidence

gemdos_int30 records calls whose saved CS has CPL 3: r3_calls, r3_last_cs and
r3_last_eip. After boot, r3_starts = 1 (one program started with user CS 0x1B),
r3_calls = 5, r3_last_cs = 0x1B (CPL 3), r3_last_eip = 0x001c89b8, which is above
the kernel end 0x001b8000. TEST.PRG returned exit code 42 and RESULT.TXT (27 bytes,
"hello from ring 3 program") is on the disk image. The built-in AES/desktop starts
in ring 0 because it is linked into the supervisor-only kernel.

### Cleanup

Removed the debug variables and writes dbg_fault, dbg_go, dbg_exec, dbg_auto and
dbg_addpart from port386/fault386.c, port386/proc386.c, port386/vgamode12.c,
bdos/kpgmld.c, bdos/proc.c, bdos/fsdir.c, bios/bios.c, bios/disk.c and
bios/blkdev.c. The ring 3 counters r3_calls, r3_last_cs, r3_last_eip and r3_starts
are kept; they only record values. After cleanup the system boots to the desktop
and TEST.PRG writes RESULT.TXT.

### Status of other gaps

- Ring 0 GEM calls on int 0x33 work: the desktop and its menus are drawn through them.
- ide.c: under PORT386 the IDE register macros use PC I/O ports 0x1F0/0x3F6 and
  0x170/0x376, and the boot reads the disk.
- Page fault from ring 3: calls the program's vector 2 handler if installed, passing
  the fault address, and retries if it returns nonzero; otherwise ends the program.
  (Stale: the frame was added later; see "Page fault delivery to a ring 3 handler".) Earlier text said it does not build a 68000 bus error stack frame, so a handler that returns
  with rte will not resume correctly.
- BIOS/XBIOS dispatch rebuilds arguments from signature strings; unusual functions
  may still have no signature.
- Floppy, CMOS RTC and serial are not implemented; the IKBD clock and MFP serial
  paths are disabled under PORT386.
- Dialog text missing (see Keyboard).
- 32-bit int versus 16-bit int differences are still not fully audited.

## Update: dialogs, icons, page fault frame, CMOS clock

### Dialogs, desktop background, icons

Cause: the VDI keeps bitmaps and the monochrome shadow buffer in 68000 byte
order (leftmost pixel in bit 7 of the first byte, a word's high byte first).
The C code read and wrote those words through UWORD pointers, which on the
little-endian 386 swaps the bytes. Also, normal_blit() was a stub, so text was
never drawn.

Fixes:
- vdi/vdi_textblit.c: C version of normal_blit() that addresses pixels in 68000
  byte order (replace, transparent, XOR, inverse transparent, logic ops,
  thicken, skew, light).
- vdi/vdi_raster.c: GetMemW/SetMemW read and write bitmap words big-endian;
  the 68000 assembler blit is not used.
- port386/beword.h: be_getw/be_setw/be_or/be_and/be_xor; used in vdi_line.c,
  vdi_fill.c and vdi_mouse.c.
- aes/gemobjop.c: G_BOXCHAR character and TEDINFO thickness are taken from the
  correct byte of the little-endian LONG.
- desk/deskapp.c and aes/geminit.c: icon bitmaps, alert images and mouse forms
  are WORD arrays stored little-endian by gcc; their bytes are swapped once so
  the blit sees 68000 order.

Result (qemu screenshots in build/screens/):
- port386_alt_f_dialog.png: Alt-F opens the alert "Drive F: does not exist."
  with the alert icon and a labelled Cancel button. Return closes it and the
  desktop is restored exactly (pixel compare). Esc does not close a GEM alert
  with one button; form_do has no Esc handling, so this is normal.
- port386_desktop_after.png: DISK C, TRASH and PRINTER icons are drawn with
  their pictures and labels.
- port386_alt_c_window.png: the DISK C window shows the AUTO folder and
  RESULT.TXT with folder and document icons, and the window gadgets.
- The desktop background is a regular black/white checkerboard (50% dither),
  the normal GEM desktop pattern; it only looks noisy when scaled down.
- Remaining: the DISK C window title bar shows a dither pattern, and the title
  text was not clearly visible in the crop checked.

### Page fault delivery to a ring 3 handler

port386/fault386.c deliver_buserr(): when a ring 3 program faults and vector 2
(address 0x08, set with Setexc) holds a handler other than default_buserr, the
kernel builds this frame on the user stack and returns to the handler:

    +0   LONG  return address of a trampoline written on the user stack
    +4   WORD  status (0x11 for a read fault, 0x01 for a write fault)
    +6   LONG  access address (CR2)
    +10  WORD  instruction register (0)
    +12  WORD  status register (low 16 bits of EFLAGS)
    +14  LONG  program counter (faulting EIP; the handler may change it)
    +18  LONG  original user ESP
    +22  trampoline: mov 0xa(%esp),%eax; mov 0xe(%esp),%esp; jmp *%eax

The frame from +4 follows the 68000 bus error layout. A 386 handler returns
with RET, which enters the trampoline; it resumes at the saved PC with the
original ESP. If no handler is installed, or the user stack is not usable, the
program ends with xterm(-1).

Test: build/prg/fault.S (FAULT.PRG, run from AUTO as TEST.PRG). It installs a
handler with Setexc(2), reads address 0 (supervisor-only page), and the handler
checks the frame, sets the saved PC to the instruction after the fault and
returns with ret. Markers written by the program to 0x200000:
before fault 0x11111111, in handler 0x33333333, after fault 0x22222222, before
Fcreate 0x44444444. Handler saw access address 0x00000000 and status 0x0011,
and the saved PC matched the faulting instruction. FAULT.TXT was written:
"00000001          00000001" (handled = 1, saved PC matched = 1; the address
field was overwritten by a spacing bug in the test program, the marker shows
it was 0). The desktop appears afterwards.

### CMOS RTC

bios/clock.c under PORT386: gettime() reads the PC CMOS clock through ports
0x70/0x71 (waits for the update flag, handles BCD or binary and 12/24 hour
modes) and returns the GEMDOS packed date/time. settime() writes it and selects
24 hour mode. Test build/prg/clock.S calls XBIOS Gettime (0x17) and writes
CLOCK.TXT: 0x5D989120 = 2026-12-24 18:09:00, matching the host clock.

### int size audit

WORD is short (16 bit) and LONG is 32 bit in include/portab.h, so the EmuTOS
types keep their sizes. No structure in the kernel headers used by GEMDOS, AES
or VDI has plain int fields. The real width problems found so far were byte
order problems in bitmap words and in packed LONGs (see above), not int size.
A full audit of every plain int local is not finished.

### Remaining

- Floppy driver (PC FDC) and serial (COM ports) are not implemented.
- BIOS/XBIOS functions without signature entries are called with no arguments.
- XBIOS functions that touch Atari hardware return defaults or do nothing.
- Window title text in desktop windows should be checked.

## Update: window title, BIOS/XBIOS signatures, serial, floppy, hardware XBIOS

### DISK C window title bar

The title bar dither is the normal GEM active-window pattern, but the title
and info text were missing. Cause: desk/gembind.c wind_set() is variadic and
reads each argument with va_arg(ap, int). In Atari gcc int is 16 bits, so a
pointer argument is read as two words. On the 386 int is 32 bits, so the whole
pointer went into int_in[2] truncated to 16 bits and int_in[3] got the next
argument (0). The AES reads the pointer with *(char **)pinwds, so the window
name and info pointers were wrong. The same applied to WF_NEWDESK.

Fix (PORT386): for WF_NAME, WF_INFO and WF_NEWDESK the pointer is read as 32
bits and stored as low word in int_in[2] and high word in int_in[3]; for
WF_NEWDESK the root object goes to int_in[4]. Other fields keep one word per
argument.

Screenshot build/screens/port386_window_title_fixed.png: the title bar shows
" C:\*.* " and the info line shows "27 bytes used in 2 items."

### BIOS/XBIOS signatures

BIOS functions 0-11 already had signatures. Added XBIOS signatures:
0x01 Ssbrk "w", 0x29 Floprate "ww", 0x2a DMAread "lwlw", 0x2b DMAwrite "lwlw",
0x2c Bconmap "w", 0x2e NVMaccess "wwwl".
call_sig() in port386/dispatch386.c only handled 6 arguments; Flopfmt (0x0a)
has 9 ("llwwwwwlw"). It now handles up to 10. The binding buffers in
bind386.c grew from 32 to 64 bytes.

Verified from a ring 3 program (SER.PRG, result SER.TXT):
Tickcal 0x14, Drvmap 4, Kbshift 0, Getrez 2, Physbase 0x001AF200,
Rsconf(-2) = 1 (9600 baud, signature "wwwwww"), Bconmap(-1) = 6,
Bconmap(7) returns 6 and Bconmap(-1) then returns 7, Iorec(0) = 0x0019EC70.

### XBIOS functions touching Atari hardware

- Physbase() read the video base registers at 0xffff8201 and caused a kernel
  page fault. It now returns v_bas_ad. setphys() is a no-op (the VGA output is
  refreshed from v_bas_ad).
- Giaccess, Ongibit, Offgibit: software YM2149 register file. The PC speaker
  (PIT channel 2 and port 0x61) plays channel A tone when enabled. Not tested
  audibly.
- Dosound: accepted, returns 0 (no sound daemon).
- Mfpint, Jdisint, Jenabint, Xbtimer: no MFP; interrupt mask changes are ignored.
- Midiws: bcostat3() returned "not ready" forever with no MIDI ACIA, so Midiws
  hung. It now reports ready and discards the data.
- Ikbdws: already a no-op with IKBD ACIA disabled. Kbrate only stores values.
- Setcolor keeps a software palette; Setpalette stores colorptr, which is not
  applied to the VGA DAC (monochrome output).

### Serial (COM ports)

port386/serial386.c drives 16550 UARTs at 0x3F8 (COM1) and 0x2F8 (COM2)
directly. BIOS device 1 uses these instead of the MFP USART: Bconstat,
Bconin, Bcostat, Bconout, Rsconf (baud codes, word length, stop bits, parity),
Iorec(0). Received bytes are polled into the input IOREC by the BIOS calls
and by the 200 Hz timer. Bconmap(6)/Bconmap(7) select COM1/COM2.

Test in qemu with -serial tcp:...: the program sent
"hello from GEMDOS 386 serial", the host sent "ABC", and the program read
0x41 0x42 0x43 with Bconin(1) and echoed them back. An initial IOREC off-by-one
(byte stored at tail instead of tail+1) dropped the first byte; fixed.

### Floppy (PC FDC)

port386/floppy386.c drives the controller at 0x3F2-0x3F7 with DMA channel 2
and a bounce buffer, polling instead of IRQ6. bios/floppy.c uses it for drive
detection, flopio (Floprd/Flopwr/Flopver and Rwabs) and media change.
Geometry comes from the floppy boot sector BPB.

Bugs fixed during testing: waiting for the controller to become idle after a
read/write never finished because the result phase keeps it busy; the disk
change line is read from DIR after selecting that drive (the DOR is write-only).

Test: qemu with a 1.44 MB FAT12 floppy containing HELLO.TXT.
- Drvmap = 7 (A, B, C). DISK A and DISK B icons appear on the desktop
  (build/screens/port386_floppy_desktop.png). B is detected although qemu has
  no drive B disk.
- Getbpb(0) returned a BPB pointer. XBIOS Floprd returned 0. Mediach returned
  2 (changed) first and 0 later. Rwabs on A returned E_CHNG (-14) before
  Getbpb, as TOS does, and 0 afterwards.
- Fsfirst("A:\*.*") found HELLO.TXT.
- Not working: Fopen("A:\HELLO.TXT"), Fopen("A:HELLO.TXT") and Fopen of
  "HELLO.TXT" after Dsetdrv(0) all return EFILNF (-33), while the same open of
  C:\AUTO\TEST.PRG succeeds. Cause not found yet.
- Floppy writes and formatting were not tested.

### int size audit

The wind_set bug above was a real 16-bit vs 32-bit int problem (variadic
arguments). It is the only va_arg use in the AES bindings. No kernel structure
in GEMDOS, AES or VDI has plain int fields except BLKDEV.unit, which is only
used in memory. The audit is still not exhaustive for every cast.

### Remaining

- Fopen on drive A fails with EFILNF although Fsfirst lists the file.
- Drive B is reported present without a disk.
- Floppy write, Flopfmt and Flopver not tested.
- PC speaker output not verified; Setpalette not applied to the VGA DAC.

## Update: floppy open, drive B detection, floppy writes, format/verify, palette, speaker

### Fopen on drive A returned EFILNF (-33)

The cause was the test floppy image, not the kernel. /workspace/g386run/mkflop.py
wrote the root directory entry with struct.pack("8s3s...", b"HELLO", b"TXT").
The "8s" format pads with NUL bytes, so the name on disk was "HELLO\0\0\0TXT"
instead of the space-padded "HELLO   TXT". Fsfirst copies the 11 name bytes and
stops displaying at the first NUL, so it listed HELLO.TXT. Fopen builds a
space-padded name and compares all 11 bytes, so it did not match.

Evidence: with the original image, Fopen("A:\HELLO.TXT") returns FFFFFFDF (-33).
After changing bytes 5-7 of the entry to spaces (floppy_sp image), the same
open returns handle 6 and reads the file. No kernel change was needed.

Ring 3 test FLOPW.PRG (build/prg/flopw.S), result C:\FLOPW.TXT, space-padded floppy:
- Fopen A:\HELLO.TXT = 6, Fread 31 bytes "floppy file contents on drive A", Fclose 0.
- Fcreate A:\NEW.TXT = 6, Fwrite 600 bytes = 0x258, Fclose 0.
- Fopen A:\NEW.TXT mode 2 = 6, Fread 600, content matches the written pattern (1).
- Fseek to 10 = 10, Fwrite "ZZZZZ" = 5, Fclose 0.
- Fsfirst/Fsnext list HELLO.TXT and NEW.TXT.
- The floppy image afterwards contains NEW.TXT, 600 bytes, with ZZZZZ at offset 10.

### Drive B

Drive detection recalibrated each drive, and in qemu that succeeds even when no
drive B is installed. Detection now reads CMOS register 0x10 (high nibble drive A,
low nibble drive B, 0 = no drive) and skips a drive whose type is 0.
Drvmap changed from 7 (A, B, C) to 5 (A, C). Screenshot
build/screens/port386_floppy_driveB_fixed.png shows DISK A and DISK C only.

### Floppy writes, Flopver, Flopfmt

- XBIOS Flopwr of 2 sectors at track 40 side 0 returned 0; Floprd read them back
  (first and last byte 0x5A). BIOS Rwabs write of logical sector 1500 on A returned
  0 and the read back byte was 0x5A. The image shows 0x5A in those sectors.
- Flopver was a stub returning EUNDEV because CONF_WITH_FDC is 0. It now reads each
  sector through the PC driver (pc_flopver). Track 0, 18 sectors: result 0, bad list
  empty (first word 0). Sector 25: listed as bad (0x19) followed by 0.
- Flopfmt now uses the PC format track command 0x4D with a CHRN table sent by DMA
  (pc_flopfmt), then verifies. Result 0, bad list empty. A bad magic returns
  EBADSF (-16). qemu's format command is a stub ("TODO: implement format" in
  hw/block/fdc.c): it reports success but does not write the fill byte or change
  sector IDs, so the formatted data could not be checked in qemu.

BIOS Rwabs on A still returns E_CHNG (-14) on the first two calls in this test,
before and after Getbpb; the GEMDOS calls that follow succeed.

### Palette and speaker

Setpalette and Setcolor now program the VGA DAC (ports 0x3C8/0x3C9). Pixel value i
is mapped through the mode 12h attribute controller table to its DAC entry, and
ST 3-bit components are scaled by 9 to 6 bits. A ring 3 program set colour 0 to
red (0x0700) and colour 15 to green (0x070). Screenshot
build/screens/port386_setpalette_red_green.png: the black border became red and the
white area became green. About 2 seconds later colour 0 reads back 0x0777 (white)
while colour 15 stays green; something after the program, apparently the desktop
starting, sets colour 0 again.

Speaker: qemu with -audiodev wav and -machine pcspk-audiodev recorded the output
(build/screens/port386_speaker.wav). With YM channel A period 0x40, tone enabled
and volume 15, port 0x61 reads 0x13/0x33 (speaker bits set) and the recording has
a tone of about 1956 Hz; the YM formula 2000000/(16*64) gives 1953 Hz.

### int size audit

The only variadic functions in the AES/desktop bindings are wind_set()
(desk/gembind.c, already fixed for pointer fields WF_NAME, WF_INFO, WF_NEWDESK)
and fun_alert_merge() (desk/deskfun.c), which reads va_arg(ap, void *) and is not
affected by int width. The GEMDOS dispatcher handles every implemented function
with arguments explicitly for 32-bit slots; 0x14/0x15 are not compiled in.
No new 16-bit vs 32-bit problem was found in this pass.

### Remaining

- qemu cannot verify the data written by Flopfmt.
- Rwabs on A reports E_CHNG on the first calls of the test program.
- Colour 0 is reset to white after a program changes the palette.

## Update: Rwabs E_CHNG, palette reset, parallel printer

### BIOS Rwabs on A: returning E_CHNG (-14)

This is expected TOS media-change behaviour, not a bug. Nothing was changed.

The change is a hardware latch: the floppy controller sets the disk-change bit
(DIR bit 7) at reset and whenever a disk is inserted. It stays set until the
drive steps to another track with a disk present. Getbpb() resets the software
media-change state, but it reads the boot sector with RW_NOMEDIACH, so it does
not look at or clear the hardware latch. TOS works the same way: the change is
reported by the next Rwabs or Mediach, and the caller must call Getbpb again.

The earlier floppy test called Getbpb first, so the pending change was only
seen by the Rwabs calls after it. Ring 3 tests (results in C:\MCH.TXT), each
value shown as Mediach/Rwabs where both were called:
- Mediach, Rwabs, Mediach, Rwabs, then Getbpb: 2/-14, 2/-14, then Getbpb, then
  Mediach 0 and Rwabs 0 from then on.
- Rwabs, Rwabs, Getbpb, Rwabs, Rwabs: -14, -14, Getbpb, 0, 0.
- Getbpb, Rwabs, Rwabs, Mediach, Rwabs, Rwabs: Getbpb, -14, -14, Mediach 2,
  -14, -14. The change stays reported until Getbpb is called again.
- Getbpb, Rwabs, Getbpb, Rwabs, Rwabs, Mediach: Getbpb, -14, Getbpb, 0, 0,
  Mediach 0.
Debug reads of DIR confirmed the latch: the first media-change check read 0x80,
and after the step in pc_flop_mediach() it read 0x00. Later checks read 0.
Fopen("A:\HELLO.TXT") succeeded in all of these runs, because GEMDOS handles
E_CHNG by calling Getbpb and retrying.

### Colour 0 turning white after a program sets the palette

This is also expected, not a bug. Nothing was changed.

AUTO folder programs run from biosmain(), before the AES starts. The AES then
opens the VDI workstation (v_opnwk), which calls init_colors(). The screen is
ST high (1 plane), so init_colors() sets VDI pen 0 to white and, through
adjust_mono_values(), maps pen 1 to hardware colour 0 as white as well. That
sets hardware colour 0 to 0x0777 and leaves the other registers alone, which
is why colour 15 stays green.

A 1-second trace of the saved palette and the screen: at 11 s colour 0 was
0x0700 (red) and colour 15 0x0070 (green), and the screen showed red and green.
At 12 s colour 0 was 0x0777 and the desktop was drawn. On a real ST, GEM also
initialises the palette after the AUTO programs have run.

### Parallel printer (LPT1)

parport_init() was skipped on the port and CONF_WITH_PRINTER_PORT is 0, so
Bcostat(0) always said "not ready" and Bconout(0) returned 0 without printing.
bios/parport.c now has a PORT386 implementation that drives LPT1 directly:
data 0x378, status 0x379 (ready when not busy and not out of paper), control
0x37A (strobe pulse). Bconout(0) waits up to 2 seconds for ready, sends the
byte, and returns -1 on success or 0 on timeout.

Test: qemu -parallel file:lpt.out, ring 3 program PRN.PRG. Bcostat(0) returned
-1. Bconout(0) returned -1 for each character of "PRN-OK\r\n", and GEMDOS
Cprnout('G') was sent too. lpt.out contained exactly "PRN-OK\r\nG".

### Remaining

- Dosound is accepted but silent (no sound daemon).
- MFP functions (Mfpint, Xbtimer, Jenabint, Jdisint) have no MFP to control.
- qemu cannot verify the data written by Flopfmt.

## Update: Dosound on the PC speaker, Bcostat(0) after printing, MFP timers, Setscreen physical address

### Dosound (XBIOS 0x20)
- bios/sound.c: new 50 Hz player `pc_sndirq()`, called from irq0_timer after kb_timerc_int.
  It follows the TOS command stream: register/value pairs (register 7 keeps bits 6-7),
  0x80 sets the temporary, 0x81 adds an increment to a register until the end value,
  a byte > 0x81 starts a delay from the next byte, and delay 0 ends playback.
  Dosound returns the previous pointer; a negative pointer only queries it.
  Giaccess still drives PIT channel 2 / port 0x61 from YM registers 0/1/7/8, so the bell
  and key click (which call Dosound) play as well.
- Test SND.PRG: tone period 0x80 for 50 ticks, period 0x40 for 50 ticks, volume 0, end.
  The program stays alive with 600 Vsync calls until the tune ends. With only 40 Vsyncs
  (about 0.2 s, since frclock counts at 200 Hz) the program exited early and its freed
  memory corrupted the sound table.
- Result (qemu wav capture of the PC speaker): SND.TXT = `00000000 00000000 00000000`
  (no sound before, previous pointer 0, pointer 0 after the end). Recording of 2.04 s:
  about 975-1000 Hz for 1.0 s (period 0x80 expects 976.6 Hz), then about 1950 Hz for
  0.9 s (period 0x40 expects 1953 Hz), then silence. Re-run after the later changes: same.

### Bcostat(0) returning 0 after printing
- PRN.TXT ended with 00000000 for the last Bcostat(0). Reading LPT status 0x379 from the
  monitor afterwards showed the port ready.
- PRN2/PRN4 poll Bcostat(0) repeatedly after the last byte. Result:
  `00000000 00000000 FFFFFFFF FFFFFFFF` (PRN2), and with GEMDOS Tgettime between polls only
  the first poll is 0. Same with and without a parallel backend.
- Conclusion: not a dispatch or argument bug. The port reports busy for a short time after
  the last strobe (qemu holds BUSY briefly after accepting a byte), and Bcostat correctly
  returns 0 while busy and -1 once ready. No change made. Programs should not treat one
  Bcostat(0) = 0 right after output as "no printer".

### MFP functions mapped onto the PC timer (bios/mfp.c)
- Mfpint(num, vec) stores vec in the Atari MFP vector slots 0x40-0x4f (addresses
  0x100-0x13c, supervisor page 0), so Setexc() reads the same slots, and enables the bit.
- Jenabint/Jdisint set/clear a software enable mask (were no-ops).
- Xbtimer for timers A, B and D: delay mode, period = prescaler * count MFP clocks
  (2457600 Hz; count 0 means 256). pc_mfp_tick() runs on every 200 Hz IRQ0 tick
  (12288 MFP clocks per tick) and calls the handler with a normal call (handler returns
  with ret, like etv_timer and the VBL queue). Periods below 5 ms fire once per tick.
  Timer D uses the low control bits, timer C the high bits. Event-count mode is not
  supported (treated as stopped, prescaler 0).
- Timer C stays the system timer. Xbtimer(2) only records vector and enable bit.
- Handlers run in ring 0 on the kernel stack, as all interrupt handlers in this port do.
- Test MFP.PRG: timer A /200, count 246 (about 50 Hz), timer D /200, count 123 (about 100 Hz).
  Counts after 400 Vsyncs (2 s): A 99, D 199. After Jdisint(13) and 200 Vsyncs: A 99, D 299.
  After Jenabint(13) and 200 Vsyncs: A 149, D 399.
- Bug found and fixed during the test: timer D first used the high control nibble, so it
  never ran (D count 0).

### Setscreen physical address
- setphys() was a no-op and Physbase() returned Logbase(). Now setphys stores pc_phys_ad,
  Physbase returns it (or v_bas_ad if unset), and vga_refresh displays it. Logbase stays
  the drawing buffer, so double buffering works.
- MFP.PRG: Physbase 001B3200 before, 001CFE00 after Setscreen(-1, buf, -1); Logbase 001B3200.
  The buffer was filled with 0xFF; screendump at 10 s is all black (build/screens/port386_setscreen_phys.png),
  then the desktop returns after the program exits.

### Remaining
- MIDI (Midiws, BIOS device 3) discards output; no PC equivalent.
- Ikbdws commands to the keyboard controller are ignored.
- XBIOS slots that are unimplemented in EmuTOS itself (Ssbrk, Prtblk, Puntaes, ...) stay unimplemented.
- Flopfmt reports success, but qemu's format command does not change disk data.
- MFP timer handlers must return with ret; there is no MFP interrupt acknowledge or MFP input lines
  (Centronics busy, display enable for timer B).

## Update: bus error frame recheck, bell and key click, IKBD commands

### Page fault / bus error frame
- The earlier "Remaining" notes saying the frame is missing were stale. port386/fault386.c
  deliver_buserr() builds the frame described in "Page fault delivery to a ring 3 handler":
  return address, status word, access address, instruction register, SR, PC, original ESP,
  then a trampoline that resumes at the saved PC when the handler returns with ret.
- Re-ran FAULT.PRG on the current kernel. FAULT.TXT = `00000001          00000001`
  (handled = 1, saved PC matched the faulting instruction). Markers at 0x200000:
  11111111 (before fault), 22222222 (after fault, resumed), 33333333 (handler ran),
  44444444 (before Fcreate). Handler saw access address 0 and status 0x0011 (read fault).
  No code change was needed. The stale notes above are marked.

### Bell and key click
- Before: the bell was silent and there was no key click.
  - Both TOS sounds use the YM envelope (amplitude register 0x10). The speaker code only
    sounded when the low volume nibble was nonzero, so envelope sounds were silent.
  - keyclick() in port386/rest386.c was an empty stub, so kcl_hook was never called.
- Changes:
  - bios/sound.c: a channel in envelope mode plays while the envelope is active. Writing the
    shape register starts a timer of one envelope cycle, 512 * EP / 2 MHz (EP * 16 / 1250
    ticks of 50 Hz). A one-shot shape that ends at level 0 (continue = 0, or hold = 1 with a
    low final level) silences the channel afterwards. pc_env_tick() counts down on the 50 Hz
    tick. The key click writes the shape before the envelope period, so a period write while
    the timer runs restarts it with the new period. The speaker has no volume control, so the
    decay itself is not reproduced, only the duration.
  - port386/rest386.c: keyclick() calls kcl_hook, as _keyclick in bios/vectors.S does.
- Test BELL.PRG: Bconout(2, 7), then Bconin(2) twice while keys were sent from the monitor.
  Speaker recording: about 2400 Hz for 1.04 s (bell period 0x34 expects 2404 Hz, envelope
  EP 4096 expects about 1.05 s), then about 2100 Hz for about 0.12 s (key click period 0x3B
  expects 2119 Hz, EP 384 expects about 0.1 s).
- CLK.PRG (no bell) recorded one click of 0.14 s at about 2100 Hz for two keys. A counter in
  keyclick() showed it was called for both keys and the player ran for both, so the second
  click was played. The qemu wav capture does not record sound that starts after a silent
  gap, so only sound that follows earlier sound without a gap ends up in the file.
  Recordings: build/screens/port386_bell_keyclick.wav, port386_keyclick.wav.

### IKBD commands (Ikbdws, Bconout(4), Initmous)
- Before: ikbd_writeb() discarded every byte, so Ikbdws commands had no effect.
- bios/ikbd.c now interprets the command stream, including commands with parameters:
  0x12 disable mouse, 0x08 relative, 0x09 absolute (with limits), 0x0a keycode mode,
  0x0c scale, 0x0e set position, 0x0f/0x10 Y origin, 0x07 buttons, 0x11/0x13 resume/pause
  output, 0x14/0x15/0x1a joystick modes (state only), 0x80 0x01 reset.
- port386/drivers386.c: the PS/2 mouse report is converted for the current mode:
  disabled or paused drops it; relative unchanged; absolute sends
  0xf7, buttons, x hi, x lo, y hi, y lo through mousevec; keycode mode sends cursor key
  make/break codes and Insert/Home for the buttons. Paused output also drops keystrokes.
  Interrogation commands (0x0d, 0x16, 0x1c) do not send replies.
- Test IKBD.PRG installed its own mousevec with Initmous and logged packets:
  - relative: f8 1e 0a (dx 30, dy 10), f8 f6 14 (dx -10, dy 20)
  - after Ikbdws 0x12 (disable): mouse moves produced no packets
  - after Ikbdws 0x08 (relative): f8 packets again
  - after Initmous(2) absolute, start 100,100, Y top: f7 00 00 82 00 6e (130,110),
    then f7 00 00 78 00 82 (120,130)
- Desktop mouse still moves the pointer after these changes (screendump differs after mouse_move).
- Dosound tune recording unchanged after these changes.

### Status
Complete and tested in qemu: boot without PC BIOS, ring 3 programs (magic 0x6038), GEMDOS/
BIOS/XBIOS/GEM traps, protected memory with bus error frame delivery, VGA mode 12h screen
with ST palette mapping and physical/logical screen, PS/2 keyboard and mouse, IKBD command
state, CMOS clock, IDE hard disk, floppy (read/write, media change, drive detection), serial
COM ports, parallel printer, PC speaker (Dosound, bell, key click), software MFP timers.

Genuinely left:
- MIDI has no PC equivalent; MIDI output is discarded.
- IKBD interrogation commands send no reply; joystick modes are tracked but there is no joystick.
- XBIOS slots unimplemented in EmuTOS itself stay unimplemented.
- Flopfmt reports success, but qemu's format command does not change disk data.
- MFP timer handlers must return with ret; no MFP input lines (timer B display enable) and no
  event-count mode.
- YM envelope decay and noise are not reproduced on the PC speaker; only channel A tone.
- 68000 programs are not supported; programs must be 386 code with magic 0x6038.

## Update: C program test (CTEST.PRG)

Program sources: build/ctest/ctest.c, crt0.S, mkprg.py.
- crt0.S reads the basepage from 4(%esp), calls Mshrink(0, basepage, text+data+bss+0x100),
  calls main, then Pterm.
- Linked with the existing C bindings: port386/bind386.c (trap1/trap13/trap14/trap2_gem),
  port386/doint386.S, the XBIOS signature table copied from dispatch386.c, and
  desk/gembind.c (appl_init/appl_exit), plus string memcpy.
- mkprg.py builds a little-endian 0x6038 header (abs flag 0) and a GEMDOS relocation
  table from the ELF R_386_32 relocations (722-729 fixups). R_386_PC32 needs no fixup.
- Loaded from AUTO as TEST.PRG and run in qemu.

### Fixes
1. Super() did not return a ring 3 program to ring 3. gd_super decided "called from ring 3"
   from the saved ring3 flag, which stays set while the program runs in supervisor mode.
   So Super(0) from supervisor was treated as another entry to supervisor. It now checks
   the CPL of the saved CS of the current call. Also, returning to ring 3 restores CS 0x1B
   and SS 0x23, because the Super(old) call itself was made with kernel selectors.
2. An AES call (int 0x33, selector 200) before the AES has started, as from an AUTO
   program, faulted in the kernel (rlr is 0 or -1) and halted. It now returns -1 and
   writes -1 to int_out[0], which is what appl_init returns.
3. Test program only: the startup pushed the dummy Mshrink argument as a long, but it is
   a word, so Mshrink failed with -40 (EIMBA) and Malloc returned 0. Fixed by pushing a word.

### Result file CTEST.TXT
```
CTEST results
CS = 0x0000001B (ring 3)
Mshrink at startup = 0 (0x00000000)
basepage = 0x001CF862 tbase = 0x001CF962
Cconws = 10 (0x0000000A)
Bconout(2) done
Super(1) inquiry in user mode = 0 (0x00000000)
Super(0) = 0 (0x00000000)
CS in supervisor = 0x00000008
Super(1) inquiry in supervisor = -1 (0xFFFFFFFF)
Super(0) back = 0 (0x00000000)
CS after return = 0x0000001B (ring 3)
Malloc(-1) largest free = 65195326 (0x03E2CD3E)
Malloc(4096) = 0x001D32C2
Malloc block read/write ok = 1 (0x00000001)
Mfree = 0 (0x00000000)
Fcreate CDATA.DAT = 6 (0x00000006)
Fwrite = 31 (0x0000001F)
Fclose = 0 (0x00000000)
Fopen CDATA.DAT = 6 (0x00000006)
Fread = 31 (0x0000001F)
read back matches = 1 (0x00000001)
BIOS Drvmap = 5 (0x00000005)
BIOS Tickcal = 20 (0x00000014)
XBIOS Getrez = 2 (0x00000002)
XBIOS Logbase = 0x001B3200
XBIOS Physbase = 0x001B3200
XBIOS Gettime = 1570284212 (0x5D98A2B4)
GEMDOS Tgetdate = 23960 (0x00005D98)
AES appl_init = -1 (0xFFFFFFFF)
AES global[0] version =00000000 global[2] ap_id =0
CTEST done
```
CDATA.DAT contains "CTEST: hello from a C program\r\n". The console showed
"CTEST says hello on the console" and "C!" (build/screens/port386_ctest_console.png).

Ring 3: CS is 0x1B at start and again after Super returns, and Super(1) reports user mode
(0) at start and supervisor mode (-1) while in supervisor.

### Remaining
- appl_init cannot succeed from the AUTO folder, because AUTO programs run before the AES
  starts. It now fails cleanly with -1. appl_init from a program started by the desktop was
  not tested.
- After the AUTO program ends, the screen is all white on the current kernel, although the
  shadow buffer at 0x1B3200 contains desktop pattern bytes. The same happens with the
  Super/AES changes reverted and with SND.PRG, so it is not caused by CTEST. The older
  build/fat.img still shows the desktop. Not investigated further.

## Update: desktop launch of CTEST.PRG

### Desktop boot panic after the dos_exec stack change
- `dos_exec()` in port386/rest386.c lowers `rlr->p_uda->u_spsuper` below the suspended Pexec frames so a child cannot overwrite them.
- The boot then panicked with exception 1 at `trap2_gem`. The AES process 0 supervisor stack (`u_supstk`) was only 590 LONGs (about 2.3 KB). The dump showed the real problem was not one deep call: the stack was filled with repeated copies of the `trap2_gem` interrupt frame, one per AES call.
- Cause: `gem_aes` in port386/aes386.S copies the interrupt frame onto the AES stack below `u_spsuper`, runs `super()` there, then stored the frame base back into `u_spsuper`. Each completed AES call therefore left `u_spsuper` one frame (40 bytes from ring 0) lower. The desktop startup loop `rsrc_obfix()` (AES opcode 114) is called once per resource object, so the stack walked down into the UDA header and the saved stack pointer. Enlarging the stack only delayed that.

### Fixes
- port386/aes386.S: on AES entry, save the current `u_spsuper` on the AES stack and point `u_spsuper` below the copied frame (and below that saved top) so a nested call cannot overwrite it. On return, pop the saved top and store it back in `u_spsuper`. Sequential AES calls no longer leak stack.
- aes/struct.h: under `#ifdef PORT386`, `AES_STACK_SIZE` is 2048 LONGs (8 KB) instead of 590. `D` grew from 0x3cb8 to 0x6a48 bytes; `__kernel_end` moved from 0x1bf000 to 0x1c2000, still below the program load area (CTEST basepage 0x1d5284). The kernel file loaded by boot.S does not include bss, so the boot sector count stayed 925.
- port386/rest386.c: `dos_exec()` headroom increased from 0x200 to 0x400.
- Earlier fixes kept: monochrome palette in port386/vgamode12.c, mouse click packing in aes/gemevlib.h, and the dos_exec lowering of `u_spsuper`.

### Verification (qemu-system-i386)
- Boot with no AUTO program: desktop appears, idle in `stop_until_interrupt`, no panic. Screenshot: build/screens/port386_desktop_stackfix.png.
- Alt+C opened C:\*.*, CTEST.PRG selected, Ctrl+O launched it. After it exited, the desktop window showed AUTO, CDATA.DAT, CTEST.PRG and CTEST.TXT. Screenshot: build/screens/port386_ctest_desktop.png (selection: build/screens/port386_ctest_selected.png).
- CTEST.TXT from that desktop launch:

```
CS = 0x0000001B (ring 3)
...
AES appl_init = 0 (0x00000000)
AES global[0] version =00000340 global[2] ap_id =0
AES appl_exit = 1 (0x00000001)
CTEST done
```

`appl_init()` returns 0 (>= 0) when CTEST.PRG is started from the desktop. CDATA.DAT contains "CTEST: hello from a C program\r\n".
- build/fat.img contains the rebuilt kernel and CTEST.PRG in the root of C:, and AUTO has no TEST.PRG.

## Update: C SDK (sdk/)

A self-contained C SDK is in `sdk/`. It does not include EmuTOS headers at build time.

Layout:
- `sdk/include/osbind.h`: GEMDOS, BIOS and XBIOS macros, `BASEPAGE`, `_DTA`, `trap1`/`trap13`/`trap14`.
- `sdk/include/gem.h`: `AESPB`, `VDIPB`, `GRECT`, `MFDB`, AES and VDI wrappers.
- `sdk/include/gemdos386.h`: umbrella header and freestanding string declarations.
- `sdk/src/`: `crt0.S`, `bind.c`, `doint.S`, `xsig.c`, `aes.c`, `vdi.c`, `string.c`.
- `sdk/tools/prg.ld`, `sdk/tools/mkprg.py`: link at 0 and convert ELF to a little-endian `0x6038` `.PRG`.
- `sdk/Makefile`, `sdk/prg.mk`: library build and reusable program rules.
- `sdk/examples/hello/`: `HELLO.PRG`.
- `sdk/examples/gemdemo/`: `GEMDEMO.PRG`.

`crt0` reads the basepage from `4(%esp)`, keeps the program plus `_stksize` bytes of stack (default 32 KB) with `Mshrink`, moves `esp` down into that retained area, calls `main`, then `Pterm`. `wind_set_string()` stores a `WF_NAME`/`WF_INFO` pointer as a little-endian long in `int_in[2..3]`.

### Build

`make clean && make` in `sdk/` completed with no errors and no warnings.
- `HELLO.PRG`: 3330 bytes, magic `0x6038` (bytes `38 60`), text 3036, data 4, bss 2176, 256 relocations, abs flag 0.
- `GEMDEMO.PRG`: 10392 bytes, magic `0x6038` (bytes `38 60`), text 9468, data 100, bss 3800, 789 relocations, abs flag 0.

### Verification (qemu-system-i386, test copy of fat.img)

`build/fat.img` itself was left unchanged (AUTO plus `CTEST.PRG`).

`HELLO.PRG` was run from AUTO as `TEST.PRG`, and also from EmuDesk (Alt+C, select `HELLO.PRG`, Ctrl+O). Both wrote `HELLO.TXT`:

```
HELLO results
CS = 0x0000001B (ring 3)
Mshrink at startup = 0
basepage = 0x001D5284
Cconws = 10
Bconout(2) done
Dgetdrv = 2
BIOS Drvmap = 5
BIOS Tickcal = 20
XBIOS Getrez = 2
GEMDOS Sversion = 8192
GEMDOS Tgetdate = 23961
Fcreate HELLO.DAT = 6
Fwrite = 38
Fclose = 0
Fopen HELLO.DAT = 6
Fread = 38
read back matches = 1
Fsfirst HELLO.DAT = 0
DTA name = HELLO.DAT
DTA length = 38
HELLO done
```

The AUTO run printed basepage `0x001D2862`; the desktop run printed `0x001D5284`. `HELLO.DAT` contains `HELLO: written by the GEMDOS 386 SDK`. After the desktop launch, the C: window showed AUTO, CTEST.PRG, GEMDEMO.PRG, HELLO.DAT, HELLO.PRG and HELLO.TXT. Screenshot: `build/screens/port386_sdk_hello_desktop.png`.

`GEMDEMO.PRG` was launched from EmuDesk the same way. It opened an AES window, drew into it with VDI, and showed a `form_alert`. Screenshot while the alert was visible: `build/screens/port386_sdk_gemdemo.png`. Return dismissed the alert (button 1). The program closed the window and returned to EmuDesk; the C: window then showed `GEMDEMO.TXT`. Screenshot: `build/screens/port386_sdk_gemdemo_desktop.png`.

`GEMDEMO.TXT`:

```
GEMDEMO results
CS = 0x0000001B (ring 3)
Mshrink at startup = 0
AES appl_init = 0
AES version = 0x00000340 ap_id = 0
graf_handle = 1
v_opnvwk handle = 2
workstation 640x400
wind_create = 1
wind_set name = 1
wind_set info = 1
wind_open = 1
work area = 40,40 360x180
message 20
work area = 40,40 360x180
evnt_multi = 16
form_alert button = 1
wind_close = 1
wind_delete = 1
v_clsvwk done
AES appl_exit = 1
GEMDEMO done
```

Notes:
- The first banner drew white text (`vst_color` 0) and, in replace mode, a white text background over a black bar, so the banner text was invisible. The banner is now a white box with black text.
- QEMU sometimes stopped in the boot sector with a disk error (red `E`, HLT at `0x7d1c`) before the kernel started. Retrying the same image booted normally. This was not caused by the SDK programs.

## Ring-3 nested Pexec, Ptermres, and desk accessory

Built with the GEMDOS 386 C SDK in `sdk/`.

### SDK additions

- `sdk/src/crt0_acc.S` and `sdk/lib/crt0_acc.o`: accessory startup. The AES loads `C:\*.ACC` with `Pexec(3)` and shrinks the TPA to text+data+bss+basepage, so the initial stack sits just above bss. The accessory startup does not call `Mshrink`. It switches to a private 16 KB stack in bss, records the basepage, and calls `main`. If `main` returns, it ends with `Pterm`.
- `sdk/prg.mk`: `CRT0 ?= $(SDK)/lib/crt0.o`. Set `CRT0=$(SDK)/lib/crt0_acc.o` to link a `.ACC`. The ELF name is derived from the program name, so `.ACC` works.
- `menu_register()` (AES opcode 35) in `sdk/include/gem.h` and `sdk/src/aes.c`.

### Programs

- Nested Pexec: `build/rt386/parent/PEXECPAR.PRG` (AUTO) and `build/rt386/child/CHILD.PRG` (`C:\CHILD.PRG`). Image `build/rt386/pexec.img`.
- Ptermres: `build/rt386/tsrpar/TSRPAR.PRG` (AUTO) and `build/rt386/tsr/TSR.PRG`. Image `build/rt386/tsr.img`.
- Desk accessory: `build/rt386/acc/DEMOACC.ACC`, linked with `crt0_acc.o`, magic `38 60`. Placed in `C:\` of `build/rt386/acc.img` beside EmuDesk. It logs `ACCBOOT.TXT`, registers `  GEMDOS 386 Demo ACC`, and waits on `evnt_mesag`. `AC_OPEN` logs `ACCOPEN.TXT` and calls `form_alert`.

### Bug: accessory alert starved by `vga_refresh`

`DEMOACC.ACC` loaded in ring 3 (`CS = 0x1B`), `appl_init` returned 2, and `menu_register` returned 0. The Desk menu showed "GEMDOS 386 Demo ACC". Selecting it delivered `AC_OPEN` (`msg[0] = 40`), and `ACCOPEN.TXT` stopped at `before form_alert`. The VGA screen showed no alert, or after an extra click only a blank white alert box.

GDB breakpoints and monitor samples, without long `stepi` loops:

- The accessory was the running AES process and, once it owned `wind_spb`, was inside AES `form_alert` / VDI (`trap2_gem` after `int $0x33`).
- CPU samples during the stall were almost always in `vga_refresh` (`0x142fe3`, the unchanged-line compare). The interrupted foreground EIP stayed at `trap2_gem+0xe`, the instruction after `int $0x33`, and a breakpoint on the next instruction was not reached.
- `hz_200` advanced about 200 times per second on the idle desktop, but only about 27-43 times per second after the accessory opened. The shadow buffer matched the refresh cache, so refresh was comparing, not stuck copying, yet it occupied the CPU.
- Patching `vga_refresh` to return immediately let the foreground continue. The alert, including text and the OK button, then appeared in the shadow buffer. The VGA image stayed stale only because refresh had been disabled.

Cause: `irq0_timer` called `vga_refresh` on every 200 Hz tick. When one refresh took longer than 5 ms, IRQ0 stayed pending and the foreground did not run between refreshes. The accessory `form_alert` therefore stopped before finishing the dialog.

Fix in `port386/start386.S`: `timer_done` calls `vga_refresh` only when `(hz_200 & 7) == 0`, i.e. 25 Hz. Skipped ticks still acknowledge the PIC, so the interrupted code runs between refreshes.

### Verification after the fix

Nested Pexec, re-run on the rebuilt kernel:

```
PEXECTST results (parent)
parent CS before Pexec = 0x0000001B
Mshrink at startup = 0
parent basepage = 0x001D2862
parent p_hitpa = 0x04000000
Malloc(-1) before Pexec = 65156638
command tail passed = [ hello from parent]
Pexec(0, C:\CHILD.PRG) returned = 42
Pexec returned (hex) = 0x0000002A
child exit code is 42 = 1
parent CS after Pexec = 0x0000001B
parent still ring 3 = 1
Super(1) inquiry after Pexec (0 = user) = 0
esp before Pexec = 0x001DC940
esp after Pexec = 0x001DC940
esp difference = 0
stack pointer unchanged across Pexec (measured around a call) = 1
stack marker intact = 1
parent basepage still = 0x001D2862
Malloc(-1) after Pexec = 65156638
child memory released = 1
Malloc(4096) after Pexec = 0x001DC9E2
Malloc block read/write ok = 1
Mfree = 0
PEXECTST done
```

```
CHILD results
CS = 0x0000001B
Mshrink at startup = 0
basepage = 0x001DC9F8
parent basepage = 0x001D2862
cmdline length = 18
cmdline = [ hello from parent]
cmdline matches expected = 1
environment = [PEXECTEST=1 | PATH=C:\]
stack marker intact = 1
CHILD exiting with Pterm(42)
```

Ptermres, re-run on the rebuilt kernel:

```
TSR results
CS = 0x0000001B
Mshrink at startup = 0
basepage = 0x001DD184
p_hitpa = 0x04000000
signature address = 0x001DDD04
buffer address = 0x001DDD84
handler address = 0x001DD494
keep bytes = 40224
Malloc(-1) inside TSR before Ptermres = 65114460
vector 0x60 now = 0x001DD494
TSR calling Ptermres
```

```
TSRTST results (parent of TSR.PRG)
parent CS = 0x0000001B
Mshrink at startup = 0
parent basepage = 0x001D2862
Malloc(-1) before Pexec TSR.PRG = 65154686
vector 0x60 before = 0x001429FB
Pexec(0, C:\TSR.PRG) returned (TSR Ptermres code) = 0
parent CS after Pexec = 0x0000001B
parent still ring 3 = 1
Malloc(-1) after TSR = 65114460
decrease = 40226
TSR.TXT bytes read = 312
TSR basepage = 0x001DD184
TSR signature address = 0x001DDD04
TSR buffer address = 0x001DDD84
TSR handler address = 0x001DD494
TSR keep bytes = 40224
vector 0x60 after = 0x001DD494
vector 0x60 points at resident handler = 1
resident handler returned = 0x54535233
handler result is TSR3 = 1
second call returns TSR3 = 1
resident signature intact = 1
resident signature = [TSR386-RESIDENT-MARKER-0123456789]
resident buffer intact = 1
Malloc(65536) after TSR = 0x001E6EA4
Malloc(-1) after that allocation = 65048924
allocation overlaps resident block = 0
resident signature intact after allocation written = 1
resident buffer intact after allocation written = 1
Mfree = 0
TSRTST done
```

DEMOACC.ACC:

```
DEMOACC boot
CS = 0x0000001B
basepage = 0x001D4D3C
p_hitpa = 0x04000000
p_tlen+p_dlen+p_blen+256 = 25580
appl_init = 2
AES version = 0x00000340
ap_id = 2
menu_register = 0
DEMOACC waiting for AC_OPEN
```

```
DEMOACC AC_OPEN
open count = 1
CS = 0x0000001B
msg[3] (menu id) = 3
msg[4] = 0
before form_alert
form_alert button = 1
DEMOACC AC_OPEN handled
```

The Desk menu listed "GEMDOS 386 Demo ACC". Opening it showed the alert "GEMDOS 386 desk accessory / DEMOACC.ACC is open. / Running in ring 3." with an OK button. Return dismissed the alert (`form_alert` button 1). Opening the Desk menu again showed the accessory entry, so EmuDesk stayed responsive.

Screenshot while the alert was visible: `build/screens/port386_acc_demo.png`.

`build/link/kernel.bin` and `build/fat.img` were rebuilt with the refresh throttle. `build/fat.img` still contains AUTO and `CTEST.PRG` only.

## Boot-sector disk error and Bochs hardening

### Intermittent red `E` in the boot sector

Before the fix, `build/fat.img` stopped in the boot sector on 5 of 10 QEMU boots (and 2 of 11 in a second batch), halted at `0x7d1c` with a red `E` at `0xb8000`.

Root cause: `read_sector` in `port386/boot.S` waited for DRQ with a 16-bit poll counter (`movw $0, %bx`, 65536 status reads). QEMU completes a PIO read asynchronously. Under host load the completion can take longer than those 65536 polls, so the loader gave up while the drive was still busy and treated that as a disk error.

Evidence from GDB, breakpoint at `rd_err` (`0x7cf1`):

- `EAX = 0xd0` (BSY | DRDY | DSC). ERR and DF were clear, so this was not an ATA error.
- `EBX = 0`, so the poll counter had expired.
- The failure was mid-load, not at reset: `lba` at `0x7d3e` was `0x2dd` (sector 733) in the captured case, and `0x2bd` / `0x23a` in other failed boots. Successful boots left `lba = 0x39e` (926, after all 925 kernel sectors).

An experiment that changed only the timeout branch (`jnz wait_drq` to `jmp wait_drq`) booted 10/10. The same host was running eight stray CPU-bound `python3` processes (load average about 8.5); those processes were not started by this work and were left alone.

Fix in `port386/boot.S`:

- DRQ and BSY waits use a 32-bit limit of `0x10000000` polls.
- Status is checked for ERR/DF only after BSY clears, because the other status bits are not valid while BSY is set.
- A 400 ns delay (four alternate-status reads) follows the SRST release, the drive select, and the READ command.
- SRST is held for at least 5 us (16 writes to port `0x80`).
- Interrupts stay disabled in the loader, so a firmware timer interrupt cannot stretch the poll loop.
- A failed sector read resets the channel and retries, up to 3 attempts.
- The loader still fits below the partition table at offset 446. `kernel_sectors` stays at offset 500.

`port386/drivers386.c` already waits for BSY to clear before checking ERR/DF, and its poll limit is 10000000, so it was not changed.

### i386 instruction set

Bochs (`model=pentium`) booted the loader, printed `GEMDOS 386: protected mode entry` and `memory top 0x04000000`, then `halted`. The Bochs debugger stopped at `halt` (`0x1412e4`), reached from `dopanic` after an invalid opcode (vector 6) at `0x109961`, `init_delay`. That instruction was `cmove`, which a Pentium does not implement. GCC's default for `-m32` is `-march=i686`, and the kernel contained many `cmov` instructions.

Fix: `-march=i386` in `build/link_all.sh`, `port386/Makefile`, `sdk/Makefile` (`CFLAGS_LIB`) and `sdk/prg.mk` (`ARCHFLAGS`). The rebuilt kernel has no `cmov` instructions. It is 443672 bytes, 867 sectors (was 473592 bytes, 925 sectors). `build/fat.img` keeps its partition layout; the kernel sector count at offset 500 is 867.

Bochs `model=i386` cannot be used with the Bochs BIOS: the BIOS executes `cpuid` at `0xe28be`, and Bochs panics with a triple fault before the boot sector runs. `i486dx4` and `pentium` both reach EmuDesk.

### Verification

- QEMU, final `build/fat.img`: 10/10 consecutive boots reached the kernel (`CS = 0008`, no red `E` at `0xb8000`). An earlier 20/20 run of the fixed boot sector with the previous kernel also had no red `E`.
- QEMU desktop screenshot: `build/screens/port386_qemu_after_harden.png`.
- `CTEST.PRG` launched from EmuDesk on the rebuilt kernel: ring 3 (`CS = 0x1B`), `Super` transitions correct, `Malloc`/`Mfree` ok, `CDATA.DAT` read back matches, `AES appl_init = 0` (version `0x0340`), `appl_exit = 1`, `CTEST done`, and EmuDesk resumed. The test files were written to a copy first; `build/fat.img` was then restored to AUTO plus `CTEST.PRG` only, with the new boot sector and kernel.
- `HELLO.PRG` from AUTO: `HELLO done`, `read back matches = 1`, ring 3.
- `GEMDEMO.PRG` from AUTO reports that it must be started from EmuDesk, which is the existing AUTO behaviour (AES is not running yet). It was rebuilt with `-march=i386` and contains no `cmov`.
- Bochs 3.0, Pentium and 486DX4, IDE primary master `build/fat.img`, VGA, PS/2 mouse, RFB display: EmuDesk desktop with Desk/File/View/Options, DISK A, DISK C, TRASH and PRINTER. No panic, triple fault or HLT-with-IF-clear after the boot. Screenshots: `build/screens/port386_bochs_desktop.png`, `build/screens/port386_bochs_pentium_desktop.png`, `build/screens/port386_bochs_i486_desktop.png`.
- Bochs config saved as `build/bochsrc.bochs`.

No zip archive was created.

## 16-color VGA and floppy formatting

### 16-color 640x480 VGA (mode 12h)

The screen driver (`port386/vgamode12.c`, `bios/screen.c`) now runs VGA mode 12h
in 16 colors with the 4 planar bitplanes, instead of the earlier monochrome
palette. The VDI uses 4 planes, `Setpalette`/`Setcolor` program the VGA DAC, and
EmuDesk draws its colour desktop (green background).

- `build/screens/port386_vga16_desktop.png`: EmuDesk in 16-color mode 12h.
- `build/screens/port386_vga16_colors.png`: ring-3 `COLTEST.PRG` showing all 16 VDI colors.
- `build/screens/port386_vga16_setcolor.png`, `build/screens/port386_vga16_after_coltest.png`.

### EmuDesk Format Disk

- `build/link_all.sh` builds with `-DCONF_WITH_FORMAT=1`, so the File menu has
  "Format floppy...".
- `get_floppy_type()` in `util/cookie.c` returns 1 (HD) for PORT386 when
  CONF_WITH_FDC is 0, so the format dialog offers high density.
- `build/screens/port386_format_menu.png` shows the File menu with "Format floppy...".

### Flopfmt on the PC controller

`pc_flopfmt()` in `port386/floppy386.c` sent FORMAT TRACK (0x4D) with the CHRN
table by DMA. The command reported success (ST0 normal termination), but the
sectors kept their old contents: a floppy image filled with 0xAA still read back
0xAA after formatting with filler 0xE5. The cause is qemu: its FORMAT TRACK is a
stub ("TODO: implement format" in hw/block/fdc.c) that returns success without
reading the ID fields or writing the filler byte.

Change: after a successful FORMAT TRACK, `pc_flopfmt()` writes the filler to
sectors 1..spt of that track with WRITE DATA. Each sector is filled with the
alternating bytes HIBYTE(virgin), LOBYTE(virgin), as TOS does. On real hardware
and on Bochs, FORMAT TRACK already writes the filler, so this writes the same
bytes again. The temporary `pc_fmt_dbg` debug array was removed.

Second problem, 720 KB media: the driver always programmed the data rate to
500 kbps (CCR = 0). qemu rejects reads and writes whose rate does not match the
medium, and a 720 KB disk is 250 kbps, so every read failed with EREADF (-11)
and formatting failed with EWRITF (-10). The driver now keeps a data rate per
drive: `pc_flopfmt()` picks 250 kbps for 10 or fewer sectors per track and
500 kbps otherwise, and reads/writes that fail three times switch to the other
rate and retry (so a blank 720 KB disk with no BPB is still readable).

### Verification (qemu-system-i386 10.0.13)

- 1.44 MB image filled with 0xAA, `FMTONLY.PRG` from AUTO: Flopfmt of tracks 3
  and 4, both sides, 18 spt, filler 0xE5 returned 0 with bad list 0. Floprd of
  track 3 sector 1 returned 0, first byte 229 (0xE5). On the host image, tracks
  3 and 4 (both sides) are entirely 0xE5 and tracks 0-2 and 5 are still 0xAA.
- 1.44 MB image filled with 0xAA, `FMTTEST.PRG` from AUTO, ring 3 (CS = 0x1B):
  bad magic returned -16; Flopfmt of tracks 0 and 1, both sides, returned 0 with
  bad list word 0x0000; "sectors on tracks 0-1 not filled with 0xE5 = 0".
  Protobt (type 4: 512 bps, 2 spc, 1 reserved, 2 FATs, 224 root entries, 2880
  sectors, media 0xF0, FAT size 5, 18 spt, 2 sides) and Flopwr of the boot
  sector, both FATs and the root directory returned 0. Fcreate A:\FMT.TXT = 6,
  Fwrite = 46, Fclose = 0, Fopen = 6, Fread = 46, "content matches = 1". The
  host floppy image lists FMT.TXT and contains its text.
- 720 KB image (737280 bytes, filled with 0xAA, with and without a 720 KB BPB),
  `FMT720.PRG` from AUTO, ring 3: Flopfmt of tracks 0 and 1, both sides, 9 spt,
  filler 0xE5 returned 0; track 5 side 1 with filler 0xF6F6 returned 0; all
  sectors read back with the expected filler. On the host image, tracks 0-1
  (both sides) are 0xE5 and track 5 side 1 is 0xF6.
- Note: qemu's FORMAT TRACK stub also sets its sectors-per-track to the value in
  the command. Formatting a 9-spt track on a 1.44 MB image therefore changes how
  qemu maps later CHS accesses on that image. This is a qemu limitation only.
- `CTEST.PRG` launched from EmuDesk on the final kernel: ring 3, Super
  transitions correct, Malloc/Mfree ok, CDATA.DAT read back matches, AES
  appl_init = 0 (version 0x0340), appl_exit = 1, CTEST done, EmuDesk resumed.
- Final kernel: 0 undefined references, no `cmov` instructions, 446520 bytes
  (873 sectors). `build/fat.img` has the boot sector, the final kernel, and only
  AUTO and CTEST.PRG on C:.

## Update: EmuCON2 built-in shell

Upstream EmuTOS's command-line shell EmuCON2 (`cli/`) is now built in and enabled
with `-DWITH_CLI=1` in `build/link_all.sh`. The six `cli/*.c` files were already
listed as OK in `build/compile_results.txt`; the 68000 assembly in `cli/cmdasm.S`
is replaced for this port.

### Port changes

- `port386/cmdasm386.S` (new): 386 version of `cli/cmdasm.S`. `coma_start` takes
  the base page from the stack, switches to a 16 KB private stack, calls
  `Mshrink` and `Pterm0` through `int $0x30` with the packed argument buffer,
  saves `p_env` (offset 0x2c) in `environment`, and calls `cmdmain`. EmuCON2 is
  linked into the kernel, so like the desktop it starts in ring 0.
  `jmp_gemdos`, `jmp_bios` and `jmp_xbios` jump to `trap1`, `trap13` and `trap14`
  in `bind386.c`, which repack the 32-bit cdecl arguments into the packed
  68000-style buffer and issue `int $0x30`, `int $0x31` or `int $0x32`.
  A GAS `.set` alias to those undefined symbols produced no symbol, so the
  jumps are used instead.
- `port386/cli386.c` (new): `getwh()` returns `v_cel_mx` in the high word and
  `v_cel_my` in the low word; `getht()` returns `v_cel_ht`. These replace the
  Line-A calls in `cmdasm.S`.
- `port386/rest386.c`: removed the placeholder stub `getwh()` (returned 80) and
  the empty stubs `jmp_gemdos`, `jmp_bios`, `jmp_xbios`. The empty stubs were
  the reason the first EmuCON2 build showed only a cursor: every shell system
  call returned without doing anything.
- `port386/vectors386.c`: removed the placeholder `environment[] = ""`.
- `cli/cmdmain.c`: `get_nflops()` reads the `nflops` variable instead of the
  Atari address 0x4a6.
- `cli/cmdutil.c`: `getjar()` reads `p_cookies` instead of the Atari address
  0x5a0, so the `_IDT` and `_VDO` cookies are found.
- `bios/screen.c`: `atari_setrez()` no longer writes the ST shifter register at
  0xffff8260 on PORT386 and leaves `sshiftmod` unchanged. Launching EmuCON2 made
  `Setscreen` write that address, which caused a kernel page fault
  (cr2 = 0xffff8260) and halted the kernel with interrupts off.

### Verification (qemu-system-i386 10.0.13)

- EmuDesk, `Ctrl-Z` (File -> Execute EmuCON): EmuCON2 starts on the 16-color
  640x480 screen with black text on white, showing "Welcome to EmuCON2 version
  GEMDOS 386", "Type HELP for builtin commands" and the prompt `C:\>` with a
  block cursor. Screenshot: `build/screens/port386_emucon2.png`.
- `version` printed `0.20`. `dir` listed `AUTO`, `CTEST.PRG` and `HELLO.PRG`.
  `help` listed the built-in commands.
- `echo hello > TEST.TXT` then `type TEST.TXT` printed `hello`; `rm TEST.TXT`
  removed it, and the next `dir` no longer listed it.
- `hello.prg` from the prompt ran in ring 3 (HELLO.TXT records
  `CS = 0x0000001B (ring 3)`), printed "HELLO from the GEMDOS 386 SDK" and
  "HI", and returned to `C:\>`. `ctest.prg` from the prompt also ran in ring 3
  (CTEST.TXT records `CS = 0x0000001B`), printed its console lines and returned
  to `C:\>`.
- `exit` returned to EmuDesk, and `Ctrl-Z` started EmuCON2 again.
  Screenshot: `build/screens/port386_emucon2_exit.png`.
- Early console: pressing Esc on the boot welcome screen started EmuCON2 before
  AUTO and the desktop (`build/screens/port386_emucon2_early.png`). `exit` then
  continued the boot to EmuDesk. (Upstream uses Esc for this, not Z.)
- `CTEST.PRG` launched from EmuDesk (Alt-C, select, Ctrl-O) on the final kernel:
  ring 3, Super transitions correct, Malloc/Mfree ok, CDATA.DAT read back
  matches, AES appl_init = 0 (version 0x0340), appl_exit = 1, CTEST done, and
  EmuDesk showed the new CTEST.TXT and CDATA.DAT.
  Screenshot: `build/screens/port386_emucon2_ctest_desktop.png`.
- Final kernel: 0 undefined references, 0 `cmov` instructions, 447160 bytes
  (874 sectors). `build/fat.img` has the boot sector, the final kernel, and only
  AUTO and `CTEST.PRG` on C:.

## VGA 80x25 text-mode CLI

Two ways to run EmuCON2 on the native VGA text screen (80x25, memory at
`0xB8000`) instead of the 640x480 graphics console. Normal graphical boot is
unchanged.

### Text console (`port386/vgatext386.c`)

- `port386_text_mode` is 0 in the regular kernel and 1 when built with
  `-DPORT386_TEXT_ONLY=1`.
- `vga_set_mode03()` programs VGA mode 03h through the registers (no BIOS),
  loads the EmuTOS 8x16 font `fnt_st_8x16` into plane 2, loads the standard
  VGA text DAC colours, and sets `vga_gfx_active = 0` so `vga_refresh()`
  leaves VGA memory alone. The sequencer memory-mode register must be
  `0x03` (odd/even addressing); `0x07` from one published table disables
  odd/even and showed every other cell as a block.
- The VT52 console is reimplemented for text memory: printable characters,
  BEL/BS/TAB/LF/CR, cursor movement, `ESC Y`, `ESC E`, `ESC H`, `ESC I`,
  `ESC J`, `ESC K`, `ESC L`, `ESC M`, `ESC d`, `ESC l`, `ESC o`, reverse
  video `ESC p`/`ESC q`, colours `ESC b`/`ESC c` (Atari colour numbers
  mapped to VGA colours, so the default is black on white), wrap
  `ESC v`/`ESC w`, cursor show/hide `ESC e`/`ESC f`, save/restore
  `ESC j`/`ESC k`, and scrolling. The hardware cursor is used.
  `vt52_init()` sets `v_cel_mx = 79`, `v_cel_my = 24`, `v_cel_ht = 16`, so
  EmuCON2's `getwh()`/`getht()` report 80x25.
- `bios/vt52.c` (`cputc`, `vt52_init`, `cursconf`), `bios/screen.c`
  (`screen_init_address`), `bios/initinfo.c`, `bios/bios.c`, `bios/font.c`
  and `include/biosext.h` only branch to this code under `#ifdef PORT386`,
  and only when `port386_text_mode` is set (except the welcome-screen hint
  and the `T` key, which exist in the regular kernel).

### Regular kernel: press T

The welcome screen shows `Press <T> for text-mode CLI`. `T` sets
`BOOTFLAG_TEXT_CLI`. After the welcome screen the kernel switches from mode
12h to mode 03h, sets `port386_text_mode = 1`, reinitialises the VT52 console
for 80x25, runs `AUTO`, and starts EmuCON2 as the main shell instead of
EmuDesk. `exit` starts EmuCON2 again. With no key, boot is the usual
640x480 16-colour desktop; `Esc` still starts the early console on the
graphics screen, and `exit` from it continues to EmuDesk. `Ctrl-Z` in
EmuDesk still starts EmuCON2.

### Dedicated CLI kernel

    bash build/link_cli.sh     # build/link_cli/k.elf, build/link_cli/kernel.bin
    bash build/mkimg_cli.sh    # build/fat_cli.img

Built with `-DWITH_AES=0 -DWITH_CLI=1 -DPORT386_TEXT_ONLY=1`, without AES,
EmuDesk or the VDI. `port386/clistubs386.c` supplies the few VDI symbols the
BIOS still needs (`fix_font_byte_order`, `update_rez_dependent`, `screen`)
and an int 0x33 stub that returns -1, so a GEM program's `appl_init()` fails
instead of faulting. AES-only code in `port386/rest386.c`,
`port386/vectors386.c`, `port386/desc386.c` and `port386/lowlevel386.c` is
under `#if WITH_AES`; without AES the OS header starts `coma_start`.
The kernel stays in text mode from the first character, shows the welcome
screen in 80x25 text, runs `AUTO`, and starts EmuCON2 at `C:\>`.

### Verification (qemu-system-i386 10.0.13)

- Dedicated kernel (224216 bytes): welcome screen in crisp 80x25 text,
  then `C:\>`. `version` printed `0.20`; `dir` listed `AUTO` and
  `CTEST.PRG`; `help` listed the built-in commands; `echo hi > T.TXT`,
  `type T.TXT` printed `hi`; `rm T.TXT` removed it. `ctest.prg` ran in
  ring 3 (`CS = 0x0000001B`), printed its console lines, finished with
  `CTEST done`, and returned to `C:\>`.
  Screenshot: `build/screens/port386_cli_textmode.png`.
- Regular kernel, `T` on the welcome screen: switched from 640x480 to
  720x400 text, `C:\>`. `version`, `dir` and `ctest.prg` (ring 3, clean
  return) worked. `appl_init()` returned -1 because the AES is not
  started. `exit` started EmuCON2 again.
  Screenshot: `build/screens/port386_regular_textcli.png`.
- Regular kernel, no key: 640x480 16-colour EmuDesk; `CTEST.PRG` launched
  from the C:\ window (Alt-C, click, Ctrl-O) created `CTEST.TXT` and
  `CDATA.DAT`. `Esc` opened the early console on the graphics screen and
  `exit` returned to EmuDesk.
  Screenshot: `build/screens/port386_regular_gfx_regression.png`.
- Regular kernel 451832 bytes; dedicated CLI kernel 224216 bytes. 0 `cmov`
  instructions in both. `build/fat.img` contains only `AUTO` and `CTEST.PRG`.

## Update: standard PC MBR partitions and multi-drive ATA PIO

### Boot sector

`port386/boot.S` stored the kernel sector count at offset 500, inside MBR
partition entry 4 (entries occupy 446..509). The count is now a word at
offset 436, before the optional disk identifier (440..443) and before the
partition table. The protected-mode copy reads it from 0x7DB4. All four
partition entries and the 0x55AA signature are left alone.

`build/mkimg.sh` now builds `build/fat.img` (regular kernel) and
`build/mkimg_cli.sh` builds `build/fat_cli.img`. Both use
`build/mkfatimg.py`: boot sector, kernel in LBA 1..959, and one active
FAT16 (type 0x06) partition starting at LBA 960, with CHS fields filled in.
`build/mkfat.py` and `build/emucon/mkimg.py` write the count at offset 436.

### ATA driver

New `port386/ata386.c` probes the four IDE devices with port I/O only:
unit 0/1 primary master/slave (0x1F0/0x3F6), unit 2/3 secondary
master/slave (0x170/0x376). A channel whose status is 0xFF for both
selections is treated as absent. Each device is selected, given the 400 ns
delay, and sent IDENTIFY DEVICE (0xEC). ATAPI signatures 0x14/0xEB and
0x69/0x96 are recorded and skipped, so a CD-ROM does not become a disk and
does not stall boot. LBA28 capacity (IDENTIFY words 60-61) and the model
string are kept.

`ata_rw(unit, write, lba, count, buf)` transfers one sector per command,
handles counts above 256 by looping, waits for BSY/DRQ with a bound, and
returns EUNDEV, ESECNF, EREADF or EWRITF.

`bios/ide.c` under `#ifdef PORT386`: `ide_rw()` calls `ata_rw()`, and
`ide_ioctl()` answers GET_DISKINFO, GET_DISKNAME and GET_MEDIACHANGE from
the new driver. EmuTOS `disk_init_all()` still scans the IDE majors and
`atari_partition()` / `process_dos_mbr()` parse the MBR and extended (EBR)
partitions, assigning C:, D:, E:, ... . The scan order is the existing
EmuTOS order: primary master, secondary master, primary slave, secondary
slave.

Also removed leftover `Dsetdrv enter` / `Dsetdrv done` debug prints from
`bdos/bdosmain.c` (PORT386), which were overwriting console output.

### Verification

- Regular kernel 452440 bytes, dedicated CLI kernel 224792 bytes. 0 `cmov`
  instructions in both.
- `fdisk -l` on both `build/fat.img` and `build/fat_cli.img`: DOS label,
  one bootable partition, start 960, end 9248, 8289 sectors, type 6 FAT16.
  `sfdisk -V`: no errors. Disk identifier 0. Partition entries 2-4 empty.
- Multi-partition disk (primary master): FAT16 primary, FAT16 primary,
  extended type 0x05 with one logical FAT16. CLI kernel listed `C:`, `D:`
  and `E:`. Writes to `D:` and `E:`, `cp c:\ctest.prg d:\ctest.prg` and
  `cp d:\ddrv.txt e:\dcopy.txt` persisted; the copied CTEST.PRG matched
  the original on the host image.
- Multi-drive: primary master, primary slave, secondary master, plus an
  ATAPI CD-ROM on the secondary slave. Boot reached `C:\>` without hanging.
  `C:` primary master, `D:` secondary master, `E:` primary slave. Reads,
  writes and copies across them worked and persisted. `F:` was not present
  (CD-ROM ignored). With a disk on the secondary slave instead, that disk
  appeared as `F:` and a write to it persisted.
- EmuDesk with the three disks showed DISK A, DISK C, DISK D and DISK E.
  Screenshots: `build/screens/port386_multidrive_cli.png`,
  `build/screens/port386_multidrive_desktop.png`.
- Regression: `build/fat.img` booted to 16-colour EmuDesk; CTEST.PRG from
  the C:\ window created CTEST.TXT and CDATA.DAT. `T` still entered the
  text CLI and ran CTEST.PRG. `build/fat_cli.img` booted to EmuCON2 and ran
  CTEST.PRG. Both images still contain only AUTO and CTEST.PRG.

## Update: SDK libc and hardware x87

The SDK now ships a freestanding libc in `sdk/lib/libc.a`, linked by `sdk/prg.mk` together with `libgemdos386.a`. Startup parses `argv` from `ARGV=` or the command tail, sets up `environ`, and initialises stdio on handles 0/1/2. See `sdk/README.md`.

### x87 FPU

Both the regular kernel (`build/link_all.sh`) and the dedicated CLI kernel (`build/link_cli.sh`) initialise the x87 in `kernel_main` via `fpu_init()` in `port386/proc386.c`:

- clear `CR0.EM` (bit 2) and `CR0.TS` (bit 3), set `CR0.MP` (bit 1);
- `fninit`, then probe with `fnstsw`/`fnstcw`; if no x87 is present, set `CR0.EM` again.

The 108-byte x87 state is saved with `fnsave` and restored with `frstor`. `fnsave` reinitialises the FPU, so a save that must keep the current state is followed by `frstor` of the same area.

- `struct proc_save` gained `fpu_valid` and a 108-byte `fpu` area. `proc_go386` calls `fpu_before_child()` to save the parent's x87 state and `fninit` the child. `termuser` calls `fpu_on_terminate()` to restore the parent.
- AES context switches (`WITH_AES=1`): `dsptch` saves the outgoing process state keyed by its UDA, `switchto` restores the incoming UDA, and `psetup` marks a new process so its first switch starts from a clean FPU. The table is `aes_fpu[64]` in `proc386.c`.

`clock()` needs the 200 Hz tick from user mode. `hz_200` is an ordinary kernel global, and page 0 is supervisor-only, so the timer IRQ also mirrors `hz_200` to `0x4BA`, which `Supexec` can read.

### Verification

`LIBCTEST.PRG foo bar 123` passed 163 checks, 0 failures, on both the dedicated CLI kernel and the regular kernel (text CLI). That includes math functions, `printf` float conversions, `sscanf`/`strtod`/`atof`, and a nested `Pexec` child that clobbers the x87 registers; the parent saw `st0=3.141593` and `st1=-1.000000` afterwards. `HEXDUMP.PRG -n 32 ctest.prg` and redirection with `> hd.txt` worked. `HELLO.PRG` ran on the CLI kernel. `GEMDEMO.PRG`, started from the desktop CLI (Ctrl-Z), opened its AES window and alert (`appl_init = 0`). `CTEST.PRG` still ran.

Screenshot: `build/screens/port386_sdk_libctest.png`.


## Update: Pure C / Turbo C and Lattice C compatibility in the SDK libc

The SDK libc (`sdk/lib/libc.a`) gained compatibility headers and functions for classic Atari ST C sources:

- `<portab.h>`: `BYTE`/`UBYTE`/`WORD`/`UWORD`/`LONG`/`ULONG`/`BOOLEAN`/`VOID`, `REG`/`LOCAL`/`MLOCAL`/`EXTERN`/`GLOBAL`/`DEFAULT`, `cdecl` as an empty macro (also in `<tos.h>` and `<ext.h>`), `TRUE`/`FALSE`/`NIL`/`EOF`/`EOS`/`SUCCESS`/`FAILURE`, `MIN`/`MAX`/`ABS`.
- `<ext.h>` + `src/libc/ext.c`: `findfirst`/`findnext` on `struct ffblk` (DTA layout, caller DTA saved and restored), `getdfree`, `getdisk`, `setdisk`, `getcurdir`, `filelength`, `getftime`/`setftime`, `kbhit`, `getch`, `getche`, `putch`, `getdate`/`setdate`, `gettime`/`settime`, `delay` (200 Hz counter read through `Supexec`), `coreleft`.
- `<dos.h>` + `src/libc/dos.c` (Lattice C): `dfind`/`dnext` on `struct FILEINFO`, `getcd`, `chgdir`, `getdsk`, `chgdsk`, `dsize`, `stcgfn`, `stcgfe`, `stcgfp`, `strmfn`, `strmfp`, `strsfn`, `stci_d`, `stcu_d`, `stci_h`, `stcl_d`, `stcl_h`, `stcd_i`, `stch_i`, `stcd_l`, `stch_l`.
- `<dirent.h>` + `src/libc/dirent.c`: `opendir`, `readdir`, `closedir`, `rewinddir`, each `DIR` with its own DTA.
- `<screen.h>`: VT52 console macros.
- `<string.h>`: added `strrev`, `stpcpy`, `swab`. `strlwr`, `strupr`, `stricmp`, `strnicmp`, `memccpy`, and `itoa`/`ltoa`/`ultoa` in `<stdlib.h>`, were already present.

`sdk/Makefile` builds the new modules and `examples/purectest` (`PURECTEST.PRG`). `/workspace/emutos` and `/workspace/emutos-aes` were not modified.

### Verification

- `libc.a` is 94986 bytes (was 85210). `libgemdos386.a` is 19042 bytes. 0 `cmov` instructions in `libc.a`, `libgemdos386.a`, `PURECTEST.PRG`, `LIBCTEST.PRG`, `HELLO.PRG`, `GEMDEMO.PRG` and `HEXDUMP.PRG`.
- On a temporary copy of `build/fat_cli.img` (the test program was copied as `PCTEST.PRG` because of 8.3 names), QEMU `qemu-system-i386` with the dedicated CLI kernel gave:
  - `PURECTEST.PRG`: PASSED, 98 checks, 0 failures.
  - `LIBCTEST.PRG foo bar 123`: PASSED, 163 checks, 0 failures, including x87 preservation across nested `Pexec`.
- `build/fat.img` and `build/fat_cli.img` are unchanged (same MD5 as before this update). No QEMU processes were left running.

## Update: shareable QEMU test disks and Linux SDK archive

Release outputs are in `release/` (not `dist`/`build`/`out`, so they survive box updates):

- `release/gemdos386-linux-sdk.tar.gz`: top-level folder `gemdos386-sdk/` with `include/`, `src/`, `lib/` (prebuilt `crt0.o`, `crt0_acc.o`, `libc.a`, `libgemdos386.a`), `tools/` (`mkprg.py`, `prg.ld`), `prg.mk`, `Makefile`, `README.md`, and `examples/` (sources and Makefiles only). The SDK refers only to paths inside itself. `sdk/README.md` now starts with Linux prerequisites, example builds, new `.PRG`/`.ACC` projects (`TARGET`, `SRCS`, `CRT0`, `_stksize`), and `mcopy -i gemdos386-desktop.img@@491520`.
- `release/gemdos386-qemu-test.tar.gz`: top-level folder `gemdos386-qemu-test/` with `gemdos386-desktop.img`, `gemdos386-cli.img`, `run-desktop.sh`, `run-cli.sh` and `README.md` (boot instructions). The images are copies of `build/fat.img` and `build/fat_cli.img`; the boot sector and kernel are byte-identical. `C:\` has `AUTO\`, `README.TXT`, `HELLO.PRG`, `HEXDUMP.PRG`, `LIBCTEST.PRG`, `PURECTST.PRG`, `CTEST.PRG`, and on the desktop image also `GEMDEMO.PRG`. `PURECTEST.PRG` is stored as `PURECTST.PRG` because GEMDOS names are 8.3 and VFAT long names are skipped. `CTEST.PRG` stays because `LIBCTEST.PRG` and `PURECTEST.PRG` look for it.

### Verification

- Clean unpack of the SDK in `/tmp/verify-sdk`: `hello`, `gemdemo`, `hexdump`, `libctest` and `purectest` all built. Every `.PRG` starts with `38 60` and is byte-identical to the in-tree build. 0 `cmov` instructions. `make clean && make lib && make examples` also rebuilt the libraries from `src/`. The documented new-project Makefile built both a `.PRG` and a `.ACC`.
- Clean unpack of the QEMU bundle in `/tmp/verify-qemu`: the desktop image booted to EmuDesk, and the `C:\` window showed all 8 items. The CLI image booted to the `C:\>` prompt; `dir`, `hello.prg`, `libctest.prg foo bar 123` (PASSED, 163 checks, 0 failures) and `purectst.prg` (PURECTEST PASSED, 98 checks, 0 failures) worked. Screenshots: `build/screens/release_desktop_verify.png`, `build/screens/release_cli_verify.png`.
- `build/fat.img` and `build/fat_cli.img` are unchanged (MD5 `5a847ec73a6c0f76cc9e76348562f10e`, `2db4e1affc774ef1a81f19ce7ba73ac5`). No QEMU processes were left running.

## Update: bare-metal RAM detection, A20 fallback, ATA delays, COM1 mouse, CHS addressing

No PC BIOS calls. `boot.S` stays LBA. `/workspace/emutos` and `/workspace/emutos-aes` were not modified. `release/` was not rebuilt.

### RAM detection

`kernel386.c` probes RAM in protected mode before paging, starting at 2 MiB and stepping by 1 MiB up to 64 MiB. Each megabyte is tested at the word 4 bytes below its top with a non-destructive save/write/read/restore of `0x55AA55AA` and `0xAA55AA55`, with a dummy write to POST port `0x80` between write and read. A write that changes the saved word at `0x100000` or at the previous megabyte top is treated as wraparound or aliasing and stops the probe. If the megabyte from 15 MiB to 16 MiB fails, the result is 15 MiB so the GEMDOS pool stays contiguous across an ISA hole. The result is floored at 2 MiB and capped at 64 MiB, stored in `ram_bytes`, and written to `phystop`.

`paging386.c` no longer maps at least 16 MiB. It maps only detected RAM (the first megabyte, including VGA at `0xA0000`, stays mapped). Pages at or above the detected top, and page-directory entries beyond the last needed table, are not present.

QEMU results, dedicated CLI kernel `phystop` / `memtop`:

- `-m 4`: `0x00400000`, one page table.
- `-m 16`: `0x01000000`, four page tables.
- `-m 64`: `0x04000000`, sixteen page tables.

The regular-kernel welcome screen showed `ST-RAM: 4 MB` and `ST-RAM: 64 MB`. The 16 MB welcome screen was missed by the screenshot timing, but `phystop` was `0x01000000`. On a forced-CHS CLI boot with `-m 32`, `CTEST.PRG` reported `Malloc(-1)` largest free `31687768` bytes.

### A20

`boot.S` checks A20 by comparing `0x0000:0x0500` with `0xFFFF:0x0510`, saving and restoring both bytes. If A20 is already on, it continues. Otherwise it tries fast A20 on port `0x92` (bit 1 set, reset bit 0 cleared), unless the read returns `0xFF`, and checks again. If A20 is still off, it uses the 8042: command `0xD1` to port `0x64`, value `0xDF` to port `0x60`, with bounded waits for the input buffer.

To stay under offset 436, the unused `boot_drive` store was removed, the duplicated ATA reset became `ata_reset`, and the kernel LBA in the boot sector is a word (kernel sectors are below LBA 960). Code and data end at offset 433. `kernel_sectors` remains at offset 436. `boot.bin` is 512 bytes, signature `0x55AA`, partition table intact.

### ATA 400 ns delays and CHS

`ata386.c` uses `ata_delay_400ns()`, four reads of alternate status (`0x3F6` or `0x376`). It runs after drive/head select, after IDENTIFY/READ/WRITE commands (also at the start of the DRQ wait), and after a write completes before polling BSY. The older primary-master helpers in `drivers386.c` got the same delay after select and after IDENTIFY/READ/WRITE. `boot.S` already delays after SRST deassert, after the initial master select, and after READ SECTORS. There was no room under offset 436 for an extra delay after the per-sector head write in `read_sector`; the delay after the command remains.

IDENTIFY records Word 49 bit 9 as `use_lba`, Words 1/3/6 as geometry, and Words 54-56 when Word 53 bit 0 is set and those words are nonzero. LBA drives use Words 60-61 as the sector count. CHS-only drives use `cyls * heads * spt`, and reads/writes convert LBA to CHS: sector `(lba % spt) + 1`, head `(lba / spt) % heads`, cylinder `(lba / spt) / heads`, with `0xA0 | (slave << 4) | head` in the drive/head register. `ata_force_chs` (compile with `-DATA_FORCE_CHS=1`) forces the CHS path on a drive that also supports LBA.

Normal CLI detection recorded `use_lba = 1`. A temporary CLI kernel built with `-DATA_FORCE_CHS=1` recorded `use_lba = 0`, geometry 60/3/51, 9180 sectors. It booted, `dir` listed `AUTO` and `CTEST.PRG`, `CTEST.PRG` ran, and `cp ctest.prg chscopy.prg` persisted. The copied file matched `CTEST.PRG`. The normal kernels were rebuilt afterwards with `ata_force_chs = 0`.

### COM1 Microsoft serial mouse

`serial_mouse_init()` runs after `ps2_init()`. If COM1 is present, it sets 1200 baud 7N1, drops DTR/RTS for 20 ms, raises DTR+RTS+OUT2, and waits up to 250 ms for `M`. COM1 is claimed only if `M` arrives. Then IER enables received-data interrupts, IRQ4 is unmasked, and vector `0x24` calls `irq4_com1`. The 3-byte Microsoft packet is turned into the same IKBD relative packet and `pc_mouse_report()` path as the PS/2 mouse. `serial386.c` does not poll or reconfigure COM1 while `pc_com1_mouse` is set. If no `M` arrives, COM1 is left for AUX serial: after boot without a serial mouse, COM1 LCR was `0x03` (8N1), IER was `0x00`, and the master PIC mask was `0xF8` (IRQ4 masked).

QEMU `-chardev msmouse` sends `M` on the DTR/RTS reset. `pc_com1_mouse` became 1. Serial mouse movement moved the EmuDesk pointer, holding the left button inverted DISK C, and a fast double-click opened `C:\*.*` showing `AUTO` and `CTEST.PRG`. Screenshot: `build/screens/hw_hardening_desktop.png`. With no serial mouse, `pc_com1_mouse` stayed 0 and the PS/2 mouse still moved the pointer.

### Other checks

- Regular kernel 455928 bytes, dedicated CLI kernel 227704 bytes. 0 `cmov` in both `k.elf` files.
- `build/fat.img` and `build/fat_cli.img` still contain only `AUTO` and `CTEST.PRG`.
- Three IDE disks (primary master, primary slave, secondary master) booted the CLI kernel; `D:` and `E:` listed `AUTO` and `CTEST.PRG`.
- Bochs 3.0, Pentium model, booted the desktop image to EmuDesk. The Bochs `i386` CPU model triple-faulted inside the Bochs BIOS before the boot sector, including with the previous image, so that model was not used as the check.

### 16-color VGA cursor save-under and text blit

Two mode 12h drawing bugs are fixed.

`vdi/vdi_mouse.c` `cur_display()` saved the two 16-pixel words under an unaligned cursor as one `ULONG`. On the little-endian 386 that store put the right word first in the save area, while `cur_replace()` restores the save area as two `UWORD`s, left word first. The two halves were swapped when the cursor moved away, which left a block at the right edge of a window's vertical scrollbar. Under `PORT386` the save now writes the left word and then the right word as `UWORD`s, matching 68000 memory order. The clipped single-word save path was already consistent and is unchanged.

`vdi/vdi_textblit.c` `normal_blit()` addressed destination bits linearly. In the 4-plane interleaved shadow buffer, a destination bit offset of 16 or more then landed in the next bitplane of the same 16-pixel group instead of the same plane of the next group. That produced red/cyan fringes on icon labels and a red tip on the horizontal scrollbar's right-arrow gadget. Destination reads and writes now use `tb_getbit_dst()` / `tb_putbit_dst()`, which step by `group * nbrplane * 2` bytes. Source reads stay linear, because the font bitmap is monochrome. With `nbrplane == 1` the new addressing is the same as the old linear addressing.

Verification: `bash build/link_all.sh` and `bash build/mkimg.sh` succeeded. `build/link/k.elf` has 0 `cmov` instructions. `build/fat.img` still contains only `AUTO` and `CTEST.PRG`. A temporary copy was booted with `timeout 90 qemu-system-i386 -m 64`, `C:\` was opened, and the pointer was moved across the right edge of the vertical scrollbar, including unaligned positions around x=315..325, y=230..250, then moved away. The window and scrollbar after that sweep match the freshly opened window pixel for pixel, and the pixels immediately right of the window are only the desktop pattern. The screenshot has no red or cyan pixels. Compared with `build/screens/hw_hardening_desktop.png`, the old red/cyan label fringes and the red right-arrow tip are gone. Screenshot: `build/screens/vga_fix_verify.png`.

## Bare-metal hardening: x87 probe, 8042 aux safety, VGA init, PIC/PIT waits, CMOS RTC, floppy DMA/motor (2026-12-26)

- **x87 (`port386/proc386.c`)**: `fpu_init()` clears CR0.EM/TS, seeds `sw`/`cw` with 0x5A5A, runs `fninit`+`fnstsw` (absent if `(sw & 0xFF) != 0`), then `fnstcw` (absent if `(cw & 0x103F) != 0x003F`). Present: MP=1, EM=TS=0. Absent: EM=1, MP=TS=0. All `fnsave`/`frstor`/`fninit` paths (`fpu_before_child`, `fpu_on_terminate`, `fpu_aes_save`, `fpu_aes_restore`, `fpu_aes_new`) are skipped when `port386_fpu_present == 0`. Normal QEMU: flag 1, LIBCTEST 163/163. QEMU 10 still executes x87 with `-cpu 486,-fpu` / `pentium,-fpu` (flag stayed 1), so the absent path was tested by nopping the probe's `fninit`/`fnstsw`/`fnstcw` in copies of both kernels: flag 0, CR0=0x80000015 (EM=1, MP=0), CLI reached `C:\>` and CTEST.PRG ran, desktop reached EmuDesk and the PS/2 pointer moved.
- **8042 (`port386/drivers386.c`)**: every input/output wait is bounded; stale bytes flushed with a bounded loop. Aux is accepted only if 0xA8 clears command-byte bit 5, aux interface test 0xA9 returns 0x00, and Set Defaults 0xF6 plus Enable 0xF4 are ACKed with 0xFA (aux bytes only). Otherwise 0xA7 disables aux, command byte keeps IRQ1 and clears aux IRQ12, slave PIC IRQ12 stays masked, keyboard re-enabled with 0xAE. `pic_init()` now leaves all slave IRQs masked until then. QEMU PS/2 mouse: `port386_ps2_mouse_present` = 1 and the pointer moved. Bochs `mouse: enabled=0`: desktop and CLI booted, keyboard input accepted.
- **VGA (`vgamode12.c`, `vgatext386.c`)**: sequencer held in synchronous reset while misc output and sequencer registers are written, then released; CRTC 0x11 bit 7 cleared before the CRTC table and kept clear when register 0x11 is written; attribute controller flip-flop reset via 0x3DA before each 0x3C0 pair, ending with 0x3DA + 0x3C0=0x20; mode 12h sets DAC mask 0x3C6=0xFF before the palette. Font load already restored sequencer and graphics controller registers for mode 03h. Desktop screenshot stayed clean (no red/cyan pixels).
- **PIC/PIT/RTC**: `io_wait()` after every PIC ICW/OCW in `pic_init()`, after EOI, after PIT divisor writes, and after the IRQ4 unmask. CMOS reads (`bios/clock.c`, floppy drive-type read) write `reg & 0x7F`. RTC read waits for UIP clear and repeats until two snapshots match; status B selects BCD/binary and 12/24-hour; century register 0x32 used if 19..21, else year >= 80 -> 1900+y else 2000+y. XBIOS Gettime wrote CLOCK.TXT: 2026-12-26 18:56 UTC (host 12:56 CST).
- **Floppy (`port386/floppy386.c`)**: motor OFF->ON waits 90 ticks (450 ms); motor stays on between transfers and `pc_floppy_timer()` (200 Hz IRQ) turns it off after ~2 s idle. `delay_ticks()` falls back to PIT channel 2 when interrupts are disabled or the tick does not advance. DMA bounce buffer is 9216 bytes aligned to 16 KiB (cannot cross a 64 KiB boundary) and checked at runtime (`dma_buf_ok()`); `nm`: desktop 0x00190000, CLI 0x00150000. Existing MSR/result/seek/recalibrate timeouts kept. QEMU `-fda` 1.44 MB: `dir` listed HELLO.TXT, `cp hello.txt copy.txt` wrote COPY.TXT with identical contents. Empty floppy drive: `dir` returned "path not found" without hanging.
- Builds: both kernels rebuilt, 0 `cmov`; `build/fat.img` and `build/fat_cli.img` contain only AUTO and CTEST.PRG. Bochs 3.0 Pentium booted to EmuDesk.

## 86Box cycle-accurate 386DX verification (2026-12-26)

Emulator: 86Box 6.0 build 9001 (AppImage `X-AppImage-Version=6.0-b9001`), official ROM set.

Hardware:
- Machine: DataExpert 386WB (`dataexpert386wb`), MR BIOS
- CPU: i386DX, 40 MHz, no FPU, interpreter (`cpu_use_dynarec = 0`)
- RAM: 8192 KB
- Video: Tseng ET4000AX
- Storage: IDE ISA, hard disk `hdd_01_parameters = 63, 16, 10` (63 sectors, 16 heads, 10 cylinders), no floppy
- Keyboard: AT keyboard
- Mouse: Microsoft serial mouse (`msserial`) on COM1

Results after the fixes below:
- Desktop `build/fat.img`: booted to EmuDesk. Serial mouse pointer moved. Keyboard reached the desktop (Alt+F opened the "Drive F: does not exist." alert). Screenshot: `build/screens/86box_desktop.png`. Mouse movement: `build/screens/86box_desktop_mouse.png`.
- CLI `build/fat_cli.img`: booted to EmuCON2 `C:\>`. Keyboard `dir` listed `AUTO` and `CTEST.PRG`. Screenshot: `build/screens/86box_cli.png`.
- `CTEST.PRG` run from the CLI prompt printed `CTEST says hello on the console` and `C!`, then returned to `C:\>`. Screenshot: `build/screens/86box_cli_ctest.png`.
- `CTEST.PRG` placed in `\AUTO` completed and wrote `CTEST.TXT`: CS = 0x001B (ring 3), Super transitions 0x08 / 0x1B, file create/write/read matched, `CTEST done`.
- `MIN.PRG` in `\AUTO` (Pterm immediately) previously reset the machine in a loop. After the segment fix it returned to `C:\>`.

Bare-metal bug found on the 86Box 386DX:

A ring-3 `IRET` nulls DS, ES, FS and GS when those registers still hold the DPL 0 kernel data selector (0x10), because the selector DPL is below the new CPL. Loaded programs therefore started with null data selectors. The program itself can run if it does not touch memory through DS, but the next interrupt or system call enters the kernel with DS = 0. The first kernel access through DS then raises #GP. The exception path also uses DS, so the fault escalates to a double fault and a triple fault, and the 386 resets. QEMU 486 did not reproduce the reset; the same `\AUTO\MIN.PRG` image reached `C:\>` there.

Fix: kernel entry stubs reload kernel data selector 0x10 into DS/ES/FS/GS before any DS access (`start386.S` exception, page-fault and IRQ stubs; `entry386.S` GEMDOS/BIOS/XBIOS entries; `aes386.S` and `clistubs386.c` GEM `int 0x33`). Before `IRET`, those paths load user data selector 0x23, which is DPL 3 and is not nulled on return to ring 3. Temporary exception debug prints used to confirm this were removed.

Also fixed: desktop `w_getsize()` / `w_setsize()` could reach GCC's `UD2` (`0F 0B`) after `w_getxptr()` returned NULL. Out-of-range selectors now return a zero rectangle or skip the copy.

Keyboard fix retained: when no auxiliary mouse is present, 8042 command-byte bit 5 (XT mode) is cleared so the keyboard controller translates set 2 to set 1.

Instruction audit of the rebuilt kernels and the patched `CTEST.PRG` (text only; data bytes are not instructions):
- `build/link/k.elf`: 0 post-386 instructions (the previous `UD2` is gone).
- `build/link_cli/k.elf`: 0 post-386 instructions.
- `CTEST.PRG` in both images is the patched 386 build (`/workspace/86box-test/CTEST_386.PRG`): the two `CMOVE` instructions were replaced by `JNE +1` / `XCHG EDX,EAX`. The following call takes the string in EAX and reloads EDX, so clobbering EDX is harmless. A `MOVUPS` previously reported at payload offset 0x3049 is in the data section, not code.
- Checked encodings include CMOV, BSWAP, CMPXCHG, XADD, INVLPG, CPUID, RDTSC, FCMOV, UD2 and SSE moves.

`LICENSE` at the project root is GNU GPL v2.

## Bootable 1.44 MB installer floppies (2026-12-26)

`build/mkfloppy.sh` builds four FAT12 installer floppies:

- `build/floppy.img` desktop, `INSTALL.PRG` built with `ARCH=i386 FPU=1`
- `build/floppy_cli.img` CLI, `INSTALL.PRG` built with `ARCH=i386 FPU=1`
- `build/floppy_softfloat.img` desktop, `INSTALL.PRG` built with `ARCH=i386 FPU=0`
- `build/floppy_cli_softfloat.img` CLI, `INSTALL.PRG` built with `ARCH=i386 FPU=0`

Each floppy has a FAT12 boot sector (`port386/floppy/floppy_boot.S`) and a stage-2 loader in reserved sectors 1..3 (`port386/floppy/floppy_stage2.S`). The loader reads `KERNEL.SYS` through the FAT12 chain with BIOS INT 13h CHS, loads it at 0x20000, enables A20, enters protected mode, copies it to 0x100000 and jumps there. The boot sector OEM name `GEM386FL` makes the kernel boot drive A: even when C: has a partition.

`INSTALL.PRG` (`sdk/examples/installer/install.c`) identifies the primary IDE master with ATA IDENTIFY after `Super(0)`, reports LBA or CHS-only from word 49 bit 9, writes `HDDBOOT.BIN` plus an MBR partition table at LBA 0, writes the kernel at LBA 1, and formats FAT16 from LBA 960 with `AUTO` and `CTEST.PRG`. Raw sectors use BIOS `Rwabs` physical mode on unit 18. The kernel ATA driver uses CHS when the drive does not support LBA.

The hard-disk boot sector (`port386/boot.S`) now loads the kernel with BIOS INT 13h CHS reads, so it works on CHS-only and LBA IDE drives.

FAT12 bug fixed in `bdos/fsfat.c`: 12-bit FAT entries were assembled big-endian and the 386 build disables `swpw`, so any file longer than one cluster was read through the wrong chain. Programs larger than 512 bytes failed from floppy with error 65535. FAT12 entries are now converted to little-endian on PORT386.

## DOS loader GEM386.EXE (2026-12-26)

`build/mkdosload.sh` builds `build/dosload/GEM386.EXE` from `port386/dosload/gem386.S`.
It is a 16-bit real-mode MZ program (32-byte header, no relocations) assembled with
GNU `as` (`.code16` / `.code32`, `-march=i386`). It boots GEMDOS 386 from MS-DOS or
FreeDOS on a normal FAT16 partition (for example partition 1 at LBA 63). The kernel
is an ordinary file, so no raw kernel sectors and no repartitioning are needed.

Usage at the DOS prompt:

- `GEM386` loads `GEM386.SYS` from the current directory (desktop kernel).
- `GEM386 GEMCLI.SYS` or `GEM386 C:\GEM386\CLI.SYS` loads the named kernel.
- `GEM386 /?` prints usage.

The default name is `GEM386.SYS`, not `KERNEL.SYS`, so it does not collide with
FreeDOS's own `C:\KERNEL.SYS` on a shared root directory.

What it does:

1. Parses the PSP command tail (length at 80h, text at 81h).
2. `SMSW`: if CR0.PE is set (V86, EMM386/QEMM), prints
   `GEM386 requires real mode (boot without EMM386/memory managers).` and exits to DOS.
3. Opens the kernel read-only (`INT 21h AH=3Dh`), gets its size by seeking to the end,
   and rejects a missing, empty, or larger-than-7-MiB file.
4. Enables A20 (port 92h, then the 8042) and checks it.
5. Reads the file in 16 KiB chunks (`AH=3Fh`). After each chunk it disables interrupts,
   enters 32-bit protected mode, copies the chunk to extended memory, returns through a
   16-bit protected-mode code segment to real mode, and restores SS:SP.
   Because DOS relocates the program, the flat protected-mode jump uses the linear
   address of the entry point, and loader variables are accessed through a data
   descriptor whose base is the load segment.
6. Chunks are staged above the kernel's final home (aligned size past 0x100000) when
   extended memory is large enough, so the HMA is overwritten only after the last DOS
   call. Otherwise they are copied straight to 0x100000.
7. Closes the file, disables interrupts, masks both PICs, enters protected mode,
   moves a staged kernel down to 0x100000, and jumps there with flat selectors
   0x08/0x10, the same state `boot.S` leaves.

The kernel chooses C: when a hard-disk partition exists. The floppy-boot check only
matches OEM name `GEM386FL` at 0x7C03, so a DOS hard-disk boot is not mistaken for a
floppy boot. DOS FAT16 partition types 0x04, 0x06 and 0x0E are mounted.

Verified in QEMU (i486, 16 MB) on a 32 MB disk with FreeDOS 1.3, partition 1 at LBA 63,
FAT16: `GEM386 GEMCLI.SYS` reached EmuCON2 `C:\>`, `dir` listed the shared DOS and
GEMDOS files, and `CTEST.PRG` ran in ring 3 and wrote `CTEST.TXT` and `CDATA.DAT`
without damaging FreeDOS `KERNEL.SYS`. `GEM386` loaded `GEM386.SYS` and reached the
EmuDesk desktop with DISK C.
