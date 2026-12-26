/*
 * gem386.S - GEM386.EXE: boot GEMDOS 386 from MS-DOS / FreeDOS.
 *
 * 16-bit real-mode MZ program, pure 80386 code (no 486+ instructions,
 * no x87).  Built by build/mkdosload.sh: the code is linked at 0 and the
 * MZ header (no relocations) is prepended, so every offset in the code
 * is relative to the load segment, which is CS = DS = SS on entry.
 *
 *   GEM386                 loads GEM386.SYS from the current directory
 *   GEM386 C:\GEM386\CLI.SYS loads the named kernel file
 *
 * The default name is GEM386.SYS so it never collides with FreeDOS's own
 * C:\KERNEL.SYS on a shared DOS partition.
 *
 * Steps: refuse V86 (EMM386 etc.), open and size the kernel, enable A20,
 * read it in 16 KiB chunks and copy each chunk to extended memory with a
 * brief protected-mode copy (interrupts off).  The chunks go to a staging
 * area above the kernel's final home when extended memory is large enough,
 * so the HMA (used by DOS=HIGH) is only overwritten after the last DOS
 * call.  Then: interrupts off, PICs masked, flat GDT, PE=1, 32-bit code,
 * move the kernel down to 0x100000 if staged, jump to 0x100000 with flat
 * selectors 0x08/0x10 - the same state boot.S leaves for the kernel.
 */
        .code16
        .text
        .globl _start
_start:
        cld
        pushw   %ds                     /* PSP */
        movw    %cs, %ax
        movw    %ax, %ds                /* DS = CS for our variables */

        /* linear base of our load segment */
        xorl    %eax, %eax
        movw    %cs, %ax
        shll    $4, %eax
        movl    %eax, seg_base

        /* ---- command line: PSP:80h length, PSP:81h text, DS = PSP ---- */
        movw    %cs, %ax
        movw    %ax, %es
        movw    $default_name, %si
        movw    $filename, %di
        movw    %cs, %ax
        movw    %ax, %ds
        call    strcpy_cs
        popw    %ds                     /* PSP again for the command tail */
        movzbw  0x80, %cx
        movw    $0x81, %si
        jcxz    args_done
skip_sp:
        movb    (%si), %al
        cmpb    $' ', %al
        je      1f
        cmpb    $9, %al
        jne     2f
1:      incw    %si
        loop    skip_sp
        jmp     args_done
2:      cmpb    $0x0D, %al
        je      args_done
        cmpb    $'/', %al               /* GEM386 /? : show usage */
        jne     3f
        movw    %cs, %ax
        movw    %ax, %ds
        jmp     usage
3:      movw    $filename, %di
        xorw    %bx, %bx
arg_copy:
        movb    (%si), %al
        cmpb    $0x0D, %al
        je      arg_end
        cmpb    $' ', %al
        je      arg_end
        cmpb    $9, %al
        je      arg_end
        movb    %al, %cs:(%di)
        incw    %di
        incw    %si
        incw    %bx
        cmpw    $78, %bx
        jae     arg_end
        loop    arg_copy
arg_end:
        testw   %bx, %bx
        jz      args_done
        movb    $0, %cs:(%di)
args_done:
        movw    %cs, %ax
        movw    %ax, %ds
        movw    %ax, %es

        /* ---- CPU must be in real mode (PE = 0) ---- */
        smsww   %ax
        testb   $1, %al
        jnz     err_v86

        movw    $msg_banner, %si
        call    puts

        /* ---- open kernel, read-only ---- */
        movw    $filename, %dx
        movw    $0x3D00, %ax
        int     $0x21
        jc      err_open
        movw    %ax, handle

        /* size = seek to end */
        movw    handle, %bx
        xorw    %cx, %cx
        xorw    %dx, %dx
        movw    $0x4202, %ax
        int     $0x21
        jc      err_read
        movw    %ax, ksize
        movw    %dx, ksize+2
        /* back to start */
        movw    handle, %bx
        xorw    %cx, %cx
        xorw    %dx, %dx
        movw    $0x4200, %ax
        int     $0x21
        jc      err_read

        movl    ksize, %eax
        testl   %eax, %eax
        jz      err_empty
        cmpl    $0x00700000, %eax       /* 7 MiB max */
        ja      err_big

        /* ---- extended memory size (KiB above 1 MiB) ---- */
        clc
        movb    $0x88, %ah
        int     $0x15
        jnc     1f
        xorw    %ax, %ax
