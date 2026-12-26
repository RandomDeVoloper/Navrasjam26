"""CTRL/DRIFT modul modelleri: A04 motor, A05 dumen, A06 fren, A07 batarya, A08 baglanti yuvasi.

Kullanim: python build_modules.py <cikti_klasoru> [atlas.png] [onizleme_klasoru]
Olculer cm. Modullerin orijini yuvanin ust yuzunun ortasidir (guverteden SOCKET_H yukarida), +X salin onu.
Kic kenari modul merkezinden 100 cm geridedir (200 x 200 platform kurali); motor ve dumen EDGE'de disari sarkar.
Her parcanin orijini kendi donme eksenindedir.
"""
import os, sys
import numpy as np
from modkit import *

SOCKET_H, STEER_X = 9.0, -115.0          # yuva yuksekligi, dumen/motor ekseninin yeri
RIM_R = 25.0                             # modul flansinin yaricapi: yuva kiskaclari bunu tutar
PROP = (-46.0, 0.0, -68.0)               # pervane ekseni, motor govdesine gore
WHEEL = (-23.0, 0.0, 88.0)               # dumen simidi gobegi
LINK = (26.0, 9.0)                       # dumen cubugunun y ve z'si (kol boyu = y)
BRAKE_Z, PACK_Z = 12.0, 4.0              # fren kolu mili, batarya oturma yuzu
rng = np.random.default_rng(8)

ATLAS = dict(motor=(64, 32, 1024, 448), hazard=(64, 512, 1024, 256), battery=(1152, 32, 512, 384), bolt=(1152, 448, 320, 320), brake=(1696, 32, 320, 160), gauge=(1696, 224, 320, 192), port=(1504, 448, 512, 128))


def decal(name, c, ua, va, w, h, pad=1.0):
    """Duzlemsel etiket izdusumu: c merkez, ua/va yazinin saga ve yukari yonu."""
    x, y, a, b = ATLAS[name]; ua, va, c = (np.asarray(k, float) for k in (ua, va, c))
    def f(P):
        u = np.clip((P - c) @ ua / w + .5, 0, 1); v = np.clip(.5 - (P - c) @ va / h, 0, 1)
        return np.stack([(x + pad + u * (a - 2 * pad)) / 2048, (y + pad + v * (b - 2 * pad)) / 1024], 1)
    return f


def plate(m, name, mat, c, n, up, w, h, t=.25, screws=True):
    """Uzerinde etiket olan ince plaka."""
    M = face(c, n, up); ua, va = -M[:3, 1], M[:3, 0]                    # yerel x = yukari, y = sol
    m.extrude(mat, rrect(h, w, .6, 3), -.1, t, .08, M, dec=decal(name, c, ua, va, w * .985, h * .97))
    if screws:
        for a in (-1, 1):
            m.lathe("Steel", [(0, 0), (.42, 0), (.42, .16), (0, .26)], face(np.array(c) + ua * a * (w / 2 - .7) + np.array(M[:3, 2]) * t + va * (h / 2 - .7), n), 12, .06)


def flange(m, mat="Dark"):
    m.lathe(mat, [(0, -4.4), (20.5, -4.4), (22, -3), (22.6, -.1), (24.2, 0), (24.2, 1.7), (0, 1.7)], None, 72, .4)
    m.frame("Steel", circle(RIM_R, 72), circle(23.2, 72), -.05, 1.5, .3)
    for a in np.arange(6) * 60 + 30.: m.bolt((21.6 * np.cos(np.radians(a)), 21.6 * np.sin(np.radians(a)), 1.7), (0, 0, 1), .75, rot=a * 1.7)


def xz(o, y0, y1):
    """(x, z) duzlemindeki kesiti Y boyunca uzatmak icin cerceve."""
    M = np.eye(4); M[:3, 0], M[:3, 1], M[:3, 2] = (1, 0, 0), (0, 0, 1), (0, -1, 0); return dict(o=o, z0=-y1, z1=-y0, M=M)


def beam(m, mat, a, b, w, h, wall=True, **kw):
    """a'dan b'ye kutu profil; w yatay, h dikey."""
    a, b = np.array(a, float), np.array(b, float); d = b - a; L = np.linalg.norm(d); M = face(a, d, (0, 0, 1) if abs(d[2]) < L * .9 else (1, 0, 0))
    m.extrude(mat, rrect(h, w, .8, 4), 0, L, .3, M, step=8, **kw)


# ------------------------------------------------------------------ A08 yuva
def by_angle(poly, n):
    """Cokgeni merkezden acilara gore ornekler, koseler korunur."""
    p = np.asarray(poly, float); q = np.roll(p, -1, 0); t = np.arange(n) / n * TAU
    for a in np.arctan2(p[:, 1], p[:, 0]) % TAU: t[np.argmin(np.abs((t - a + np.pi) % TAU - np.pi))] = a
    d = np.stack([np.cos(t), np.sin(t)], 1); e = q - p; nr = np.stack([e[:, 1], -e[:, 0]], 1); nr /= np.linalg.norm(nr, axis=1, keepdims=True)
    return d * ((nr * p).sum(1) / np.maximum(d @ nr.T, 1e-9)).min(1)[:, None], t


def chamfered(h, c):
    return [(h, -h + c), (h, h - c), (h - c, h), (-h + c, h), (-h, h - c), (-h, -h + c), (-h + c, -h), (h - c, -h)]


