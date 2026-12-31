    .set noreorder
    .section .text.start
    .global _start
_start:
    lui   $t0, 0x4000
    mtc0  $t0, $12
    nop
    nop
    la    $sp, 0x801ffff0
    la    $t0, __bss_start
    la    $t1, __bss_end
1:  sltu  $t2, $t0, $t1
    beqz  $t2, 2f
    nop
    sw    $0, 0($t0)
    b     1b
    addiu $t0, $t0, 4
2:  jal   main
    nop
3:  b     3b
    nop
