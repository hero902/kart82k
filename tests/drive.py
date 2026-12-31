import math
from retro import *


def pilot(who=0, brake=True, line=0):
    seg = P("seg", who)
    t = (seg + 3) % 256
    rx, rz = half("right_x", t * 2) / 4096, half("right_z", t * 2) / 4096
    tx, tz = word("center", t * 12) + rx * line, word("center", t * 12 + 8) + rz * line
    want = math.atan2(tx - (P("pos_x", who) >> 8), tz - (P("pos_z", who) >> 8)) / (2 * math.pi) * 4096
    diff = (want - P("heading", who) + 2048) % 4096 - 2048
    hd = lambda i: half("seg_heading", 2 * (i % 256))
    bend = abs((hd(seg + 9) - hd(seg) + 2048) % 4096 - 2048)
    limit = 60 if not brake or bend < 250 else 32 if bend < 600 else 25
    spd = P("speed", who) >> 8
    b = ([CROSS] if spd < limit else [L2] if spd > limit + 5 else [])
    return b + ([RIGHT] if diff > 50 else [LEFT] if diff < -50 else [])


def stats():
    return word("stat_fps"), word("stat_cpu"), word("stat_gpu")


def start_quick(trk, laps=1, level=0, mode=0):
    run(120); tap(B)
    for _ in range(mode): tap(DOWN, 6)
    tap(B); tap(B)
    for _ in range(trk): tap(RIGHT, 6)
    put("laps", laps); put("level", level)
    tap(B, 4)
    assert word("state") == 7, word("state")


def main_row(n):
    assert word("state") == 1, word("state")
    while word("cursor") != n: tap(DOWN, 6)
