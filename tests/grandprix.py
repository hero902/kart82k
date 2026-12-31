from drive import *
card = open(SRC + "Kart82K.mcd", "rb").read()
boot(SRC + "kart-packed.exe", card, analog=True); shots = []; run(120); audio.clear()
def snap(): shots.append(shot())
tap(B); tap(DOWN, 6); tap(B); tap(B, 40); put("laps", 1); snap(); tap(B, 4)
for race in range(3):
    n = 0
    while word("state") == 7 and n < 6000:
        run(1, pilot() if word("countdown") < 20 else []); n += 1
        if race == 0 and n == 600:
            tap(START, 20); print("flow paused", word("state") == 8); snap(); t = word("race_time"); run(60); print("flow frozen", word("race_time") == t)
            audio.clear(); run(30); print("flow pause audio", level()); tap(START, 2)
    run(20); print("flow race", race, "state", word("state"), "place", P("place"), "track", word("track"))
    tap(B, 20); 
    if race == 1: snap()
    tap(B, 20)
print("flow champion", word("state") == 11, "trophy", word("records", 4 + 4 + 36) & 0xffffff); snap()
tap(B, 30)
main_row(4); tap(B, 20); tap(RIGHT, 6); snap(); tap(B, 30)
saved = read_card()
same = [i for i in range(1024) if saved[i*128:i*128+128] != card[i*128:i*128+128]]
print("flow changed frames", same, "count", word("records", 4), "best0", word("records", 8))
open("saved.mcd", "wb").write(saved)
tap(DOWN, 4); tap(B); snap()
sheet(shots, "flow.png", 3)
