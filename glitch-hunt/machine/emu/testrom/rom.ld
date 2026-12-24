OUTPUT_ARCH(mips)
ENTRY(_start)
SECTIONS
{
    . = 0x80000400;
    .text : { *(.text.start) *(.text*) *(.rodata*) *(.data*) *(.sdata*) *(.lit4) *(.lit8) }
    .bss  : { *(.bss*) *(.sbss*) *(COMMON) }
    /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.comment) *(.gnu.attributes) *(.note*) *(.eh_frame*) *(.mdebug*) }
}
