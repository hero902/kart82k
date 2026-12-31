import struct, sys

path, exe = sys.argv[1:3]
card = bytearray(open(path, "rb").read())
payload = open(exe, "rb").read()[2048:]
SAVE, MAGIC = 1000, 0x5452414B

config = card.index(b"FREEPSXBOOT FASTLOAD PAYLOAD", 64 * 128) // 128
START = config + 1
frames = struct.unpack_from("<I", card, config * 128 + 16)[0]
assert frames * 128 == len(payload) and START + frames <= SAVE

card[512 * 128:] = bytes(512 * 128)
card[START * 128:START * 128 + len(payload)] = payload
for frame in (SAVE, SAVE + 1):
    struct.pack_into("<I", card, frame * 128, MAGIC)
assert START * 128 + len(payload) == 82 * 1024, "the game must stay 82 kB, or needs a new name"
open(path, "wb").write(card)
print(path, "card used", START * 128 + len(payload), "of 131072")
