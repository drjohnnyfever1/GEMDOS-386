/*
 * boot.S - boot sector for the GEMDOS 386 port
 *
 * The PC firmware loads this 512-byte sector at 0x7C00 and starts it in
 * 16-bit real mode.  The kernel image (sectors 1..N) is read from the
 * boot disk with BIOS INT 13h CHS reads (AH=02h).  The geometry comes
 * from INT 13h AH=08h.  BIOS CHS reads work on every 386 BIOS, on
 * CHS-only (pre-LBA) IDE drives and on LBA drives alike.
 *
 * Then A20 is enabled (checked by a wraparound test, fast A20 port 0x92
 * first, then the 8042 keyboard controller), a flat GDT is loaded,
 * CR0.PE is set, the kernel is moved from 0x10000 to 0x100000 and
 * control jumps to the 32-bit kernel entry at 0x100000.
 *
 * Disk layout: sector 0 = this loader, sectors 1..N = kernel image.
 * N is patched into kernel_sectors by the build (see offset 436).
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
        sti
        cld
        cmpb    $0x80, %dl
        jae     1f
        movb    $0x80, %dl              /* booted from HDD */
1:      movb    %dl, drive

        /* geometry: INT 13h AH=08h -> DH = max head, CL & 3F = sectors/track */
        movb    $0x08, %ah
        int     $0x13
        jc      disk_error
        andb    $0x3F, %cl
        jz      disk_error
        movb    %cl, spt
        movb    %dh, maxhead

        movw    $1, lba                 /* kernel starts at sector 1 */
        movw    kernel_sectors, %cx
        movw    $0x1000, %ax            /* load address 0x10000 */
        movw    %ax, %es
        xorw    %bx, %bx

read_loop:
        testw   %cx, %cx
        jz      read_done
        pushw   %cx
        call    read_sector             /* LBA lba -> es:bx */
        popw    %cx
        jc      disk_error
        incw    lba
        addw    $512, %bx
        jnc     2f
        movw    %es, %ax                /* crossed 64 KiB: next segment */
        addw    $0x1000, %ax
        movw    %ax, %es
2:      decw    %cx
        jmp     read_loop

read_done:
        cli
        /* Enable A20. */
        call    check_a20
        jnz     a20_done                /* already enabled */

        inb     $0x92, %al
        cmpb    $0xFF, %al
        je      a20_kbc
        orb     $0x02, %al
        andb    $0xFE, %al
        outb    %al, $0x92
        call    check_a20
        jnz     a20_done

a20_kbc:
        call    kbc_wait_in
        movb    $0xD1, %al
        outb    %al, $0x64
        call    kbc_wait_in
        movb    $0xDF, %al
        outb    %al, $0x60
        call    kbc_wait_in
a20_done:
        lgdtl   gdt_desc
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
/* read one sector at lba into es:bx.  carry set on error. */
read_sector:
        movb    $3, retries
retry:
        /* CHS: sector = lba % spt + 1, head = (lba / spt) % (maxhead+1),
         * cylinder = (lba / spt) / (maxhead+1) */
        movw    lba, %ax
        xorw    %dx, %dx
        movzbw  spt, %cx
        divw    %cx                     /* ax = lba / spt, dx = remainder */
        incw    %dx
        movb    %dl, %cl                /* sector */
        xorw    %dx, %dx
        pushw   %cx
        movzbw  maxhead, %cx
        incw    %cx
        divw    %cx                     /* ax = cylinder, dx = head */
        movb    %dl, %dh                /* dh = head */
        popw    %cx
        movb    %al, %ch                /* cylinder low */
        shlb    $6, %ah
        orb     %ah, %cl                /* cylinder high bits */
        movb    drive, %dl
        movw    $0x0201, %ax
        pushw   %bx
        int     $0x13
        popw    %bx
        jnc     ok
        decb    retries
        jz      fail
        xorw    %ax, %ax                /* reset disk */
        movb    drive, %dl
        int     $0x13
        jmp     retry
fail:
        stc
        ret
ok:
        clc
        ret

check_a20:
        pushw   %es
        movw    $0xFFFF, %ax
        movw    %ax, %es
        movb    0x0500, %bl
        movb    %es:0x0510, %bh
        movb    $0x00, 0x0500
        movb    $0xFF, %al
        movb    %al, %es:0x0510
        cmpb    %al, 0x0500
        movb    %bh, %es:0x0510
        movb    %bl, 0x0500
        popw    %es
        ret

kbc_wait_in:
        movw    $0xFFFF, %cx
kbc_w:
        inb     $0x64, %al
        testb   $0x02, %al
        loopnz  kbc_w
        ret

disk_error:
        movw    $0xB800, %ax
        movw    %ax, %es
        movw    $0x0C45, %ax            /* red 'E' */
        xorw    %di, %di
        movw    %ax, %es:(%di)
halt:
        cli
        hlt
        jmp     halt

drive:    .byte 0x80
retries:  .byte 0
spt:      .byte 17
maxhead:  .byte 15
lba:      .word 0

        .balign 4
gdt:
        .quad   0
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x9A, 0xCF, 0x00
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x92, 0xCF, 0x00
gdt_end:
gdt_desc:
        .word   gdt_end - gdt - 1
        .long   gdt

        .org    436
kernel_sectors: .word 0                 /* patched by the build */
        .org    510
        .word   0xAA55
