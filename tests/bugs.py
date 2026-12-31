import os
import retro
from drive import *

which = sys.argv[1]
card = open("livery.mcd" if which == "liveries2" else SRC + "Kart82K.mcd", "rb").read()
boot(SRC + "kart-packed.exe", card)
S = lambda: word("state")
RACE, RESULTS = 7, 9


def go():
    while word("countdown") >= 20: run(1)


def quit_race():
    tap(START); tap(DOWN, 6); tap(DOWN, 6); tap(B, 40)
    assert S() == 1, S()


def saved_best(track):
    slots = [struct.unpack_from("<32i", read_card(), 128 * f) for f in (1000, 1001)]
    return max(slots, key=lambda s: s[1])[2 + track]


ok = True
if which == "camera":
    start_quick(0); tap(TRI); tap(TRI); before = P("view"); quit_race()
    tap(B); tap(B); tap(B); ok = before == 2 and P("view") == 2
elif which == "record":
    start_quick(0, 3); go()
    while P("lap") < 2: run(1, pilot())
    quit_race(); ok = word("records", 8) > 0 and saved_best(0) == word("records", 8)
elif which == "order":
    start_quick(1, 1, 0); go(); ok = True
    while S() != RESULTS: run(1, pilot())
    for _ in range(12):
        run(120)
        done = [P("done") if i == 0 else RV(i - 1, "done") for i in (word("order", 4 * n) for n in range(6))]
        ok &= all(done) and done == sorted(done)
    print(done)
elif which == "controls2":
    lib.retro_set_controller_port_device(1, 0); run(130); tap(B)
    for _ in range(4): tap(DOWN, 6)
    tap(B); [tap(DOWN, 6) for _ in range(3)]; tap(B); [tap(DOWN, 6) for _ in range(5)]; tap(B); tap(B)
    ok = S() == 16 and word("waiting") == 1
    tap(START); ok &= word("waiting") == 0
elif which == "reverse":
    start_quick(0); go(); run(400, [L2]); tap(SELECT)
    ok = P("seg") < 24; print("seg", P("seg"), "place", P("place"))
    while S() != RESULTS and P("total_time") < 4000: run(1, pilot())
    ok &= S() == RESULTS
elif which == "ghost":
    start_quick(0, 1, 0, 2); go()
    while S() != RESULTS: run(1, pilot())
    ok = word("ghost_ready") == 1; tap(TRI, 40); ok &= S() == 1 and word("ghost_ready") == 0
    ok &= word("cursor") == 2; tap(B); tap(B); tap(B); ok &= word("ghost_ready") == 1
if which == "brake":
    start_quick(0); go(); run(150, pilot()); fast = P("speed"); run(40, [L2])
    ok = P("speed") < fast // 2 and P("notice") == 0
    setp("pos_x", P("pos_x") + (200 << 8)); run(150, [CROSS]); tap(SELECT, 2); ok &= P("notice") > 0 and P("lateral") == 0 and word("meter") == 0
    tap(START); tap(SELECT); ok &= word("meter") == 1
if which == "demo":
    run(130); ok = word("showing") == 1; tap(B); ok &= word("showing") == 1; tap(B); tap(B); tap(B, 4); ok &= word("showing") == 0
    quit_race(); ok &= word("showing") == 1
if which == "picture":
    import composite
    sharp = lambda: retro.C.string_at(retro.ram + sym["sharp"], 1)[0]
    run(130); tap(B, 40); soft = composite.shimmer(shot().convert("RGB")); ok = sharp() == 0
    main_row(4); tap(B); tap(DOWN, 6); tap(B); [tap(DOWN, 6) for _ in range(6)]; tap(RIGHT, 6); ok &= sharp() == 1
    shot().save("picture.png"); tap(TRI); tap(TRI, 40); ok &= composite.shimmer(shot().convert("RGB")) > soft * 2
    open("picture.mcd", "wb").write(read_card()); ok &= read_card()[1000 * 128 + 119] | read_card()[1001 * 128 + 119] == 1
if which == "liveries":
    run(130)
    tap(B); tap(B); [tap(RIGHT, 6) for _ in range(4)]; tap(DOWN, 6); tap(DOWN, 6); tap(B, 30)
    open("livery.mcd", "wb").write(read_card())
    sys.exit(subprocess.call([sys.executable, os.path.abspath(__file__), "liveries2"]))
elif which == "liveries2":
    run(130)
    ok = P("kart") == 4 and retro.C.string_at(retro.ram + sym["livery"], 1)[0] == 2
    tap(B); tap(B); tap(SQUARE, 30); tap(TRI, 30); byte = lambda n, o: retro.C.string_at(retro.ram + sym[n] + o, 1)[0]
    ok &= byte("livery", 0) == 2
    tap(SQUARE, 30); tap(RIGHT, 6); ok &= byte("livery", 0) == 4 and byte("paint", 0) == 14 and byte("paint", 4) == 10
print("bug", which, "FIXED" if ok else "PRESENT")
