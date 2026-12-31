from drive import *
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130); shots = []
def snap(): run(20); shots.append(shot())
def down(n): [tap(DOWN, 6) for _ in range(n)]
def main(n):
    while word("cursor") != n: tap(DOWN, 6)
snap(); tap(B); snap(); tap(B); snap(); tap(SQUARE, 30); snap(); tap(TRI, 30); tap(R1, 30); snap(); tap(TRI, 30)
tap(B); snap(); tap(TRI); tap(TRI); main(1); tap(B); tap(B); snap(); tap(TRI); tap(TRI); main(3); tap(B); snap(); tap(TRI)
main(4); tap(B); snap(); tap(B); snap(); tap(TRI); down(1); tap(B); snap(); tap(TRI); down(2); tap(B); snap(); down(5); tap(B); snap(); tap(TRI); tap(TRI); tap(TRI)
main(5); tap(B); snap(); tap(TRI); main(0); tap(B); tap(B); put("laps", 1); tap(B, 60); tap(START); snap()
sheet(shots, "menus.png", 4)
