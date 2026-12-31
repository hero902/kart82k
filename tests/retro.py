import ctypes as C, os, struct, subprocess, sys
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = ROOT + "/src/"
lib = C.CDLL(ROOT + "/vendor/pcsx_rearmed/pcsx_rearmed_libretro.so")
ENV = C.CFUNCTYPE(C.c_bool, C.c_uint, C.c_void_p)
VIDEO = C.CFUNCTYPE(None, C.c_void_p, C.c_uint, C.c_uint, C.c_size_t)
SAMPLE = C.CFUNCTYPE(None, C.c_int16, C.c_int16)
BATCH = C.CFUNCTYPE(C.c_size_t, C.POINTER(C.c_int16), C.c_size_t)
POLL = C.CFUNCTYPE(None)
STATE = C.CFUNCTYPE(C.c_int16, C.c_uint, C.c_uint, C.c_uint, C.c_uint)


class Game(C.Structure):
    _fields_ = [("path", C.c_char_p), ("data", C.c_void_p), ("size", C.c_size_t), ("meta", C.c_char_p)]


fmt, last, audio, keep = [0], [None], [], []
held = [set(), set()]
axes = [{}, {}]
sysdir = C.c_char_p(b"/tmp")
OPTIONS = {b"pcsx_rearmed_memcard1": b"libretro"}


def env(cmd, data):
    if cmd == 10:
        fmt[0] = C.cast(data, C.POINTER(C.c_int))[0]
        return True
    if cmd in (9, 31):
        C.cast(data, C.POINTER(C.c_char_p))[0] = sysdir
        return True
    if cmd == 15:
        v = C.cast(data, C.POINTER(C.c_char_p))
        if v[0] in OPTIONS:
            v[1] = OPTIONS[v[0]]
            return True
    return False


def video(p, w, h, pitch):
    if p:
        raw = np.frombuffer(C.string_at(p, pitch * h), np.uint16).reshape(h, pitch // 2)[:, :w]
        last[0] = np.dstack([(raw >> 11) << 3, (raw >> 5 & 63) << 2, (raw & 31) << 3]).astype(np.uint8)


def batch(p, n):
    audio.append(np.ctypeslib.as_array(p, (n * 2,)).copy())
    return n


def state(port, dev, idx, i):
    if port > 1:
        return 0
    if dev & 255 == 5:
        return axes[port].get((idx, i), 0)
    return int(i in held[port])


cbs = [ENV(env), VIDEO(video), SAMPLE(lambda a, b: None), BATCH(batch), POLL(lambda: None), STATE(state)]
for name, cb in zip(("environment", "video_refresh", "audio_sample", "audio_sample_batch", "input_poll", "input_state"), cbs):
    getattr(lib, "retro_set_" + name)(cb)
lib.retro_get_memory_data.restype = C.c_void_p
lib.retro_get_memory_data.argtypes = [C.c_uint]
lib.retro_get_memory_size.restype = C.c_size_t
lib.retro_load_game.restype = C.c_bool


def boot(exe, card=None, pads=2, analog=False):
    global ram
    lib.retro_init()
    assert lib.retro_load_game(C.byref(Game(exe.encode(), None, 0, None)))
    for p in range(pads):
        lib.retro_set_controller_port_device(p, 517 if analog else 1)
    if card:
        C.memmove(lib.retro_get_memory_data(0), card, len(card))
    ram = lib.retro_get_memory_data(2)


def read_card():
    return C.string_at(lib.retro_get_memory_data(0), 131072)


B, SELECT, START, UP, DOWN, LEFT, RIGHT, TRI, CIRCLE, L1, R1, L2, R2 = 0, 2, 3, 4, 5, 6, 7, 9, 8, 10, 11, 12, 13
CROSS, SQUARE = 0, 1


def run(n=1, one=(), two=()):
    held[0].clear(); held[0].update(one)
    held[1].clear(); held[1].update(two)
    for _ in range(n):
        lib.retro_run()


def tap(b, wait=16, port=0):
    run(2, [b] if not port else [], [b] if port else [])
    run(wait)


def level():
    a = np.concatenate(audio) if audio else np.zeros(1)
    audio.clear()
    return int(np.abs(a.astype(int)).max())


def shot():
    return Image.fromarray(last[0])


def sheet(shots, path, cols=3, scale=1):
    w, h = shots[0].width * scale, shots[0].height * scale
    out = Image.new("RGB", (cols * (w + 4), (len(shots) + cols - 1) // cols * (h + 4)), "white")
    for i, s in enumerate(shots):
        out.paste(s.resize((w, h), 0), (i % cols * (w + 4), i // cols * (h + 4)))
    out.save(path, quality=86)


sym = {}


def symbols():
    for l in subprocess.check_output(["mipsel-linux-gnu-nm", SRC + "kart.elf"], text=True).splitlines():
        p = l.split()
        if len(p) == 3:
            sym[p[2]] = int(p[0], 16) & 0x1FFFFF


def word(name, off=0):
    return struct.unpack("<i", C.string_at(ram + sym[name] + off, 4))[0]


def half(name, off=0):
    return struct.unpack("<h", C.string_at(ram + sym[name] + off, 2))[0]


def put(name, value, off=0):
    C.memmove(ram + sym[name] + off, struct.pack("<i", value), 4)


FIELDS = """pos_x pos_z vel_x vel_z speed heading steer seg along lateral y vy air slope lap lap_time total_time best halfway done place
item charges boost shield spin drift slide draft stuck wrong notice bump banner warned zapped revving gear rpm wheel kart view skidding
cam_heading cam_tilt cam_y shake fall""".split()


def P(field, who=0):
    return word("players", (who * len(FIELDS) + FIELDS.index(field)) * 4)


def setp(field, value, who=0):
    put("players", value, (who * len(FIELDS) + FIELDS.index(field)) * 4)


RF = "s lane speed spin wait boost done kart skill wheel goal".split()


def RV(i, field):
    return word("rivals", (i * len(RF) + RF.index(field)) * 4)


symbols()
