/*
 * boot.S - boot sector for the GEMDOS 386 port
 *
 * The PC firmware loads this 512-byte sector at 0x7C00 and starts it in
 * 16-bit real mode.  From then on no firmware (PC BIOS) call is used:
 * the kernel image is read from the boot disk with ATA PIO, A20 is
 * enabled (checked by a wraparound test, fast A20 port 0x92 first,
 * then the 8042 keyboard controller), a flat GDT is loaded, CR0.PE is set and
 * control jumps to the 32-bit kernel entry at 0x10000.
 *
 * Disk layout: sector 0 = this loader, sectors 1..N = kernel image.
 * N is patched into kernel_sectors by the build (see Makefile).
 *
 * The loader assumes it was booted from the primary IDE master.
 */
        .code16
        .section .boot, "ax"
        .globl _start
_start:
        cli
        xorw    %ax, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    %ax, %ss
        movw    $0x7C00, %sp
        /* Keep interrupts disabled.  The firmware leaves the PIT and IRQ0
         * running; a BIOS timer interrupt taken while the loader polls the
         * ATA status makes each poll much slower in wall-clock time, but
         * the loader never needs interrupts. */
        cld

        /* reset the primary ATA channel (SRST pulse on the control port) */
        call    ata_reset

        /* select master, LBA mode */
        movw    $0x1F6, %dx
        movb    $0xE0, %al
        outb    %al, %dx
        call    delay_400ns

        movw    $1, lba                 /* kernel starts at sector 1 */
        movw    kernel_sectors, %cx
        movw    $0x1000, %ax            /* load address 0x10000 */
        movw    %ax, %es
        xorw    %di, %di

read_loop:
        testw   %cx, %cx
        jz      read_done
        movb    $3, retries             /* attempts per sector */
retry:
        pushw   %cx
        call    read_sector
        popw    %cx
        jnc     sector_ok
        decb    retries
        jz      disk_error
        /* reset the channel and try this sector again */
        call    ata_reset
        jmp     retry
sector_ok:
        incw    lba
        /* rep insw already advanced di by 512; di == 0 means it wrapped */
        testw   %di, %di
        jnz     no_wrap
        movw    %es, %ax                /* crossed 64 KiB: next segment */
        addw    $0x1000, %ax
        movw    %ax, %es
no_wrap:
        decw    %cx
        jmp     read_loop

read_done:
        /* Enable A20.  Port 0x92 (fast A20) does not exist on many 386/486
         * boards, where reading it returns 0xFF, so check the result with a
         * wraparound test and fall back to the 8042 keyboard controller. */
        call    check_a20
        jnz     a20_done                /* already enabled */

        /* fast A20 through port 0x92 (bit 1), without the reset bit */
        inb     $0x92, %al
        cmpb    $0xFF, %al
        je      a20_kbc                 /* no fast A20 register */
        orb     $0x02, %al
        andb    $0xFE, %al
        outb    %al, $0x92
        call    check_a20
        jnz     a20_done

a20_kbc:
        /* 8042: write output port (command 0xD1), value 0xDF = A20 on */
        call    kbc_wait_in
        movb    $0xD1, %al
        outb    %al, $0x64
        call    kbc_wait_in
        movb    $0xDF, %al
        outb    %al, $0x60
        call    kbc_wait_in
a20_done:
        lgdtl   gdt_desc                /* interrupts are still disabled */
        movl    %cr0, %eax
        orl     $1, %eax
        movl    %eax, %cr0
        ljmpl   $0x08, $pm_entry

        .code32
pm_entry:
        movw    $0x10, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    %ax, %fs
        movw    %ax, %gs
        movw    %ax, %ss
        /* The kernel is linked at 0x100000, above the VGA/ROM area
         * (0xA0000-0xFFFFF), because with the EmuTOS sources its bss and
         * boot stack no longer fit below 0xA0000.  It was loaded at
         * 0x10000; move it up now that we are in protected mode. */
        xorl    %ecx, %ecx
        movw    0x7db4, %cx             /* kernel sectors (offset 436) */
        shll    $7, %ecx                /* * 512 / 4 = longwords */
        movl    $0x10000, %esi
        movl    $0x100000, %edi
        cld
        rep movsl
        movl    $0x100000, %eax
        jmpl    *%eax

        .code16
