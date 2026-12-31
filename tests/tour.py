from drive import *
trk = int(sys.argv[1]); laps = int(sys.argv[2]) if len(sys.argv) > 2 else 1; lvl = int(sys.argv[3]) if len(sys.argv) > 3 else 0
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read())
start_quick(trk, laps, lvl)
shots, rates, resp, prev, used, airs, places, spins = [], [], 0, 0, {}, 0, [], 0
for f in range(12000):
    b = pilot() if word("countdown") < 20 else []
    it = P("item")
    if it and f % 50 == 0:
        used[it] = used.get(it, 0) + 1; b = b + [R2]
    run(1, b)
    if f > 20: rates.append(stats())
    n = P("notice"); resp += n > prev; prev = n
    airs = max(airs, P("air")); spins += P("spin") == 47
    if f in (150, 480, 900, 1500): shots.append(shot())
    if word("state") == 9: break
run(20); shots.append(shot())
cpu = [r[1] for r in rates]; gpu = [r[2] for r in rates]
print("track", trk, "done", word("state") == 9, "place", P("place"), "time %.1f" % (P("total_time") / 60), "best %.1f" % (P("best") / 60), "respawns", resp, "used", used, "air", airs, "spun", spins,
      "| slow frames %.3f" % (sum(r[0] < 60 for r in rates) / len(rates)), "cpu avg %d max %d" % (sum(cpu) / len(cpu), max(cpu)), "gpu max", max(gpu), "lowlat", word("low_latency"))
sheet(shots, f"tour{trk}.png", 5)
