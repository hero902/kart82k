import composite
from drive import *
name = sys.argv[1]; opt = sys.argv[2:]
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130); shots = {}
for o in opt: put(o.split("=")[0], int(o.split("=")[1]))
load = []
tap(B, 40); shots["menu"] = shot(); tap(B, 60); shots["kart"] = shot()
tap(B, 40); shots["track"] = shot(); put("laps", 1); tap(B, 4)
while word("countdown") >= 20: run(1)
run(200, pilot()); shots["race"] = shot()
for t in (1, 3):
    tap(START); tap(DOWN, 6); tap(DOWN, 6); tap(B, 40); tap(B); tap(B, 30); [tap(RIGHT, 6) for _ in range(t if t == 1 else 2)]; tap(B, 4)
    while word("countdown") >= 20: run(1)
    for _ in range(260): run(1, pilot())
    shots["race%d" % t] = shot()
for k, s in shots.items():
    s = s.convert("RGB"); s.save(f"tv_{name}_{k}.png"); composite.picture(s).save(f"tv_{name}_{k}_tv.png")
    print("tv", name, k, s.size, "gpu", stats(), "shimmer %.2f" % composite.shimmer(s))
o = Image.new("RGB", (1920, 1440))
for n, k in enumerate(("race", "menu", "race1", "kart")): o.paste(Image.open(f"tv_{name}_{k}_tv.png").resize((960, 720)), (n % 2 * 960, n // 2 * 720))
o.save(f"tv_{name}.png")