def socket_base():
    s = Model("SM_Socket_Base")
    s.extrude("Dark", fillet(chamfered(40, 15), 1.2, 3), -9, -6.9, .35)
    o, t = by_angle(chamfered(36.4, 13.5), 160); c = lambda r: np.stack([r * np.cos(t), r * np.sin(t)], 1)
    s.frame("White", o, c(31.4), -7.1, 0, .55, mid=2)
    s.frame("Dark", c(31.5), c(29.2), -7.0, -.55, .15)                               # isik kanalinin yatagi
    ring = c(30.9), c(29.7); s.frame("Glow", *ring, -1.2, .12, .12, dec=lambda P: np.stack([np.full(len(P), .5), np.zeros(len(P))], 1))
    s.frame("Steel", c(29.3), c(25.5), -7.0, .3, .3)
    for a in np.arange(24) * 15.:                                                    # kilit bilezigi disleri
        s.rbox("Dark", 1.6, 1.1, .5, R("z", a) @ T(27.4, 0, .35), .12)
    s.lathe("Black", [(0, -7), (26, -7), (26, -6.3), (0, -6.3)], None, 64, .1)
    for k in range(10):                                                              # iris kanatlari (bos yuvada gorunur)
        L = []
        for q in np.linspace(0, 1, 26):
            r = 25.7 * (1 - q) + 2.0 * q; a0 = np.radians(k * 36 + 78 * q ** 1.25); a1 = a0 + np.radians(46 + 40 * q); w = np.linspace(0, 1, 9)
            a = a0 + (a1 - a0) * w; z = -5.7 + 1.9 * w ** 1.2 + .5 * q
            top = np.stack([r * np.cos(a), r * np.sin(a), z + .18], 1); bot = np.stack([r * np.cos(a), r * np.sin(a), z - .18], 1)[::-1]; L.append(np.concatenate([top, bot]))
        s.loft("Iris", L)
    s.lathe("Steel", [(0, -5.5), (4.4, -5.5), (4.4, -3.2), (3.2, -2.3), (0, -2.1)], None, 40, .3); s.bolt((0, 0, -2.2), (0, 0, 1), 1.2)
    for k in range(4):                                                               # kose kiskac yuvalari
        M = R("z", 45 + 90 * k)
        for y in (-1, 1): s.extrude("Yellow", fillet([(31.9, y * 7.6 - 2.5), (41.0, y * 6.6 - 2.3), (41.0, y * 6.6 + 2.3), (31.9, y * 7.6 + 2.5)], .5, 3), -.3, 4.9, .4, M)
        s.extrude("Yellow", fillet([(32.4, -10.0), (41.2, -8.8), (41.2, 8.8), (32.4, 10.0)], .7, 3), 4.6, 5.8, .4, M)
        s.rbox("Dark", 1.2, 9.6, 4.6, M @ T(40.6, 0, 2.3), .2)
        for x, y in ((34.2, 7.2), (34.2, -7.2), (39.4, 6.5), (39.4, -6.5)): s.bolt((x, y, 5.8), (0, 0, 1), .7, M=M, rot=x * y)
        N = R("z", 90 * k)
        for y in (-17.5, 17.5): s.bolt((38.2, y, -6.9), (0, 0, 1), 1.05, M=N, rot=y + k * 31)
        for z in (-5.3, -3.7, -2.1): s.rbox("Black", .5, 20, .75, N @ T(36.35, 0, z), .2)
    plate(s, "port", "White", (33.9, 0, 0), (0, 0, 1), (-1, 0, 0), 17, 4.2, .22, False)
    return Model(s.name).merge(s, T(0, 0, SOCKET_H))


def socket_clamp():
    """+X yonunde kapali konumda; acilinca +X'e kayar."""
    s = Model("SM_Socket_Clamp"); Z = T(0, 0, SOCKET_H)
    s.extrude("Steel", fillet([(23.9, -3.0), (25.6, -4.6), (35.2, -4.6), (35.2, 4.6), (25.6, 4.6), (23.9, 3.0)], .6, 3), 1.6, 4.3, .4, Z)
    for x in (27.0, 28.6, 30.2): s.rbox("Dark", .7, 7.4, .5, Z @ T(x, 0, 4.4), .15)
    s.rbox("Rubber", 1.6, 5.6, .5, Z @ T(25.4, 0, 1.55), .15); return s


# ------------------------------------------------------------------ A04 motor
def motor_mount():
    m = Model("SM_Motor_Mount"); flange(m); m.lathe("Dark", [(0, 1.6), (20, 1.6), (20, 3.6), (0, 3.6)], None, 64, .4)
    for y in (-11.5, 11.5):
        beam(m, "Dark", (15, y, 7.5), (-103.4, y, 7.5), 7, 8)
        g = xz(fillet([(-103.5, 11.2), (-68, 11.2), (-68, 12.6), (-101, 26), (-103.5, 26)], .6, 3), y - .7, y + .7); m.extrude("Dark", g["o"], g["z0"], g["z1"], .25, g["M"])
        for s in (-1, 1): m.weld([(-102.8, y + s * .8, 11.7), (-70, y + s * .8, 11.7)])
        m.weld([(14, y + 3.4 * np.sign(y), 3.8), (-14, y + 3.4 * np.sign(y), 3.8)])
        for x in (-28, -46): m.bolt((x, y, 11.5), (0, 0, 1), .9, rot=x)
    beam(m, "Dark", (-82, -31, 7.2), (-82, 31, 7.2), 7, 6.4)                          # yan destek ayaklari
    for y in (-27.5, 27.5):
        m.lathe("Steel", [(0, -8), (1.1, -8), (1.1, 13.5), (0, 13.5)], T(-82, y, 0), 20, .2, fn=None)
        m.lathe("Rubber", [(0, -9), (4.4, -9), (4.4, -8.0), (2.4, -6.4), (0, -6.4)], T(-82, y, 0), 32, .3)
        for z in (10.5, 2.4): m.extrude("Steel", fillet(ngon(1.9, 6), .2, 2), z, z + 1.5, .2, T(-82, y, 0) @ R("z", y))
    for y in (-1, 1): m.rbox("Yellow", 7.3, .8, 6.7, T(-82, y * 31.3, 7.2), .2)
    m.extrude("Dark", rrect(48, 50, 2, 4), 0, 1.4, .3, face((-103.4, 0, 0), (-1, 0, 0), (0, 0, 1)) @ T(0, 0, 0))     # ayna sac + takoz
    m.extrude("Wood", rrect(46, 44, .8, 3), 1.5, 5.6, .35, face((-103.4, 0, 0), (-1, 0, 0), (0, 0, 1)), uv=2, tint=.8)
    for y in (-18, 18):
        for z in (-18, 18): m.bolt((-103.4, y, z), (1, 0, 0), 1.1, rot=y + z); m.bolt((-109.0, y, z), (-1, 0, 0), 1.1, rot=y)
    for y in (-6.5, 6.5):                                                            # mengene kollari + sikma vidalari
        m.sweep("Graphite", spline([(-97.6, y, 9), (-97.6, y, 24), (-97.6, y, 30), (-102, y, 30), (-111, y, 30), (-111.6, y, 30), (-111.6, y, 20), (-111.6, y, -23)], 3), fillet([(-1.7, -1.6), (1.7, -1.6), (1.7, 1.6), (-1.7, 1.6)], .4, 3), up=(1, 0, 0))
        X = face((-103.2, y, 13), (1, 0, 0)); m.lathe("Steel", [(0, 0), (2.3, 0), (2.3, .8), (1.0, 1.3), (1.0, 15), (0, 15)], X, 24, .15)
        for k in np.arange(2.2, 11.5, .62): m.lathe("Steel", [(.9, 0), (1.22, .2), (.9, .4)], X @ T(0, 0, k), 18, 0, closed=True)
        m.lathe("Graphite", [(0, 4), (2.5, 4), (2.5, 7.8), (0, 7.8)], X, 28, .3)
        m.tube("Steel", [(-89, y - 4.4, 10.5), (-89, y + 4.4, 15.5)], .62, it=0); [m.lathe("Steel", [(0, -.9), (.9, -.9), (.9, .9), (0, .9)], face((-89, y + s * 4.4, 13 + s * 2.5), (0, s * 4.4, s * 2.5)), 14, .4) for s in (-1, 1)]
    Y = face((-113, 0, 26), (0, 1, 0)); m.lathe("Steel", [(0, -14), (1.6, -14), (1.6, 14), (0, 14)], Y, 28, .2); m.lathe("Graphite", [(0, -11.5), (2.9, -11.5), (2.9, 11.5), (0, 11.5)], Y, 32, .4)
    for s in (-1, 1): m.extrude("Steel", fillet(ngon(2.5, 6), .25, 2), s * 12.6 - .9, s * 12.6 + .9, .25, Y)
    m.frame("Graphite", circle(4.1, 40), circle(2.5, 40), -21.5, 21.5, .4, T(STEER_X, 0, 0))                          # dumen mili kovani
    for z in (17, 0, -17): m.rbox("Graphite", 5.5, 15, 4.2, T(-112.6, 0, z), .6)
    for z in (-12, 10): m.lathe("Brass", [(0, 0), (.6, 0), (.6, .7), (.3, 1.2), (0, 1.3)], face((-115, 4, z), (0, 1, 0)), 12, .1)
    # surucu kutusu, sogutma kanatlari, kablolar
    m.rbox("Steel", 34, 27, 11.6, T(0, 0, 17.2), 1.0, 2.2); m.rbox("Dark", 35, 28, 1.2, T(0, 0, 19), .3, 2.4)
    for y in np.linspace(-11.4, 11.4, 12): m.rbox("Graphite", 29, .75, 4.2, T(0, y, 24.7), .22)
    for x, y in ((-15.4, -12), (-15.4, 12), (15.4, -12), (15.4, 12)): m.bolt((x, y, 23), (0, 0, 1), .75, rot=x)
    plate(m, "bolt", "Yellow", (17.05, 0, 15.6), (1, 0, 0), (0, 0, 1), 8, 8, .25, False)
    for y, p in ((5, [(-17, 5, 16), (-30, 5, 16), (-60, 3, 14.6), (-84, 1.6, 15), (-92, 1.4, 26), (-94, 1.4, 38), (-98, 1.4, 41), (-104, 1.4, 40)]), (-1, [(-17, -1, 16), (-32, -1, 16), (-60, -1.6, 14.6), (-83, -1.8, 15), (-91, -1.6, 27), (-93, -1.6, 39), (-98, -1.6, 42), (-104, -1.6, 40)])):
        m.lathe("Black", [(0, 0), (2.3, 0), (2.3, 1.6), (1.8, 3.6), (0, 3.6)], face((-16.8, y, 16), (-1, 0, 0)), 24, .25); m.tube("Orange" if y > 0 else "Rubber", p, 1.15, n=16)
    beam(m, "Dark", (13.6, -8, 7.5), (13.6, 8, 7.5), 2.8, 7.6); m.rbox("Dark", 26, 17, 1, T(1, 0, 11), .2)
    for x in (-38, -62): m.rbox("Steel", 1.6, 11, .5, T(x, .8, 16.6), .15); [m.rbox("Steel", 1.6, .5, 5, T(x, .8 + s * 5.3, 14), .15) for s in (-1, 1)]
    return m


