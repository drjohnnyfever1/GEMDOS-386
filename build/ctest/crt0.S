/* 386 PRG startup: basepage at 4(%esp); shrink TPA to the program size, call main, Pterm */
        .code32
        .text
        .globl _start
_start:
        movl    4(%esp), %ebx
        movl    %ebx, basepage
        movl    12(%ebx), %eax
        addl    20(%ebx), %eax
        addl    28(%ebx), %eax
        addl    $0x100, %eax
        pushl   %eax
        pushl   %ebx
        pushw   $0
        pushw   $0x4a
        int     $0x30
        addl    $12, %esp
        movl    %eax, shrink_res
        call    main
        pushw   %ax
        pushw   $0x4c
        int     $0x30
1:      jmp     1b
        .globl basepage
        .bss
basepage: .long 0
        .globl shrink_res
shrink_res: .long 0
