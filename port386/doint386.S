/*
 * doint386.S - LONG do_int(const UBYTE *buf, int vec)
 *
 * Copies the 32-byte packed argument buffer onto the caller's own stack,
 * points esp at it and issues int 0x30 (GEMDOS), 0x31 (BIOS) or 0x32
 * (XBIOS).  The entry code finds the buffer at the caller's esp (saved
 * user esp for ring 3, just above the iret frame for ring 0).
 * The caller's esp is kept in ebp, which the kernel entry paths restore.
 */
        .code32
        .text
        .globl do_int
do_int:
        pushl   %ebp
        pushl   %esi
        pushl   %edi
        movl    %esp, %ebp
        movl    16(%ebp), %esi          /* buf */
        subl    $40, %esp
        movl    %esp, %edi
        andl    $-4, %edi
        movl    %edi, %esp              /* esp -> aligned buffer copy */
        movl    $8, %ecx
        cld
        rep     movsl
        movl    20(%ebp), %ecx          /* vec */
        cmpl    $0x30, %ecx
        je      1f
        cmpl    $0x31, %ecx
        je      2f
        int     $0x32
        jmp     3f
1:      int     $0x30
        jmp     3f
2:      int     $0x31
3:      movl    %ebp, %esp
        popl    %edi
        popl    %esi
        popl    %ebp
        ret
