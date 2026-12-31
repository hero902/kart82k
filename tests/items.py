from drive import *
boot(SRC + "kart-packed.exe"); start_quick(0, 5)
for f in range(700): run(1, pilot() if word("countdown") < 20 else [])
names = ["", "TURBO", "SHIELD", "OIL", "ROCKET", "ZAP", "TRIPLE"]
shots = []
def rv(i, f, v): put("rivals", v, (i * len(RF) + RF.index(f)) * 4)
def go(n, extra=()):
    for _ in range(n): run(1, pilot() + list(extra))
def mine(): return ((P("lap") - 1) * 256 + P("seg")) << 8
for it in range(1, 7):
    for i in range(5): rv(i, "s", mine() + (900 + 700 * i if it != 3 else -700 - 500 * i)); rv(i, "lane", P("lateral")); rv(i, "goal", P("lateral")); rv(i, "spin", 0); rv(i, "wait", 9999)
    setp("shield", 0); setp("boost", 0); setp("spin", 0); setp("item", it); setp("charges", 3 if it == 6 else 1)
    v0 = P("speed") >> 8
    run(1, pilot() + [R2]); seen = 0; mx = 0; oil = 0
    for f in range(160):
        run(1, pilot()); seen |= sum((RV(i, "spin") > 0) << i for i in range(5)); mx = max(mx, P("speed") >> 8); 
        if f == 9: shots.append(shot())
    print("item", names[it], "speed", v0, "->", mx, "rivals hit", bin(seen).count("1"), "left", P("item"), P("charges"))
# rival rocket against player, with and without shield
for sh in (0, 400):
    setp("shield", sh); setp("spin", 0); setp("boost", 0)
    for k in range(3): put("rockets", 0, k * 20 + 8)
    vals = [mine() - 2500, P("lateral"), 200, 0, 1]
    for j, v in enumerate(vals): put("rockets", v, j * 4)
    warn = spun = 0
    for f in range(120):
        run(1, pilot()); warn |= P("warned") > 0; spun |= P("spin") > 0
        if f == 14: shots.append(shot())
    print("item incoming rocket shield", sh, "warned", warn, "spun", spun)
sheet(shots, "items.png", 4)
