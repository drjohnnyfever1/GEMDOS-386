# prg.mk - reusable rules for building a GEMDOS 386 .PRG.
#
# In your program directory:
#   SDK    = /path/to/gemdos386/sdk
#   TARGET = MYAPP.PRG        (or PROG = MYAPP.PRG)
#   SRCS   = myapp.c
#   include $(SDK)/prg.mk
#
# Then "make" builds $(TARGET).  Override CFLAGS if needed.
#
# SRCS may contain .c, .S (preprocessed GNU assembly) and .s (plain GNU
# assembly).
#
# The program is compiled with -m32 -march=i386 -ffreestanding -nostdinc
# and -I$(SDK)/include, and linked with crt0.o, libc.a, libgemdos386.a and
# the 64-bit and (with FPU=0) soft-float helpers.
#
# ASM_ONLY = 1 builds a pure assembly program: only your objects are
# linked, with no crt0.o, libc.a or libgemdos386.a.  Your code must then
# provide its own _start (see include/gemdos386.inc and
# examples/asmhello).  With ASM_ONLY = 0 (default), .S/.s files are linked
# together with crt0.o and the libraries, so assembly can call C code and
# C code can call assembly.

SDK ?= $(abspath $(dir $(lastword $(MAKEFILE_LIST))))

CC      ?= gcc
AS      ?= as
LD      ?= ld
AR      ?= ar
PYTHON  ?= python3

ARCH    ?= i386
# FPU=1 (default): hardware 387.  FPU=0: software floating point, and the
# assembler rejects any x87 instruction because +387 is omitted.
FPU     ?= 1
ifeq ($(FPU),0)
ARCHFLAGS = -m32 -march=$(ARCH) -mtune=$(ARCH) -mno-mmx -mno-sse -mno-sse2 -msoft-float -mno-80387 -mno-fp-ret-in-387 -DGEMDOS_SOFTFLOAT -Wa,-march=$(ARCH)
AS_MARCH  = $(ARCH)
LIBC_NAME = libc_softfloat.a
else
ARCHFLAGS = -m32 -march=$(ARCH) -mtune=$(ARCH) -mno-mmx -mno-sse -mno-sse2 -Wa,-march=$(ARCH)+387
AS_MARCH  = $(ARCH)+387
LIBC_NAME = libc.a
endif
CFLAGS  ?= -O2 -Wall -Wextra
CFLAGS  += $(ARCHFLAGS) -ffreestanding -fno-pic -fno-pie -fno-stack-protector \
           -fno-asynchronous-unwind-tables -fno-unwind-tables \
           -fno-builtin -nostdlib -nostdinc -I$(SDK)/include
ASFLAGS ?= --32
# Appended, so ARCH/FPU and the include path apply even if ASFLAGS is overridden.
ASFLAGS += -march=$(AS_MARCH) -I$(SDK)/include
LDFLAGS  = -m elf_i386 --no-warn-rwx-segments -T $(SDK)/tools/prg.ld --emit-relocs -nostdlib

# Entry symbol recorded in the ELF file.  The .PRG itself always starts at
# the first byte of the text, so the entry code must be placed first:
# tools/prg.ld puts the section .text._start before the rest of .text.
ENTRY   ?= _start
LDFLAGS += -e $(ENTRY)

ASM_ONLY ?= 0

# CRT0 = $(SDK)/lib/crt0_acc.o builds a desk accessory (no Mshrink, private stack).
CRT0    ?= $(SDK)/lib/crt0.o
LIBGEM  = $(SDK)/lib/libgemdos386.a
LIBC    = $(SDK)/lib/$(LIBC_NAME)

# TARGET is the preferred name; PROG is kept for older example Makefiles.
TARGET  ?= $(PROG)
PROG    ?= $(TARGET)

OBJS = $(patsubst %.c,%.o,$(patsubst %.S,%.o,$(patsubst %.s,%.o,$(SRCS))))
ELF  = $(basename $(TARGET)).elf

ifeq ($(ASM_ONLY),1)
LINK_START =
LINK_LIBS  =
LINK_DEPS  =
else
LINK_START = $(CRT0)
LINK_LIBS  = $(LIBC) $(LIBGEM) $(LIBC)
LINK_DEPS  = $(CRT0) $(LIBC) $(LIBGEM)
endif

.PHONY: all sdkclean
all: $(TARGET)

$(SDK)/lib/crt0.o $(SDK)/lib/crt0_acc.o $(LIBGEM) $(LIBC):
	$(MAKE) -C $(SDK) lib ARCH=$(ARCH) FPU=$(FPU)

%.o: %.c
	$(CC) $(ARCHFLAGS) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(ARCHFLAGS) -x assembler-with-cpp -nostdinc -I$(SDK)/include -c $< -o $@

%.o: %.s
	$(AS) $(ASFLAGS) -o $@ $<

$(ELF): $(OBJS) $(LINK_DEPS) $(SDK)/tools/prg.ld
	$(LD) $(LDFLAGS) -o $@ $(LINK_START) $(OBJS) $(LINK_LIBS)

$(TARGET): $(ELF) $(SDK)/tools/mkprg.py
	$(PYTHON) $(SDK)/tools/mkprg.py $(ELF) $@

clean:
	rm -f $(OBJS) $(ELF) $(TARGET)