COWL = [(0, 42.8, 30.6, 17.9, -17, 3.0), (.10, 46.5, 31.6, 18.9, -17, 3.0), (.34, 56, 31.2, 18.7, -17.2, 2.9), (.6, 68, 29.0, 17.2, -18.0, 2.8), (.8, 77, 24.8, 14.6, -19.0, 2.7), (.92, 82.4, 18.6, 10.8, -19.8, 2.5), (.98, 84.7, 9.5, 5.4, -20.3, 2.2), (1, 85.2, 1.5, .9, -20.5, 2)]


def oval(a, b, xc, p, n=132, taper=.2):
    t = np.arange(n) / n * TAU; c, s = np.cos(t), np.sin(t); x = a * np.sign(c) * np.abs(c) ** (2 / p); y = b * np.sign(s) * np.abs(s) ** (2 / p)
    return np.stack([xc + x, y * (1 - taper * np.clip(-x / a, 0, 1) ** 1.6)], 1)


def motor_body():
    m = Model("SM_Motor_Body"); m.lathe("Steel", [(0, -28.5), (2.0, -28.5), (2.0, 34), (0, 34)], None, 28, .3)
    for z in (24.6, -25.2): m.extrude("Graphite", fillet([(3.8, -3), (3.8, 3), (0, 5.2), (-16, 6.2), (-16, -6.2), (0, -5.2)], 1.6, 4), z - 2.0, z + 2.0, .5); m.extrude("Steel", fillet(ngon(2.7, 6), .3, 2), z - 3.6 if z < 0 else z + 2, z - 2 if z < 0 else z + 3.6, .25)
    # ayak
    k = keys([(0, 36, 16, 10, -18, 2.8), (.14, 24, 12.6, 7.8, -18, 2.6), (.4, 2, 11.2, 6.4, -18, 2.4), (.7, -26, 11.6, 5.4, -18.4, 2.3), (.88, -48, 13.6, 4.4, -19.5, 2.2), (1, -66, 12.6, 3.4, -20, 2.1)], 46)
    m.loft("Graphite", [lift(oval(r[2], r[3], r[4], r[5], 72, .35), r[1]) for r in k])
    pl = np.array([(1, -2.5), (1, 2.5), (-12, 7.6), (-30, 10.8), (-54, 9.6), (-54, -9.6), (-30, -10.8), (-12, -7.6)])
    m.extrude("Graphite", fillet(pl, 2.4, 5), -51.0, -49.7, .4); m.extrude("Graphite", fillet(pl * [.78, .74] - [3, 0], 2, 5), -40.2, -39.2, .35)
    G = face((5, 0, PROP[2]), (-1, 0, 0)); m.lathe("Graphite", [(0, 0), (2.0, .6), (4.0, 4), (5.5, 11), (6.0, 21), (5.5, 34), (4.7, 46), (0, 46)], G, 56, 2.2, step=1.6)
    sk = [(-70, 28, -5, 2.6), (-76, 25, -7, 2.0), (-84, 20, -11, 1.5), (-90, 15, -15, 1.1), (-92.6, 10, -18, .8)]; m.loft("Graphite", [lift(foil(c, th, 44, x0), z) for z, c, x0, th in keys([(i, *r) for i, r in enumerate(sk)], 18)[:, 1:]])
    for s in (-1, 1):
        for i in range(5): m.rbox("Black", .7, .5, 4.2, T(-8 - i * 1.7, s * 4.0, -58) @ R("x", s * -8), .15)      # su girisi
        for x, z in ((-12, 14), (-24, 14), (-12, -34), (-24, -34)): y = 7.0 if z > 0 else 5.1; m.bolt((x, s * (y - .5), z), (0, s, 0), .85, rot=x + z)
    m.loft("Steel", [lift(foil(9, 1.6, 24, -43), z) for z in (-51, -52, -55, -57.5)], tint=1); m.rbox("Steel", 9, 1.1, 4, T(-19, -5.6, -14), .4)
    # alt tekne, conta, kaporta
    k = keys([(0, 33.6, 22, 11.5, -17, 2.6), (.3, 35.2, 28, 16, -17, 2.8), (.7, 38.5, 30.8, 18.2, -17, 3), (1, 42.0, 31, 18.4, -17, 3)], 14); m.loft("Dark", [lift(oval(*r[2:]), r[1]) for r in k])
    m.loft("Rubber", [lift(oval(30.2, 17.6, -17, 3), z) for z in (41.6, 42.2, 43.0)])
    k = keys(COWL, 74); L = []
    for t, z, a, b, xc, p in k:
        d = .55 * np.exp(-((z - 51.2) / .55) ** 2); o = oval(a - d, b - d, xc, p); q = np.clip((t - .25) / .75, 0, 1); L.append(np.column_stack([o, z + .13 * (xc - o[:, 0]) * q * q * (3 - 2 * q)]))
    L.insert(0, lift(oval(29.6, 16.9, -17, 3), 42.6)); f = [decal("motor", (-17.5, 0, 64.5), (s, 0, 0), (0, 0, 1), 49, 21.4) for s in (1, -1)]

    def side(P):
        uv = np.where(P[:, 1:2] < 0, f[0](P), f[1](P)); uv[np.abs(P[:, 1]) < 4, 1] = (32 + 1) / 1024; return uv
    m.loft("Red", L, dec=side)
    row = lambda z: np.array([np.interp(z, k[:, 1], k[:, i]) for i in range(2, 6)])
    for i, z in enumerate(np.linspace(57, 73, 7)):                                                                     # arka hava izgarasi
        a, b, xc, p = row(z); m.rbox("Black", 3.0, 15.5 - i * .5, 1.25, T(xc - a + .6, 0, z + 2.6) @ R("y", -20), .3)
    m.rbox("Steel", 1.0, 5, 6.5, T(-48.4, 0, 43), .35); m.rbox("Steel", 1.6, 3.4, 2, T(-49.2, 0, 45), .4)               # kaporta kilidi
    for s in (-1, 1): m.rbox("Steel", 5, .8, 4.6, T(-6, s * 18.6, 43), .3); m.bolt((-6, s * 18.9, 41.8), (0, s, 0), .5)
    # dumen kolu (yeke)
    m.rbox("Graphite", 9, 9, 5.5, T(14, 0, 38), .8, 1.4); A = face((16, 0, 38.6), (1, 0, .13), (0, 0, 1))
    m.loft("Graphite", [lift(rrectn(h, w, min(h, w) * .32), z) for z, h, w in [(0, 5.6, 6.4), (.6, 6.2, 7), (8, 5.4, 6.0), (20, 4.4, 5.0), (30, 4.2, 4.8), (30.6, 3.6, 4.2)]], A)
    m.lathe("Rubber", [(0, 30), (2.3, 30), (2.3, 44), (0, 44)], A, 40, .5, fn=lambda t, z: 1 + .05 * np.sign(np.sin(t * 14)) * (31 < z < 43), step=1.2); m.lathe("Red", [(0, 43.8), (1.5, 43.8), (1.5, 45.4), (0, 45.6)], A, 24, .3)
    m.lathe("Red", [(0, 0), (1.4, 0), (1.2, 1.3), (0, 1.5)], A @ T(2.4, 0, 14) @ R("y", 90), 24, .25)
    return m


