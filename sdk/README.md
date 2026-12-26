# GEMDOS 386 SDK

License: GNU General Public License version 2 (see `LICENSE`).

Self-contained SDK for cross-building GEMDOS 386 programs (`.PRG`) and desk
accessories (`.ACC`) on a Linux PC. The output files are 32-bit little-endian
i386 programs with the PRG magic `0x6038` (bytes `38 60`), and they run in ring 3.

Everything the build needs is inside this folder: headers, startup code, the
libraries, the linker script `tools/prg.ld`, the ELF-to-PRG converter
`tools/mkprg.py`, and the reusable rules in `prg.mk`. You can unpack it anywhere.

## 1. Prerequisites (Linux)

You only need the ordinary GNU toolchain in 32-bit mode. No special cross-compiler is required.

| Tool | Used for |
| --- | --- |
| `gcc` with 32-bit support | compiling with `-m32 -march=i386` |
| `binutils` (`as`, `ld`, `ar`, `objdump`) | assembling, linking (`-m elf_i386`), archiving |
| `make` | building the libraries and programs |
| `python3` | `tools/mkprg.py` |
| `mtools` (`mcopy`, `mdir`) | copying `.PRG` files onto the QEMU test disk image |

- Debian / Ubuntu: `sudo apt install gcc gcc-multilib binutils make python3 mtools`
- Fedora: `sudo dnf install gcc glibc-devel.i686 libgcc.i686 binutils make python3 mtools`

Quick check: `echo 'int main(void){return 0;}' | gcc -m32 -x c - -o /tmp/t32 && echo 32-bit OK`

## 2. Quick start: build the examples

```sh
tar xzf gemdos386-linux-sdk.tar.gz
cd gemdos386-sdk

make -C examples/hello        # HELLO.PRG     console and file I/O (osbind)
make -C examples/gemdemo      # GEMDEMO.PRG   AES window, VDI drawing, form_alert
make -C examples/hexdump      # HEXDUMP.PRG   portable ANSI C hex dump
make -C examples/libctest     # LIBCTEST.PRG  libc / math self-test
make -C examples/purectest    # PURECTEST.PRG Pure C / Lattice C compatibility test
make -C examples/asmhello     # ASMHELLO.PRG  pure assembly program (ASM_ONLY=1)
```

`make` at the top level builds the libraries and then all six examples.
`make lib` rebuilds `lib/crt0.o`, `lib/crt0_acc.o`, `lib/libc.a` and
`lib/libgemdos386.a` from `src/`. `make clean` removes build output, including
the prebuilt libraries; run `make lib` (or just `make`) afterwards.

Each example directory has its own `Makefile`:

```make
SDK ?= $(abspath ../..)
TARGET = HELLO.PRG
SRCS = hello.c
include $(SDK)/prg.mk
```

## 3. Your own program

Create a directory with your sources and a `Makefile`:

```make
SDK    = /path/to/gemdos386-sdk
TARGET = MYAPP.PRG
SRCS   = main.c util.c
include $(SDK)/prg.mk
```

Then run `make`. `prg.mk`:

- compiles with `-m32 -march=i386 -O2 -ffreestanding -nostdinc -nostdlib -I$(SDK)/include`;
- links `crt0.o`, your objects, `libc.a` and `libgemdos386.a` at address 0 with
  `tools/prg.ld` and `--emit-relocs`;
- runs `tools/mkprg.py` to write the little-endian `0x6038` `.PRG`.

`make clean` in that directory removes the objects, the `.elf` and the `.PRG`.

Useful variables:

