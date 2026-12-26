"""Modul malzemesinin texture'lari (hepsi dikissiz) ve etiket atlasi.

Kullanim: python build_module_textures.py <tarama_klasoru> <cikti_klasoru>
Taramalar CC0, ambientCG 2K-JPG: PaintedMetal004, PaintedMetal006, Rust005, Rust009, Metal046B, Rubber004
"""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SRC, OUT = sys.argv[1:3]
N = 2048
rng = np.random.default_rng(5)


def load(a, m, mode="L"):
    im = Image.open(f"{SRC}/{a}/{a}_2K-JPG_{m}.jpg").convert(mode)
    return np.asarray(im if im.size == (N, N) else im.resize((N, N), Image.LANCZOS)).astype(float) / 255


FX, FY = np.meshgrid(np.fft.rfftfreq(N, 1 / N), np.fft.fftfreq(N, 1 / N))


def blur(a, px):
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * px / N) ** 2 * (FX ** 2 + FY ** 2)), (N, N))


def rank(a):
    """Degerleri 0..1 arasina esit dagitir: esik = kaplanan alan orani."""
    o = np.empty(N * N); o[np.argsort(a, axis=None)] = np.linspace(0, 1, N * N); return o.reshape(N, N)


def fractal(lo, hi, p):
    """lo..hi frekanslari arasinda dikissiz gurultu, ortalamasi 0, sapmasi 1."""
    f = np.hypot(FX, FY); amp = np.where((f >= lo) & (f <= hi), 1 / np.maximum(f, 1) ** p, 0)
    a = np.fft.irfft2(np.fft.rfft2(rng.standard_normal((N, N))) * amp, (N, N)); return (a - a.mean()) / a.std()


def save(a, name):
    Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(f"{OUT}/{name}.png")


# --- maskeler: R boya dokulme sirasi (0 = once dokulur), G cizik, B kir/leke ---
flake = 1 - np.clip((load("PaintedMetal006", "Displacement") - .16) / .12, 0, 1)      # taramadaki dokulmus boya
near = sum(blur(flake, s) * k for s, k in ((2, .5), (10, .8), (36, 1.0)))
order = 1 - rank(near + .17 * fractal(6, 500, 1.35) + .05 * fractal(60, 1000, 1.0))
scratch = np.clip((1 - load("PaintedMetal004", "Opacity") - .12) / .5, 0, 1)
grunge = rank(.6 * fractal(2, 200, 1.5) + .8 * (blur(load("Rust005", "Roughness"), 2) - .7) * 5)
save(np.stack([order, scratch, grunge], -1), "T_Module_M")

# --- normaller ---
n1 = load("PaintedMetal004", "NormalDX", "RGB") * 2 - 1
peel = fractal(90, 420, .8) * .55                                                    # hafif portakal kabugu boya
n1[..., 0] += (np.roll(peel, -1, 1) - np.roll(peel, 1, 1)) * .10; n1[..., 1] += (np.roll(peel, -1, 0) - np.roll(peel, 1, 0)) * .10
n1 /= np.linalg.norm(n1, axis=-1, keepdims=True); save(n1 * .5 + .5, "T_Module_N")
save(load("Rust005", "NormalDX", "RGB"), "T_ModuleRust_N"); save(load("Rubber004", "NormalDX", "RGB"), "T_ModuleRubber_N")

# --- pas rengi: iki tarama, koyu ve turuncu bolgeler ---
k = np.clip(.5 + .35 * fractal(2, 60, 1.6), 0, 1)[..., None]
save((load("Rust005", "Color", "RGB") * (1 - k) + load("Rust009", "Color", "RGB") * .78 * k), "T_ModuleRust_BC")

# --- etiket atlasi (2048 x 1024, sol ust kose saydam) ---
A = Image.new("RGBA", (2048, 1024), (235, 235, 230, 0)); FONT = "C:/Windows/Fonts/"
font = lambda n, s: ImageFont.truetype(FONT + n, s)
WHITE, BLACK, RED, YEL = (232, 230, 222, 255), (16, 16, 17, 255), (176, 24, 16, 255), (240, 176, 12, 255)


def paste(im, x, y): A.paste(im, (x, y))


