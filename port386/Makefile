# Build the GEMDOS 386 port kernel and bootable disk image.
#   make -C port386
CC = gcc
CFLAGS = -m32 -march=i386 -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -O2 \
         -DPORT386 -I../include -I. -Wall -Wno-unused
ASFLAGS = -m32 -march=i386 -DPORT386 -I../include -I.
LDFLAGS = -m elf_i386 -nostdlib
B = ../build

PORT_C = string386.c desc386.c paging386.c fault386.c drivers386.c proc386.c dispatch386.c aestrap386.c kernel386.c
PORT_S = start386.S entry386.S aes386.S ui_start386.S
EMU_C = ../bdos/bdosmain.c ../bdos/kpgmld.c ../bdos/proc.c

OBJS = $(addprefix $(B)/,$(PORT_C:.c=.o) $(PORT_S:.S=.o))

all: $(B)/disk.img

$(B)/%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@
$(B)/%.o: %.S
	$(CC) $(ASFLAGS) -c $< -o $@
$(B)/stubs386.o: stubs386.c
	$(CC) $(CFLAGS) -c $< -o $@

# standalone image: port files + stubs (EmuTOS C files are compiled
# separately with "make check"; see PORT386.md)
$(B)/kernel.elf: $(OBJS) $(B)/stubs386.o kernel386.ld
	ld $(LDFLAGS) -T kernel386.ld $(OBJS) $(B)/stubs386.o -o $@
$(B)/kernel.bin: $(B)/kernel.elf
	objcopy -O binary $< $@

$(B)/boot.bin: boot.S boot.ld
	$(CC) -m32 -c boot.S -o $(B)/boot.o
	ld -m elf_i386 -T boot.ld $(B)/boot.o -o $@

$(B)/disk.img: $(B)/boot.bin $(B)/kernel.bin
	cp $(B)/boot.bin $@
	cat $(B)/kernel.bin >> $@
	python3 -c "import os,struct; n=(os.path.getsize('$(B)/kernel.bin')+511)//512; f=open('$@','r+b'); f.seek(436); f.write(struct.pack('<H',n)); f.close(); print('kernel sectors:',n)"
	truncate -s %512 $@ 2>/dev/null || true

check:
	@for f in $(PORT_C) bind386.c $(EMU_C); do \
	  if $(CC) $(CFLAGS) -c $$f -o $(B)/check.o 2> $(B)/check.err; then echo "OK    $$f"; \
	  else echo "FAIL  $$f"; sed 's/^/      /' $(B)/check.err | grep -m3 error; fi; done
	@for f in $(PORT_S) boot.S; do \
	  if $(CC) $(ASFLAGS) -c $$f -o $(B)/check.o 2> $(B)/check.err; then echo "OK    $$f"; \
	  else echo "FAIL  $$f"; sed 's/^/      /' $(B)/check.err | grep -m3 error; fi; done

clean:
	rm -f $(B)/*.o $(B)/*.elf $(B)/*.bin $(B)/disk.img
