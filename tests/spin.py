from drive import *
duel = int(sys.argv[1]); boot(SRC + "kart-packed.exe"); run(120); tap(B)
for _ in range(3 * duel): tap(DOWN, 6)
tap(B, 30); shots = []
for i in range(20):
    run(12); shots.append(shot().crop((60, 45, 260, 165) if not duel else (20, 45, 300, 165)))
sheet(shots, f"spin{duel}.png", 5, 2 if not duel else 1)
