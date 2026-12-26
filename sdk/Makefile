ARCH ?= i386
FPU  ?= 1
# GEMDOS 386 C SDK
SDK := $(abspath .)

.PHONY: all lib examples clean

# softfloat.c belongs only to libc_softfloat.a
LIBC_SRCS = $(filter-out src/libc/softfloat.c,$(wildcard src/libc/*.c))
LIBC_OBJS = $(patsubst src/libc/%.c,lib/libc/%.o,$(LIBC_SRCS)) lib/libc/setjmp.o
LIBC_SF_OBJS = $(patsubst src/libc/%.c,lib/libc_sf/%.o,$(LIBC_SRCS)) lib/libc_sf/softfloat.o lib/libc_sf/setjmp.o

all: lib examples

ifeq ($(FPU),0)
lib: lib/crt0.o lib/crt0_acc.o lib/libgemdos386.a lib/libc.a lib/libc_softfloat.a
else
lib: lib/crt0.o lib/crt0_acc.o lib/libgemdos386.a lib/libc.a
endif

# -nostdinc: never use the host's headers; the SDK provides its own
# freestanding <stdio.h>, <stddef.h>, <stdarg.h>, ... in include/.
CFLAGS_LIB = -m32 -march=$(ARCH) -mtune=$(ARCH) -mno-mmx -mno-sse -mno-sse2 -Wa,-march=$(ARCH)+387 -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
             -fno-stack-protector -fno-asynchronous-unwind-tables \
             -fno-unwind-tables -fno-builtin -nostdlib -nostdinc -Iinclude

lib/crt0.o: src/crt0.S
	gcc -m32 -march=$(ARCH) -Wa,-march=$(ARCH)+387 -c $< -o $@

lib/crt0_acc.o: src/crt0_acc.S
	gcc -m32 -march=$(ARCH) -Wa,-march=$(ARCH)+387 -c $< -o $@

lib/bind.o: src/bind.c include/osbind.h
	gcc $(CFLAGS_LIB) -c $< -o $@

lib/xsig.o: src/xsig.c
	gcc $(CFLAGS_LIB) -c $< -o $@

lib/aes.o: src/aes.c include/gem.h include/osbind.h
	gcc $(CFLAGS_LIB) -c $< -o $@

lib/vdi.o: src/vdi.c include/gem.h include/osbind.h
	gcc $(CFLAGS_LIB) -c $< -o $@

lib/doint.o: src/doint.S
	as --32 $< -o $@

# The string routines now live in libc.a (src/libc/string.c).
lib/libgemdos386.a: lib/bind.o lib/doint.o lib/xsig.o lib/aes.o lib/vdi.o
	rm -f $@
	ar rcs $@ $^

lib/libc/%.o: src/libc/%.c $(wildcard include/*.h)
	@mkdir -p lib/libc
	gcc $(CFLAGS_LIB) -c $< -o $@

lib/libc/setjmp.o: src/libc/setjmp.S
	@mkdir -p lib/libc
	gcc -m32 -march=$(ARCH) -Wa,-march=$(ARCH)+387 -c $< -o $@

lib/libc.a: $(LIBC_OBJS)
	rm -f $@
	ar rcs $@ $^

# Software floating point.  Objects live in lib/libc_sf so they never mix
# with the hardware-FPU objects in lib/libc.
CFLAGS_SF = -m32 -march=$(ARCH) -mtune=$(ARCH) -mno-mmx -mno-sse -mno-sse2 -msoft-float -mno-80387 -mno-fp-ret-in-387 -DGEMDOS_SOFTFLOAT -Wa,-march=$(ARCH) -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
             -fno-stack-protector -fno-asynchronous-unwind-tables \
             -fno-unwind-tables -fno-builtin -nostdlib -nostdinc -Iinclude

lib/libc_sf/%.o: src/libc/%.c $(wildcard include/*.h)
	@mkdir -p lib/libc_sf
	gcc $(CFLAGS_SF) -c $< -o $@

lib/libc_sf/setjmp.o: src/libc/setjmp.S
	@mkdir -p lib/libc_sf
	gcc -m32 -march=$(ARCH) -Wa,-march=$(ARCH) -c $< -o $@

lib/libc_softfloat.a: $(LIBC_SF_OBJS)
	rm -f $@
	ar rcs $@ $^

examples: lib
	$(MAKE) -C examples/hello SDK=$(SDK) ARCH=$(ARCH) FPU=$(FPU)
	$(MAKE) -C examples/gemdemo SDK=$(SDK) ARCH=$(ARCH) FPU=$(FPU)
	$(MAKE) -C examples/libctest SDK=$(SDK) ARCH=$(ARCH) FPU=$(FPU)
	$(MAKE) -C examples/hexdump SDK=$(SDK) ARCH=$(ARCH) FPU=$(FPU)
	$(MAKE) -C examples/purectest SDK=$(SDK) ARCH=$(ARCH) FPU=$(FPU)
	$(MAKE) -C examples/asmhello SDK=$(SDK) ARCH=$(ARCH) FPU=$(FPU)

clean:
	rm -f lib/*.o lib/*.a lib/libc/*.o lib/libc_sf/*.o
	$(MAKE) -C examples/hello SDK=$(SDK) clean
	$(MAKE) -C examples/gemdemo SDK=$(SDK) clean
	-$(MAKE) -C examples/libctest SDK=$(SDK) clean
	-$(MAKE) -C examples/hexdump SDK=$(SDK) clean
	-$(MAKE) -C examples/purectest SDK=$(SDK) clean
	-$(MAKE) -C examples/asmhello SDK=$(SDK) clean
