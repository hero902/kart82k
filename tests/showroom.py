import retro
from drive import *
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130); tap(B); tap(B, 30); shots = []
for k in range(6):
    out = Image.new("RGB", (160 * 5, 110))
    for n in range(5):
        want = (1720, 300, 2250, 1200, 700)[n]
        while abs(word("ticks") * 18 % 4096 - want) > 12: run(1)
        out.paste(shot().crop((80, 42, 240, 152)), (160 * n, 0))
        tap(DOWN, 2)
        if n == 4: shots.append(out)
    tap(RIGHT, 4)
sheet(shots, "karts.png", 1, 2)