| Variable | Meaning |
| --- | --- |
| `TARGET` | output file name (`PROG` also works). Keep it to 8.3 (at most 8 characters before `.PRG`). |
| `SRCS` | `.c`, `.S` (preprocessed assembly) and `.s` (plain assembly) sources |
| `ASM_ONLY` | `0` by default. `1` links only your objects, with no `crt0.o`, `libc.a` or `libgemdos386.a` (see section 5). |
| `ENTRY` | ELF entry symbol, default `_start`. The `.PRG` always starts at the first byte of its text. |
| `CRT0` | startup object. Default `$(SDK)/lib/crt0.o`. Set `CRT0 = $(SDK)/lib/crt0_acc.o` to build a desk accessory. |
| `CFLAGS` | extra compiler flags, e.g. `CFLAGS = -O2 -Wall -DMYFLAG` |

**Desk accessory (`.ACC`):**

```make
SDK    = /path/to/gemdos386-sdk
TARGET = MYACC.ACC
SRCS   = myacc.c
CRT0   = $(SDK)/lib/crt0_acc.o
include $(SDK)/prg.mk
```

Copy it to the root of `C:` so the AES loads it at boot.

**Stack size.** `crt0` keeps the program plus `_stksize` bytes of stack
(default 32 KB) and gives the rest of the memory back with `Mshrink`. To change it,
define the variable in one of your source files:

```c
#include <osbind.h>
ULONG _stksize = 65536;     /* 64 KB stack */
```

**Libraries and math.** `libc.a` (standard C, `<math.h>`, POSIX-style file I/O,
Pure C / Lattice C extras) and `libgemdos386.a` (GEMDOS/BIOS/XBIOS, AES and VDI
bindings) are always linked, so there is nothing to add for `-lm`: `<math.h>`
functions come from `libc.a` and use the hardware x87 FPU. The host `libgcc` is
not linked; the 64-bit division helpers are in `libc.a`.

**CPU and FPU options.** Both `Makefile` and `prg.mk` default to a plain 386 with a hardware 387:

| Variable | Default | Meaning |
| --- | --- | --- |
| `ARCH` | `i386` | Instruction set. The default emits only 386 instructions; the assembler is told `-march=i386+387` (or `-march=i386` with `FPU=0`). Opt in to later instructions with e.g. `make ARCH=i486`. |
| `FPU` | `1` | `1`: hardware x87. Programs link `lib/libc.a`, and `<math.h>` uses x87 instructions. `0`: software floating point for 386 machines without a 387. Programs are compiled with `-msoft-float -mno-80387 -mno-fp-ret-in-387 -DGEMDOS_SOFTFLOAT -Wa,-march=$(ARCH)` (no `+387`, so the assembler rejects any x87 instruction) and link `lib/libc_softfloat.a`. |

```sh
make                          # 386, hardware 387 (default)
make FPU=0 lib                # also build lib/libc_softfloat.a
make -C examples/libctest FPU=0
make ARCH=i486                # optional, not the default
```

`libc.a` and `libc_softfloat.a` can both be present in `lib/`. The soft-float objects are built in `lib/libc_sf/`, separate from `lib/libc/`, so switching between `make` and `make FPU=0` does not mix them. `libc_softfloat.a` contains IEEE-754 software helpers (`__adddf3`, `__muldf3`, `__divsf3`, comparisons and conversions) and pure-C `<math.h>` functions. `LIBCTEST.PRG` built with `FPU=0` skips the check that x87 registers survive a nested `Pexec`, because that check uses x87 instructions; the nested `Pexec` itself is still tested.

Standard C / CLI program:

```c
#include <stdio.h>

int main(int argc, char *argv[])
{
    printf("Hello from GEMDOS 386! (%d args)\n", argc);
    return 0;
}
```

GEM program (start it from EmuDesk):

```c
#include <gem.h>

int main(void)
{
    if (appl_init() < 0)
        return 1;
    form_alert(1, "[1][Hello from GEMDOS 386!][OK]");
    appl_exit();
    return 0;
}
```

## 4. Copy a program onto the QEMU test disk image

The disk images are PC hard-disk images. The FAT16 partition that GEMDOS mounts
as `C:` starts at sector 960, byte offset `960 * 512 = 491520`. `mtools` can
access it with the `@@offset` syntax:

