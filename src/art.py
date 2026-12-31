import random
import numpy as np
from PIL import Image, ImageDraw

rnd = random.Random(7)
np.random.seed(7)

pages = [np.zeros((256, 256), np.uint8) for _ in range(3)]
used = [0, 0, 0]
cluts, textures = [], []


def rgb555(c):
    r, g, b = (max(0, min(255, int(v))) >> 3 for v in c)
    return (r | g << 5 | b << 10) or 0x0421


def add(name, image, page, x, y, palettes=None):
    im = image.convert("RGBA")
    a = np.array(im)
    solid = a[..., 3] > 110
    rgb = Image.fromarray(a[..., :3])
    flat = np.array(rgb)
    if solid.any() and not solid.all():
        flat[~solid] = flat[solid].mean(0)
    q = Image.fromarray(flat).quantize(15, kmeans=3, dither=0)
    index = np.array(q) + 1
    index[~solid] = 0
    colors = q.getpalette()[:45]
    colors += [0] * (45 - len(colors))
    base = [0] + [rgb555(colors[i * 3:i * 3 + 3]) for i in range(15)]
    pages[page][y:y + im.height, x:x + im.width] = index
    used[page] = max(used[page], y + im.height)
    textures.append((name, page, x, y, im.width, im.height, len(cluts)))
    cluts.append([c and c | 0x8000 for c in base] if name in ("PUFF", "FLARE") else base)
    for extra, change in (palettes or {}).items():
        textures.append((extra, page, x, y, im.width, im.height, len(cluts)))
        cluts.append([0] + [rgb555(change(np.array(colors[i * 3:i * 3 + 3], float))) for i in range(15)])


def canvas(w, h, color=(0, 0, 0, 0), s=4):
    im = Image.new("RGBA", (w * s, h * s), color)
    return im, ImageDraw.Draw(im)


