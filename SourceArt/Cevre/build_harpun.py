"""Zipkin ve balik.

Kullanim: python build_harpun.py <fbx_klasoru> [onizleme_klasoru] [model,model]
SM_Zipkin: ucu +X'e bakar, orijin elin tuttugu yer. Uc x = 78, halatin baglandigi halka x = -62 (ARaftHarpoon bunlari kullanir).
SM_Balik: burnu +X'e bakar, orijin govdenin ortasi, boy ~62 cm.
"""
from cevrekit import *

UC, HALKA = 78.0, -62.0
BOY = lambda x: face((x, 0, 0), (1, 0, 0), (0, 1, 0))                      # yerel Z = +X


def zipkin():
    m = Cevre("SM_Zipkin")
    # sap: hafif sis karinli, elle yontulmus agac
    z = np.linspace(-56, 40, 26); t = np.arange(20) / 20 * TAU; g = gurultu(11)
    r = 1.75 + .35 * np.cos((z + 6) / 62 * np.pi / 2) ** 2
    m.loft("Kiris", [lift(np.stack([(a + .10 * g(q, 3 * np.cos(t))) * np.cos(t), (a + .10 * g(q + 200, 3 * np.sin(t))) * np.sin(t)], 1), q) for q, a in zip(z, r)], BOY(0), uv=2.0, wet=.15)
    # elin tuttugu yerde ve ucta halat sargisi
    M = BOY(0)
    for a, tur, h in ((-9, 13, .42), (31, 8, .42)):
        k = np.linspace(0, tur * TAU, tur * 18); R0 = 2.25 if a < 0 else 2.05
        m.halat(apply(M, np.stack([R0 * np.cos(k), R0 * np.sin(k), a + k / TAU * h * 2.05], 1)), h, it=0, adim=.5, tint=.95)
    # celik kovan, sac bilezikler, govde
    m.lathe("Demir", [(0, 38), (2.2, 38), (2.35, 39), (2.1, 47), (1.25, 53), (0, 53)], M, 28, .35, step=3)
    for q in (39.6, 45.5): m.lathe("Pirinc", [(2.0, q), (2.55, q + .1), (2.55, q + 1.3), (2.0, q + 1.4)], M, 28, .15, closed=True)
    m.lathe("Galvaniz", [(0, 52), (.95, 52), (.85, 66), (0, 66)], M, 18, .1, step=3)
    # yaprak uc ve iki cengel: et kalinligi keskin kenara iner
    uc = np.array([(62, 0), (66, 2.9), (69.5, 2.5), (UC, .05), (69.5, -2.5), (66, -2.9)])
    for k, ka in ((1.0, .12), (.55, .75)):
        c = uc.mean(0); m.extrude("Galvaniz", (c + (uc - c) * k)[::-1], -ka, ka, .08, None, seg=1)
    for s in (-1, 1):
        kanca = np.array([(66.5, s * .5), (63.5, s * 3.2), (56.5, s * 6.0), (55.6, s * 5.5), (60.0, s * 2.7), (61.5, s * .5)]); m.extrude("Galvaniz", kanca if s < 0 else kanca[::-1], -.42, .42, .16, None, seg=1)
    # arkada halka ve dugum
    m.lathe("Demir", [(0, -59), (1.0, -59), (1.9, -57.5), (2.0, -52), (1.75, -51.5), (0, -51.5)], M, 24, .25)
    m.tube("Demir", [(HALKA + 3.2 * np.cos(a), 0, 3.2 * np.sin(a)) for a in np.arange(28) / 28 * TAU], .55, n=10, it=0, closed=True, step=2)
    for i, a in enumerate((-.7, .0, .7)): b = np.linspace(0, TAU, 22)[:-1]; m.halat(np.stack([HALKA - 3.2 + 1.3 * np.cos(b), np.full(21, a), 1.3 * np.sin(b)], 1), .42, it=0, kapali=True, adim=.5)
    return m


def balik():
    """Istavrit gibi mekik govde, catal kuyruk, sirt ve karin yuzgecleri."""
    m = Cevre("SM_Balik"); L = 27.0; t = np.arange(28) / 28 * TAU
    k = keys([(-L, .9, .55), (-L * .78, 1.7, .8), (-L * .4, 4.6, 2.3), (0, 6.6, 3.3), (L * .35, 6.4, 3.3), (L * .68, 4.7, 2.6), (L * .9, 2.6, 1.5), (L * 1.02, .6, .45)], 30)
    # yerel X = dunya Y (en), yerel Y = dunya Z (boy); sirt biraz sivri
    m.loft("Balik", [lift(np.stack([w * np.cos(t), h * np.sin(t) * (1 + .06 * np.sin(t))], 1), x) for x, h, w in k], face((0, 0, 0), (1, 0, 0), (0, 1, 0)), uv=2.0)
    D = R("x", 90)                                                        # yerel XY -> dunya XZ
    def yuzgec(p, ka): p = np.asarray(p, float); m.extrude("Balik", p if (p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]).sum() > 0 else p[::-1], -ka, ka, .06, D, seg=1)
    yuzgec([(-24.5, .3), (-35, 9.0), (-30.6, .2), (-24.5, 0)], .28); yuzgec([(-24.5, -.3), (-24.5, 0), (-30.6, -.2), (-35, -9.0)], .28)
    yuzgec([(9, 5.8), (4.5, 11.2), (-1, 8.6), (-9, 5.2)], .2); yuzgec([(-5, -5.4), (-9.5, -9.2), (-15, -3.6)], .2); yuzgec([(-10, 4.4), (-13, 6.8), (-20, 2.0)], .2)
    for s in (-1, 1):
        m.extrude("Balik", np.array([(0, 0), (-8.5, -2.6), (-9.5, .6), (-1, 1.8)]), -.14, .14, .04, T(11, s * 3.0, -1.8) @ R("z", -s * 24) @ D, seg=1)
        m.lathe("Beyaz", [(0, 0), (1.05, 0), (.8, .42), (0, .5)], face((20.6, s * 2.0, 1.5), (.25, s, .12)), 16, .1); m.lathe("Siyah", [(0, .3), (.55, .3), (.4, .62), (0, .68)], face((20.6, s * 2.0, 1.5), (.25, s, .12)), 14, .08)
        m.tube("Siyah", [(14.4, s * 3.05, 3.4), (13.0, s * 3.3, 1.0), (13.2, s * 3.15, -1.6), (14.6, s * 2.7, -3.4)], .16, n=6, step=1)     # solungac
    return m


U = dict(SM_Zipkin=zipkin, SM_Balik=balik)
if __name__ == "__main__":
    U = {k: (lambda f=f, i=i: (tohum(900 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Zipkin=[(-62, 20), (-62, 28, 4.0, (62, 0, 0)), (-62, 28, 4.0, (-52, 0, 0)), (-20, 40)], SM_Balik=[(-90, 6), (-40, 20), (30, 15), (-90, 70)]))
