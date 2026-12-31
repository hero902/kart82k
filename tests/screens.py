"""Renders the README pictures into docs/."""
import os
from drive import *

ROOT = os.path.dirname(SRC.rstrip("/"))
os.makedirs(ROOT + "/docs", exist_ok=True)
boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); run(130)


def save(name): shot().convert("RGB").resize((640, 480), Image.NEAREST).save(f"{ROOT}/docs/{name}.png", optimize=True)


def race(track, frames):
    tap(B); tap(B); tap(B, 30)
    while word("track") != track: tap(RIGHT, 6)
    tap(B, 4)
    while word("countdown") >= 20: run(1)
    for _ in range(frames): run(1, pilot())


def leave(): tap(START); tap(DOWN, 6); tap(DOWN, 6); tap(B, 40)


run(150); save("title")
tap(B)
tap(B, 40); tap(RIGHT, 6); run(60); save("karts"); tap(TRI, 30); tap(TRI, 30)
race(0, 200); save("race"); leave(); tap(TRI, 30)
race(1, 260); save("night"); leave()