```sh
mdir  -i gemdos386-desktop.img@@491520 ::/
mcopy -i gemdos386-desktop.img@@491520 MYAPP.PRG ::/
mdir  -i gemdos386-desktop.img@@491520 ::/
```

Use `gemdos386-cli.img` instead for the text-mode CLI image. Shut QEMU down
before changing the image. To copy into a subdirectory, use for example
`::/AUTO/MYAPP.PRG`. To take a file off the image, use
`mcopy -i gemdos386-desktop.img@@491520 ::/HELLO.TXT .`.

## 5. Assembly programs

The SDK builds standalone assembly programs as well as C programs. `SRCS` may
list `.S` files (GNU assembly run through the C preprocessor, so `#include`
works) and `.s` files (plain GNU assembly, assembled with `as`). Both can be
mixed with `.c` files.

### Pure assembly (`ASM_ONLY = 1`)

With `ASM_ONLY = 1`, `prg.mk` links only your own objects. `crt0.o`, `libc.a`
and `libgemdos386.a` are not linked, and the libraries do not even need to be
built. Your code supplies its own `_start`.

```make
SDK      = /path/to/gemdos386-sdk
TARGET   = MYASM.PRG
SRCS     = myasm.S
ASM_ONLY = 1
include $(SDK)/prg.mk
```

A loaded `.PRG` starts executing at the **first byte of its text**, in ring 3.
The ELF entry symbol does not change that, so `_start` must be first. Put it in
the section `.text._start`, which `tools/prg.ld` places before the rest of
`.text`:

```asm
        .section .text._start,"ax",@progbits
        .globl  _start
_start:
        movl    4(%esp), %ebx       /* basepage */
```

`ENTRY ?= _start` only sets the entry symbol recorded in the `.elf`.

At entry, `(%esp)` is a dummy return address (0) and `4(%esp)` is the basepage
pointer, as with `4(sp)` on the 68000. The stack starts at the top of the TPA.
If you release memory with `Mshrink`, move `%esp` down into the memory you keep
first, otherwise the stack sits in memory that has been given back.

### Assembly mixed with C (`ASM_ONLY = 0`, the default)

Leave `ASM_ONLY` unset to link `.S`/`.s` objects together with `crt0.o`,
`libc.a` and `libgemdos386.a`. The C startup still owns `_start` and calls
`main`, so assembly routines should use other names and follow the 32-bit cdecl
convention (arguments on the stack, result in `%eax`, `%ebx`, `%esi`, `%edi`
and `%ebp` preserved).

### `include/gemdos386.inc`

```asm
#include <gemdos386.inc>        /* in a .S file */
        .include "gemdos386.inc" /* in a .s file; prg.mk passes -I$(SDK)/include */
```

The header defines:

- trap numbers `INT_GEMDOS` (0x30), `INT_BIOS` (0x31), `INT_XBIOS` (0x32) and `INT_GEM` (0x33);
- basepage offsets `P_LOWTPA`, `P_HITPA`, `P_TBASE`, `P_TLEN`, `P_DBASE`, `P_DLEN`, `P_BBASE`, `P_BLEN`, `P_DTA`, `P_PARENT`, `P_ENV`, `P_CMDLIN`;
- GEMDOS, BIOS and XBIOS function numbers (`GEMDOS_CCONWS`, `BIOS_BCONIN`, `XBIOS_GETTIME`, ...);
- macros named like the C bindings: `Pterm0`, `Cconin`, `Cconout`, `Cconws`, `Pterm`, `Mshrink`, `Malloc`, `Mfree`, `Fopen`, `Fread`, `Fwrite`, `Fclose`, `Fcreate`, `Sversion`, `Bconin`, `Bconout`, `Getrez`, `Vsync`, `Gettime`, and others;
- generic `GEMDOS_CALL fn, argbytes`, `BIOS_CALL`, `XBIOS_CALL` and `GEM_CALL selector, pb` for calls without a named macro.

