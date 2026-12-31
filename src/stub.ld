ENTRY(_start)
SECTIONS
{
    . = 0x80100000;
    .text : { *(.text.start) *(.text*) *(.rodata*) *(.data*) }
    .bss : { *(.sbss*) *(.bss*) *(COMMON) }
    /DISCARD/ : { *(.MIPS.abiflags) *(.reginfo) *(.pdr) *(.gnu.attributes) *(.comment) }
}
