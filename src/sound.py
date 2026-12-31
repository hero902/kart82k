import re
import numpy as np

rng = np.random.default_rng(3)
FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def encode(x, loop=None):
    x = np.asarray(x, float)
    x = np.concatenate([x, np.zeros(-len(x) % 28)])
    peak = np.abs(x).max()
    x = np.clip(x / peak * 30000, -32768, 32767)
    out, h1, h2 = bytearray(), 0, 0
    blocks = len(x) // 28
    for b in range(blocks):
        block = x[b * 28:b * 28 + 28]
        best = None
        for f, (k1, k2) in enumerate(FILTERS):
            if b == 0 and f:
                break
            for shift in range(13):
                p1, p2, err, nib = h1, h2, 0.0, []
                step = 1 << (12 - shift)
                for s in block:
                    pred = (p1 * k1 + p2 * k2 + 32) >> 6
                    n = int(np.clip(round((s - pred) / step), -8, 7))
                    v = max(-32768, min(32767, pred + n * step))
                    err += (v - s) ** 2
                    if best and err >= best[0]:
                        break
                    nib.append(n & 15)
                    p2, p1 = p1, v
                else:
                    best = (err, f, shift, nib, p1, p2)
        _, f, shift, nib, h1, h2 = best
        flag = 0
        if loop is not None:
            flag = 2
            if b == loop // 28:
                flag |= 4
            if b == blocks - 1:
                flag |= 1
        elif b == blocks - 1:
            flag = 1
        out.append(shift | f << 4)
        out.append(flag)
        out += bytes(nib[i] | nib[i + 1] << 4 for i in range(0, 28, 2))
    return bytes(out)


def smooth(x, n):
    k = np.hanning(n + 2)[1:-1]
    return np.convolve(x, k / k.sum(), "same")


def cycle(harmonics, n=56):
    t = np.arange(n) / n
    return sum(a * np.sin(2 * np.pi * (i + 1) * t + p) for i, (a, p) in enumerate(harmonics))