Calling convention: GEMDOS, BIOS and XBIOS read a packed argument buffer at the
caller's `%esp`. The buffer starts with the 16-bit function number, followed by
the arguments, each a 16-bit word or a 32-bit long, in the same layout as the
68000 trap stack. Push the arguments last first (`pushw` for a word, `pushl`
for a long), then the function word, then `int`. The result is returned in
`%eax`; the other general registers are preserved. The macros remove the buffer
afterwards. Macro operands are assembler operands: `$msg`, `%eax`, `basepage`.
Wrap an operand that contains a comma in parentheses.

```asm
        Cconws  $msg
        Sversion
        Fopen   $fname, $FO_READ
        Pterm   $0
```

GEM (AES/VDI) uses `int $0x33` with the selector in `%eax` (200 = AES,
115 = VDI) and the parameter block in `%edx`.

### CPU and FPU

Assembly builds follow the same defaults as C builds. `ARCH ?= i386` makes the
assembler reject 486 and later instructions (`-march=i386`); `make ARCH=i486`
opts in. `FPU ?= 1` assembles with `-march=$(ARCH)+387`. `FPU=0` drops `+387`,
so the assembler rejects any x87 instruction. This applies to both the `.S`
and the `.s` rules.

### Example: `examples/asmhello`

`examples/asmhello/asmhello.S` is a pure assembly program (`ASM_ONLY = 1`).
It reads the basepage from `4(%esp)`, computes the size of the program image
plus a 4 KB stack, moves `%esp` down into that area and calls `Mshrink`. It then
prints a greeting, the basepage address, the kept size, the `Mshrink` result and
the GEMDOS version (`Sversion`) with `Cconws`/`Cconout`, and exits with
`Pterm(0)`. The result is `ASMHELLO.PRG`, about 500 bytes, with no C runtime.

```sh
make -C examples/asmhello
make -C examples/asmhello FPU=0     # same program, x87 forbidden
```

---

The rest of this file is the SDK reference.

Self-contained C SDK for the GEMDOS 386 port. Programs are 32-bit little-endian i386 .PRG files with magic 0x6038, loaded in ring 3.

The SDK does not include EmuTOS headers. Build it with the host toolchain: gcc -m32, as --32, ld -m elf_i386, ar, and Python 3.

## Layout

```
sdk/
  Makefile              builds the library and the examples
  prg.mk                reusable rules for a user program
  README.md
  LICENSE               GNU GPL v2
  include/
    osbind.h            GEMDOS, BIOS, XBIOS macros, BASEPAGE, _DTA
    gem.h               AES and VDI parameter blocks and wrappers
    gemdos386.h         umbrella header plus freestanding string routines
    gemdos386.inc       GNU as definitions and macros for assembly programs
  src/
    crt0.S              startup: basepage, Mshrink, main, Pterm
    bind.c              trap1 / trap13 / trap14 / trap2_gem
    doint.S             packed argument buffer and int 0x30/0x31/0x32
    xsig.c              XBIOS argument signatures
    aes.c               AES bindings (int 0x33, eax = 200)
    vdi.c               VDI bindings (int 0x33, eax = 115)
    string.c            memcpy, memset, memmove, strlen, strcpy, ...
  lib/                  prebuilt crt0.o, crt0_acc.o, libc.a, libc_softfloat.a
                        and libgemdos386.a
  tools/
    prg.ld              link at address 0
    mkprg.py            ELF to little-endian 0x6038 .PRG
  examples/
    hello/              HELLO.PRG, console and file I/O
    gemdemo/            GEMDEMO.PRG, AES window, VDI drawing, form_alert
    hexdump/            HEXDUMP.PRG, portable ANSI C hex dump
    libctest/           LIBCTEST.PRG, libc / math self-test
    purectest/          PURECTEST.PRG, Pure C / Lattice C compatibility test
    asmhello/           ASMHELLO.PRG, pure assembly program (ASM_ONLY=1)
```

