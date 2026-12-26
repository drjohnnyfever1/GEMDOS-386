/*
 * setjmp386.S - setjmp/longjmp for the 386.
 *
 * Written in assembly so the compiler cannot add a stack frame or put the
 * jmp_buf pointer in a register the routine overwrites.  (The earlier C
 * version with inline asm did both: gcc kept the jmp_buf pointer in eax,
 * the asm loaded the stack pointer into eax, and the saved-esp store then
 * wrote over setjmp's own return address, so setjmp "returned" into the
 * stack.  That was the page fault after blkdev_boot().)
 *
 * jmp_buf layout (long words): 0 ebx, 1 esi, 2 edi, 3 ebp, 4 esp after
 * return, 5 return address.
 */
        .code32
        .text
        .globl setjmp
setjmp:
        movl    4(%esp), %edx           /* env */
        movl    %ebx, 0(%edx)
        movl    %esi, 4(%edx)
        movl    %edi, 8(%edx)
        movl    %ebp, 12(%edx)
        leal    4(%esp), %eax
        movl    %eax, 16(%edx)
        movl    (%esp), %eax
        movl    %eax, 20(%edx)
        xorl    %eax, %eax
        ret

        .globl longjmp
longjmp:
        movl    4(%esp), %edx           /* env */
        movl    8(%esp), %eax           /* val */
        testl   %eax, %eax
        jnz     1f
        movl    $1, %eax
1:      movl    0(%edx), %ebx
        movl    4(%edx), %esi
        movl    8(%edx), %edi
        movl    12(%edx), %ebp
        movl    16(%edx), %esp
        jmp     *20(%edx)
