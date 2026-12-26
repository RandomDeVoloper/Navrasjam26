"""Moduler ahsap iskele seti (A10): kare zemin, uzun parca, rampa, halatli direk, korkuluk.

Kullanim: python build_iskele.py <fbx_klasoru> [onizleme_klasoru] [model,model]
200 cm izgara. Orijin guverte ust yuzunun ortasi: z = 0 yurunen yuz. Suyun z = -75'te oldugu varsayilir (islak iz icin).
"""
from cevrekit import *

SU = -75.0
islak = lambda P: np.clip((SU + 34 + 5 * np.sin(P[:, 0] * .13 + P[:, 1] * .17) - P[:, 2]) / 26, 0, 1)      # su hatti ustunde yumusak gecis
DIP = -330.0


def doseme(m, x0, x1, kiris_y, yari=100.0, z=0.0, M=None):
    """x boyunca dizilen, y'ye uzanan guverte tahtalari ve civileri."""
    f = (lambda p: p) if M is None else (lambda p: apply(M, np.array([p]))[0]); up = (0, 0, 1) if M is None else M[:3, 2]; n = int(round((x1 - x0) / 19.4)); w = rng.uniform(17.5, 21.5, n); w *= (x1 - x0) / w.sum(); x = x0
    for k in w:
        c, e0, e1, dz = x + k / 2, rng.uniform(-2.2, 1.4), rng.uniform(-2.2, 1.4), rng.uniform(-.35, .35); t = 4.4
        m.tahta(f((c, -yari - e0 + 1, z - t / 2 + dz)), f((c, yari + e1 - 1, z - t / 2 + dz)), k - rng.uniform(.6, 1.5), t, yan=(1, 0, 0) if M is None else M[:3, 0], wet=.12, r=.7)
        for y in kiris_y:
            for s in (-1, 1): m.civi(f((c + s * k * .27 + rng.uniform(-.6, .6), y + rng.uniform(-1.2, 1.2), z + dz - .05)), up, rng.uniform(.5, .62))
        x += k


def kazik(m, x, y, ust, dip=DIP, r=11.5):
    m.kutuk((x, y, dip), (x + rng.uniform(-2, 2), y + rng.uniform(-2, 2), ust), r * rng.uniform(1.0, 1.08), r * rng.uniform(.9, .97), wet=islak, tepe=1.0)


def zemin():
    m = Cevre("SM_Iskele_Zemin"); ky = (-78, 0, 78); doseme(m, -100, 100, ky)
    for y in ky: m.tahta((-99, y, -12.6), (99, y, -12.6), 16, 9, mat="Kiris", yan=(0, 0, 1), wet=islak, r=.9)
    for x in (-68, 68):
        m.tahta((x, -97, -28.6), (x, 97, -28.6), 16, 14, mat="Kiris", yan=(0, 0, 1), wet=islak, r=1.1)
        for y in (-70, 70):
            kazik(m, x, y, -36.4); s = np.sign(y)
            for q in (-1, 1): m.rbox("Demir", .7, 6, 26, T(x + q * 7.4, y, -34), .2); m.bolt((x + q * 7.7, y, -28), (q, 0, 0), 1.2, "Demir", rot=y + q * 9); m.bolt((x + q * 7.7, y, -40), (q, 0, 0), 1.2, "Demir", rot=y * q)
    return m


