    .set noreorder
    .section .text.start
    .global _start
_start:
    mtc0  $0, $12
    nop
    nop
    li    $sp, 0x801ffff0
    lui   $a0, 0x8001
    jal   unpack
    nop
    li    $t2, 0xa0
    jalr  $t2
    li    $t1, 0x44
    lui   $t0, 0x8001
    jr    $t0
    nop

    .section .rodata
    .align 2
    .global packed
packed:
    .incbin "game.lzma"
