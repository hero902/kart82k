from drive import *
OPTIONS.clear(); boot(SRC + "kart-packed.exe"); run(150); print("nocard state", word("state"), "ticks", word("ticks"), "save", word("save_state")); tap(B); print("nocard menu", word("state"))