def uzun():
    m = Cevre("SM_Iskele_Uzun"); ky = (-80, 0, 80); doseme(m, -300, 300, ky)
    for y in ky:
        a = rng.uniform(-40, 40)
        for x0, x1 in ((-299, a - .4), (a + .4, 299)): m.tahta((x0, y, -13.4), (x1, y, -13.4), 18, 9.5, mat="Kiris", yan=(0, 0, 1), wet=islak, r=.9)
    for x in (-220, 0, 220):
        for q in (-1, 1): m.tahta((x + q * 13.5, -99, -31.4), (x + q * 13.5, 99, -31.4), 18, 8, mat="Kiris", yan=(0, 0, 1), wet=islak, r=.9)
        for y in (-76, 76):
            kazik(m, x, y, -23.5, r=12.5)
            for z in (-27, -36): [m.bolt((x + q * 17.6, y + (z + 31) * .5, z), (q, 0, 0), 1.35, "Demir", rot=y + z) for q in (-1, 1)]
        for s in (-1, 1): m.tahta((x + s * 15.5, -84 * s, -52), (x + s * 15.5, 84 * s, -142), 15, 5, mat="Kiris", yan=(0, .5, 1), wet=islak, r=.7); [m.bolt((x + s * 18.2, y * s, z), (s, 0, 0), 1.3, "Demir", rot=z) for y, z in ((-74, -57.5), (74, -136.5))]
    for s in (-1, 1): m.tahta((-298, s * 101.8, -9), (298, s * 101.8, -9), 17, 4, yan=(0, 0, 1), wet=islak, r=.7); [m.civi((x, s * 103.7, -9 + q * 4), (0, s, 0), .6) for x in np.arange(-280, 300, 80) for q in (-1, 1)]
    return m


def rampa(dus=100.0, boy=400.0):
    m = Cevre("SM_Iskele_Rampa"); L = np.hypot(boy, dus); M = T(-boy / 2, 0, 0) @ R("y", np.degrees(np.arctan2(dus, boy))) ; ky = (-80, 0, 80); f = lambda x, y, z: apply(M, np.array([(x, y, z)]))[0]; up = M[:3, 2]
    doseme(m, 0, L, ky, M=M)
    for y in ky: m.tahta(f(1, y, -12.6), f(L - 1, y, -12.6), 16, 9, mat="Kiris", yan=up, wet=islak, r=.9)
    for x in np.arange(24, L - 10, 43.):                                                                             # kaymayi onleyen citalar
        m.tahta(f(x, -70 + rng.uniform(-3, 3), 1.5), f(x, 70 + rng.uniform(-3, 3), 1.5), 5.2, 3.2, yan=M[:3, 0], r=.6, wet=.1); [m.civi(f(x, y, 3.0), up, .55) for y in (-62, -20, 20, 62)]
    for s in (-1, 1):
        m.tahta(f(2, s * 95, 4.2), f(L - 2, s * 95, 4.2), 9.5, 8.4, mat="Kiris", yan=(0, 1, 0), r=1.0, wet=.1); [m.bolt(f(x, s * 95, 8.3), up, 1.1, "Demir", rot=x) for x in np.arange(30, L, 88)]
    for x in (62, L - 62):
        a = f(x, 0, 0); m.tahta((a[0], -98, a[2] - 29), (a[0], 98, a[2] - 29), 15, 13, mat="Kiris", yan=(0, 0, 1), wet=islak, r=1.0); [kazik(m, a[0], y, a[2] - 36.4) for y in (-72, 72)]
    return m


