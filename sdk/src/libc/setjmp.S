/* setjmp.S - i386 setjmp/longjmp.
 * jmp_buf layout (longs): 0 ebx, 1 esi, 2 edi, 3 ebp, 4 esp (after ret),
 * 5 return eip. */
        .code32
        .text
        .globl setjmp
        .globl _setjmp
        .type setjmp, @function
setjmp:
_setjmp:
        movl    4(%esp), %eax
        movl    %ebx, 0(%eax)
        movl    %esi, 4(%eax)
        movl    %edi, 8(%eax)
        movl    %ebp, 12(%eax)
        leal    4(%esp), %ecx
        movl    %ecx, 16(%eax)
        movl    (%esp), %ecx
        movl    %ecx, 20(%eax)
        xorl    %eax, %eax
        ret

        .globl longjmp
        .globl _longjmp
        .type longjmp, @function
longjmp:
_longjmp:
        movl    4(%esp), %edx
        movl    8(%esp), %eax
        testl   %eax, %eax
        jnz     1f
        incl    %eax
1:      movl    0(%edx), %ebx
        movl    4(%edx), %esi
        movl    8(%edx), %edi
        movl    12(%edx), %ebp
        movl    16(%edx), %esp
        jmp     *20(%edx)
