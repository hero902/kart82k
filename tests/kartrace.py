from drive import *
k = int(sys.argv[1]); boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130); shots = []
tap(B); tap(B); [tap(RIGHT, 4) for _ in range(k)]; [tap(DOWN, 4) for _ in range(k % 4)]; run(60); shots.append(shot())
tap(B); [tap(RIGHT, 4) for _ in range([0, 1, 8, 3, 5, 2][k])]; put("laps", 1); put("level", 1); tap(B, 4); cpu = []; late = 0
f = 0
while word("state") == 7 and f < 3000:
    b = pilot() if word("countdown") < 20 else []
    if P("item") and f % 50 == 0: b = b + [R2]
    run(1, b); f += 1; s = stats()
    if f > 20: cpu.append(s[1]); late += s[0] < 60
    if f in (100, 260, 420): shots.append(shot())
print("kart", k, "place", P("place"), "cpu max", max(cpu), "avg", sum(cpu) // len(cpu), "late", late)
sheet(shots, f"race{k}.png", 4)