/* read one sector at lba into es:di.  carry set on error. */
read_sector:
        call    wait_not_busy

        movw    $0x1F2, %dx
        movb    $1, %al
        outb    %al, %dx                /* sector count */
        movw    lba, %ax                /* kernel sectors are below LBA 960 */
        movw    $0x1F3, %dx
        outb    %al, %dx                /* LBA 0-7 */
        movb    %ah, %al
        movw    $0x1F4, %dx
        outb    %al, %dx                /* LBA 8-15 */
        movw    $0x1F5, %dx
        xorb    %al, %al
        outb    %al, %dx                /* LBA 16-23 */
        movb    $0xE0, %al              /* master, LBA */
        movw    $0x1F6, %dx
        outb    %al, %dx

        movw    $0x1F7, %dx
        movb    $0x20, %al              /* READ SECTORS */
        outb    %al, %dx
        call    delay_400ns             /* BSY may take 400 ns to assert */

        /* Wait for BSY to clear, then check ERR/DF and DRQ.  Status bits
         * other than BSY are only valid while BSY is clear.
         * The old loader counted 65536 polls in a 16-bit register.  A PIO
         * read is completed asynchronously by the host, and under host load
         * that completion can take longer than 65536 polls, so the loader
         * gave up while the drive was still busy (status 0xD0) and halted
         * with the red 'E'.  Use a 32-bit limit of about 2^28 polls. */
        movl    $0x10000000, %ebx
wait_drq:
        movw    $0x1F7, %dx
        inb     %dx, %al
        testb   $0x80, %al              /* BSY */
        jnz     drq_again
        testb   $0x21, %al              /* ERR or DF */
        jnz     rd_err
        testb   $0x08, %al              /* DRQ */
        jnz     got_drq
drq_again:
        decl    %ebx
        jnz     wait_drq
rd_err:
        stc
        ret
got_drq:
        movw    $0x1F0, %dx
        movw    $256, %cx
        cld
        rep insw
        clc
        ret

wait_not_busy:
        movw    $0x3F6, %dx
        movl    $0x10000000, %ebx       /* about 2^28 polls */
wnb:
        inb     %dx, %al
        testb   $0x80, %al
        jz      wnb_done
        decl    %ebx
        jnz     wnb
wnb_done:
        ret

/* about 400 ns: four reads of the alternate status register */
delay_400ns:
        pushw   %dx
        movw    $0x3F6, %dx
        inb     %dx, %al
        inb     %dx, %al
        inb     %dx, %al
        inb     %dx, %al
        popw    %dx
        ret

/* at least 5 us on a real ISA bus: 16 writes to the POST port 0x80 */
delay_5us:
        movw    $16, %cx
d5:
        outb    %al, $0x80
        loop    d5
        ret


/* reset the primary ATA channel: SRST pulse, then wait until not busy */
ata_reset:
        movw    $0x3F6, %dx
        movb    $0x06, %al
        outb    %al, %dx
        /* SRST must stay asserted for at least 5 us */
        call    delay_5us
        movb    $0x02, %al              /* SRST off, interrupts disabled (nIEN) */
        outb    %al, %dx
        call    delay_400ns
        jmp     wait_not_busy

/* check_a20: compare 0x0000:0x0500 with 0xFFFF:0x0510.
 * Returns ZF=0 (not equal, no wrap) if A20 is enabled, ZF=1 if disabled.
 * Both bytes are saved and restored.  DS is 0 afterwards. */
check_a20:                      /* DS is 0 here; BX, CX, ES are scratch */
        movw    $0xFFFF, %bx
        movw    %bx, %es                /* 0xFFFF */
        movb    0x0500, %bl             /* save both bytes */
        movb    %es:0x0510, %bh
        movb    $0x00, 0x0500
        movb    $0xFF, %al
        movb    %al, %es:0x0510
        cmpb    %al, 0x0500             /* equal: wrapped, A20 disabled */
        movb    %bh, %es:0x0510         /* restore */
        movb    %bl, 0x0500
        ret                             /* DS is still 0 */

/* wait until the 8042 input buffer is empty, bounded so a missing
 * controller cannot hang the boot */
kbc_wait_in:
        movw    $0xFFFF, %cx
kbc_w:
        inb     $0x64, %al
        testb   $0x02, %al
        loopnz  kbc_w
        ret

disk_error:
        /* no BIOS text output: show the error on the screen border? just halt.
         * write 'E' to VGA text memory so a failure is visible. */
        movw    $0xB800, %ax
        movw    %ax, %es
        movw    $0x0C45, %ax            /* red 'E' */
        xorw    %di, %di
        movw    %ax, %es:(%di)
halt:
        cli
        hlt
        jmp     halt

        .balign 4
gdt:
        .quad   0
        /* 0x08: 32-bit code, base 0, limit 4 GiB */
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x9A, 0xCF, 0x00
        /* 0x10: 32-bit data, base 0, limit 4 GiB */
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x92, 0xCF, 0x00
gdt_end:
gdt_desc:
        .word   gdt_end - gdt - 1
        .long   gdt

lba:            .word 0
retries:        .byte 0

        /* Kernel sector count lives at offset 436 (bytes 436..437), in the
         * unused area before the partition table.  Bytes 440..443 are the
         * optional disk identifier, and offsets 446..509 (0x1BE..0x1FD) are
         * the four standard PC MBR partition entries; all stay untouched.
         * Offset 500, used before, was inside entry 4. */
        .org    436
kernel_sectors: .word 0                 /* patched by the build */
        .org    510
        .word   0xAA55