def motor_propeller():
    m = Model("SM_Motor_Propeller"); X = face((5, 0, 0), (-1, 0, 0))
    m.lathe("Brass", [(1.4, 0), (4.6, 0), (4.8, 3), (4.4, 10), (3.6, 13.5), (1.4, 13.5)], X, 48, .35, closed=True); m.lathe("Steel", [(0, 0), (1.7, 0), (1.7, 15.5), (0, 15.5)], X, 24, .3); m.extrude("Steel", fillet(ngon(2.4, 6), .25, 2), 13.5, 15, .25, X)
    for b in range(3):
        L = []
        for q in np.linspace(0, 1, 30):
            r = 3.6 + 12.9 * q; ch = np.interp(q, [0, .25, .6, .85, .95, 1], [8.5, 11.5, 13.2, 10.6, 7, 2.6]); th = 1.15 * (1 - q) + .28; be = np.arctan(27 / (TAU * r)); o = foil(ch, th, 34, ch * .5 - .8 * q * 3)
            c, n = o[:, 0], o[:, 1] - .45 * np.sin(np.pi * q) * (1 - (2 * o[:, 0] / ch) ** 2); ph = (c * np.cos(be) - n * np.sin(be)) / r + b * TAU / 3 - .25 * q ** 2; ax = c * np.sin(be) + n * np.cos(be) - 1.5 - 1.6 * q
            L.append(np.stack([ax, r * np.cos(ph), r * np.sin(ph)], 1))
        m.loft("Brass", L)
    return m


