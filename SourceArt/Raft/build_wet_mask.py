"""Salin islaklik maskesini ve su yuzeyi normalini uretir (doseme seklinde tekrar eder).
R: emilme lekeleri (damar = U boyunca uzun)   G: sicrama damlalari (0 = yok, 1 = damlanin ortasi)   B: birikinti cukurlari
Normal: damlalarin kubbesi + birikintinin damar boyunca hafif kivrimi (hareketsiz).
Kullanim: python build_wet_mask.py <maske.png> <normal.png>
"""
import sys
import numpy as np
from PIL import Image

N = 1024
rng = np.random.default_rng(11)


def noise(cells_u, cells_v, octaves, gain=0.5):
    """Dikissiz gurultu; frekans uzayinda, damar yonunde uzatilmis. Esit dagilimli 0..1 doner."""
    fu = np.fft.fftfreq(N, 1 / N)[None, :] / cells_u
    fv = np.fft.fftfreq(N, 1 / N)[:, None] / cells_v
    f = np.hypot(fu, fv)
    amp = sum((gain / 2) ** o * np.exp(-((f / 2 ** o - 1) ** 2) / 0.18) for o in range(octaves))
    spec = np.fft.fft2(rng.standard_normal((N, N))) * amp
    x = np.real(np.fft.ifft2(spec))
    order = np.empty(N * N)
    order[np.argsort(x, axis=None)] = np.linspace(0, 1, N * N)
    return order.reshape(N, N)


def droplets():
    """Kume kume, cogu kucuk damlalar; bazilari firlama yonunde uzamis."""
    out = np.zeros((N, N))
    dome = np.zeros((N, N))
    density = noise(3, 3, 2)
    placed = 0
    while placed < 1500:
        x, y = rng.uniform(0, N, 2)
        if rng.random() > density[int(y), int(x)] ** 2.2:
            continue
        placed += 1
        r = min(2.2 * (1 + rng.pareto(1.9)), 17)
        stretch, angle = rng.uniform(1, 1.7), rng.uniform(0, np.pi)
        m = int(r * 2) + 3
        yy, xx = np.mgrid[-m:m + 1, -m:m + 1]
        a = xx * np.cos(angle) + yy * np.sin(angle)
        b = -xx * np.sin(angle) + yy * np.cos(angle)
        theta = np.arctan2(b, a)
        wobble = 1 + 0.13 * np.sin(3 * theta + rng.uniform(0, 6.3)) + 0.08 * np.sin(5 * theta + rng.uniform(0, 6.3))
        d = np.hypot(a / stretch, b) / (r * wobble)
        v = np.clip(1 - d ** 2, 0, 1) * rng.uniform(0.45, 1)
        iy, ix = (int(y) + yy) % N, (int(x) + xx) % N
        out[iy, ix] = np.maximum(out[iy, ix], v)
        dome[iy, ix] = np.maximum(dome[iy, ix], np.clip(1 - d ** 2, 0, 1) * r * 0.24)  # kenar egimi ~25 derece
    return out, dome


def slopes(h):
    return (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2


stain = noise(4, 11, 6, 0.7)
drops, dome = droplets()
pools = noise(5, 13, 4, 0.5)
Image.fromarray((np.stack([stain, drops, pools], -1) * 255 + 0.5).astype(np.uint8)).save(sys.argv[1])

film = noise(9, 22, 3, 0.45)
sx, sy = slopes(film)
k = np.tan(np.radians(7)) / np.sqrt(np.mean(sx ** 2 + sy ** 2))  # ortalama 7 derece egim
bead = dome > 0
dx, dy = slopes(dome)
sx, sy = np.where(bead, dx, sx * k), np.where(bead, dy, sy * k)
n = np.stack([-sx, -sy, np.ones((N, N))], -1)
n /= np.linalg.norm(n, axis=-1, keepdims=True)
Image.fromarray(((n * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8)).save(sys.argv[2])
