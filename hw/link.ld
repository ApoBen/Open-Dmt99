/* SPDX-License-Identifier: GPL-3.0-or-later */
ENTRY(_start)
MEMORY {
    FLASH (rx) : ORIGIN = 0x6400, LENGTH = 0x34000 - 0x6400
    RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}
_stack_size = 6K;
_stack_top = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
    .text : { KEEP(*(.head)) *(.text .text.*) *(.rodata .rodata.* .srodata .srodata.*) . = ALIGN(4); } > FLASH
    .data : ALIGN(4) { _data = .; __global_pointer$ = . + 0x800; *(.ramfunc .ramfunc.*) *(.data .data.* .sdata .sdata.*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
    _data_load = LOADADDR(.data);
    .bss (NOLOAD) : ALIGN(4) { _bss = .; *(.bss .bss.* .sbss .sbss.* COMMON) . = ALIGN(4); _ebss = .; } > RAM
    ASSERT(_ebss + _stack_size <= _stack_top, "RAM yetmiyor")
    /DISCARD/ : { *(.eh_frame*) *(.comment) *(.riscv.attributes) *(.note*) }
}