# ------------------------------------------------------------------ A05 dumen
def rudder_base():
    m = Model("SM_Rudder_Base"); flange(m); m.lathe("Dark", [(0, 1.6), (20.5, 1.6), (20.5, 3.2), (0, 3.2)], None, 64, .4)
    k = keys([(0, 2.8, 25, 32), (.05, 6, 24.6, 31.4), (.4, 36, 18, 23), (.75, 66, 15.5, 19), (1, 84, 17, 20)], 30); m.loft("Blue", [lift(rrectn(a, b, 3.4, 6, 9), z) for _, z, a, b in k])
    for s in (-1, 1): m.extrude("Dark", rrect(26 if s < 0 else 34, 13, 1.6, 4), 0, .55, .18, face((s * 10.0, 0, 33 if s < 0 else 34), (s, 0, .115), (0, 0, 1)))
    for y in (-5, 5):
        for z in (22.5, 44): m.bolt((-11.6 + (z - 22.5) * .115, y, z), (-1, 0, .1), .55, rot=z + y)
    plate(m, "bolt", "Yellow", (-9.7, 0, 57), (-1, 0, .06), (0, 0, 1), 7, 7, .2, False)
    m.frame("Steel", rrectn(26.5, 33.5, 4, 6, 8), rrectn(23.0, 30.0, 3, 6, 8), 3.0, 4.4, .3)
    for a in range(8): x, y = (12.6, 15.8); q = [(x, 9), (x, -9), (-x, 9), (-x, -9), (7, y), (-7, y), (7, -y), (-7, -y)][a]; m.bolt((*q, 4.3), (0, 0, 1), .6, rot=a * 13)
    X = face((15, 0, WHEEL[2]), (-1, 0, 0)); m.lathe("Blue", [(0, 0), (8.6, 0), (10.6, 2.2), (10.6, 24), (9.4, 27), (0, 27)], X, 64, .8); m.lathe("Steel", [(0, 26.6), (7.4, 26.6), (7.4, 28.6), (4.2, 30), (4.2, 33), (2.2, 33.4), (2.2, 40), (0, 40)], X, 48, .3)
    for z in (5, 21.5): m.lathe("Brass", [(10.4, z), (11.2, z), (11.2, z + 1.6), (10.4, z + 1.6)], X, 64, .25, closed=True)
    for a in np.arange(6) * 60: m.bolt((-12.0, 8.6 * np.cos(np.radians(a)), WHEEL[2] + 8.6 * np.sin(np.radians(a))), (-1, 0, 0), .6, rot=a)
    C = T(2, 0, WHEEL[2] + 9.6); m.lathe("Brass", [(0, 0), (6.2, 0), (6.2, 2), (7.4, 3), (7.4, 5.4), (6.4, 5.8), (6.2, 5.2), (0, 5.2)], C, 56, .3)   # pusula
    m.lathe("Black", [(0, 5.0), (6.1, 5.0), (5.4, 6.8), (3.2, 8.0), (0, 8.4)], C, 48, 1.0); m.rbox("Red", 4.6, .6, .3, C @ T(0, 0, 8.4) @ R("z", 25), .1)
    # disli kutusu + koruk
    y, z = LINK; m.rbox("Dark", 22, 13, 13, T(0, y - 4.5, z), .9, 1.8); m.rbox("Dark", 23.4, 1.2, 14.4, T(0, y + 2.2, z), .3, 2); m.rbox("Blue", 13, 10, 8, T(0, 13, 10), .8)
    for x in (-9.6, 9.6): [m.bolt((x, y + 2.8, z + s * 5.2), (0, 1, 0), .6, rot=x * s) for s in (-1, 1)]
    zz = np.linspace(0, 15, 41); m.lathe("Rubber", np.concatenate([[(0, 0)], np.stack([3.6 + .75 * np.cos(zz * TAU / 1.875) - zz * .06, zz], 1), [(0, 15)]]), face((-11, y, z), (-1, 0, 0)), 36, 0)
    m.lathe("Steel", [(2.6, 14.2), (3.4, 14.2), (3.4, 15.4), (2.6, 15.4)], face((-11, y, z), (-1, 0, 0)), 32, .15, closed=True)
    # basamak: tirtikli sac
    beam(m, "Dark", (-14, -2, 4.3), (-46, -2, 4.3), 16, 4.6); m.rbox("Dark", 57, 43, 15.4, T(-72.5, -2, -1.0), .7, 1.6); m.rbox("Steel", 55, 41, .6, T(-72.5, -2, 6.9), .2, 1.2)
    for i, x in enumerate(np.arange(-97, -47.5, 3.1)):
        for j, yy in enumerate(np.arange(-20.5, 17.6, 3.1)): m.lathe("Steel", [(0, 0), (1.35, 0), (1.05, .28), (0, .34)], T(x, yy, 7.15) @ R("z", 45 if (i + j) % 2 else -45) @ S(1, .34, 1), 10, 0)
    for s in (-1, 1): m.extrude("Yellow", rrect(4.4, 42.6, .5, 3), 6.5, 7.6, .25, T(-72.5 + s * 26.6, -2, 0), dec=decal("hazard", (-72.5 + s * 26.6, -2, 7), (0, 1, 0), (1, 0, 0), 42.6, 10.6))
    for s in (-1, 1):
        for x in (-90, -79, -68, -57): m.rbox("Black", 6.5, .5, 2.2, T(x, -2 + s * 21.4, 1), .2)
    # kic braketi ve kovanlar
    m.extrude("Dark", rrect(46, 28, 2, 4), 0, 1.5, .3, face((-101.6, 0, -13), (-1, 0, 0), (0, 0, 1)))
    for z in (2, -26):
        m.rbox("Steel", 9.5, 7, 3.6, T(-107, 0, z), .6); m.frame("Steel", circle(4.9, 40), circle(2.75, 40), z - 2.6, z + 2.6, .4, T(STEER_X, 0, 0)); m.weld([(-103.4, -3.4, z + 1.9), (-103.4, 3.4, z + 1.9)])
        for s in (-1, 1): m.bolt((-103.1, s * 10, z - 3), (-1, 0, 0), 1.0, rot=z)
    return m


def rudder_wheel():
    m = Model("SM_Rudder_Wheel"); sec = rrect(4.8, 5.4, 1.5, 5)                      # sec: x eksen boyunca, y yaricap boyunca
    for i in range(8):
        a = np.radians(np.linspace(i * 45 + .25, (i + 1) * 45 - .25, 22) + 22.5); L = [np.stack([sec[:, 0], (30 + sec[:, 1]) * np.cos(q), (30 + sec[:, 1]) * np.sin(q)], 1) for q in a]
        m.loft("Wood", L, uv=2, tint=rng.uniform(.62, .84)); M = R("x", i * 45 + 22.5)                                 # ek yerlerinde pirinc plaka
        for s in (-1, 1): m.rbox("Brass", .35, 3.6, 7.5, M @ T(s * 2.45, 30, 0), .12, .8); [m.lathe("Steel", [(0, 0), (.38, 0), (.3, .18), (0, .22)], M @ face((s * 2.62, 30, z), (s, 0, 0)), 10, .04) for z in (-2.6, 2.6)]
        P = face((0, 0, 0), M[:3, :3] @ np.array([0, np.cos(np.radians(22.5)), -np.sin(np.radians(22.5))]))              # parmaklik
        m.lathe("Wood", [(0, 5), (1.7, 5), (1.7, 10), (2.0, 12), (1.25, 15.5), (1.9, 19), (1.9, 21.5), (1.5, 24), (1.7, 28), (1.7, 33.5), (1.15, 34.6), (1.5, 37), (1.95, 41), (1.75, 44.5), (.9, 46.4), (0, 46.7)], P, 22, .5, uv=2, step=1.5, tint=rng.uniform(.62, .84))
        m.lathe("Brass", [(1.2, 32.7), (2.35, 32.7), (2.35, 33.8), (1.2, 33.8)], P, 24, .2, closed=True)
    X = face((-3.6, 0, 0), (1, 0, 0)); m.lathe("Wood", [(0, .2), (9, .2), (9.4, 1), (9.4, 6.2), (9, 7), (0, 7)], X, 64, .5, uv=2, tint=.7)
    for M in (X, face((3.6, 0, 0), (-1, 0, 0))): m.lathe("Brass", [(0, -.6), (7.4, -.6), (7.8, .1), (7.8, .6), (0, .6)], M, 56, .2); [m.bolt((np.cos(q) * 5.9, np.sin(q) * 5.9, -.6), (0, 0, -1), .5, "Brass", False, M, rot=q * 50) for q in np.arange(6) * TAU / 6]
    m.lathe("Brass", [(0, 0), (3.2, 0), (3.2, 1.4), (2.4, 3.2), (1.0, 4.2), (0, 4.4)], face((-4.0, 0, 0), (-1, 0, 0)), 40, .5)
    m.tube("Rope", [(1.75 * np.cos(q), 1.75 * np.sin(q), 36.4 + q / TAU * .82) for q in np.linspace(0, TAU * 6.4, 150)], .43, face((0, 0, 0), (0, 0, 1), (0, 1, 0)), 8, 0, .7)       # kral parmaklik sargisi
    return m


