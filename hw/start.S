# SPDX-License-Identifier: GPL-3.0-or-later
# Dosyanın başı 0x6400'e yüklenir: atlama, 12 nop, ebreak, 0x38'de kesme tablosu.
    .section .head, "ax"
    .option norvc
    .globl _start
_start:
    j   reset
    .rept 12
    nop
    .endr
    ebreak
vectors:
    .word _start
    .rept 52                # 1..52
    .word fault
    .endr
    .word usart1_irq        # 53
    .rept 50                # 54..103
    .word fault
    .endr
    .option rvc
    .text
reset:
    csrci mstatus, 8        # kesmeler kapalı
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
4:  li  t0, 0x1f            # WCH: boru hattı ve dallanma tahmini açık (orijinaldeki değer)
    csrw 0xbc0, t0
    csrw 0x804, zero        # WCH donanım yığını kapalı: kesmeler standart giriş kodunu kullanır
    la  t0, vectors
    ori t0, t0, 3           # tabloda mutlak adresler var
    csrw mtvec, t0
    # Güncelleme bölümü buraya bir kesmenin içinden atlar. mret ile çıkılmazsa
    # o kesme etkin kalır ve başka hiçbir kesme gelmez.
    li  t0, 0x80            # mret sonrasında kesmeler kapalı kalsın, sys_init açar
    csrc mstatus, t0
    li  t0, 0x1800
    csrs mstatus, t0
    la  t0, main
    csrw mepc, t0
    mret
fault:                      # beklenmeyen kesme: bekçi zamanlayıcı yeniden başlatır
    j   fault

# Kesme sarmalayıcısı: C işlevinin bozabileceği yazmaçları saklar.
    .macro irq name, fn
\name:
    addi sp, sp, -64
    sw  ra, 0(sp)
    sw  t0, 4(sp)
    sw  t1, 8(sp)
    sw  t2, 12(sp)
    sw  t3, 16(sp)
    sw  t4, 20(sp)
    sw  t5, 24(sp)
    sw  t6, 28(sp)
    sw  a0, 32(sp)
    sw  a1, 36(sp)
    sw  a2, 40(sp)
    sw  a3, 44(sp)
    sw  a4, 48(sp)
    sw  a5, 52(sp)
    sw  a6, 56(sp)
    sw  a7, 60(sp)
    call \fn
    lw  ra, 0(sp)
    lw  t0, 4(sp)
    lw  t1, 8(sp)
    lw  t2, 12(sp)
    lw  t3, 16(sp)
    lw  t4, 20(sp)
    lw  t5, 24(sp)
    lw  t6, 28(sp)
    lw  a0, 32(sp)
    lw  a1, 36(sp)
    lw  a2, 40(sp)
    lw  a3, 44(sp)
    lw  a4, 48(sp)
    lw  a5, 52(sp)
    lw  a6, 56(sp)
    lw  a7, 60(sp)
    addi sp, sp, 64
    mret
    .endm
    irq usart1_irq, usart1_c
