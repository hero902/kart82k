from drive import *
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(120); shots = []
S = lambda: word("state")
tap(B); r = []
def chk(name, want): r.append((name, S() == want))
tap(TRI); chk("main>title", 0); tap(B)
tap(B); tap(TRI); chk("kart>main", 1); tap(B); tap(B); tap(TRI); chk("track>kart", 2); tap(CIRCLE); chk("circle", 1)
tap(DOWN, 6); tap(B); tap(B); chk("cup", 4); shots.append(shot()); tap(TRI); tap(TRI)
main_row(3)
tap(B); run(2, [], [TRI]); run(16); chk("duel p2 back", 1)
main_row(4)
tap(B); chk("options", 5)
tap(B); chk("race settings", 13)
for i in range(3): tap(RIGHT, 6)
r.append(("extreme", word("level") == 3)); shots.append(shot())
for i in range(5): tap(DOWN, 6)
tap(B); chk("race back row", 5)
for i in range(4): tap(DOWN, 6)
shots.append(shot()); tap(B, 40); chk("options back row", 1)
r.append(("level saved", word("records", 47) & 255 == 3))
main_row(5)
tap(B); chk("credits", 6); tap(TRI); chk("credits>main", 1)
main_row(1); tap(B); tap(B); put("laps", 1); tap(B, 4)
while word("countdown") > 50: run(1)
n = seen = 0
while word("race_time") < 260:
    run(1, [B] if word("race_time") < 5 else pilot())
    seen += P("banner") < 0
    if P("banner") == -20: shots.append(shot())
print("fix perfect start frames", seen)
tap(START); shots.append(shot()); tap(TRI, 4); chk("pause back", 7)
while S() == 7: run(1, pilot())
run(20); tap(B); chk("standings", 10); shots.append(shot()); tap(TRI); chk("standings>menu", 1)
print("fix", r, "ALL OK" if all(x[1] for x in r) else "FAIL"); sheet(shots, "fix.png", 3)