def rudder_link():
    """Orijin catal pimi; cubuk +X'e, koruge dogru uzanir."""
    m = Model("SM_Rudder_Link"); X = face((0, 0, 0), (1, 0, 0)); m.lathe("Steel", [(0, 6), (1.0, 6), (1.0, 98), (0, 98)], X, 20, .2, step=6)
    for z in (-1, 1): m.extrude("Dark", fillet([(-2.2, -2), (5, -2), (7.5, -1.5), (7.5, 1.5), (5, 2), (-2.2, 2)], .9, 4), z * 2 - .45, z * 2 + .45, .15)
    m.rbox("Dark", 3.4, 3.4, 4.9, T(7.6, 0, 0), .4, .8); m.lathe("Steel", [(0, -3.4), (.85, -3.4), (.85, 3), (0, 3)], None, 18, .15); m.bolt((0, 0, 2.5), (0, 0, 1), 1.0); m.lathe("Steel", [(0, 0), (1.3, 0), (1.3, .5), (0, .5)], T(0, 0, -3.3), 18, .1)
    for z in (11, 33.5): m.extrude("Steel", fillet(ngon(1.65, 6), .2, 2), z, z + 1.6, .2, X)
    m.lathe("Brass", [(0, 13), (1.5, 13), (2.0, 15), (2.0, 31), (1.5, 33), (0, 33)], X, 6, .15, step=4); return m


def rudder_blade():
    m = Model("SM_Rudder_Blade"); m.lathe("Steel", [(0, -46), (2.45, -46), (2.45, 14), (0, 14)], None, 32, .3); m.lathe("Steel", [(0, 13.6), (1.2, 13.6), (1.2, 16.4), (0, 16.4)], None, 20, .2); m.extrude("Steel", fillet(ngon(2.5, 6), .25, 2), 14, 15.6, .25)
    L = []; Rk = 5.0                                                                 # koseleri Rk ile yuvarlatilmis duz kanat
    for q in np.r_[0, .15, .5, 1.1, 2, 3.3, Rk, np.linspace(7, 57, 14), 64 - Rk, 60.7, 62, 62.9, 63.5, 63.85, 64]:
        d = Rk - np.sqrt(max(Rk ** 2 - max(Rk - min(q, 64 - q), 0) ** 2, 0)); sw = q * .05; L.append(lift(foil(42 - 1.9 * d - sw, 5.2 - .5 * d, 64, 9 - .9 * d - sw), -35 - q))
    m.loft("Blue", L)
    y, z = LINK; m.lathe("Dark", [(0, z - 3.4), (4.6, z - 3.4), (4.6, z + 3.4), (0, z + 3.4)], None, 40, .4)
    m.extrude("Dark", fillet([(-3.6, 0), (3.6, 0), (2.2, y), (1.6, y + 2.2), (-1.6, y + 2.2), (-2.2, y)], .9, 4), z - 1.2, z + 1.2, .3); m.bolt((4.4, 0, z), (1, 0, 0), .9)
    m.lathe("Steel", [(2.4, -31), (4.2, -31), (4.2, -28.8), (2.4, -28.8)], None, 32, .3, closed=True)
    for zz in (-47, -82):
        for s in (-1, 1): m.extrude("Steel", rrect(31, 4.4, 1.2, 4), 0, .6, .2, face((-7.5, s * 2.35, zz), (-.03, s, 0), (1, 0, 0))); [m.bolt((x, s * (2.9 + .03 * (x + 7.5) * -1 * 0), zz), (0, s, 0), .75, rot=x) for x in (3, -4, -11, -18)]
    m.rbox("Steel", 9, 1.6, 4, T(-16, 2.6, -66), .5, 1); return m


# ------------------------------------------------------------------ A06 fren
def brake_base():
    m = Model("SM_Brake_Base"); flange(m); m.lathe("Dark", [(0, 1.6), (21, 1.6), (21, 3.2), (0, 3.2)], None, 64, .4); Z = BRAKE_Z
    a = np.radians(np.linspace(-14, 194, 60)); side = np.concatenate([[(-20, 2.6), (20, 2.6)], np.stack([26 * np.cos(a), Z + 26 * np.sin(a)], 1)]); side = side[(side[:, 1] > 2.5)]
    for s in (-1, 1): g = xz(fillet(side, .7, 2, step=2.5), s * 8 - .8, s * 8 + .8); m.extrude("Red", g["o"], g["z0"], g["z1"], .3, g["M"])
    q = np.radians(np.linspace(0, 180, 90)); hx, hy, hw, hh = ATLAS["hazard"]
    for s in (-1, 1):                                                                # ikaz seritli kavisli kapak, ortasi kol icin acik
        y0, y1 = sorted((s * 1.75, s * 7.3)); sec = rrect(y1 - y0, 2.2, .35, 3); L = [np.stack([(24.2 + sec[:, 1]) * np.cos(t), sec[:, 0] + (y0 + y1) / 2, Z + (24.2 + sec[:, 1]) * np.sin(t)], 1) for t in q]
        m.loft("Yellow", L, dec=lambda P: np.stack([(hx + 1 + (np.arctan2(P[:, 2] - Z, P[:, 0]) / np.pi).clip(0, 1) * (hw - 2)) / 2048, (hy + 40 + (P[:, 1] + 8) / 16 * 176) / 1024], 1))
        for t in np.radians((8, 172, 60, 120)): m.bolt((25.3 * np.cos(t), s * 5.6, Z + 25.3 * np.sin(t)), (np.cos(t), 0, np.sin(t)), .55, washer=False, rot=t * 40)
    Y = face((0, 0, Z), (0, 1, 0)); m.lathe("Black", [(0, -7.6), (20.5, -7.6), (20.5, 7.6), (0, 7.6)], Y, 72, .3)
    for t in np.radians(np.arange(42, 139, 4.0)): m.rbox("Steel", 1.5, .7, .95, T(0, 2.35, Z) @ R("y", -np.degrees(t)) @ T(25.6, 0, 0), .15)          # kademe disleri
    for s in (-1, 1):
        W = face((0, s * 8.7, Z), (0, s, 0)); m.lathe("Steel", [(0, 0), (6, 0), (6, 1), (4.2, 1.8), (4.2, 3), (0, 3)], W, 48, .3); m.extrude("Steel", fillet(ngon(2.3, 6), .25, 2), 3, 4.6, .25, W)
        for a in np.arange(6) * 60: m.bolt((5.1 * np.cos(np.radians(a)), 5.1 * np.sin(np.radians(a)), .9), (0, 0, 1), .45, washer=False, M=W, rot=a)
        plate(m, "brake", "Red", (0, s * 8.8, Z + 16.5), (0, s, 0), (0, 0, 1), 17, 8.2); plate(m, "gauge", "Black", (s * 14.6, s * 8.8, Z + 2.2), (0, s, 0), (0, 0, 1), 11.5, 6.6)
        for x in (-17, 17): m.bolt((x, s * 8.8, 5.6), (0, s, 0), .9, rot=x); m.extrude("Dark", fillet([(-18, 0), (18, 0), (16, 3.4), (-16, 3.4)], .5, 3), 3.0, 4.2, .25, T(0, s * 8.6, 0) @ S(1, s, 1))
    # hidrolik silindir + hortum (kictan asagi iner)
    m.lathe("Steel", [(0, 0), (3.1, 0), (3.1, 15), (2.2, 16), (0, 16)], face((8, 15.6, 7.4), (-1, 0, 0)), 36, .4); m.lathe("Brass", [(0, 16), (1.5, 16), (1.5, 18.6), (0, 18.6)], face((8, 15.6, 7.4), (-1, 0, 0)), 6, .15)
    m.lathe("Black", [(0, 0), (2, 0), (2, 3.6), (2.4, 3.6), (2.4, 5), (0, 5.2)], T(3, 15.6, 10), 28, .25); [m.rbox("Dark", 2, 7.6, 1.2, T(x, 15.6, 3.8), .3) for x in (5, -4)]
    m.tube("Rubber", [(-10, 15.6, 7.4), (-20, 15.6, 7.4), (-34, 14, 7), (-43, 13, 3), (-46, 13, -6), (-54, 13, -7.8), (-76, 15, -7.8), (-94, 14, -7.6), (-103, 14, -8), (-105.5, 14, -16), (-105.5, 14, -42)], 1.15, n=16)
    for x in (-60, -88): m.tube("Steel", [(x, 10.6, -8.6), (x, 12.4, -8.4), (x, 12.9, -6.3), (x, 14, -5.7 - .7 * (x < -80)), (x, 15.5, -6.3), (x, 16, -8.4), (x, 17.6, -8.6)], .35, n=8, it=2)
    return m


