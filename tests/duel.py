from drive import *
boot(SRC + "kart-packed.exe"); run(120); shots = []
tap(B); [tap(DOWN, 6) for _ in range(3)]; tap(B, 40)
run(2, [], [RIGHT]); run(20); shots.append(shot()); print("duel karts", P("kart"), P("kart", 1), "humans", word("humans"))
tap(B); trk = int(sys.argv[1]); [tap(RIGHT, 6) for _ in range(trk)]; put("laps", 2); tap(B, 4)
rates = []; f = 0
for f in range(9000):
    go = word("countdown") < 20
    run(1, pilot(0, True, -80) if go else [], pilot(1, True, 80) if go else [])
    if f % 90 == 0: 
        for w in (0, 1):
            if P("item", w): run(1, [R2] if w == 0 else [], [R2] if w else [])
    rates.append(stats())
    if f in (150, 420, 1000): shots.append(shot())
    if word("state") == 9: break
run(30); shots.append(shot())
fps = [r[0] for r in rates[20:]]
print("duel done", word("state") == 9, "places", P("place"), P("place", 1), "times %.1f %.1f" % (P("done") / 60, P("done", 1) / 60), "fps min", min(fps), "avg %.1f" % (sum(fps) / len(fps)), "cpu max", max(r[1] for r in rates))
tap(TRI, 30); print("duel back to menu", word("state") == 1, "humans", word("humans"))
sheet(shots, "duel.png", 3)