## Build

```
cd sdk
make clean && make
```

This produces lib/crt0.o, lib/libgemdos386.a, examples/hello/HELLO.PRG and examples/gemdemo/GEMDEMO.PRG.

## Your own program

```
SDK  = /path/to/gemdos386/sdk
PROG = MYAPP.PRG
SRCS = myapp.c
include $(SDK)/prg.mk
```

make compiles with -m32 -ffreestanding, links crt0.o and libgemdos386.a at address 0 with --emit-relocs, and converts the ELF to a .PRG.

Minimal program:

```c
#include <osbind.h>

int main(void)
{
    Cconws("Hello from GEMDOS 386\r\n");
    return 0;
}
```

## ABI notes

- Entry is ring 3 (CS = 0x1B, DS/SS = 0x23). The BASEPAGE pointer is at 4(%esp).
- crt0 stores it in _basepage, calls Mshrink to keep the program plus _stksize bytes of stack (default 32 KB), moves esp into that retained area, calls main, then Pterm.
- Define ULONG _stksize in your program to change the stack reservation.
- GEMDOS int 0x30, BIOS int 0x31, XBIOS int 0x32. Arguments are packed as 68000 words/longs by the trap bindings.
- GEM int 0x33: eax = 200 AES, eax = 115 VDI, edx = parameter block.
- wind_set() takes four words. For WF_NAME and WF_INFO, use wind_set_string(), which stores the 32-bit pointer in int_in[2] and int_in[3].
- appl_init() succeeds only after the AES is running, so start GEM programs from EmuDesk, not from AUTO.

## .PRG format

28-byte little-endian header: magic 0x6038 (bytes 38 60), text length, data length, bss length, then zeros, and abs flag 0. The relocation table starts with the 32-bit offset of the first R_386_32 fixup, followed by byte deltas (1 skips 254 bytes, 0 ends the table).

## Freestanding libc

`make` also builds `lib/libc.a` and `lib/crt0_acc.o`. `prg.mk` links `crt0.o`, the program objects, `libc.a` and `libgemdos386.a`. The host `libgcc` is an x86-64 library, so it is not linked; 64-bit division helpers (`__udivdi3`, `__umoddi3`, `__divdi3`, `__moddi3` and friends) are in `libc.a`.

Compile flags: `-m32 -march=i386 -nostdinc -nostdlib -ffreestanding -I$(SDK)/include`. The compiler builtin headers (`stdarg.h`, `stddef.h`, `stdint.h`, `stdbool.h`, `limits.h`, `float.h`) are provided in `sdk/include/`.

Startup (`crt0.S` then `_crt0_start` in `src/libc/crt0_c.c`):

- shrinks the TPA with `Mshrink`, clears BSS, stores `_basepage` and `_base`;
- builds `argc`/`argv` from the `ARGV=` block in the environment when present, otherwise from the command tail (`p_cmdlin`, length byte plus text), splitting on blanks and honouring quotes; `argv[0]` is `""` for a command tail;
- sets `environ` / `_envp`, skipping the `ARGV=` block;
- initialises stdin, stdout and stderr on GEMDOS handles 0, 1 and 2, with CR/LF translation in text mode;
- calls `main(argc, argv)` and `exit()`, which runs `atexit` handlers, flushes and closes `FILE *` streams, and calls `Pterm`.

`crt0_acc.S` is unchanged in purpose and still builds `.ACC` accessories.

### Headers

Standard: `assert.h`, `ctype.h`, `errno.h`, `fcntl.h`, `float.h`, `inttypes.h`, `limits.h`, `malloc.h`, `math.h`, `memory.h`, `setjmp.h`, `signal.h`, `stdarg.h`, `stdbool.h`, `stddef.h`, `stdint.h`, `stdio.h`, `stdlib.h`, `string.h`, `strings.h`, `time.h`, `unistd.h`, `sys/types.h`, `sys/stat.h`.

