import os
import retro
from drive import *
byte = lambda n, o: struct.unpack("b", retro.C.string_at(retro.ram + sym[n] + o, 1))[0]
S = lambda: word("state"); res = {}; shots = []
if len(sys.argv) < 2:
    boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130)
    tap(B); tap(B, 30); shots.append(shot()); tap(R1, 30); res["opens"] = S() == 17; shots.append(shot())
    [tap(RIGHT, 5) for _ in range(5)]; tap(DOWN, 5); tap(LEFT, 5); tap(LEFT, 5); tap(DOWN, 5); [tap(LEFT, 5) for _ in range(3)]; run(20); shots.append(shot())
    res["values"] = [byte("tune", i) for i in range(5)] == [3, -2, -3, 0, 0]; tap(TRI, 40); res["back"] = S() == 2; shots.append(shot())
    open("tune.mcd", "wb").write(read_card()); tap(TRI); [tap(DOWN, 6) for _ in range(3)]; tap(B, 40); shots.append(shot()); tap(R1, 30, 1); shots.append(shot())
    res["player 2"] = S() == 17 and word("who") == 1; tap(RIGHT, 5, 1); res["separate"] = byte("tune", 5) == 1 and byte("tune", 0) == 3
    sheet(shots, "tuning.png", 3, 2)
    print("tuning", "ALL OK" if all(res.values()) else "FAIL", res)
    sys.exit(subprocess.call([sys.executable, os.path.abspath(__file__), "again"]) if all(res.values()) else 1)
boot(SRC + "kart-packed.exe", open("tune.mcd", "rb").read()); run(130); res["saved"] = [byte("tune", i) for i in range(5)] == [3, -2, -3, 0, 0]
start_quick(int(sys.argv[2]) if len(sys.argv) > 2 else 0, 5)
def trial(values):
    for i, v in enumerate(values): retro.C.memmove(retro.ram + sym["tune"] + i, struct.pack("b", v), 1)
    put("rival_count", 0); setup = retro.ram + sym["setup"]; retro.C.memmove(setup + 6, b"\0", 1); retro.C.memmove(setup + 7, b"\0", 1)
    tap(START); tap(DOWN, 6); tap(B, 4)
    while word("countdown") >= 20: run(1)
    f = 0; early = 0; top = 0
    while P("lap") < 3 and f < 5000:
        run(1, pilot()); f += 1; top = max(top, P("speed") >> 8) if not P("boost") else top
        if f == 90: early = P("speed") >> 8
    return early, top, round(P("best") / 60, 2)
out = {n: trial(v) for n, v in {"stock": (0, 0, 0, 0, 0), "long gears": (3, 0, 0, 0, 0), "short gears": (-3, 0, 0, 0, 0), "low wing": (0, 0, -3, 0, 0), "all max": (3, 3, 3, 3, 3), "all min": (-3, -3, -3, -3, -3)}.items()}
print("tuning laps", out); res["gears work"] = out["long gears"][1] >= out["stock"][1] > out["short gears"][1] and out["short gears"][0] >= out["stock"][0] >= out["long gears"][0]
print("tuning", "ALL OK" if all(res.values()) else "FAIL", res)
