/*
 * floppy_boot.S - 1.44 MB FAT12 boot sector for the GEMDOS 386 floppy.
 *
 * Loaded by the PC BIOS at 0x7C00 in real mode.  Keeps a standard
 * 1.44 MB FAT12 BPB (reserved sector count patched by mkfloppy.sh) and
 * loads the stage-2 loader from the reserved sectors 1..N-1 to 0x7E00
 * with BIOS INT 13h CHS reads, then jumps to it.
 *
 * The OEM name "GEM386FL" at offset 3 tells the kernel that it was
 * booted from the floppy, so it boots drive A: even if a hard disk
 * with a valid partition is attached.  The boot sector stays at 0x7C00.
 */
        .code16
        .section .boot, "ax"
        .globl _start
_start:
        jmp     start
        nop
oem:    .ascii  "GEM386FL"
        .word   512             /* bytes per sector */
        .byte   1               /* sectors per cluster */
        .word   16              /* reserved sectors (patched by mkfloppy.sh) */
        .byte   2               /* FATs */
        .word   224             /* root directory entries */
        .word   2880            /* total sectors */
        .byte   0xF0            /* media */
        .word   9               /* sectors per FAT */
        .word   18              /* sectors per track */
        .word   2               /* heads */
        .long   0               /* hidden sectors */
        .long   0               /* total sectors (32-bit) */
        .byte   0               /* drive */
        .byte   0
        .byte   0x29            /* extended boot signature */
        .long   0x47454D33      /* volume serial */
        .ascii  "GEMDOS386  "
        .ascii  "FAT12   "

start:
        cli
        xorw    %ax, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    %ax, %ss
        movw    $0x7C00, %sp
        sti
        cld
        movb    %dl, drive

        movw    $msg_boot, %si
        call    puts

        /* stage 2: reserved sectors 1 .. reserved-1 -> 0x0000:0x7E00 */
        movw    0x7C0E, %cx
        decw    %cx
        movw    $1, %ax                 /* LBA */
        movw    $0x7E00, %bx
1:      pushw   %cx
        pushw   %ax
        call    read_lba                /* reads LBA ax to es:bx */
        popw    %ax
        popw    %cx
        jc      disk_error
        incw    %ax
        addw    $512, %bx
        loop    1b

        movb    drive, %dl
        ljmp    $0x0000, $0x7E00

/* read one sector LBA ax into es:bx */
read_lba:
        pushw   %bx
        /* CHS: sector = lba % 18 + 1, head = (lba / 18) % 2, cyl = lba / 36 */
        xorw    %dx, %dx
        movw    $18, %cx
        divw    %cx                     /* ax = lba/18, dx = lba%18 */
        movw    %dx, %cx
        incw    %cx                     /* cl = sector */
        xorw    %dx, %dx
        pushw   %cx
        movw    $2, %cx
        divw    %cx                     /* ax = cyl, dx = head */
        movb    %dl, %dh                /* dh = head */
        popw    %cx
        movb    %al, %ch                /* ch = cylinder */
        popw    %bx
        movb    $3, retries
retry:
        movb    drive, %dl
        movw    $0x0201, %ax
        int     $0x13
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

puts:
        lodsb
        testb   %al, %al
        jz      1f
        movb    $0x0E, %ah
        movw    $7, %bx
        int     $0x10
        jmp     puts
1:      ret

disk_error:
        movw    $msg_err, %si
        call    puts
halt:   cli
        hlt
        jmp     halt

drive:   .byte 0
retries: .byte 0
msg_boot: .asciz "GEMDOS 386 floppy boot "
msg_err:  .asciz "\r\nDisk error loading stage 2\r\n"

        .org    510
        .word   0xAA55
