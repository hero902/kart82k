from drive import *
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130); out = []
tap(B); tap(B, 30); k = int(sys.argv[1]); [tap(RIGHT, 4) for _ in range(k)]
row = Image.new("RGB", (4 * 180, 110))
for n, want in enumerate((1750, 2048, 2250, 3000)):
    while abs(word("ticks") * 18 % 4096 - want) > 12: run(1)
    row.paste(shot().crop((70, 48, 250, 158)), (n * 180, 0))
tap(B); tap(B, 4)
while word("countdown") >= 20: run(1)
for f in range(170): run(1, pilot())
row2 = Image.new("RGB", (4 * 180, 110))
for n, keys in enumerate(([], [LEFT], [RIGHT], [RIGHT, CROSS])):
    run(14, keys); row2.paste(shot().crop((70, 130, 250, 240)), (n * 180, 0)); run(30, pilot())
sheet([row, row2], f"steer{k}.png", 1, 2)