TOS compatibility: `tos.h`, `aes.h`, `vdi.h`, `gemfast.h`, `mint/osbind.h`, `mint/basepage.h`, `mint/ostruct.h`, plus the existing `osbind.h` and `gem.h`.

### Modules

`stdio` (fopen family, buffering, text/binary), `printf`/`sprintf`/`snprintf`/`vsnprintf` including `%f` `%F` `%e` `%E` `%g` `%G`, `scanf`/`sscanf` including `%f` `%e` `%g` `%lf`, `stdlib` (malloc arena over GEMDOS `Malloc`, `strtol` family, `strtod`/`strtof`/`atof`, `qsort`, `getenv`/`setenv`, `exit`), `string`/`strings`, `ctype`, `errno` and `_gemdos_to_errno`, `unistd`, `time` (`CLOCKS_PER_SEC` 200; `clock()` reads the 200 Hz counter at `0x4BA` through `Supexec`), `setjmp`/`longjmp`, `signal`, and `math`.

### `<math.h>`

Uses the hardware x87. Functions: `fabs`, `floor`, `ceil`, `trunc`, `round`, `fmod`, `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `exp`, `log`, `log10`, `log2`, `pow`, `ldexp`, `frexp`, `modf`, `hypot`, `sinh`, `cosh`, `tanh`, `isnan`, `isinf`, `isfinite`, `signbit`, `copysign`. Constants: `M_PI`, `M_PI_2`, `M_PI_4`, `M_E`, `HUGE_VAL`, `NAN`, `INFINITY`.

### Examples

- `examples/hello`: `HELLO.PRG`, osbind console and file I/O.
- `examples/gemdemo`: `GEMDEMO.PRG`, AES/VDI demo. Start it from EmuDesk.
- `examples/libctest`: `LIBCTEST.PRG`, self-checking libc and math suite. Run `libctest.prg foo bar 123`.
- `examples/hexdump`: `HEXDUMP.PRG`, portable hex dump. `hexdump.prg -n 32 ctest.prg`.


## Pure C / Turbo C and Lattice C compatibility

Added for porting classic Atari ST C sources. All of it is in `lib/libc.a`.

### `<portab.h>` (DRI / Alcyon / Pure C / Lattice C)

- Types: `BYTE` (signed char), `UBYTE`, `WORD`, `UWORD`, `LONG`, `ULONG`, `BOOLEAN` (short), `VOID`. `WORD`..`ULONG` and `UBYTE` are shared with `osbind.h`, so the headers can be included in either order.
- Storage macros: `REG`, `LOCAL`, `MLOCAL`, `EXTERN`, `GLOBAL`, `DEFAULT` (int).
- `cdecl` is an empty macro (i386 GCC already uses cdecl). It is also defined by `<tos.h>` and `<ext.h>`, so `int cdecl foo(...)` compiles.
- `TRUE`, `FALSE`, `NULL`, `NIL` (-1), `EOF`, `EOS` ('\0'), `SUCCESS` (0), `FAILURE` (-1), `MIN`, `MAX`, `ABS`.

### `<ext.h>` (Pure C / Turbo C)

- `struct ffblk` has the GEMDOS `_DTA` layout (`ff_reserved[21]`, `ff_attrib`, `ff_ftime`, `ff_fdate`, `ff_fsize`, `ff_name[14]`). `findfirst(path, ff, attrib)` and `findnext(ff)` return 0 on success and -1 at the end or on error, and they save and restore the caller's DTA.
- Attributes: `FA_RDONLY`, `FA_HIDDEN`, `FA_SYSTEM`, `FA_LABEL` (0x08), `FA_DIREC` (0x10), `FA_ARCH` (0x20), `FA_UPDATE` (0x40).
- `struct dfree` (`df_avail`, `df_total`, `df_bsec`, `df_sclus`) and `getdfree(drive, df)`. Drive 0 is the current drive and 1 is A:. On error `df_avail` is 0xFFFFFFFF.
- `getdisk()`, `setdisk(drive)` (returns the number of drives), `getcurdir(drive, dir)` (no leading backslash).
- `filelength(fd)`, `struct ftime` bitfields, `getftime(fd, ft)`, `setftime(fd, ft)`.
- `kbhit()`, `getch()`, `getche()`, `putch(c)`. For a key with no ASCII code, `getch()` returns 0 and the next call returns its scancode.
- `struct date` (`da_year`, `da_day`, `da_mon`), `struct time` (`ti_min`, `ti_hour`, `ti_hund`, `ti_sec`), `getdate`, `setdate`, `gettime`, `settime`.
- `delay(ms)` waits on the 200 Hz counter, which it reads through `Supexec` because page 0 is supervisor-only in ring 3. `sleep(seconds)` comes from `<unistd.h>`.
- `coreleft()` returns `Malloc(-1)`.
- `<ext.h>` also includes `<sys/stat.h>` and `<unistd.h>`, so `stat`, `fstat` and `isatty` are visible.

### `<dos.h>` (Lattice C)

- `struct FILEINFO` (DTA layout), `dfind(info, name, attr)`, `dnext(info)`. Both return 0 or -1 and restore the caller's DTA.
- `getcd(drive, path)`, `chgdir(path)`, `getdsk()`, `chgdsk(drive)`, `dsize(drive, &free_bytes, &total_bytes)`.
- Filename parsing: `stcgfn` (filename without extension), `stcgfe` (extension without the dot), `stcgfp` (directory part without the drive or leading and trailing backslash), `strsfn` (splits into drive, path, node and extension), `strmfn` (builds from drive, path, node and extension), `strmfp` (joins path and node). Each returns the length of the string it produced.
- Conversions: `stci_d`, `stcu_d`, `stci_h`, `stcl_d`, `stcl_h` return the length written. `stcd_i`, `stch_i`, `stcd_l`, `stch_l` return the number of characters consumed, or 0 if there were no digits.

### `<dirent.h>`

`DIR`, `struct dirent` (`d_name[256]`, `d_attrib`, `d_size`, `d_time`, `d_date`), `opendir`, `readdir`, `closedir`, `rewinddir`. Each `DIR` has its own DTA, so several searches can be open at once. `opendir` accepts `""`, `"."`, `"C:"`, `"C:\"`, `"C:/"`, `"C:\AUTO"` and `"C:\AUTO\"`. It returns NULL with `ENOENT` if the directory does not exist and `ENOTDIR` if the path is a file.

