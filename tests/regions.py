"""Pretends to be each BIOS version and checks the 50/60 Hz choice, the game speed and the saved setting."""
import ctypes
import os
import retro
from drive import *

BIOS_ROM = 0x2fc00000
byte = lambda n: retro.C.string_at(retro.ram + sym[n], 1)[0]
if len(sys.argv) > 2:
    version, want = sys.argv[1], int(sys.argv[2])
    boot(SRC + "kart-packed.exe", open("pal.mcd" if want == 2 else SRC + "Kart82K.mcd", "rb").read())
    ctypes.memmove(BIOS_ROM + 0x7ff32, version.encode() + b"\0", len(version) + 1)
    run(130); print("region pal", byte("pal"), "fast", byte("fast"), "rate", word("rate"), "size", shot().size)
    ok = byte("pal") == (want > 0) and word("rate") == (50 if want == 1 else 60)
    start_quick(0)
    while word("countdown") >= 20: run(1)
    run(10, pilot()); t0 = word("race_time"); f0 = 0
    for _ in range(300): run(1, pilot())
    steps = word("race_time") - t0; print("region steps in 300 screens", steps); ok &= abs(steps - (360 if want == 1 else 300)) < 4
    if want == 1:
        shot().save("pal.png"); tap(START); tap(DOWN, 6); tap(DOWN, 6); tap(B, 40); main_row(4); tap(B); tap(DOWN, 6); tap(B); [tap(DOWN, 6) for _ in range(7)]
        run(20); shot().save("palmenu.png"); tap(RIGHT, 10); ok &= word("rate") == 60 and byte("fast") == 1; tap(TRI); tap(TRI, 60); open("pal.mcd", "wb").write(read_card())
    print("region", "OK" if ok else "FAIL", version)
    sys.exit(not ok)
bad = 0
for version, want in (("System ROM Version 4.1 12/16/97 E", 1), ("System ROM Version 4.1 12/16/97 E", 2), ("System ROM Version 4.1 12/16/97 A", 0),
                      ("System ROM Version 4.0 08/18/97 J", 0), ("System ROM Version 1.1 01/22/95", 0), ("", 0)):
    for _ in range(5):
        code = subprocess.call([sys.executable, os.path.abspath(__file__), version, str(want)])
        if code >= 0: break  # the emulator sometimes maps its BIOS elsewhere and the poke crashes
    bad += code != 0
print("regions", "FAIL" if bad else "ALL OK")
