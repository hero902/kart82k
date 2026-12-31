from drive import *
mode = int(sys.argv[1]); boot(SRC + "kart-packed.exe"); shots = []
if mode == 9:
    run(120); shots.append(shot()); tap(B); shots.append(shot()); tap(B); shots.append(shot()); tap(B); shots.append(shot())
    tap(TRI); tap(TRI); tap(DOWN, 6); tap(B); tap(B); shots.append(shot()); tap(TRI); tap(TRI); [tap(DOWN, 6) for _ in range(3)]; tap(B); shots.append(shot()); tap(TRI); [tap(DOWN, 6) for _ in range(4)]; tap(B); shots.append(shot()); tap(RIGHT); shots.append(shot()); tap(B); [tap(DOWN, 6) for _ in range(5)]; tap(B); shots.append(shot())
    sheet(shots, "hud9.png", 3)
else:
    start_quick(0, 10, 0, mode)
    for f in range(1900):
        g = word("countdown") < 20
        run(1, pilot() if g else [], pilot(1, True, 90) if g and mode == 3 else [])
        if f in (100, 200, 700, 1890):
            if f == 700:
                setp("item", 6); setp("charges", 3); setp("item", 4, 1); setp("draft", 0); run(3, pilot())
            if f == 1890: setp("warned", 6); setp("item", 2); put("ticks", 4); run(1)
            shots.append(shot())
    sheet(shots, f"hud{mode}.png", 2, 2)
