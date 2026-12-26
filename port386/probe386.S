/*
 * probe386.S - check_read_byte() with recovery from a page fault.
 *
 * EmuTOS probes Atari hardware addresses with check_read_byte().  On the
 * PC those addresses are not mapped, so the read causes a page fault.
 * While probe_active is set, the page fault handler resumes at
 * check_read_recover, and the function returns 0.
 */
        .code32
        .text
        .globl check_read_byte
check_read_byte:
        movl    $1, probe_active
        movl    4(%esp), %eax
        movzbl  (%eax), %eax
        movl    $0, probe_active
        movl    $1, %eax
        ret
        .globl check_read_recover
check_read_recover:
        movl    $0, probe_active
        xorl    %eax, %eax
        ret

        .bss
        .globl probe_active
probe_active:
        .long 0