def brake_lever():
    m = Model("SM_Brake_Lever"); Y = face((0, 0, 0), (0, 1, 0)); m.lathe("Dark", [(0, -1.45), (5.4, -1.45), (5.4, 1.45), (0, 1.45)], Y, 48, .35)
    k = keys([(0, 2, 6.4, 2.5), (.2, 14, 5.0, 2.4), (.4, 24, 4.4, 2.3), (.85, 54, 3.7, 2.1), (1, 62, 3.4, 2.1)], 20); m.loft("Steel", [lift(rrectn(w, t, .75), z) for _, z, w, t in k])
    m.lathe("Steel", [(0, 60), (2.1, 60), (2.1, 62), (1.3, 63), (1.3, 76), (0, 76)], None, 28, .25); m.lathe("Rubber", [(0, 62.4), (1.95, 62.4), (2.15, 66), (1.95, 72.6), (0, 72.6)], None, 32, .4, fn=lambda t, z: 1 + .035 * np.sin(z * TAU / 1.1), step=.35)
    t = np.linspace(-np.pi / 2 * .93, np.pi / 2, 30); m.lathe("Gloss", np.concatenate([[(0, 72.7)], np.stack([4.7 * np.cos(t), 77.4 + 4.7 * np.sin(t)], 1)]), None, 56, 0); m.lathe("Brass", [(0, 71.6), (2.4, 71.6), (2.4, 73.2), (0, 73.2)], None, 28, .25)
    m.lathe("Steel", [(0, 12.4), (.5, 12.4), (.5, 58), (0, 58)], T(4.4, 0, 0), 12, .1, step=8)                          # mandal cubugu, yay, tetik
    m.tube("Steel", [(4.4 + .95 * np.cos(q), .95 * np.sin(q), 28.6 + q / TAU * .8) for q in np.linspace(0, TAU * 9, 170)], .2, n=7, it=0, step=.35)
    for z in (27.4, 36.2, 50): m.rbox("Dark", 4.6, 2.9, 1.3, T(3.2, 0, z), .3)
    m.rbox("Dark", 1.9, 1.5, 3.4, T(4.4, 0, 13.4), .35); m.tube("Steel", [(3.0, 0, 55.5), (5.0, 0, 57.6), (6.4, 0, 60), (6.2, 0, 65), (5.6, 0, 70), (6.0, 0, 72)], .6, n=12); m.lathe("Steel", [(0, -1.9), (.6, -1.9), (.6, 1.9), (0, 1.9)], face((3.0, 0, 55.6), (0, 1, 0)), 14, .1)
    for z in (0,): [m.bolt((3.6 * np.cos(q), 1.4, 3.6 * np.sin(q)), (0, 1, 0), .45, washer=False) for q in (3.6, 4.7, 5.8)]
    return m


# ------------------------------------------------------------------ A07 batarya
OCT = np.pi / 8


def battery_cradle():
    m = Model("SM_Battery_Cradle"); flange(m); m.extrude("Dark", fillet(ngon(22, 8, OCT), .8, 3), 1.5, PACK_Z, .3); m.frame("Dark", by_angle(ngon(22, 8, OCT), 96)[0], by_angle(ngon(20.7, 8, OCT), 96)[0], 3.6, 9.6, .3)
    for s in (-1, 1):                                                                # mandallar
        m.rbox("Yellow", 9, 1.6, 9, T(0, s * 22.4, 8.4), .4, .8); m.lathe("Steel", [(0, -5.2), (.7, -5.2), (.7, 5.2), (0, 5.2)], face((0, s * 23.6, 10.4), (1, 0, 0)), 14, .15); m.tube("Steel", [(-3.4, s * 23.8, 10.4), (-3.4, s * 23.4, 18), (-2.6, s * 21.8, 20.2), (2.6, s * 21.8, 20.2), (3.4, s * 23.4, 18), (3.4, s * 23.8, 10.4)], .42, n=10, it=2)
        m.rbox("Steel", 5.6, .9, 6.2, T(0, s * 24.0, 7.2) @ R("x", s * 6), .3); m.bolt((0, s * 23.2, 5.4), (0, s, 0), .5, washer=False)
    m.rbox("Black", 6, 9, 5.4, T(-23.4, 0, 6.2), .6, 1); m.lathe("Black", [(0, 0), (2.4, 0), (2.4, 1.8), (1.9, 4), (0, 4)], face((-26.2, 0, 6.2), (-1, 0, 0)), 24, .25)
    m.tube("Orange", [(-28, 0, 6.2), (-36, 0, 6.2), (-43, 1, 4), (-46, 2, -4), (-52, 3, -7.4), (-60, 3, -6.6), (-67, 3, -5)], 1.2, n=16)
    m.rbox("Dark", 15, 15, 6.6, T(-73, 3, -5.7), .7, 1.5); m.lathe("Black", [(0, 0), (2.4, 0), (2.4, 1.4), (1.9, 3), (0, 3)], face((-65.6, 3, -5), (1, 0, 0)), 24, .25); [m.bolt((-73 + x, 3 + y, -2.4), (0, 0, 1), .55, rot=x * y) for x in (-5.8, 5.8) for y in (-5.8, 5.8)]
    return m