1:      movzwl  %ax, %eax
        shll    $10, %eax
        movl    %eax, ext_bytes

        /* staging: above the kernel image if there is room */
        movl    ksize, %eax
        addl    $4095, %eax
        andl    $0xFFFFF000, %eax
        movl    %eax, %ebx
        addl    ksize, %ebx             /* aligned size + size */
        addl    $0x10000, %ebx
        cmpl    ext_bytes, %ebx
        ja      no_stage
        addl    $0x100000, %eax
        movl    %eax, stage_base
        jmp     stage_done
no_stage:
        movl    ext_bytes, %eax
        testl   %eax, %eax
        jz      1f                      /* unknown: try anyway */
        cmpl    ksize, %eax
        jb      err_mem
1:      movl    $0x100000, stage_base
stage_done:

        /* ---- enable A20 ---- */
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
        call    check_a20
        jz      err_a20
a20_done:

        /* prepare protected-mode addresses */
        movl    seg_base, %eax
        addl    $gdt, %eax
        movl    %eax, gdt_desc+2
        movl    seg_base, %eax
        addl    $buffer, %eax
        movl    %eax, src_lin
        movl    stage_base, %eax
        movl    %eax, dst_lin
        movw    %cs, rm_cs
        movw    %cs, pm_rmjump+4        /* real-mode CS for the way back */
        /* Flat CS (base 0): the protected-mode entry offset is linear. */
        movl    seg_base, %eax
        addl    $pm_entry, %eax
        movl    %eax, pm_entry_ptr
        /* descriptors 0x18/0x20: loader data/code, base = seg_base */
        movl    seg_base, %eax
        movw    %ax, gdt_loader+2
        movw    %ax, gdt_code16+2
        shrl    $16, %eax
        movb    %al, gdt_loader+4
        movb    %ah, gdt_loader+7
        movb    %al, gdt_code16+4
        movb    %ah, gdt_code16+7

        movw    $msg_loading, %si
        call    puts
        movw    $filename, %si
        call    puts

        /* ---- read and copy loop ---- */
        movl    ksize, %eax
        movl    %eax, left
read_loop:
        movl    left, %eax
        testl   %eax, %eax
        jz      read_done
        cmpl    $CHUNK, %eax
        jbe     1f
        movl    $CHUNK, %eax
1:      movw    %ax, %cx
        movw    handle, %bx
        movw    $buffer, %dx
        movb    $0x3F, %ah
        int     $0x21
        jc      err_read
        testw   %ax, %ax
        jz      err_read                /* unexpected EOF */
        movzwl  %ax, %eax
        movl    %eax, chunk_len

        call    pm_copy                 /* buffer -> dst_lin */

        movl    chunk_len, %eax
        addl    %eax, dst_lin
        subl    %eax, left
        movb    $'.', %al
        call    putc
        jmp     read_loop
read_done:
        movw    handle, %bx
        movb    $0x3E, %ah
        int     $0x21
        movw    $msg_ok, %si
        call    puts

        /* ---- final switch ---- */
        cli
        movb    $0xFF, %al
        outb    %al, $0x21
        outb    %al, $0xA1
        movb    $1, final
        call    enter_pm
        .code32
pm_final:
        movl    stage_base, %esi
        cmpl    $0x100000, %esi
        je      1f
        movl    ksize, %ecx             /* DS still loader segment */
        movw    $0x10, %ax              /* flat DS for the move */
        movw    %ax, %ds
        movl    $0x100000, %edi
        movl    %ecx, %edx
        shrl    $2, %ecx
        cld
        rep movsl
        movl    %edx, %ecx
        andl    $3, %ecx
        rep movsb
1:      movl    $0x100000, %eax
        jmpl    *%eax

/* ------------------------------------------------------------------ */
        .code16
/* copy chunk_len bytes from src_lin to dst_lin via protected mode */
pm_copy:
        pushfw
        cli
        movb    $0, final
        movw    $after_copy, ret_ip
        jmp     enter_pm
after_copy:
        popfw
        ret

/* enter 32-bit protected mode; returns to real mode unless final */
enter_pm:
        movw    %ss, saved_ss
        movw    %sp, saved_sp
        lgdtl   gdt_desc
        movl    %cr0, %eax
        orl     $1, %eax
        movl    %eax, %cr0
        ljmpl   *pm_entry_ptr

        .code32
pm_entry:
        /* DS = loader segment (base seg_base): offsets of our variables.
         * ES = flat 4 GiB for extended memory. */
        movw    $0x18, %ax
        movw    %ax, %ds
        movw    $0x10, %ax
        movw    %ax, %es
        movw    %ax, %fs
        movw    %ax, %gs
        movw    %ax, %ss
        cmpb    $0, final
        jne     pm_final

        movl    $buffer, %esi           /* DS-relative source */
        movl    dst_lin, %edi           /* linear destination */
        movl    chunk_len, %ecx
        movl    %ecx, %edx
        shrl    $2, %ecx
        cld
        rep movsl
        movl    %edx, %ecx
        andl    $3, %ecx
        rep movsb

        /* back to real mode: first to 16-bit protected mode (CS 0x20,
         * base = seg_base) so the real-mode CS reload is 16-bit. */
        ljmpl   *pm_p16jump
        .code16
