    .section .text.start
    .globl _start
_start:
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    li sp, 0x407FFEF0
    call main
    li a7, 93
    ecall
1:  j 1b
