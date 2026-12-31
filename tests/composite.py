"""NTSC composite simulation: encode a 320-wide frame to one signal per line, decode it like a plain TV."""
import numpy as np
from PIL import Image

OVER = 8
CYCLES = 1 / 1.875 / OVER
YIQ = np.array([[.299, .587, .114], [.596, -.274, -.322], [.211, -.523, .312]])
RGB_ = np.linalg.inv(YIQ)


def low(x, cut, taps=129):
    n = np.arange(taps) - taps // 2
    k = np.sinc(2 * cut * n) * np.hamming(taps)
    k /= k.sum()
    pad = np.pad(x, ((0, 0), (taps // 2, taps // 2)), mode="edge")
    size = pad.shape[1] + taps
    out = np.fft.irfft(np.fft.rfft(pad, size) * np.fft.rfft(k, size), size)
    return out[:, taps - 1:taps - 1 + x.shape[1]]


def tv(image, phase=0.0):
    a = np.asarray(image.convert("RGB"), float) / 255
    a = np.repeat(a, OVER, 1) @ YIQ.T
    h, w = a.shape[:2]
    t = np.arange(w) * CYCLES + (np.arange(h)[:, None] * (3413 / 15)) + phase
    c, s = np.cos(2 * np.pi * t), np.sin(2 * np.pi * t)
    mhz = 1 / (6.7116 * OVER)
    i, q = low(a[..., 1], 1.3 * mhz), low(a[..., 2], 1.3 * mhz)
    signal = low(a[..., 0] + i * c + q * s, 4.2 * mhz)
    band = signal - low(signal, 2.6 * mhz)
    y = low(signal - low(band * c, .6 * mhz) * 2 * c - low(band * s, .6 * mhz) * 2 * s, 4.2 * mhz)
    out = np.stack([y, low(band * c, .6 * mhz) * 2, low(band * s, .6 * mhz) * 2], -1) @ RGB_.T
    return out[:, OVER // 4::OVER // 2].clip(0, 1)


def picture(image, phase=0.0):
    return Image.fromarray((tv(image, phase) * 255).astype(np.uint8)).resize((image.width * 3, image.height * 3), Image.BILINEAR)


def shimmer(image):
    """Average change between two frames of a still picture, caused only by the colour carrier."""
    return float(np.abs(tv(image, 0) - tv(image, .5)).mean() * 255)
