/*
 * floppy_stage2.S - FAT12 stage-2 loader for the GEMDOS 386 floppy.
 *
 * Entered at 0x7E00 in real mode, DL = boot drive.  Finds KERNEL.SYS in
 * the root directory of A:, follows its FAT12 cluster chain and reads it
 * to 0x20000 (one sector at a time through a buffer at 0x8000), enables
 * A20, enters 32-bit protected mode, copies the kernel to 0x100000 and
 * jumps there: the same entry state boot.S gives the kernel.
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
        movb    %dl, drive

        /* layout from the BPB in the boot sector */
        movw    0x7C0E, %ax             /* reserved sectors */
        movw    %ax, fat_start
        movb    0x7C10, %cl
        xorb    %ch, %ch                /* number of FATs */
        movw    0x7C16, %ax             /* sectors per FAT */
        movw    %ax, fat_secs
        mulw    %cx
        addw    fat_start, %ax
        movw    %ax, root_start
        movw    0x7C11, %ax             /* root entries */
        movw    $32, %cx
        mulw    %cx
        addw    $511, %ax
        movb    $9, %cl
        shrw    %cl, %ax                /* root sectors */
        movw    %ax, root_secs
        addw    root_start, %ax
        movw    %ax, data_start

        /* read FAT1 to 0x1000:0x0000 = 0x10000 */
        movw    fat_start, %ax
        movw    fat_secs, %cx
        movw    $0x1000, %bx
        movw    %bx, %es
        xorw    %bx, %bx
        call    read_multi
        jc      disk_error

        /* search root directory for KERNEL.SYS */
        movw    root_start, %ax
        movw    %ax, cur_root
        movw    root_secs, %ax
        movw    %ax, left_root
next_root:
        cmpw    $0, left_root
        je      not_found
        movw    $0x0900, %ax
        movw    %ax, %es
        xorw    %bx, %bx
        movw    cur_root, %ax
        call    read_lba
        jc      disk_error
        xorw    %di, %di
        movw    $16, %cx
cmp_entry:
        pushw   %cx
        pushw   %di
        movw    $name_kernel, %si
        movw    $11, %cx
        repe cmpsb
        popw    %di
        popw    %cx
        je      found
        addw    $32, %di
        loop    cmp_entry
        incw    cur_root
        decw    left_root
        jmp     next_root

found:
        movw    %es:26(%di), %ax        /* first cluster */
        movw    %ax, cluster
        movl    $0x20000, dest
        movw    $0, count

next_cluster:
        movw    cluster, %ax
        cmpw    $2, %ax
        jb      bad_chain
        cmpw    $0xFF8, %ax
        jae     load_done
        /* LBA = data_start + (cluster - 2) * spc */
        subw    $2, %ax
        movb    0x7C0D, %cl
        xorb    %ch, %ch
        mulw    %cx
        addw    data_start, %ax
        movw    %ax, cur_lba
        movb    0x7C0D, %al
        movb    %al, left_clus
sec_loop:
        movw    $0x0900, %ax
        movw    %ax, %es
        xorw    %bx, %bx
        movw    cur_lba, %ax
        call    read_lba
        jc      disk_error
        /* copy 512 bytes from 0x8000 to dest (dest < 1 MB) */
        pushw   %ds
        movl    dest, %eax
        movl    %eax, %ebx
        shrl    $4, %ebx
        movw    %bx, %es
        andw    $0x000F, %ax
        movw    %ax, %di
        movw    $0x0900, %ax
        movw    %ax, %ds
        xorw    %si, %si
        movw    $256, %cx
        rep movsw
        popw    %ds
        addl    $512, dest
        cmpl    $0xA0000, dest
        ja      too_big
        incw    cur_lba
        incw    count
        movw    count, %ax
        andw    $15, %ax
        jnz     1f
        movb    $'.', %al
        call    putc
1:      decb    left_clus
        jnz     sec_loop

        /* next cluster from FAT12 at 0x1000:0 */
        movw    cluster, %ax
        movw    %ax, %bx
        shrw    $1, %bx
        addw    %ax, %bx                /* bx = cluster + cluster/2 */
        pushw   %ds
        movw    $0x1000, %cx
        movw    %cx, %ds
        movw    (%bx), %dx
        popw    %ds
        testw   $1, %ax
        jz      even_cl
        movb    $4, %cl
        shrw    %cl, %dx
even_cl:
        andw    $0x0FFF, %dx
        movw    %dx, cluster
        jmp     next_cluster

load_done:
        cmpw    $0, count
        je      not_found
        movw    $msg_ok, %si
        call    puts

        /* Enable A20: check, fast A20 port 0x92, then 8042. */
        call    check_a20
        jnz     a20_done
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
        cli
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
        movzwl  count, %ecx
        shll    $7, %ecx                /* sectors * 128 longwords */
        movl    $0x20000, %esi
        movl    $0x100000, %edi
        cld
        rep movsl
        movl    $0x100000, %eax
        jmpl    *%eax

        .code16
/* read cx sectors starting at LBA ax to es:bx (one sector per call) */
read_multi:
        pushw   %cx
        pushw   %ax
        pushw   %bx
        call    read_lba
        popw    %bx
        popw    %ax
        popw    %cx
        jc      1f
        incw    %ax
        addw    $512, %bx
        loop    read_multi
        clc
1:      ret

/* read one sector LBA ax into es:bx */
read_lba:
        pushw   %bx
        xorw    %dx, %dx
        movw    $18, %cx
        divw    %cx
        movw    %dx, %cx
        incw    %cx
        xorw    %dx, %dx
        pushw   %cx
        movw    $2, %cx
        divw    %cx
        movb    %dl, %dh
        popw    %cx
        movb    %al, %ch
        popw    %bx
        movb    $3, retries
retry:
        movb    drive, %dl
        movw    $0x0201, %ax
        int     $0x13
        jnc     ok
        decb    retries
        jz      fail
        xorw    %ax, %ax
        movb    drive, %dl
        int     $0x13
        jmp     retry
fail:
        stc
        ret
ok:
        clc
        ret

putc:
        movb    $0x0E, %ah
        movw    $7, %bx
        int     $0x10
        ret
puts:
        lodsb
        testb   %al, %al
        jz      1f
        call    putc
        jmp     puts
1:      ret

check_a20:
        pushw   %es
        movw    $0xFFFF, %bx
        movw    %bx, %es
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

not_found:
        movw    $msg_nf, %si
        jmp     die
bad_chain:
        movw    $msg_bad, %si
        jmp     die
too_big:
        movw    $msg_big, %si
        jmp     die
disk_error:
        movw    $msg_err, %si
die:
        call    puts
halt:   cli
        hlt
        jmp     halt

drive:      .byte 0
retries:    .byte 0
fat_start:  .word 0
fat_secs:   .word 0
root_start: .word 0
root_secs:  .word 0
data_start: .word 0
cur_root:   .word 0
left_root:  .word 0
cluster:    .word 0
cur_lba:    .word 0
left_clus:  .byte 0
count:      .word 0
dest:       .long 0
name_kernel: .ascii "KERNEL  SYS"
msg_ok:  .asciz " OK\r\n"
msg_nf:  .asciz "\r\nKERNEL.SYS not found\r\n"
msg_bad: .asciz "\r\nBad FAT chain\r\n"
msg_big: .asciz "\r\nKERNEL.SYS too big\r\n"
msg_err: .asciz "\r\nDisk error\r\n"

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
