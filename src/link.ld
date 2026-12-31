ENTRY(_start)
SECTIONS
{
    . = 0x80010000;
    .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) *(.data*) *(.sdata*) . = ALIGN(4); }
    .bss  : { . = ALIGN(4); __bss_start = .; *(.sbss*) *(.bss*) *(.scommon) *(COMMON) . = ALIGN(4); __bss_end = .; }
    /DISCARD/ : { *(.MIPS.abiflags) *(.reginfo) *(.pdr) *(.gnu.attributes) *(.comment) }
}
