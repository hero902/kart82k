import lzma, struct, subprocess, sys

raw = open(sys.argv[1], "rb").read()
assert len(raw) < 0xF0000
best = None
for lc in range(4):
    for pb in range(3):
        f = [{"id": lzma.FILTER_LZMA1, "dict_size": 1 << 20, "lc": lc, "lp": 0, "pb": pb,
              "mode": lzma.MODE_NORMAL, "nice_len": 273, "mf": lzma.MF_BT4, "depth": 1000}]
        out = lzma.compress(raw, format=lzma.FORMAT_RAW, filters=f)
        if not best or len(out) < len(best[0]):
            best = out, lc, pb
data, lc, pb = best
open("game.lzma", "wb").write(struct.pack("<I", len(raw)) + data[1:] + bytes(8))

cc = "mipsel-linux-gnu-"
subprocess.run([cc + "gcc", "-O2", "-march=r3000", "-mabi=32", "-msoft-float", "-mno-abicalls", "-fno-pic", "-G0",
                "-ffreestanding", "-nostdlib", "-Wl,--build-id=none", "-T", "stub.ld", "-DLC=%d" % lc, "-DPB=%d" % pb,
                "stub.s", "unpack.c", "-o", "stub.elf"], check=True)
subprocess.run([cc + "objcopy", "-O", "binary", "-R", ".bss", "stub.elf", "stub.bin"], check=True)
exe = open("stub.bin", "rb").read()
exe += bytes(-len(exe) % 2048)
head = bytearray(2048)
head[:8] = b"PS-X EXE"
for off, val in ((0x10, 0x80100000), (0x18, 0x80100000), (0x1C, len(exe)), (0x30, 0x801FFF00)):
    struct.pack_into("<I", head, off, val)
open(sys.argv[2], "wb").write(head + exe)
print("unpacked", len(raw), "packed", len(data), "exe", len(exe), "card", 80 * 128 + len(exe))