def shrink(im, s=4):
    return im.resize((im.width // s, im.height // s), Image.LANCZOS)


def noise(w, h, cells, wrap=True):
    g = np.random.rand(cells, cells)
    big = np.tile(g, (3, 3)) if wrap else g
    im = Image.fromarray((big * 255).astype(np.uint8)).resize((w * 3, h * 3), Image.BICUBIC)
    return np.array(im)[h:2 * h, w:2 * w] / 255.0


def fractal(w, h, cells):
    out = sum(noise(w, h, c) * k for c, k in cells)
    return (out - out.min()) / (out.max() - out.min())


def ramp(v, stops):
    v = np.clip(v, 0, 1)
    pos = [p for p, _ in stops]
    return np.dstack([np.interp(v, pos, [c[i] for _, c in stops]) for i in range(3)]).astype(np.uint8)


CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-<>:!/+"
GLYPHS = """75557 26227 71747 71717 55711 74717 74757 71111 75757 75717
25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 55655 44447 57755 65555 25552 65644 25563 65655 34216 72222
55557 55552 55775 55255 55222 71247 00002 00700 12421 42124 02020 22202 11244 02720""".split()


def glyph(ch):
    if ch == "M":
        rows = ("10001", "11011", "10101", "10001", "10001")
    else:
        rows = [format(int(d), "03b") for d in GLYPHS[CHARS.index(ch)]]
    return [[int(b) for b in r] for r in rows]


def pixel_text(string, scale):
    parts = []
    for ch in string:
        parts += [np.zeros((5, 2), int) if ch == " " else np.array(glyph(ch)), np.zeros((5, 1), int)]
    return np.kron(np.hstack(parts[:-1]), np.ones((scale, scale), int))


def stamp(im, string, scale, color, shadow=None):
    m = pixel_text(string, scale)
    a = np.array(im)
    y, x = (a.shape[0] - m.shape[0]) // 2, (a.shape[1] - m.shape[1]) // 2
    for d, c in ((1, shadow), (0, color)):
        if c:
            a[y + d:y + d + m.shape[0], x + d:x + d + m.shape[1]][m > 0] = c + (255,)
    return Image.fromarray(a)


def build_world():
    g = fractal(64, 64, ((4, .5), (16, .5), (32, .9)))
    im = Image.fromarray(ramp(g, [(0, (38, 104, 34)), (.5, (72, 148, 50)), (1, (126, 190, 74))]))
    d = ImageDraw.Draw(im)
    for _ in range(26):
        x, y = rnd.randrange(64), rnd.randrange(60)
        d.line((x, y, x + rnd.choice((-1, 1)), y + 3), fill=(44, 112, 38))
    for _ in range(6):
        x, y = rnd.randrange(63), rnd.randrange(63)
        d.point((x, y), fill=(236, 226, 120))
    add("GRASS", im, 1, 0, 0, {"GRASS_NIGHT": lambda c: (c[0] * .30, c[1] * .40, c[2] * .55 + 22)})

    s = fractal(64, 64, ((3, .9), (8, .5), (32, .45)))
    im = Image.fromarray(ramp(s, [(0, (168, 188, 218)), (.5, (208, 220, 238)), (1, (244, 248, 252))]))
    add("SNOW", im, 1, 64, 0, {"SAND": lambda c: (c[0] * .98, c[1] * .80, c[2] * .52)})

    r = fractal(64, 64, ((8, .35), (32, .8), (64, .9)))
    r = r * .8 + .1
    r -= .17 * np.exp(-((np.arange(64) - 34) / 9.0) ** 2)[None, :]
    im = Image.fromarray(ramp(r, [(0, (66, 66, 74)), (.5, (100, 100, 108)), (1, (134, 134, 140))]))
    d = ImageDraw.Draw(im)
    x = 12
    for y in range(8, 40):
        x += rnd.choice((-1, 0, 0, 1))
        d.point((x, y), fill=(62, 62, 70))
    add("TARMAC", im, 1, 128, 0, {
        "TARMAC_NIGHT": lambda c: (c[0] * .50, c[1] * .52, c[2] * .80),
        "TARMAC_SNOW": lambda c: (c[0] * .92 + 14, c[1] * .96 + 16, c[2] + 28),
        "TARMAC_SAND": lambda c: (c[0] * 1.06 + 12, c[1] * .98 + 6, c[2] * .86)})

    im, d = canvas(64, 64, (52, 56, 70, 255))
    for i in range(3):
        y = 200 - i * 84
        d.polygon([(128, y - 96), (240, y), (240, y + 40), (128, y - 56), (16, y + 40), (16, y)], fill=(255, 190 - i * 30, 40, 255))
    d.rectangle((0, 0, 10, 255), fill=(235, 235, 240, 255))
    d.rectangle((245, 0, 255, 255), fill=(235, 235, 240, 255))
    add("PAD", shrink(im), 1, 192, 0)

    def pine(snow):
        im, d = canvas(64, 64)
        d.rectangle((116, 206, 140, 255), fill=(98, 64, 36, 255))
        d.rectangle((130, 206, 140, 255), fill=(70, 44, 26, 255))
        for i, (top, base, half) in enumerate(((116, 218, 104), (62, 160, 84), (8, 104, 60))):
            for side, col in ((-1, (58, 138, 62)), (1, (28, 84, 48))):
                pts = [(128, top)]
                for k in range(5):
                    t = (k + 1) / 5
                    x = 128 + side * half * t
                    y = top + (base - top) * t
                    pts += [(x, y + 6), (x - side * half * .10, y - 4)]
                pts.append((128, base - 8))
                d.polygon(pts, fill=col + (255,))
            for _ in range(20):
                t = rnd.random()
                x = 128 + (rnd.random() * 2 - 1) * half * t * .8
                y = top + (base - top) * t
                d.line((x, y, x + 8, y + 12), fill=((94, 172, 80, 255) if x < 128 else (44, 108, 58, 255)), width=5)
            if snow:
                d.polygon([(128, top), (128 - half * .62, top + (base - top) * .66), (128 - half * .3, top + (base - top) * .5),
                           (128 - half * .1, top + (base - top) * .72), (128 + half * .2, top + (base - top) * .48),
                           (128 + half * .5, top + (base - top) * .58)], fill=(236, 242, 250, 255))
        return shrink(im)

    add("PINE", pine(False), 1, 0, 64)
    add("PINE_SNOW", pine(True), 1, 64, 64)

    im, d = canvas(64, 64)
    for y in range(256):
        w = 96 - 40 * abs((y - 90) / 110) ** 2
    crowns = [(128, 84, 78), (78, 104, 52), (178, 108, 54), (104, 56, 48), (160, 60, 50)]
    d.polygon([(116, 256), (120, 140), (136, 140), (142, 256)], fill=(104, 70, 42, 255))
    for x, y, r in crowns:
        d.ellipse((x - r, y - r + 6, x + r, y + r + 6), fill=(34, 92, 44, 255))
    for x, y, r in crowns:
        d.ellipse((x - r * .86, y - r * .92, x + r * .7, y + r * .6), fill=(66, 146, 60, 255))
    for _ in range(90):
        x, y = rnd.gauss(118, 44), rnd.gauss(76, 32)
        if not any((x + 6 - cx) ** 2 + (y + 5 - cy) ** 2 < (r * .85) ** 2 for cx, cy, r in crowns):
            continue
        d.ellipse((x, y, x + 12, y + 9), fill=rnd.choice(((104, 180, 78, 255), (48, 118, 50, 255), (130, 200, 92, 255))))
    add("TREE", shrink(im), 1, 128, 64)

    im, d = canvas(64, 64)
    def limb(x0, y0, x1, y1, w):
        d.line((x0, y0, x1, y1), fill=(52, 124, 62, 255), width=w)
        for x, y in ((x0, y0), (x1, y1)):
            d.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=(52, 124, 62, 255))
        d.line((x0 - w * .2, y0, x1 - w * .2, y1), fill=(98, 176, 88, 255), width=w // 4)
    limb(128, 252, 128, 36, 46)
    limb(56, 150, 118, 150, 30)
    limb(56, 150, 56, 86, 30)
    limb(138, 178, 198, 178, 30)
    limb(198, 178, 198, 104, 30)
    for y in range(40, 250, 16):
        for x in (120, 138):
            d.line((x, y, x + 5, y + 5), fill=(232, 236, 190, 255), width=4)
    d.ellipse((112, 6, 144, 28), fill=(236, 90, 120, 255))
    add("CACTUS", shrink(im), 1, 192, 64)

    im = Image.new("RGBA", (64, 64), (58, 64, 112, 255))
    d = ImageDraw.Draw(im)
    for y in range(3, 62, 10):
        for x in range(4, 60, 10):
            on = rnd.random() < .62
            c = rnd.choice(((255, 214, 110), (250, 190, 86), (255, 236, 170))) if on else (34, 40, 78)
            d.rectangle((x, y, x + 5, y + 5), fill=c + (255,))
        d.line((0, y + 8, 63, y + 8), fill=(76, 84, 140, 255))
    add("FACADE", im, 1, 0, 128)

    im = Image.new("RGBA", (64, 64), (74, 80, 98, 255))
    d = ImageDraw.Draw(im)
    for row in range(5):
        y = 3 + row * 12
        d.rectangle((0, y + 9, 63, y + 11), fill=(142, 148, 164, 255))
        for x in range(1 + (row & 1) * 3, 62, 7):
            c = rnd.choice(((226, 62, 56), (60, 116, 224), (242, 208, 62), (240, 240, 240), (84, 192, 104), (232, 120, 46)))
            d.rectangle((x, y + 4, x + 4, y + 8), fill=c + (255,))
            d.rectangle((x + 1, y, x + 3, y + 3), fill=(236, 190, 150, 255))
    add("CROWD", im, 1, 64, 128)

    def board(string, back, fore, scale):
        im, d = canvas(64, 32, back + (255,))
        d.rectangle((0, 0, 255, 127), outline=(240, 240, 240, 255), width=9)
        return stamp(shrink(im), string, scale, fore)
    add("BOARD_A", board("M.A.", (196, 34, 40), (255, 255, 255), 3), 1, 128, 128)
    add("BOARD_B", board("TURBO", (24, 60, 160), (255, 220, 60), 2), 1, 128, 160)
    add("BOARD_C", board("82K", (250, 196, 30), (30, 30, 40), 3), 1, 192, 128)

    im, d = canvas(64, 32, (250, 200, 24, 255))
    d.rectangle((0, 0, 255, 127), outline=(28, 28, 34, 255), width=10)
    for x in (24, 98, 172):
        d.polygon([(x, 22), (x + 30, 22), (x + 66, 64), (x + 30, 106), (x, 106), (x + 36, 64)], fill=(28, 28, 34, 255))
    add("ARROW", shrink(im), 1, 192, 160)

    im = Image.new("RGBA", (64, 32), (235, 235, 238, 255))
    d = ImageDraw.Draw(im)
    for y in range(4):
        for x in range(8):
            if (x + y) & 1:
                d.rectangle((x * 8, y * 8, x * 8 + 7, y * 8 + 7), fill=(24, 24, 30, 255))
    add("CHECKER", im, 1, 0, 192)

    im, d = canvas(64, 32, (206, 46, 44, 255))
    d.rectangle((128, 0, 255, 127), fill=(232, 232, 228, 255))
    for k, a in ((0, 60), (1, 30)):
        d.rectangle((0, k * 10, 255, k * 10 + 10), fill=(255, 255, 255, 255) if not k else (244, 150, 140, 255))
    d.rectangle((0, 96, 255, 127), fill=(120, 30, 34, 255))
    d.rectangle((128, 96, 255, 127), fill=(150, 152, 160, 255))
    d.rectangle((0, 0, 255, 12), fill=(92, 96, 110, 255))
    for x in (126, 254):
        d.line((x, 0, x, 127), fill=(70, 72, 84, 255), width=6)
    add("BARRIER", shrink(im), 1, 64, 192, {
        "BARRIER_NIGHT": lambda c: (c[0] * .62, c[1] * .55, c[2] * .85 + 18),
        "BARRIER_SAND": lambda c: (c[0], c[1] * .88 + (30 if c[0] > 180 and c[1] < 120 else 0), c[2] * .68)})

    im, d = canvas(32, 32)
    for r, a in ((62, 225), (48, 240), (32, 255)):
        d.ellipse((64 - r, 64 - r, 64 + r, 64 + r), fill=(a - 40, a - 40, a - 34, 255))
    add("PUFF", shrink(im), 1, 160, 192)

    yy, xx = np.mgrid[0:32, 0:32] - 15.5
    fall = np.clip(1 - np.hypot(xx, yy) / 15.5, 0, 1) ** 1.4 * 255
    im = Image.fromarray(np.dstack([fall] * 3 + [np.where(fall > 9, 255, 0)]).astype(np.uint8), "RGBA")
    add("FLARE", im, 2, 64, 96)

    im, d = canvas(64, 32)
    d.rectangle((6, 6, 249, 121), fill=(26, 26, 32, 255))
    d.rectangle((14, 14, 241, 113), fill=(210, 30, 34, 255))
    add("START", stamp(shrink(im), "START", 2, (255, 255, 255)), 1, 192, 192)


def build_patterns():
    body, shade, light, trim, trim_shade, white, black = range(1, 8)
    yy, xx = np.mgrid[0:32, 0:32]
    plain = np.full((32, 32), body)
    plain[:, :1] = plain[:, 31:] = shade
    plain[30:] = shade
    plain[:1] = light
    out = {"PLAIN": plain}

    p = plain.copy()
    p[:, 8:13] = p[:, 19:24] = trim
    p[:, 7] = p[:, 13] = p[:, 18] = p[:, 24] = trim_shade
    out["STRIPES"] = p

    p = plain.copy()
    p[xx + yy // 2 > 23] = trim
    p[(xx + yy // 2 > 21) & (xx + yy // 2 < 24)] = white
    out["SPLIT"] = p

    p = plain.copy()
    p[((xx // 8 + yy // 8) & 1) == 1] = trim
    out["CHECKER"] = p

    p = plain.copy()
    edge = 15 + 9 * np.abs(((xx * 3 / 32) % 1) - .5) * 2 - 4 * np.sin(xx * .9)
    p[yy < edge] = trim
    p[(yy < edge) & (yy > edge - 3)] = white
    out["FLAMES"] = p

    n = fractal(32, 32, ((4, 1), (8, .5)))
    p = plain.copy()
    p[n > .56] = trim
    p[n < .34] = shade
    p[n > .76] = trim_shade
    out["CAMO"] = p

    p = plain.copy()
    wave = (yy + 3 * np.sin(xx * .32)) % 11
    p[(wave < 4.5) & ((xx + yy // 11 * 9) % 32 > 4)] = trim
    out["TIGER"] = p

    p = plain.copy()
    im = Image.new("L", (128, 128))
    d = ImageDraw.Draw(im)
    for cx, cy, r in ((64, 66, 60),):
        d.polygon([(cx + (r if k % 2 == 0 else r * .42) * np.sin(k * np.pi / 5), cy - (r if k % 2 == 0 else r * .42) * np.cos(k * np.pi / 5)) for k in range(10)], fill=255)
    p[np.array(im.resize((32, 32), Image.BOX)) > 120] = trim
    out["STARS"] = p

    p = plain.copy()
    p[(xx + yy) % 32 < 14] = trim
    p[((xx + yy) % 32 >= 14) & ((xx + yy) % 32 < 17)] = white
    out["RACING"] = p

    p = np.where((xx // 2 + yy // 2) & 1, black, shade)
    p[:, 13:19] = trim
    out["CARBON"] = p

    side = np.abs(xx - 15.5)
    p = plain.copy()
    p[(yy + side) % 32 < 13] = trim
    p[((yy + side) % 32 >= 10) & ((yy + side) % 32 < 13)] = black
    out["FOX"] = p

    def drawn(shapes, color, base):
        im = Image.new("L", (128, 128))
        d = ImageDraw.Draw(im)
        for kind, xy in shapes:
            getattr(d, kind)(xy, fill=255)
        base[np.array(im.resize((32, 32), Image.BOX)) > 110] = color
        return base

    bolt = [(84, 0), (30, 70), (60, 70), (40, 128), (100, 52), (68, 52), (104, 0)]
    p = drawn([("polygon", [(x + 8, y) for x, y in bolt])], black, plain.copy())
    out["BOLT"] = drawn([("polygon", bolt)], trim, p)

    p = plain.copy()
    row = yy // 16
    col = (xx + row * 8) % 16
    slant = np.abs(yy % 16 - 7.5) * .5
    p[(yy % 16 < 3) | (np.abs(col - 8) > 9 - slant)] = trim
    p[(row == 0) & (yy >= 3) & (np.abs(col - 8) <= 9 - slant) & (xx >= 16)] = black
    out["HONEY"] = p

    p = plain.copy()
    angle = np.arctan2(yy - 34, xx - 15.5) / np.pi * 11
    p[(np.floor(angle) % 2) == 0] = trim
    ring = np.hypot(yy - 32, xx - 15.5)
    p[ring < 12] = white
    p[ring < 9] = trim
    out["SUN"] = p

    p = plain.copy()
    row = yy // 11
    around = np.hypot((xx + row % 2 * 8) % 16 - 7.5, yy % 11)
    p[around > 8] = trim
    p[(around > 6) & (around <= 8)] = shade
    out["OWL"] = p

    paw = [("ellipse", (30, 66, 98, 120))] + [("ellipse", (x - 13, y - 18, x + 13, y + 18)) for x, y in ((18, 58), (46, 26), (82, 26), (110, 58))]
    out["PAW"] = drawn(paw, trim, plain.copy())

    for i, (name, p) in enumerate(out.items()):
        x, y = i % 8 * 32, 144 + i // 8 * 32
        pages[2][y:y + 32, x:x + 32] = p
        textures.append(("PATTERN_" + name, 2, x, y, 32, 32, 0))
    used[2] = 208


def build_icons():
    def base(c0, c1):
        im, d = canvas(32, 32, s=8)
        d.rounded_rectangle((6, 6, 249, 249), 44, fill=(255, 255, 255, 255))
        for y in range(18, 238):
            t = (y - 18) / 220
            d.line((18, y, 237, y), fill=tuple(int(a + (b - a) * t) for a, b in zip(c0, c1)) + (255,))
        return im, d
    white, ink = (255, 255, 255, 255), (30, 26, 44, 255)

    im, d = canvas(32, 32, (44, 50, 66, 255), s=8)
    for k in range(0, 60, 2):
        t = k / 60
        d.rectangle((32 + k, 32 + k, 223 - k, 223 - k), fill=(int(14 + 60 * t), int(120 + 110 * t), int(140 + 90 * t), 255))
    for x in (0, 200):
        for y in (0, 200):
            d.rectangle((x, y, x + 55, y + 55), fill=(170, 180, 198, 255))
    bolt = [(156, 26), (52, 146), (112, 146), (92, 232), (204, 104), (144, 104), (186, 26)]
    d.polygon([(x + 8, y + 8) for x, y in bolt], fill=ink)
    d.polygon(bolt, fill=white)
    add("ITEMBOX", shrink(im, 8), 2, 0, 64)

    im, d = base((255, 130, 50), (190, 30, 30))
    bolt = [(148, 34), (76, 140), (122, 140), (104, 222), (184, 108), (134, 108), (166, 34)]
    d.polygon([(x + 7, y + 7) for x, y in bolt], fill=ink)
    d.polygon(bolt, fill=(255, 236, 90, 255))
    add("ICON_TURBO", shrink(im, 8), 2, 32, 64)

    im, d = base((90, 180, 255), (30, 70, 190))
    shape = [(128, 36), (206, 64), (198, 146), (128, 220), (58, 146), (50, 64)]
    d.polygon(shape, fill=white)
    d.polygon([(128, 60), (182, 80), (176, 138), (128, 192), (80, 138), (74, 80)], fill=(40, 110, 220, 255))
    d.rectangle((118, 86, 138, 160), fill=white)
    d.rectangle((94, 112, 162, 132), fill=white)
    add("ICON_SHIELD", shrink(im, 8), 2, 64, 64)

    im, d = base((190, 200, 80), (90, 120, 30))
    d.ellipse((64, 100, 192, 224), fill=ink)
    d.polygon([(128, 30), (80, 134), (176, 134)], fill=ink)
    d.ellipse((86, 130, 112, 176), fill=(150, 130, 200, 255))
    add("ICON_OIL", shrink(im, 8), 2, 96, 64)

    im, d = base((120, 220, 130), (20, 120, 60))
    d.polygon([(128, 28), (162, 84), (162, 178), (94, 178), (94, 84)], fill=white)
    d.polygon([(128, 28), (162, 84), (94, 84)], fill=(230, 50, 46, 255))
    d.polygon([(94, 128), (56, 190), (94, 178)], fill=(230, 50, 46, 255))
    d.polygon([(162, 128), (200, 190), (162, 178)], fill=(230, 50, 46, 255))
    d.ellipse((112, 98, 144, 130), fill=(60, 130, 220, 255))
    d.polygon([(104, 180), (152, 180), (128, 232)], fill=(255, 200, 60, 255))
    add("ICON_ROCKET", shrink(im, 8), 2, 128, 64)

    im, d = base((190, 110, 250), (80, 30, 160))
    for a in range(12):
        t = a * np.pi / 6
        r = 104 if a & 1 else 66
        d.line((128, 128, 128 + r * np.cos(t), 128 + r * np.sin(t)), fill=(255, 236, 110, 255), width=16)
    d.ellipse((84, 84, 172, 172), fill=white)
    add("ICON_ZAP", shrink(im, 8), 2, 160, 64)

    im, d = base((255, 90, 120), (170, 20, 70))
    for ox, oy in ((-50, 26), (0, -22), (50, 26)):
        pts = [(128 + (x - 128) * .56 + ox, 128 + (y - 128) * .56 + oy) for x, y in bolt]
        d.polygon([(x + 5, y + 5) for x, y in pts], fill=ink)
        d.polygon(pts, fill=(255, 236, 90, 255))
    add("ICON_TRIPLE", shrink(im, 8), 2, 192, 64)

    im, d = canvas(32, 32)
    for x, y, r in ((64, 64, 48), (30, 70, 24), (98, 58, 26), (78, 96, 26), (48, 32, 22)):
        d.ellipse((x - r, y - r * .9, x + r, y + r * .9), fill=(24, 20, 34, 255))
    d.ellipse((44, 40, 78, 58), fill=(110, 90, 170, 255))
    d.ellipse((80, 70, 96, 80), fill=(70, 130, 150, 255))
    add("SPLAT", shrink(im), 2, 224, 64)

    im, d = canvas(48, 48)
    gold, dark, light = (250, 190, 40, 255), (176, 104, 14, 255), (255, 240, 150, 255)
    d.arc((14, 26, 80, 96), 90, 270, fill=gold, width=12)
    d.arc((112, 26, 178, 96), 270, 90, fill=gold, width=12)
    d.pieslice((40, -60, 152, 124), 0, 180, fill=gold)
    d.polygon([(40, 18), (152, 18), (150, 60), (42, 60)], fill=gold)
    d.pieslice((104, -60, 152, 124), 0, 90, fill=dark)
    d.rectangle((56, 24, 70, 84), fill=light)
    d.rectangle((86, 118, 106, 150), fill=dark)
    d.rectangle((58, 148, 134, 164), fill=gold)
    d.rectangle((46, 162, 146, 184), fill=dark)
    d.rectangle((34, 12, 158, 24), fill=light)
    grey = lambda c: (lambda v: (v * .86, v * .92, v))(c.mean() * 1.45)
    add("CUP_GOLD", shrink(im), 2, 0, 96, {
        "CUP_SILVER": grey,
        "CUP_BRONZE": lambda c: (c[0] * .82, c[1] * .60, c[2] * .55 + 16),
        "CUP_NONE": lambda c: (c.mean() * .34 + 14,) * 2 + (c.mean() * .34 + 34,)})

    m = pixel_text("KART 82K", 7)
    out = np.zeros((64, 248, 4), np.uint8)
    y, x = 13, (248 - m.shape[1]) // 2 - 1
    for dy, dx in ((4, 3), (3, 3), (2, 2), (0, 2), (2, 0), (-2, 0), (0, -2), (-2, -2), (2, -2), (-2, 2)):
        ys, xs = np.nonzero(m)
        ys, xs = ys + y + dy, xs + x + dx
        keep = (xs >= 0) & (xs < 248)
        out[ys[keep], xs[keep]] = (24, 12, 34, 255)
    bands = [(255, 246, 170), (255, 222, 70), (255, 176, 30), (244, 104, 24), (206, 36, 26)]
    for row in range(35):
        line = out[y + row, x:x + m.shape[1]]
        line[m[row] > 0] = bands[row // 7] + (255,)
    add("LOGO", Image.fromarray(out, "RGBA"), 2, 0, 0)


def build_fonts():
    fonts, x, y = [], 0, 0
    for scale in (2, 3, 4):
        h, glyphs = 5 * scale + 2, []
        for ch in CHARS:
            m = np.kron(np.array(glyph(ch)), np.ones((scale, scale), int))
            w = m.shape[1] + 2
            if x + w > 256:
                x, y = 0, y + h
            cell = np.zeros((h, w), np.uint8)
            cell[2:, 2:][m > 0] = 1
            cell[:-2, :-2][m > 0] = 15
            pages[0][y:y + h, x:x + w] = cell
            glyphs.append((x, y, w))
            x += w
        fonts.append((h, scale, glyphs))
        x, y = 0, y + h
    used[0] = y
    font_clut = len(cluts)
    cluts.append([0] + [rgb555((8 + 247 * i / 14,) * 3) for i in range(15)])
    return fonts, font_clut


def main():
    build_world()
    build_icons()
    build_patterns()
    fonts, font_clut = build_fonts()

    blob = b""
    for page, n in zip(pages, used):
        p = page[:n]
        blob += (p[:, 0::2] | p[:, 1::2] << 4).astype(np.uint8).tobytes()
    clut_words = np.zeros((4, 256), np.uint16)
    for i, c in enumerate(cluts):
        clut_words[i // 16, i % 16 * 16:i % 16 * 16 + 16] = c
    blob += clut_words.tobytes()
    open("art.bin", "wb").write(blob)

    out = ["#pragma once", '#include "psx.h"', "", "enum {"]
    out += ["    %s," % n for n, *_ in textures] + ["    TEXTURES", "};", ""]
    out.append("#define ART_ROWS { %d, %d, %d }" % tuple(used))
    out.append("#define FONT_CLUT %d" % font_clut)
    out.append('#define FONT_CHARS "%s"' % CHARS)
    out.append("#ifdef ART_TABLES")
    out.append("static const struct { u8 page, x, y, w, h, clut; } tex[TEXTURES] = {")
    out += ["    { %d, %d, %d, %d, %d, %d }," % (p, x, y, w, h, c) for _, p, x, y, w, h, c in textures]
    out.append("};")
    out.append("static const struct { u8 h, scale; struct { u8 x, y, w; } glyph[%d]; } fonts[3] = {" % len(CHARS))
    for h, scale, glyphs in fonts:
        out.append("    { %d, %d, { %s } }," % (h, scale, ", ".join("{%d,%d,%d}" % g for g in glyphs)))
    out += ["};", "#endif", ""]
    open("art.h", "w").write("\n".join(out))

    sheet = Image.new("RGB", (768 + 20, 256), (90, 30, 90))
    for n, p in enumerate(pages):
        view = np.zeros((256, 256, 3), np.uint8)
        view[:] = (90, 30, 90)
        for _, pg, x, y, w, h, c in ([t for t in textures if t[1] == n] if n else [(0, 0, 0, 0, 256, used[0], font_clut)]):
            pal = np.array([((v & 31) << 3, (v >> 5 & 31) << 3, (v >> 10 & 31) << 3) for v in cluts[c]], np.uint8)
            cell = p[y:y + h, x:x + w]
            region = view[y:y + h, x:x + w]
            region[cell > 0] = pal[cell[cell > 0]]
        sheet.paste(Image.fromarray(view), (n * 266, 0))
    sheet.resize((sheet.width * 2, 512), 0).save("../sheet.png")
    print("textures", len(textures), "cluts", len(cluts), "rows", used, "bytes", len(blob))


main()