def battery_pack():
    m = Model("SM_Battery_Pack"); o = lambda r, f=1.4: fillet(ngon(r, 8, OCT), f, 4); g = lambda z: np.zeros_like(z)
    m.extrude("Dark", o(20), 0, 10, 1.0); m.extrude("Dark", o(20), 52, 62, 1.4); m.extrude("Dark", o(16.4), 61.4, 63.4, .5); m.extrude("Amber", o(18.3), 9, 53, .3)
    for a in range(8):
        M = R("z", a * 45)
        for z0 in (1.9, 54.2): [m.rbox("Rubber", .9, 13.4, .95, M @ T(20.05, 0, z0 + i * 1.75), .25) for i in range(4)]
        m.extrude("Steel", circle(1.0, 14), 10, 52, .1, R("z", a * 45 + 22.5) @ T(19.4, 0, 0)); m.bolt((19.0, 0, 62), (0, 0, 1), .7, M=R("z", a * 45 + 22.5), rot=a * 9)
        hz = lambda P, M=M: decal("hazard", M[:3, :3] @ (18.7, 0, 12.4), M[:3, 1], (0, 0, 1), 26, 6.5)(P)
        if a == 0:                                                                   # sarj gostergesi
            m.rbox("Black", 1.4, 11.6, 39.6, M @ T(18.7, 0, 31), .4, 1.2); m.frame("Dark", rrectn(39.6, 11.6, 1.2, 4, 10), rrectn(37.2, 9.2, .8, 4, 10), .6, 1.5, .25, M @ face((18.6, 0, 31), (1, 0, 0), (0, 0, 1)))
            for i in range(8): m.rbox("Glow", .9, 7.6, 3.5, M @ T(19.4, 0, 31 + (i - 3.5) * 4.55), .22, .5, dec=np.array([(i + .5) / 8, 0.]))
        else:
            m.rbox("Amber", .9, 11.8, 32.6, M @ T(18.5, 0, 33.4), .35, 1.4); m.rbox("Yellow", .7, 13.4, 5.6, M @ T(18.4, 0, 13), .25, .5, dec=hz)
            if a in (2, 6): plate(m, "battery", "White", M[:3, :3] @ (18.95, 0, 38), M[:3, 0], (0, 0, 1), 10.8, 8.1, .2, False)
            elif a == 4: plate(m, "bolt", "Yellow", M[:3, :3] @ (18.95, 0, 38), M[:3, 0], (0, 0, 1), 10, 10, .2, False)
            else: [m.rbox("Black", .4, 7.6, .8, M @ T(18.95, 0, 27 + i * 2.1), .15) for i in range(7)]
    for s in (-1, 1):
        m.rbox("Dark", 5, 5.4, 3, T(s * 11, 0, 64.2), .6, 1); m.bolt((s * 11, 1.6, 65.7), (0, 0, 1), .5); m.bolt((s * 11, -1.6, 65.7), (0, 0, 1), .5)
        m.lathe("Brass" if s > 0 else "Steel", [(0, 0), (1.8, 0), (1.8, 2.2), (1.0, 2.4), (1.0, 4), (0, 4)], T(0, s * 10.5, 63.3), 28, .2); m.lathe("Red" if s > 0 else "Black", [(1.9, 0), (3, 0), (3, .9), (1.9, .9)], T(0, s * 10.5, 63.3), 32, .2, closed=True)
    m.tube("Steel", [(-11, 0, 65), (-11, 0, 73), (-9, 0, 76.5), (-5, 0, 77), (5, 0, 77), (9, 0, 76.5), (11, 0, 73), (11, 0, 65)], .95, n=16); m.lathe("Rubber", [(0, -5.6), (1.6, -5.6), (1.85, 0), (1.6, 5.6), (0, 5.6)], face((0, 0, 76.9), (1, 0, 0)), 28, .35, fn=lambda t, z: 1 + .04 * np.sin(z * TAU / .9), step=.3)
    return m


if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); at = lambda x=0, y=0, z=0: T(x, y, z + SOCKET_H)
    S45 = lambda k, d=0.: R("z", 45 + 90 * k) @ T(d, 0, 0)
    full = [("SM_Socket_Base", np.eye(4))] + [("SM_Socket_Clamp", S45(k)) for k in range(4)]; empty = full[:1] + [("SM_Socket_Clamp", S45(k, 5.4)) for k in range(4)]
    sets = {"yuva": empty, "motor": full + [("SM_Motor_Mount", at()), ("SM_Motor_Body", at(STEER_X)), ("SM_Motor_Propeller", at(STEER_X + PROP[0], 0, PROP[2]))],
            "dumen": full + [("SM_Rudder_Base", at()), ("SM_Rudder_Wheel", at(*WHEEL)), ("SM_Rudder_Link", at(STEER_X, *LINK)), ("SM_Rudder_Blade", at(STEER_X))],
            "fren": full + [("SM_Brake_Base", at()), ("SM_Brake_Lever", at(0, 0, BRAKE_Z) @ R("y", 14))], "batarya": full + [("SM_Battery_Cradle", at()), ("SM_Battery_Pack", at(0, 0, PACK_Z))]}
    only = sys.argv[4].split(",") if len(sys.argv) > 4 else list(sets); need = dict.fromkeys(n for s in only for n, _ in sets[s])
    names = dict(SM_Socket_Base=socket_base, SM_Socket_Clamp=socket_clamp, SM_Motor_Mount=motor_mount, SM_Motor_Body=motor_body, SM_Motor_Propeller=motor_propeller, SM_Rudder_Base=rudder_base,
        SM_Rudder_Wheel=rudder_wheel, SM_Rudder_Link=rudder_link, SM_Rudder_Blade=rudder_blade, SM_Brake_Base=brake_base, SM_Brake_Lever=brake_lever, SM_Battery_Cradle=battery_cradle, SM_Battery_Pack=battery_pack)
    done = {}
    for n in need:
        if n.startswith("SM_Socket") and len(sys.argv) > 4 and "yuva" not in only: continue
        f = done[n] = finish(names[n]()); write_fbx(f, f"{out}/{n}.fbx"); lo, hi = f["P"].min(0), f["P"].max(0); print(f"{n:20s} ucgen {len(f['F']):7d}  boyut {np.round(hi - lo, 1)}  alt {lo[2]:.1f} ust {hi[2]:.1f}  {f['slots']}")
    if len(sys.argv) > 3:
        from PIL import Image
        dec = np.asarray(Image.open(sys.argv[2]).convert("RGBA")).astype(float) / 255; dec[..., :3] **= 2.2
        col = dict(Red=(.42, .02, .015), Gloss=(.55, .015, .01), Dark=(.045, .05, .055), Graphite=(.09, .095, .10), White=(.62, .62, .58), Yellow=(.75, .42, .02), Blue=(.03, .15, .22), Amber=(.62, .24, .02), Orange=(.8, .2, .02), Steel=(.45, .46, .47), Brass=(.6, .4, .13), Rubber=(.03, .03, .03), Black=(.02, .02, .022), Iris=(.09, .08, .12), Wood=(.32, .2, .1), Rope=(.45, .35, .2), Glow=(.1, .9, .3))
        for s in only:
            it = [(done[n], M) for n, M in sets[s] if n in done]; v = [(-140, 20), (40, 24), (-60, 14), (150, 40)]
            im = [Image.fromarray(render(it, col, a, e, (760, 700), dec)) for a, e in v]; o = Image.new("RGB", (1520, 1400)); [o.paste(k, (i % 2 * 760, i // 2 * 700)) for i, k in enumerate(im)]; o.save(f"{sys.argv[3]}/on_{s}.jpg", quality=90)
