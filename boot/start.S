# SPDX-License-Identifier: GPL-3.0-or-later
    .section .head, "ax"
    .option norvc
    .globl _start
_start:
    j   reset
    .rept 15
    nop
    .endr
    .option rvc
    .text
reset:
    csrci mstatus, 8
    .option push
    .option norelax
    la  gp, __global_pointer$
    .option pop
    la  sp, _stack_top
    la  a0, _data_load
    la  a1, _data
    la  a2, _edata
1:  bgeu a1, a2, 2f
    lw  t0, 0(a0)
    sw  t0, 0(a1)
    addi a0, a0, 4
    addi a1, a1, 4
    j   1b
2:  la  a1, _bss
    la  a2, _ebss
3:  bgeu a1, a2, 4f
    sw  zero, 0(a1)
    addi a1, a1, 4
    j   3b
4:  li  t0, 0x1f
    csrw 0xbc0, t0
    csrw 0x804, zero
    call boot_main
5:  j   5b
