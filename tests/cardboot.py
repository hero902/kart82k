import os
from drive import *
import retro

LOADER = """
    .set noreorder
    .global _start
_start:
    li $a0, 1
    li $t2, 0xb0
    jalr $t2
    li $t1, 0x4a
    li $t2, 0xb0
    jalr $t2
    li $t1, 0x4b
    la $t0, stage1
    li $t3, 0x80008000
    li $t4, 32
1:  lw $t5, 0($t0)
    addiu $t0, $t0, 4
    sw $t5, 0($t3)
    addiu $t4, $t4, -1
    bnez $t4, 1b
    addiu $t3, $t3, 4
    li $t2, 0xa0
    jalr $t2
    li $t1, 0x44
    li $gp, 0xa0010ff0
    li $t0, 0x80008000
    jr $t0
    li $v0, 1
    .align 4
stage1:
    .byte %s
"""
path = sys.argv[1] if len(sys.argv) > 1 else SRC + "Kart82K.mcd"
card = open(path, "rb").read()
start = card.index(b"FREEPSXBOOT FASTLOAD PAYLOAD", 64 * 128) // 128 + 1
exe = open(SRC + "kart-packed.exe", "rb").read()[2048:]
raw = open(SRC + "kart.bin", "rb").read()

open("loader.s", "w").write(LOADER % ",".join(str(b) for b in card[16 * 128:17 * 128]))
cc = "mipsel-linux-gnu-"
subprocess.run([cc + "gcc", "-march=r3000", "-mabi=32", "-msoft-float", "-mno-abicalls", "-fno-pic", "-G0", "-nostdlib",
                "-Wl,-Ttext=0x80180000,--build-id=none,-e,_start", "loader.s", "-o", "loader.elf"], check=True)
subprocess.run([cc + "objcopy", "-O", "binary", "-j", ".text", "loader.elf", "loader.bin"], check=True)
code = open("loader.bin", "rb").read()
code += bytes(-len(code) % 2048)
head = bytearray(2048)
head[:8] = b"PS-X EXE"
for off, val in ((0x10, 0x80180000), (0x18, 0x80180000), (0x1C, len(code)), (0x30, 0x801FFF00)):
    struct.pack_into("<I", head, off, val)
open("loader.exe", "wb").write(head + code)

intact = card[start * 128:start * 128 + len(exe)] == exe
boot("loader.exe", card)
for second in range(1, 60):
    run(60)
    if word("ticks") > 0 and C.string_at(retro.ram + 0x10000, 4096) == raw[:4096]:
        break
run(120)
ok = intact and word("ticks") > 0 and word("state") == 0 and word("save_state") == 1 and level() > 0
print("card", "ALL OK" if ok else "FAIL", "size", start * 128 + len(exe), "booted after", second, "s", os.path.basename(path))