def periodic_noise(n, lo, hi, rate):
    spec = np.zeros(n // 2 + 1, complex)
    f = np.fft.rfftfreq(n, 1 / rate)
    band = (f > lo) & (f < hi)
    spec[band] = np.exp(2j * np.pi * rng.random(band.sum()))
    return np.fft.irfft(spec, n)


samples = {}
samples["LEAD"] = encode(cycle([((1 / (i + 1)) * (1 if i % 2 == 0 else .45), 0) for i in range(14)]), 0)
samples["SOFT"] = encode(cycle([(1, 0), (.35, .4), (.22, 0), (.06, 0), (.08, 0)]), 0)
samples["BASS"] = encode(cycle([(1, 0), (.62, 0), (.42, .2), (.22, 0), (.12, 0), (.06, 0)]), 0)
samples["PLUCK"] = encode(cycle([(1, 0), (.7, 0), (.1, 0), (.42, 0), (.05, 0), (.2, 0), (.0, 0), (.1, 0)]), 0)

R = 14700
t = np.arange(int(R * .16)) / R
samples["KICK"] = encode(np.sin(2 * np.pi * (46 * t + 150 * .028 * (1 - np.exp(-t / .028)))) * np.exp(-t / .055)
                         + rng.normal(0, .35, len(t)) * np.exp(-t / .003))
t = np.arange(int(R * .17)) / R
n = rng.normal(0, 1, len(t))
samples["SNARE"] = encode((n - smooth(n, 7)) * np.exp(-t / .045) * .8 + np.sin(2 * np.pi * 190 * t) * np.exp(-t / .035))
t = np.arange(int(R * .05)) / R
n = rng.normal(0, 1, len(t))
samples["HAT"] = encode(np.diff(n, prepend=0) * np.exp(-t / .012))
R2 = 11025
t = np.arange(int(R2 * .42)) / R2
n = rng.normal(0, 1, len(t))
samples["CRASH"] = encode((smooth(n, 5) * 2.2 + n * .3) * np.exp(-t / .11) + 1.4 * np.sin(2 * np.pi * 70 * t) * np.exp(-t / .07)
                          + .5 * np.sin(2 * np.pi * 1130 * t) * np.exp(-t / .05) * (t > .05))
samples["NOISE"] = encode(periodic_noise(28 * 60, 250, 5000, R2), 0)
m = 28 * 50
tt = np.arange(m) / m
skid = periodic_noise(m, 900, 1700, R2)
skid = skid / np.abs(skid).max() + .55 * np.sin(2 * np.pi * 125 * tt + 1.8 * np.sin(2 * np.pi * 3 * tt)) + .3 * np.sin(2 * np.pi * 250 * tt)
samples["SKID"] = encode(skid, 0)
fires = 8
m = 28 * 40
engine = np.zeros(m)
for k in range(fires):
    p0 = k * m // fires
    amp = 1 + .22 * (k % 2) - .16 * (k % 4 == 3)
    x = np.arange(m) / (m / fires)
    pulse = np.exp(-x * 4.2) * np.sin(2 * np.pi * 2.6 * x) + .35 * np.exp(-x * 7) * np.sin(2 * np.pi * 7.3 * x)
    engine += amp * np.roll(pulse, p0)
engine += .10 * periodic_noise(m, 600, 4000, 22050) / .02 * .02
samples["ENGINE"] = encode(engine - engine.mean(), 0)

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def note(s):
    m = re.fullmatch(r"([A-G])([#b]?)(\d)", s)
    return NAMES[m[1]] + (m[2] == "#") - (m[2] == "b") + 12 * (int(m[3]) + 1)


def melody(src):
    out = []
    for tok in src.replace("|", " ").split():
        name, length = tok.split(":")
        out += [0 if name == "R" else note(name)] + [255] * (int(length) - 1)
    assert len(out) == 128, len(out)
    return out


def chords(src):
    out = []
    for tok in src.split():
        minor = tok.endswith("m")
        out.append(note(tok.rstrip("m") + "2") | (128 if minor else 0))
    assert len(out) == 8
    return out


songs = [
    (7, 1, "Am F C G Am F G E", """
     A4:3 C5:3 E5:2 D5:2 C5:2 D5:4 | C5:3 A4:3 F4:2 A4:4 C5:4 | G4:3 C5:3 E5:2 G5:4 E5:4 | D5:6 B4:2 G4:4 R:4
     A4:3 C5:3 E5:2 A5:4 G5:4 | F5:3 E5:3 D5:2 C5:4 A4:4 | B4:3 D5:3 G5:2 F5:4 D5:4 | E5:8 G#4:4 B4:4"""),
    (6, 0, "C G Am F C G F G", """
     E5:2 G5:2 C6:4 B5:2 G5:2 E5:4 | D5:2 G5:2 B5:4 A5:2 G5:2 D5:4 | C5:2 E5:2 A5:4 G5:2 E5:2 C5:4 | F5:4 A5:4 G5:4 F5:4
     E5:2 G5:2 C6:4 D6:2 C6:2 G5:4 | B5:2 A5:2 G5:4 D5:4 G5:4 | A5:3 G5:3 F5:2 E5:4 D5:4 | G5:6 A5:2 B5:4 G5:4"""),
    (7, 2, "Dm Bb F C Dm Bb Gm A", """
     D5:6 F5:2 A5:6 G5:2 | F5:4 D5:4 Bb4:4 D5:4 | C5:6 F5:2 A5:4 C6:4 | G5:8 E5:4 C5:4
     D5:3 A5:3 D6:2 C6:4 A5:4 | Bb5:6 A5:2 F5:4 D5:4 | G5:3 A5:3 Bb5:2 A5:4 G5:4 | A5:8 C#5:4 E5:4"""),
    (7, 3, "G Em C D G Em Am D", """
     B5:4 D6:4 G5:4 B5:4 | G5:4 B5:4 E5:4 G5:4 | E5:4 G5:4 C6:4 B5:4 | A5:6 F#5:2 D5:4 R:4
     B5:2 A5:2 G5:4 D6:4 B5:4 | G5:2 F#5:2 E5:4 B5:4 G5:4 | C6:4 B5:4 A5:4 E5:4 | D5:4 F#5:4 A5:4 D6:4"""),
    (6, 4, "Em Em F Em Am Em F Em", """
     E5:3 F5:1 G#5:4 F5:2 E5:2 B4:4 | E5:2 G#5:2 B5:4 A5:2 G#5:2 F5:4 | A5:3 G#5:1 F5:4 C5:4 F5:4 | E5:8 R:4 B4:4
     A5:3 B5:1 C6:4 B5:2 A5:2 E5:4 | G#5:2 A5:2 B5:4 G#5:4 E5:4 | F5:2 E5:2 F5:2 G#5:2 A5:4 F5:4 | E5:12 R:4"""),
]

blob, offsets = b"", {}
for name, data in samples.items():
    offsets[name] = 0x1010 + len(blob)
    blob += data
blob += bytes(-len(blob) % 64)
open("sound.bin", "wb").write(blob)

pitch = [round(440 * 2 ** ((n - 69) / 12) * 56 / 44100 * 4096) for n in range(24, 109)]
with open("sound.h", "w") as f:
    f.write("#pragma once\n#include \"psx.h\"\n\n")
    f.write("enum {\n" + "".join("    S_%s = 0x%x,\n" % i for i in offsets.items()) + "};\n")
    f.write("#define SOUND_BYTES %d\n" % len(blob))
    f.write("#define SONGS %d\n" % len(songs))
    f.write("static const u16 note_pitch[] = { %s };\n" % ", ".join(map(str, pitch)))
    f.write("static const struct { u8 speed, style, chord[8], tune[128]; } songs[SONGS] = {\n")
    for speed, style, ch, tune in songs:
        f.write("    { %d, %d, { %s }, { %s } },\n" % (speed, style, ", ".join(map(str, chords(ch))), ",".join(map(str, melody(tune)))))
    f.write("};\n")
print({k: len(v) for k, v in samples.items()}, len(blob))
