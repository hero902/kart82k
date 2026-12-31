import retro
from drive import *
card = open(SRC + "Kart82K.mcd", "rb").read()
boot(SRC + "kart-packed.exe", card, analog=True); run(130); S = lambda: word("state"); res = {}; shots = []
def snap(): shots.append(shot())
def by(name, off): return retro.C.string_at(retro.ram + sym[name] + off, 1)[0]
def down(n): [tap(DOWN, 4) for _ in range(n)]
tap(B); tap(B); snap(); tap(SQUARE, 30); res["paint opens"] = S() == 12
tap(RIGHT, 5); tap(RIGHT, 5); tap(RIGHT, 5); down(1); [tap(RIGHT, 4) for _ in range(8)]; down(1); [tap(RIGHT, 4) for _ in range(9)]; down(1); [tap(RIGHT, 4) for _ in range(3)]; down(1); [tap(RIGHT, 4) for _ in range(4)]; down(1); [tap(RIGHT, 3) for _ in range(6)]; run(60); snap()
paint1 = [by("paint", i) for i in range(6)]
down(2); tap(B, 40); res["paint done"] = S() == 2; snap(); tap(TRI, 20)
down(4); tap(B); res["options"] = S() == 5; snap(); tap(B); snap()
down(1); tap(LEFT); tap(LEFT); res["opponents 3"] = by("setup", 6) == 3; tap(TRI)
res["cursor kept"] = word("cursor") == 0; down(1); tap(B); snap(); [tap(LEFT, 3) for _ in range(4)]; res["music 6"] = by("setup", 0) == 6; down(3); tap(RIGHT); res["mph"] = by("setup", 3) == 1; tap(TRI)
down(1); tap(B); res["controls page"] = S() == 15
axes[0][(0, 0)] = 5200; run(10); v0 = word("pads", 4)
print("custom raw", v0, "deadzone", by("controls", 8)); 
[tap(LEFT, 3) for _ in range(3)]; res["deadzone 0"] = by("controls", 8) == 0; down(1); [tap(RIGHT, 3) for _ in range(3)]; res["sense 130"] = by("controls", 9) == 130; axes[0][(0, 0)] = 20000; axes[0][(0, 1)] = -9000; run(6); snap(); axes[0].clear(); run(4)
down(4); tap(B); res["buttons page"] = S() == 16; snap()
tap(B, 10); snap(); tap(R1, 10); res["gas=R1"] = by("controls", 0) == 11; res["swap up=X"] = by("controls", 6) == 14
down(1); tap(B, 8); tap(START, 8); res["cancel"] = by("controls", 1) == 8; snap()
tap(TRI); tap(TRI); tap(TRI, 60); res["main"] = S() == 1
saved = read_card(); open("custom.mcd", "wb").write(saved)
tap(UP, 4); tap(UP, 4); [tap(UP, 4) for _ in range(2)]; tap(B); tap(B); put("laps", 1); tap(B, 4)
while word("countdown") >= 20: run(1)
run(60, [B]); a = P("speed") >> 8; run(80, [R1]); b = P("speed") >> 8
res["X no longer gas"] = a == 0; res["R1 is gas"] = b > 15; res["race opponents"] = word("rival_count") == 3; run(60, [R1]); snap()
print("custom", "ALL OK" if all(res.values()) else "FAIL", res); print("custom paint", paint1)
sheet(shots, "custom.png", 4)