# motor yan yazisi: 1024 x 448, kenarda en az 40 px saydam pay
m = Image.new("RGBA", (1024, 448), (235, 235, 230, 0)); d = ImageDraw.Draw(m)
d.polygon([(60, 300), (960, 300), (930, 330), (60, 330)], fill=WHITE); d.polygon([(60, 344), (916, 344), (900, 360), (60, 360)], fill=BLACK)
t = Image.new("RGBA", (1024, 448), (235, 235, 230, 0)); ImageDraw.Draw(t).text((40, 92), "DRIFT", font=font("ariblk.ttf", 190), fill=WHITE)
t = t.transform(t.size, Image.AFFINE, (1, .22, -66, 0, 1, 0), Image.BICUBIC); m.alpha_composite(t)
t = Image.new("RGBA", (1024, 448), (235, 235, 230, 0)); ImageDraw.Draw(t).text((770, 176), "40", font=font("ariblk.ttf", 104), fill=YEL)
t = t.transform(t.size, Image.AFFINE, (1, .22, -66, 0, 1, 0), Image.BICUBIC); m.alpha_composite(t); paste(m, 64, 32)

# ikaz seridi: 1024 x 256, dikissiz
h = np.zeros((256, 1024, 4), np.uint8); yy, xx = np.mgrid[0:256, 0:1024]; h[...] = np.where((((xx + yy) % 256) < 128)[..., None], YEL, BLACK); paste(Image.fromarray(h), 64, 512)

# batarya etiketi: 512 x 384
b = Image.new("RGBA", (512, 384), WHITE); d = ImageDraw.Draw(b); d.rectangle((0, 0, 512, 92), fill=YEL); d.polygon([(52, 14), (92, 80), (12, 80)], fill=BLACK); d.polygon([(56, 30), (42, 56), (51, 56), (46, 74), (64, 48), (54, 48)], fill=YEL)
d.text((112, 22), "HIGH VOLTAGE", font=font("bahnschrift.ttf", 54), fill=BLACK); d.text((22, 104), "48V", font=font("ariblk.ttf", 112), fill=BLACK); d.text((300, 146), "120 Ah", font=font("bahnschrift.ttf", 60), fill=BLACK)
d.line((22, 256, 490, 256), fill=BLACK, width=4); d.text((22, 268), "LiFePO4 MARINE CELL   IP67", font=font("bahnschrift.ttf", 33), fill=BLACK); d.text((22, 316), "KEEP DRY  -  LIFT BY HANDLE", font=font("bahnschrift.ttf", 33), fill=RED); paste(b, 1152, 32)

# simsek: 320 x 320 saydam
z = Image.new("RGBA", (320, 320), (16, 16, 17, 0)); ImageDraw.Draw(z).polygon([(188, 26), (70, 176), (148, 176), (118, 294), (250, 128), (168, 128)], fill=BLACK); paste(z, 1152, 448)

# fren plakalari: 320 x 160 ve 320 x 192
p = Image.new("RGBA", (320, 160), RED); d = ImageDraw.Draw(p); d.rectangle((8, 8, 311, 151), outline=WHITE, width=5); d.text((160, 78), "BRAKE", font=font("ariblk.ttf", 72), fill=WHITE, anchor="mm"); paste(p, 1696, 32)
p = Image.new("RGBA", (320, 192), BLACK); d = ImageDraw.Draw(p); d.text((18, 14), "OFF", font=font("bahnschrift.ttf", 52), fill=WHITE); d.text((302, 14), "FULL", font=font("bahnschrift.ttf", 52), fill=YEL, anchor="ra")
d.polygon([(24, 150), (240, 150), (240, 84)], fill=WHITE); d.polygon([(250, 84), (298, 117), (250, 150)], fill=YEL); paste(p, 1696, 224)

# yuva yazisi: 512 x 128 saydam
p = Image.new("RGBA", (512, 128), (24, 25, 27, 0)); d = ImageDraw.Draw(p); d.text((256, 62), "MODULE PORT", font=font("bahnschrift.ttf", 72), fill=(24, 25, 27, 255), anchor="mm"); paste(p, 1504, 448)
A.save(f"{OUT}/T_ModuleDecals.png")