def direk():
    m = Cevre("SM_Iskele_Direk"); m.kutuk((0, 0, DIP), (1.5, -1, 122), 16.5, 14.2, wet=islak, tepe=2.6, n=52, adim=4.5); r = 14.9
    m.sarim((1, -.6), r + .1, 58, 7, 1.9); m.sarim((.8, -.5), r + .5, 24, 3, 1.9, tint=.9)
    m.lathe("Demir", [(r - .4, 104), (r + .55, 104), (r + .55, 109.5), (r - .4, 109.5)], T(1.3, -.9, 0), 52, .15, closed=True, fn=lambda t, z: 1 + .012 * np.sin(t * 3 + 1))
    m.bolt((1.3 + r + .5, -.9, 106.7), (1, 0, 0), 1.3, "Demir")
    # halkadan sarkan baglama halati ve gevsek ucu
    m.halat([(12, -10, 72), (17.5, -12, 70), (20.5, -8, 58), (20.5, 0, 45), (19.5, 8, 50), (17, 12, 63), (12, 13, 73)], 1.9)
    m.halat([(-12, 10, 60), (-17.5, 10, 55), (-19, 7, 40), (-18.5, 5, 22), (-20.5, 4, 8), (-26, 3, 2.1), (-38, 8, 1.95), (-44, 20, 1.95), (-36, 30, 1.95), (-22, 28, 1.95), (-18, 18, 1.95), (-27, 12, 3.6), (-41, 17, 3.7), (-40, 29, 3.6), (-27, 33, 2.4), (-14, 36, 1.95)], 1.9)
    Y = face((1.3, -.9 - r - .4, 88), (0, -1, 0)); m.rbox("Demir", 9, 7, 1.0, Y, .2, 1.2); [m.bolt((1.3 + x, -.9 - r - .9, 88 + z), (0, -1, 0), .8, "Demir", rot=x * 9) for x, z in ((-2.2, 3), (2.2, 3), (-2.2, -3), (2.2, -3))]
    m.tube("Demir", [(1.3 + 2.2 * np.cos(a), -17.6 - 2.2 * np.sin(a) - .4, 88) for a in np.linspace(0, np.pi, 9)], .75, it=1, n=12); t = np.linspace(0, TAU, 40)[:-1]; m.tube("Demir", np.stack([1.3 + 6 * np.sin(t), -19.2 - .9 * np.cos(t), 82 + 6 * np.cos(t)], 1), .8, n=12, it=0, closed=True)
    return m


def korkuluk():
    m = Cevre("SM_Iskele_Korkuluk"); ips = (72, 42)
    for x in (-90, 90):
        m.tahta((x, 0, -24), (x + rng.uniform(-.6, .6), rng.uniform(-.6, .6), 98), 9.5, 9.5, mat="Kiris", yan=(1, 0, 0), r=.9, egri=.6); [m.bolt((x, -4.8, z), (0, -1, 0), 1.15, "Demir", rot=z * 7) for z in (-9, -18)]
        for z in ips:                                                                                               # halatin gectigi delik + kosele
            for s in (-1, 1): m.lathe("Demir", [(2.0, -.2), (3.3, -.2), (3.3, .5), (2.0, .5)], face((x + s * 4.75, 0, z), (s, 0, 0)), 24, .15, closed=True)
    m.tahta((-101, 0, 100.3), (101, 0, 100.3), 14.5, 4.6, yan=(0, 1, 0), r=1.1, egri=.8); [m.civi((x + q, q * .8, 102.6), (0, 0, 1), .65) for x in (-90, 90) for q in (-2.4, 2.4)]
    m.tahta((-100, 0, 7.5), (100, 0, 7.5), 13, 3.2, yan=(0, 0, 1), r=.7)
    for z in ips:
        x = np.linspace(-104, 104, 30); sag = 7.5 * (1 - np.clip(np.abs(x) / 90, 0, 1) ** 2) * rng.uniform(.8, 1.1); m.halat(np.stack([x, np.sin(x * .05) * .5, z - sag], 1), 1.55, it=1)
        for s in (-1, 1): m.sarim((0, 0), 1.6, 0, 3, 1.0) if False else m.halat(np.stack([s * 97 + np.linspace(-3, 3, 40), 2.3 * np.cos(np.linspace(0, 3 * TAU, 40)), z + 2.3 * np.sin(np.linspace(0, 3 * TAU, 40))], 1), .95, it=0)
    return m


if __name__ == "__main__":
    U = dict(SM_Iskele_Zemin=zemin, SM_Iskele_Uzun=uzun, SM_Iskele_Rampa=rampa, SM_Iskele_Direk=direk, SM_Iskele_Korkuluk=korkuluk); U = {k: (lambda f=f, i=i: (tohum(100 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Iskele_Zemin=[(-50, 28), (-50, 60, 2.4, (0, 0, 0))], SM_Iskele_Uzun=[(-60, 25), (-90, 4)], SM_Iskele_Rampa=[(-60, 25), (50, 30, 1.6, (0, 0, -50))], SM_Iskele_Direk=[(-50, 18, 3.4, (0, 0, 60)), (150, 20, 1)], SM_Iskele_Korkuluk=[(-60, 15), (-75, 25, 3, (-80, 0, 70))]))