### `<screen.h>`

VT52 macros that write through `Cconws`/`Cconout`: `Clear_home`, `Clear_eos`/`Clear_down`, `Clear_eol`, `Clear_bol`, `Clear_line`, `Cur_home`, `Cur_up`, `Cur_down`, `Cur_right`, `Cur_left`, `Cur_on`, `Cur_off`, `Save_pos`, `Rest_pos`, `Goto_pos(r,c)` (0-based), `Rev_on`, `Rev_off`, `Wrap_on`, `Wrap_off`, `Ins_line`, `Del_line`, `Set_fg(c)`, `Set_bg(c)`. The Atari VT52 has no blinking-character attribute, so `Blink_on`/`Blink_off` turn cursor blinking on or off through `Cursconf(2/3, 0)`.

### `<stdlib.h>` and `<string.h>` extensions

- `itoa`, `ltoa`, `ultoa`.
- `strlwr`, `strupr`, `strrev`, `stricmp`, `strnicmp`, `stpcpy` (returns a pointer to the terminating NUL), `memccpy`, `swab(src, dst, n)`.

### Test

`examples/purectest/PURECTEST.PRG` checks all of the above and prints `PURECTEST PASSED: N checks, 0 failures`.

## License

The GEMDOS 386 SDK is distributed under the GNU General Public License
version 2. The full license text is in `LICENSE`.