pm_16:
        movl    %cr0, %eax
        andl    $0xFFFFFFFE, %eax
        movl    %eax, %cr0
        ljmpl   *pm_rmjump              /* DS base = seg_base */
        .code16
pm_real:
        movw    %cs, %ax
        movw    %ax, %ds
        movw    saved_ss, %ss
        movw    saved_sp, %sp
        jmp     *ret_ip                 /* back to the real-mode caller */
pm_real_unused:
        movw    %cs, %ax
        movw    %ax, %ds
        movw    %ax, %es
        movw    saved_ss, %ss
        movw    saved_sp, %sp
        popfw
        ret

        .code16
strcpy_cs:                              /* ds:si -> cs:di, asciz */
        lodsb
        movb    %al, %cs:(%di)
        incw    %di
        testb   %al, %al
        jnz     strcpy_cs
        ret

putc:
        pushw   %bx
        movb    $0x0E, %ah
        movw    $7, %bx
        int     $0x10
        popw    %bx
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

usage:
        movw    $msg_usage, %si
        jmp     fail
err_v86:
        movw    $msg_v86, %si
        jmp     fail
err_open:
        movw    $msg_open, %si
        call    puts
        movw    $filename, %si
        call    puts
        movw    $msg_crlf, %si
        jmp     fail
err_read:
        movw    handle, %bx
        movb    $0x3E, %ah
        int     $0x21
        movw    $msg_read, %si
        jmp     fail
err_empty:
        movw    $msg_empty, %si
        jmp     fail
err_big:
        movw    $msg_big, %si
        jmp     fail
err_mem:
        movw    $msg_mem, %si
        jmp     fail
err_a20:
        movw    $msg_a20, %si
fail:
        call    puts
        movw    $0x4C01, %ax
        int     $0x21

        .balign 4
CHUNK = 16384
handle:     .word 0
ksize:      .long 0
left:       .long 0
chunk_len:  .long 0
ext_bytes:  .long 0
seg_base:   .long 0
stage_base: .long 0
src_lin:    .long 0
dst_lin:    .long 0
saved_ss:   .word 0
saved_sp:   .word 0
final:      .byte 0
rm_cs:      .word 0
pm_rmjump:  .long pm_real
            .word 0                     /* patched: real-mode CS */
ret_ip:     .word 0
pm_entry_ptr: .long 0                   /* patched: linear pm_entry */
            .word 0x08
pm_p16jump: .long pm_16                 /* offset within loader segment */
            .word 0x20
            .word 0x08

        .balign 8
gdt:
        .quad   0
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x9A, 0xCF, 0x00
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x92, 0xCF, 0x00
        /* 0x18: loader data, base patched with seg_base, 64 KiB, 32-bit */
gdt_loader:
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x92, 0x40, 0x00
        /* 0x20: loader 16-bit code, base patched with seg_base, 64 KiB */
gdt_code16:
        .word   0xFFFF, 0x0000
        .byte   0x00, 0x9A, 0x00, 0x00
gdt_end:
gdt_desc:
        .word   gdt_end - gdt - 1
        .long   0                       /* patched: linear base */

default_name: .asciz "GEM386.SYS"
msg_banner:  .asciz "GEM386: DOS loader for GEMDOS 386\r\n"
msg_loading: .asciz "Loading "
msg_ok:      .asciz " OK\r\n"
msg_usage:   .asciz "Usage: GEM386 [kernel-file]   (default GEM386.SYS)\r\n"
msg_v86:     .asciz "GEM386 requires real mode (boot without EMM386/memory managers).\r\n"
msg_open:    .asciz "GEM386: cannot open kernel file "
msg_read:    .asciz "\r\nGEM386: error reading kernel file\r\n"
msg_empty:   .asciz "GEM386: kernel file is empty\r\n"
msg_big:     .asciz "GEM386: kernel file too large\r\n"
msg_mem:     .asciz "GEM386: not enough extended memory\r\n"
msg_a20:     .asciz "GEM386: cannot enable A20\r\n"
msg_crlf:    .asciz "\r\n"

        .balign 16
filename:    .space 96
        .balign 4
buffer:      .space CHUNK
        .balign 16
stack_bottom:
        .space 2048
stack_top:
