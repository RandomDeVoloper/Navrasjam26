"""Liman evleri (A12): balikci evi ve tekne atolyesi; govdeler ve catilar ayri, her govdeye metal ya da ahsap cati oturur.

Kullanim: python build_ev.py <fbx_klasoru> [onizleme_klasoru] [model,model]
Orijin tabanin ortasi, +X on cephe, mahya X boyunca. Catilar govdeyle ayni orijini kullanir: ayni konuma koymak yeter.
"""
from cevrekit import *
from build_konteyner import trapez

EV = dict(hx=230.0, hy=190.0, z0=22.0, zd=262.0, egim=np.tan(np.radians(38)), sac=34.0)          # yari boy, yari en, doseme, duvar ustu, cati egimi, sacak
ATO = dict(hx=410.0, hy=310.0, z0=30.0, zd=372.0, egim=np.tan(np.radians(29)), sac=38.0)
ETIKET = dict(balik=(32, 704, 992, 224), atolye=(1056, 704, 960, 224), no=(1664, 960, 224, 160))


def etiket(ad, c, ua, va, w, h):
    x, y, a, b = ETIKET[ad]; ua, va, c = (np.asarray(k, float) for k in (ua, va, c))
    return lambda P: np.stack([(x + np.clip((P - c) @ ua / w + .5, 0, 1) * a) / 2048, (y + np.clip(.5 - (P - c) @ va / h, 0, 1) * b) / 2048], 1)


def cephe(x, y, yaw):
    """Yerel cerceve: X duvarin sagi, Y disari, Z yukari (distan bakinca)."""
    return T(x, y, 0) @ R("z", yaw)


CEP = lambda e: dict(on=(cephe(e["hx"], 0, -90), e["hy"], True), arka=(cephe(-e["hx"], 0, 90), e["hy"], True), sag=(cephe(0, e["hy"], 0), e["hx"], False), sol=(cephe(0, -e["hy"], 180), e["hx"], False))
pt = lambda M, x, y, z: apply(M, np.array([(x, y, z)], float))[0]


def bosluk(a, b, delik, z0, z1):
    """[a, b] araligindan bu yukseklikteki acikliklari cikarir."""
    P = [(a, b)]
    for x, w, k0, k1 in delik:
        if min(z1, k1) - max(z0, k0) < (z1 - z0) * .45: continue
        P = [q for s, e in P for q in ((s, min(e, x - w / 2)), (max(s, x + w / 2), e)) if q[1] - q[0] > 1]
    return P


def bindirme(m, e, M, yari, ucgen, delik, adim=14.5, mat="Duvar"):
    """Yatay bindirme tahta kaplama; ucgen = kalkan duvari."""
    ust = e["zd"] + (e["hy"] * e["egim"] if ucgen else 0) - 4; z = e["z0"]; k = 0
    while z < ust:
        g = min(yari, (ust - 9 - z) / e["egim"]) if ucgen and z > e["zd"] - 16 else yari
        if g < 6: break
        for a, b in bosluk(-g, g, delik, z, z + adim):
            ek = [a] + ([a + (b - a) * rng.uniform(.3, .7)] if b - a > 260 else []) + [b]
            for s, t in zip(ek, ek[1:]): m.tahta(pt(M, s + .25, 1.6 + rng.uniform(-.15, .15), z + 8.4), pt(M, t - .25, 1.6 + rng.uniform(-.15, .15), z + 8.4 + rng.uniform(-.25, .25)), adim + 3.2, 1.9, yan=M[:3, 2] * 1.0 + M[:3, 1] * -.09, mat=mat, r=.45, egri=.5, adim=46)
        z += adim; k += 1


def dikme(m, e, M, yari, ucgen, delik, w=21.0, mat="Duvar"):
    """Dikey tahta + derz citasi kaplama."""
    n = int(round(2 * yari / w)); w = 2 * yari / n
    for i in range(n + 1):
        x = -yari + i * w; h = lambda x: e["zd"] + ((e["hy"] - abs(x)) * e["egim"] if ucgen else 0) - 5
        for tip, xc in ((0, x + w / 2), (1, x)):
            if (tip == 0 and i == n) or abs(xc) > yari - 1: continue
            P = [(e["z0"] - 4, h(xc) - (w / 2 * e["egim"] if ucgen and not tip else 0))]
            for dx, dw, k0, k1 in delik:
                if abs(xc - dx) < dw / 2 + (0 if tip else w * .1): P = [q for s, t in P for q in ((s, min(t, k0)), (max(s, k1), t)) if q[1] - q[0] > 2]
            for s, t in P: m.tahta(pt(M, xc, 1.2 if not tip else 3.0, s - rng.uniform(0, 1.5)), pt(M, xc, 1.2 if not tip else 3.0, t), w - .4 if not tip else 5.4, 2.2 if not tip else 1.8, yan=M[:3, 0], mat=mat, r=.4, egri=.6, adim=48)


def egik(m, e, M):
    """Kalkanda cati cizgisini izleyen beyaz pervaz."""
    a = np.arctan(e["egim"]); zt = e["zd"] + e["hy"] * e["egim"] - 9
    for s in (-1, 1): m.tahta(pt(M, s * 1, 4.4, zt - 6), pt(M, s * (e["hy"] + 2), 4.4, zt - 6 - (e["hy"] + 2) * e["egim"]), 19, 3.0, yan=M[:3, 2] * np.cos(a) + M[:3, 0] * s * np.sin(a), mat="Beyaz", egri=.2, adim=60)


def gov(m, e):
    """Ic govde: kaplama araliklarindan arkasi gorunmesin."""
    hx, hy = e["hx"] - .6, e["hy"] - .6; t = e["zd"] + hy * e["egim"] - 4; sec = np.array([(-hy, e["z0"] - 6), (hy, e["z0"] - 6), (hy, e["zd"] - 4), (0, t), (-hy, e["zd"] - 4)])
    M = np.eye(4); M[:3, 0] = (0, 1, 0); M[:3, 1] = (0, 0, 1); M[:3, 2] = (1, 0, 0); m.extrude("Siyah", fillet(sec, .5, 2, step=60), -hx, hx, .3, M, seg=1, step=200)


def pencere(m, M, x, z, w, h, bol=(2, 2), panjur=False, mat="Beyaz"):
    """Dogramali pencere; z = alt kenar."""
    F = M @ T(x, 0, z); m.kutu("Cam", (-w / 2, w / 2), (.2, 1.0), (0, h), .1, F); k = lambda ex, ey, ez, b=.5: m.kutu(mat, ex, ey, ez, b, F)
    for s in (-1, 1): m.tahta(pt(F, s * (w / 2 + 4), 3.6, -3), pt(F, s * (w / 2 + 4), 3.6, h + 1), 10, 3.4, yan=M[:3, 0], mat=mat, egri=.3, adim=50)
    m.tahta(pt(F, -w / 2 - 11.5, 4.0, h + 6), pt(F, w / 2 + 11.5, 4.0, h + 6), 12, 4.0, yan=M[:3, 2], mat=mat, egri=.3, adim=50); m.tahta(pt(F, -w / 2 - 13, 5.6, h + 12.8), pt(F, w / 2 + 13, 5.6, h + 12.8), 9, 2.2, yan=M[:3, 1], mat=mat, egri=.2, adim=50)
    m.tahta(pt(F, -w / 2 - 13, 5.4, -3.6), pt(F, w / 2 + 13, 5.4, -3.6), 12, 4.0, yan=M[:3, 1], mat=mat, egri=.2, adim=50); m.tahta(pt(F, -w / 2 - 9, 3.4, -9.8), pt(F, w / 2 + 9, 3.4, -9.8), 8, 2.6, yan=M[:3, 2], mat=mat, egri=.2, adim=50)
    for s in (-1, 1): k((s * (w / 2 - 1.8) - 1.8, s * (w / 2 - 1.8) + 1.8), (.8, 3.0), (0, h)); k((-w / 2, w / 2), (.8, 3.0), ((h - 3.6 if s > 0 else 0), (h if s > 0 else 3.6)))
    for i in range(1, bol[0]): c = -w / 2 + w * i / bol[0]; k((c - 1.1, c + 1.1), (.9, 2.6), (2, h - 2), b=.3)
    for i in range(1, bol[1]): c = h * i / bol[1]; k((-w / 2 + 2, w / 2 - 2), (.9, 2.4), (c - 1.0, c + 1.0), b=.3)
    if panjur:
        for s in (-1, 1):
            c = s * (w / 2 + 9.5 + w * .27); q = w * .5; [m.tahta(pt(F, c + (i - 1.5) * q / 4, 4.4, -1), pt(F, c + (i - 1.5) * q / 4, 4.4, h + 1), q / 4 - .35, 2.2, yan=M[:3, 0], mat="Kapi", egri=.4, adim=50) for i in range(4)]
            for zz in (h * .17, h * .83): m.tahta(pt(F, c - q / 2 + 1, 6.4, zz), pt(F, c + q / 2 - 1, 6.4, zz), 7, 2.0, yan=M[:3, 2], mat="Kapi", egri=.2, adim=50); m.kutu("Demir", (c - s * q * .5 - 4, c - s * q * .5 + 10) if s < 0 else (c - s * q * .5 - 10, c - s * q * .5 + 4), (7.3, 8.0), (zz - 1.4, zz + 1.4), .2, F)


def kapi(m, M, x, z, w, h, cam=True):
    F = M @ T(x, 0, z); n = 6
    for i in range(n): c = -w / 2 + w * (i + .5) / n; m.tahta(pt(F, c, 2.2, .8), pt(F, c, 2.2, h - .5), w / n - .3, 3.2, yan=M[:3, 0], mat="Kapi", egri=.35, adim=50)
    for s in (-1, 1): m.tahta(pt(F, s * (w / 2 + 5.4), 3.6, -4), pt(F, s * (w / 2 + 5.4), 3.6, h + .8), 10.4, 5, yan=M[:3, 0], mat="Beyaz", egri=.3, adim=50)
    m.tahta(pt(F, -w / 2 - 13, 4.0, h + 6.6), pt(F, w / 2 + 13, 4.0, h + 6.6), 12, 5.6, yan=M[:3, 2], mat="Beyaz", egri=.3, adim=50); m.tahta(pt(F, -w / 2 - 11, 8, -1.8), pt(F, w / 2 + 11, 8, -1.8), 20, 4.4, yan=M[:3, 1], mat="Kiris", egri=.3)
    for zz in (h * .13, h * .55): m.tahta(pt(F, -w / 2 + 2, 4.9, zz), pt(F, w / 2 - 2, 4.9, zz), 12, 2.4, yan=M[:3, 2], mat="Kapi", egri=.2, adim=50)
    m.tahta(pt(F, -w / 2 + 8, 4.9, h * .13 + 8), pt(F, w / 2 - 8, 4.9, h * .55 - 8), 11, 2.3, yan=M[:3, 2], mat="Kapi", egri=.2, adim=50)
    for zz in (h * .13, h * .55): m.kutu("Demir", (-w / 2 - 5, w * .22), (6.1, 6.9), (zz - 2.1, zz + 2.1), .25, F); m.lathe("Demir", [(0, -4), (1.5, -4), (1.5, 4), (0, 4)], F @ T(-w / 2 - 1.5, 6.6, zz), 14, .3); [m.bolt(pt(F, xx, 6.9, zz), M[:3, 1], .75, rot=xx) for xx in (-w / 2 + 8, -w * .15, w * .12)]
    m.kutu("Demir", (w / 2 - 13, w / 2 - 6), (3.8, 4.6), (h * .42, h * .42 + 19), .3, F); m.tube("Demir", [pt(F, w / 2 - 9.5, 4.4, h * .42 + 3), pt(F, w / 2 - 9.5, 9, h * .42 + 4), pt(F, w / 2 - 9.5, 9.4, h * .42 + 9.5), pt(F, w / 2 - 9.5, 9, h * .42 + 15), pt(F, w / 2 - 9.5, 4.4, h * .42 + 16)], .8, n=10)
    if cam: m.kutu("Cam", (-w * .22, w * .22), (3.6, 4.4), (h * .68, h * .9), .1, F); [m.kutu("Beyaz", a, (3.8, 6), b, .4, F) for a, b in (((-w * .22 - 3, -w * .22), (h * .68 - 3, h * .9 + 3)), ((w * .22, w * .22 + 3), (h * .68 - 3, h * .9 + 3)), ((-w * .22, w * .22), (h * .68 - 3, h * .68)), ((-w * .22, w * .22), (h * .9, h * .9 + 3)), ((-.9, .9), (h * .68, h * .9)))]


def fener(m, p, n):
    """Duvar feneri: konsol, kafes, cam ve kizgin tel."""
    p, n = np.array(p, float), np.array(n, float); c = p + n * 17 + (0, 0, -12); m.extrude("Demir", rrect(16, 9, 1, 2), 0, 1.2, .3, face(p, n, (0, 0, 1))); m.tube("Demir", [p + (0, 0, 2), p + n * 8 + (0, 0, 9), p + n * 16 + (0, 0, 8), c + (0, 0, 13)], .9, n=10)
    m.lathe("Demir", [(0, 12.5), (2, 12), (2.6, 10), (8.4, 6.5), (8.4, 5.6), (0, 5.6)], T(*c), 28, .3); m.lathe("Isik", [(0, 5.5), (3.6, 5.5), (4.4, 0), (3.6, -7.4), (0, -7.4)], T(*c), 20, .6); m.lathe("Demir", [(0, -7.2), (5.8, -7.2), (5.8, -9.2), (2, -10.6), (0, -10.6)], T(*c), 24, .3)
    for a in np.arange(5) * TAU / 5: m.tube("Demir", [c + (5.4 * np.cos(a), 5.4 * np.sin(a), -8), c + (6.8 * np.cos(a), 6.8 * np.sin(a), 0), c + (6.6 * np.cos(a), 6.6 * np.sin(a), 6.2)], .32, n=6, step=4)


def simit(m, c, n, r=26.0):
    M = face(c, n, (0, 0, 1)); t = np.arange(48) / 48 * TAU
    for k in range(4):
        for mat, a0, a1 in (("Beyaz", 13, 77), ("Kirmizi", -13, 13)): a = np.radians(np.linspace(a0, a1, 18 if mat == "Beyaz" else 8) + 90 * k); m.sweep(mat, apply(M, np.stack([r * np.cos(a), r * np.sin(a), np.full(len(a), 6.0)], 1)), circle(5.6 if mat == "Beyaz" else 5.8, 16), up=M[:3, 2], caps=(False, False))
    m.halat(apply(M, np.stack([(r + 6.6 + 3.2 * np.abs(np.sin(2 * t))) * np.cos(t), (r + 6.6 + 3.2 * np.abs(np.sin(2 * t))) * np.sin(t), np.full(48, 6.0)], 1)), .7, it=1, kapali=True, adim=1.4)


def samandira(m, p, renk=("Samandira", "Beyaz"), r=8.5, h=30.0, ip=26.0):
    """Istakoz samandirasi: iki renkli govde, cubuk ve askisi."""
    M = T(*p) @ R("y", rng.uniform(-6, 6)); m.lathe(renk[0], [(0, 0), (r * .55, 0), (r, h * .22), (r, h * .55), (0, h * .55)], M, 24, 1.6); m.lathe(renk[1], [(0, h * .53), (r, h * .53), (r, h * .78), (r * .5, h), (0, h)], M, 24, 1.6); m.lathe("Kiris", [(0, -9), (1.5, -9), (1.5, h + 5), (0, h + 5)], M, 10, .3, step=20)
    m.halat([apply(M, np.array([(0, 0, h + 4)]))[0], np.array(p) + (0, 0, h + ip * .6), np.array(p) + (0, 0, h + ip)], .6, adim=1.2)


def ag(m, M, w, h, n=(26, 15)):
    """Duvara asilmis balik agi: gevsek dugumlu iplikler ve mantarlar."""
    gx, gz = n; u, v = np.meshgrid(np.linspace(0, 1, gx * 2 + 1), np.linspace(0, 1, gz * 2 + 1), indexing="ij"); f1, f2 = gurultu(.33), gurultu(.16); asim = np.abs(((u * 3) % 1) - .5) * 2; sark = (1 - asim ** 2) * 13
    X = (u - .5) * w * (1 - .16 * v) + f1(u + 3, v) * 6 * v; Z = -v * h * (1 + .12 * f1(u + 9, 0)) - sark * (1 - .5 * v); Y = 5.5 + 2.4 * f2(u + 5, v + 2) + 2 * np.sin(u * 40 + f1(u, v) * 3) * v; P = np.stack([X, Y, Z], -1)
    for i in range(0, 2 * gx + 1, 2):
        for d in (1, -1):
            q = [(i + d * k, k) for k in range(2 * gz + 1) if 0 <= i + d * k <= 2 * gx]
            if len(q) > 3: m.tube("Ag", apply(M, P[tuple(np.array(q).T)]), .34, n=4, it=0, step=7)
    top = apply(M, P[:, 0]); m.halat(top, 1.0, it=1, adim=1.6)
    for i in range(1, 2 * gx, 4): m.lathe("Samandira", [(0, -3.4), (2.7, -3.0), (3.3, 0), (2.7, 3.0), (0, 3.4)], face(top[i], top[i + 1] - top[i - 1]), 14, .8)
    for i in range(3): m.lathe("Demir", [(0, 0), (.9, 0), (.9, 9), (1.4, 9.4), (0, 10)], face(apply(M, np.array([((i / 2 - .5) * w * .96, 0, 0)]))[0], M[:3, 1]), 10, .1)


def kulce(m, p, n, r=13.0):
    """Civiye asili halat kangali."""
    M = face(p, n, (0, 0, 1)); m.lathe("Demir", [(0, 0), (1, 0), (1, 11), (1.6, 11.5), (0, 12)], M, 10, .1); L = []
    for k in range(5): t = np.linspace(0, TAU, 26)[:-1] + k * .3; q = r * rng.uniform(.88, 1.1); L.append(np.stack([-q * .95 + q * np.cos(t), q * .78 * np.sin(t) + rng.uniform(-1, 1), 3.2 + k * 1.3 + .6 * np.sin(t * 2 + k)], 1))
    m.halat(apply(M, np.concatenate(L)), 1.15, it=1, adim=1.7)


def balik(m, p, L=34.0, yaw=0.0):
    """Kuyrugundan asili kurutulmus balik."""
    M = T(*p) @ R("z", yaw); k = keys([(0, 0, .8, .35), (.08, -3, 1.5, .5), (.3, -L * .3, 3.6, 1.5), (.6, -L * .6, 4.6, 2.1), (.85, -L * .85, 3.4, 1.7), (.97, -L * .97, 1.2, .8), (1, -L, .3, .3)], 16); t = np.arange(18) / 18 * TAU
    m.loft("Balik", [lift(np.stack([a * np.cos(t), b * np.sin(t)], 1), z) for _, z, a, b in k], M); m.extrude("Balik", np.array([(0, 0), (4.6, 7.5), (1.6, 5.2), (-1.6, 5.2), (-4.6, 7.5)])[::-1], -.2, .2, .08, M @ R("x", 90), seg=1); m.extrude("Balik", np.array([(3.4, -L * .35), (6.4, -L * .42), (6.0, -L * .62), (4.2, -L * .66)]), -.15, .15, .05, M @ R("x", 90), seg=1)


# ------------------------------------------------------------------ balikci evi
def balikci():
    e = EV; m = Cevre("SM_BalikciEvi"); C = CEP(e); hx, hy, z0, zd = e["hx"], e["hy"], e["z0"], e["zd"]; gov(m, e)
    KAPI, PEN = (-82, 84, z0, z0 + 200), (72, 96, z0 + 92, z0 + 180); acik = dict(on=[KAPI, PEN, (0, 26, zd + 45, zd + 67)], arka=[(20, 80, z0 + 100, z0 + 180)], sag=[(-90, 90, z0 + 96, z0 + 180)], sol=[(70, 90, z0 + 96, z0 + 180)])
    for k, (M, y, u) in C.items(): bindirme(m, e, M, y, u, [(x, w + 14, a - 6, b + 8) for x, w, a, b in acik[k]])
    for s in (-1, 1):                                                                                                   # taban kirisleri, kose tahtalari
        m.tahta((-hx - 6, s * (hy - 6), 9), (hx + 6, s * (hy - 6), 9), 17, 17, mat="Kiris"); m.tahta((s * (hx - 6), -hy, 9.4), (s * (hx - 6), hy, 9.4), 17, 17, mat="Kiris")
        for t in (-1, 1): m.tahta((s * (hx + 2.6), t * (hy - 3.2), z0 - 4), (s * (hx + 2.6), t * (hy - 3.2), zd + 2), 12, 2.8, yan=(0, 1, 0), mat="Beyaz", egri=.3, adim=50); m.tahta((s * (hx - 4.0), t * (hy + 2.6), z0 - 4), (s * (hx - 4.0), t * (hy + 2.6), zd + 2), 12, 2.8, yan=(1, 0, 0), mat="Beyaz", egri=.3, adim=50)
    F = C["on"][0]; kapi(m, F, KAPI[0], z0, KAPI[1], 198); pencere(m, F, PEN[0], PEN[2], PEN[1], 88, (2, 2)); pencere(m, C["arka"][0], 20, z0 + 100, 80, 80, (2, 2)); pencere(m, C["sag"][0], -90, z0 + 96, 90, 84, (3, 2), True); pencere(m, C["sol"][0], 70, z0 + 96, 90, 84, (3, 2), True)
    V = F @ T(0, 0, zd + 56) @ face((0, 0, 0), (0, 1, 0), (0, 0, 1)); m.lathe("Beyaz", [(16, 0), (23, 0), (23, 5), (16, 5)], V, 40, .6, closed=True); m.lathe("Siyah", [(0, 0), (17, 0), (17, 1.2), (0, 1.2)], V, 30, .1); [m.rbox("Beyaz", 1.6, 34, 4.4, V @ T(z, 0, 2.6) @ R("y", 34), .2) for z in np.linspace(-13, 13, 6)]
    egik(m, e, F); egik(m, e, C["arka"][0])
    # tente: iki renkli, sarkik kumas
    x0, x1, zt, der = PEN[0] - 68, PEN[0] + 68, z0 + 214, 92; ns = 10
    for i in range(ns):
        a, b = x0 + (x1 - x0) * i / ns, x0 + (x1 - x0) * (i + 1) / ns; u, v = np.meshgrid(np.linspace(0, 1, 5), np.linspace(0, 1, 13), indexing="ij"); X = a + (b - a) * u; g = (X - x0) / (x1 - x0); Y = 4 + der * v; Z = zt - 46 * v - 5.5 * np.sin(np.pi * v) * (.5 + .5 * np.sin(np.pi * g)) + .5 * np.sin(g * 60) * v
        P = np.stack([X, Y, Z], -1).reshape(-1, 3); q = (np.arange(4)[:, None] * 13 + np.arange(12)).ravel(); f = np.concatenate([np.stack([q, q + 13, q + 14], 1), np.stack([q, q + 14, q + 1], 1)]); mt = "Kumas" if i % 2 == 0 else "KumasB"; UV = P[:, :2] / 60
        for nz in (1, -1): m.yuz(mt, P + [0, 0, .12 * nz], UV, f, (0, 0, nz) if nz > 0 else (0, 0, -1), F)
        t = np.linspace(0, 1, 13); W = np.stack([np.tile(a + (b - a) * t, 3), np.full(39, 4 + der + .1), np.concatenate([np.full(13, zt - 46), np.full(13, zt - 53), zt - 57 - 6 * np.sin(np.pi * t)])], 1); W[26:, 1] += 1.2; q = (np.arange(2)[:, None] * 13 + np.arange(12)).ravel(); f = np.concatenate([np.stack([q, q + 1, q + 14], 1), np.stack([q, q + 14, q + 13], 1)])
        for ny in (1, -1): m.yuz(mt, W + [0, .12 * ny, 0], W[:, [0, 2]] / 60, f, F[:3, 1] * ny, F)
    for x in (x0 + 2, x1 - 2): m.tube("Demir", [pt(F, x, 3, zt - 1.5), pt(F, x, 4 + der - 1, zt - 47.5)], 1.1, n=10, it=0, step=20); m.tube("Demir", [pt(F, x, 3, zt - 88), pt(F, x, 4 + der - 2, zt - 48.5)], .95, n=10, it=0, step=20); m.kutu("Demir", (x - 3, x + 3), (2.6, 4), (zt - 95, zt - 82), .3, F)
    m.tube("Demir", [pt(F, x0, 4 + der - 1, zt - 47.5), pt(F, x1, 4 + der - 1, zt - 47.5)], 1.1, n=10, it=0, step=20)
    # tabela, fener, duvardaki malzemeler
    c = pt(F, 0, 6.4, zd + 8); m.tahta(pt(F, -92, 5.2, zd + 8), pt(F, 92, 5.2, zd + 8), 34, 3.0, yan=(0, 0, 1), mat="Beyaz", egri=.2, adim=30, dec=etiket("balik", c, -F[:3, 0], (0, 0, 1), 142, 32)); [m.bolt(pt(F, x, 6.6, zd + 8 + z), F[:3, 1], .9) for x in (-86, 86) for z in (-11, 11)]
    fener(m, pt(F, -26, 2.6, z0 + 186), F[:3, 1]); S = C["sag"][0]; O = C["sol"][0]
    simit(m, pt(S, 60, 3, z0 + 140), S[:3, 1]); ag(m, O @ T(-105, 0, z0 + 196), 176, 118); kulce(m, pt(S, 128, 3, z0 + 168), S[:3, 1]); kulce(m, pt(S, 176, 3, z0 + 150), S[:3, 1], 11)
    for x, z, r in ((126, 92, ("Samandira", "Beyaz")), (150, 74, ("Kirmizi", "Beyaz")), (176, 88, ("Beyaz", "Samandira"))): p = pt(S, x, 13, z0 + z - 30); m.lathe("Demir", [(0, 0), (.8, 0), (.8, 14), (0, 14)], face(pt(S, x, 2, z0 + z + 25), S[:3, 1]), 8, .1); samandira(m, p, r)
    for i, x in enumerate((198, 211)): a, b = pt(S, x, 14, z0 - 20), pt(S, x - 8 + i * 4, 4.5, z0 + 196); m.tahta(a + (b - a) * .3, b, 4.6, 4.2, mat="Kiris", egri=.6); m.tahta(a, a + (b - a) * .31, 13, 2.4, yan=S[:3, 0], mat="Kapi", egri=.3)          # kurekler
    a, b = pt(F, 182, 8, zd - 46), pt(F, 330, 58, zd - 52); m.kutuk((b[0], b[1], -6), (b[0], b[1], b[2] + 12), 6.0, 5.0, n=20, tepe=1); m.tahta(pt(F, 182, 2, zd - 46), pt(F, 182, 12, zd - 46), 7, 5, mat="Kiris", egri=0)               # balik kurutma ipi
    t = np.linspace(0, 1, 26)[:, None]; H = a + (b - a) * t - np.array([0, 0, 1.]) * 13 * np.sin(np.pi * t); m.halat(H, .7, it=0, adim=1.4)
    for i in (4, 8, 12, 16, 20): balik(m, H[i] - (0, 0, 7), rng.uniform(28, 38), rng.uniform(-30, 30) + 20)
    return m


def cati_iskeleti(m, e, kalin=5.0, mertek=62.0):
    """Mertek uclari, asiklar ve kalkan/sacak tahtalari. Geri: yamac cerceveleri (yerel X mahya, Y yamac asagi, Z disari)."""
    hx, hy, s = e["hx"], e["hy"], e["sac"]; a = np.arctan(e["egim"]); L = (hy + s) / np.cos(a); zt = e["zd"] + hy * e["egim"]; Y = []
    for sy in (-1, 1):
        d = np.array([0, sy * np.cos(a), -np.sin(a)]); n = np.array([0, sy * np.sin(a), np.cos(a)]); M = np.eye(4); M[:3, 0] = np.cross(d, n); M[:3, 1] = d; M[:3, 2] = n; M[:3, 3] = (0, 0, zt); Y.append(M)
        for x in np.linspace(-hx - s + 5, hx + s - 5, int(2 * (hx + s) / mertek) + 1): m.tahta(pt(M, x, 6, 4.5), pt(M, x, L - 3, 4.5), 9, 6, yan=n, mat="Kiris", egri=.3, adim=60)
        for y in np.linspace(14, L - 8, max(4, int(L / 48))): m.tahta(pt(M, -hx - s + 2, y, 10.4), pt(M, hx + s - 2, y, 10.4), 7, 3, yan=d, mat="Kiris", egri=.3, adim=60)
        for q in (-1, 1): m.tahta(pt(M, q * (hx + s), -1, 6), pt(M, q * (hx + s), L, 6), 17, 2.8, yan=n, mat="Beyaz", egri=.3, adim=60)
        m.tahta(pt(M, -hx - s, L - 1, 5), pt(M, hx + s, L - 1, 5), 15, 2.6, yan=n, mat="Beyaz", egri=.3, adim=60)
    return Y, L, zt


def boru(m, x, y, z, h=95.0, r=8.0):
    """Soba bacasi: ek bilezikleri, dip saci, sapkasi ve gergi telleri."""
    m.lathe("Galvaniz", [(0, -45), (r, -45), (r, h), (0, h)], T(x, y, z), 28, .3, step=30); m.lathe("Galvaniz", [(r - .5, -6), (r * 2.2, -9), (r * 2.2, -8), (r + .2, 3)], T(x, y, z), 28, .3, closed=True)
    for q in (h * .33, h * .72): m.lathe("Galvaniz", [(r - .3, q), (r + 1, q), (r + 1, q + 4), (r - .3, q + 4)], T(x, y, z), 28, .4, closed=True)
    m.lathe("Galvaniz", [(0, h + 20), (r * 1.9, h + 9), (r * 1.9, h + 8), (0, h + 18)], T(x, y, z), 28, .3); [m.kutu("Galvaniz", (r - .4, r + .4), (-1.2, 1.2), (h - 6, h + 14), .1, T(x, y, z) @ R("z", 120 * k)) for k in range(3)]


def oluklu(m, M, L, x0, x1, adim, d, gen, kalin=.35, mat="Sac", sinus=True, z=12.4):
    """Yamaca bindirmeli oluklu sac plakalar ve vidalar."""
    n = int(np.ceil((x1 - x0) / gen)); g = (x1 - x0) / n
    for i in range(n):
        w = g + adim * 1.2; xc = x0 + g * (i + .5); ka = int(w / adim * 8); x = np.linspace(-w / 2, w / 2, ka); pr = np.column_stack([x, d * np.sin(x / adim * TAU)]) if sinus else trapez(w, adim, d, .6)
        o = np.concatenate([pr, pr[::-1] - [0, kalin]]); yy = np.linspace(rng.uniform(-1, 2), L + 7 + rng.uniform(-3, 3), 9); yw, lf, bg = rng.normal(0, .0035), rng.uniform(0, .5) + (i % 2) * .5, gurultu(70); rows = []
        for y in yy: q = o + 0; zz = q[:, 1] + z + lf + bg(q[:, 0] + i * 90, y) * .8 + np.clip((y - L + 14) / 21, 0, 1) ** 2 * rng.uniform(-.6, 1.6); rows.append(np.column_stack([q[:, 0] + xc + yw * (y - L / 2), np.full(len(q), y), zz]))
        m.loft(mat, rows, M, caps=(False, False), tint=1)
        for y in np.linspace(14, L - 8, max(4, int(L / 48))):
            for k in range(3): xx = xc + (round((k - 1) * w * .36 / adim) + .25) * adim; m.lathe("Demir", [(0, -.4), (1.5, -.4), (1.4, .2), (.7, .8), (0, .9)], M @ T(xx, y, z + d + lf + .3), 10, .1)


def mahya(m, e, zt, mat="Sac"):
    a = np.arctan(e["egim"]); w = 21; o = [(-w * np.cos(a), -w * np.sin(a)), (-2.5, -1.6), (0, 0), (2.5, -1.6), (w * np.cos(a), -w * np.sin(a))]; p = fillet(o, 1.4, 4, closed=False, step=8); q = np.concatenate([p, p[::-1] - [0, .5]])
    x = np.linspace(-e["hx"] - e["sac"] - 3, e["hx"] + e["sac"] + 3, 24); g = gurultu(60); m.loft(mat, [np.column_stack([np.full(len(q), k), q[:, 0] * (1 + .03 * g(k, 1)), q[:, 1] + zt + 17.5 / np.cos(a) + g(k, 5) * .7]) for k in x], caps=(False, False))
    for k in x[1::2]: [m.bolt((k, s * 13 * np.cos(a), zt + 17.5 / np.cos(a) - 13 * np.sin(a) + .4), (0, s * np.sin(a), np.cos(a)), .8) for s in (-1, 1)]


def cati_metal(ad, e, adim, d, gen, sinus):
    m = Cevre(ad); Y, L, zt = cati_iskeleti(m, e); [oluklu(m, M, L, -e["hx"] - e["sac"] - 3, e["hx"] + e["sac"] + 3, adim, d, gen, sinus=sinus) for M in Y]; mahya(m, e, zt); return m, Y, L, zt


def pullar(m, M, L, x0, x1, acik=15.5, boy=38.0):
    """Ahsap pul (hartama) kaplama: her pul ayri, kalinligi ve egriligi farkli."""
    A = {k: ([], [], [], []) for k in "ukl"}; n = {k: 0 for k in "ukl"}; sira = int(np.ceil((L + 6) / acik)); q4 = np.array([(0, 1, 2), (0, 2, 3)])

    def ekle(k, P, uv, F, t): A[k][0].append(P); A[k][1].append(uv); A[k][2].append(F + n[k]); A[k][3].append(np.full(len(P), t)); n[k] += len(P)
    for r in range(sira):
        ye = L + 6 - r * acik; x = x0 - rng.uniform(0, 9)
        while x < x1:
            w = rng.uniform(8.5, 17.5); a, b = max(x, x0) + .2, min(x + w - rng.uniform(.3, .9), x1); x += w
            if b - a < 3: continue
            y1 = ye + rng.uniform(-1.6, 1.4); y0 = max(-1, y1 - boy); t1, t0 = rng.uniform(1.5, 2.4), .3; z1, z0 = 13.4 + 2.6 + rng.uniform(-.2, .5), 13.4 - .2; cup = rng.uniform(-.15, .5); u = np.linspace(0, 1, 4); v = np.linspace(0, 1, 4); U, V = np.meshgrid(u, v, indexing="ij"); jag = rng.uniform(-.5, .5, 4)
            top = np.stack([a + (b - a) * U, y0 + (y1 + jag[:, None] * (V > .99) - y0) * V, z0 + t0 + (z1 + t1 - z0 - t0) * V + cup * (2 * U - 1) ** 2 * V + (V == 1) * -.12], -1); s = int(rng.integers(7)); va, vb = (SEAMS[s] + 16) / 2048, (SEAMS[s + 1] - 16) / 2048; uo = rng.uniform(0, 1); ti = float(np.clip(rng.normal(.95, .2), .5, 1.4)); f = lambda y: uo + y / 150
            i = (np.arange(3)[:, None] * 4 + np.arange(3)).ravel(); ekle("u", top.reshape(-1, 3), np.stack([f(top[..., 1]), va + (vb - va) * U * min(1, (b - a) / 18)], -1).reshape(-1, 2), np.concatenate([np.stack([i, i + 4, i + 5], 1), np.stack([i, i + 5, i + 1], 1)]), ti)
            e1 = top[:, -1]; e0 = e1 - [0, 0, t1]; P = np.concatenate([e1, e0]); j = np.arange(3); ekle("k", P, np.stack([P[:, 0] / 52 + uo, P[:, 2] / 52 + uo], 1), np.concatenate([np.stack([j, j + 4, j + 5], 1), np.stack([j, j + 5, j + 1], 1)]), ti * .8)
            for g, sg in ((0, -1), (-1, 1)): P = np.array([top[g, 0], top[g, -1], top[g, -1] - [0, 0, t1], top[g, 0] - [0, 0, t0]]); ekle("l", P, np.stack([f(P[:, 1]), va + .01 + P[:, 2] / 400], 1), q4 if sg < 0 else q4[:, ::-1], ti * .85)
    for k, mt in (("u", "Tahta"), ("k", "UcDamar"), ("l", "Tahta")):
        P, uv, F = (np.concatenate(A[k][i]) for i in range(3)); W = apply(M, P)
        if k == "u": fn = np.cross(W[F[:, 1]] - W[F[:, 0]], W[F[:, 2]] - W[F[:, 0]]) @ M[:3, 2]; F = np.where((fn < 0)[:, None], F[:, ::-1], F)
        elif k == "k": fn = np.cross(W[F[:, 1]] - W[F[:, 0]], W[F[:, 2]] - W[F[:, 0]]) @ M[:3, 1]; F = np.where((fn < 0)[:, None], F[:, ::-1], F)
        else: c = np.repeat([-1, 1], 2)[np.arange(len(F)) % 4]; fn = np.cross(W[F[:, 1]] - W[F[:, 0]], W[F[:, 2]] - W[F[:, 0]]) @ M[:3, 0] * c; F = np.where((fn < 0)[:, None], F[:, ::-1], F)
        m.parts.append(dict(mat=mt, P=W, UV=uv, F=F, D=np.tile(NO_DECAL, (len(P), 1)), wear=1.0, tint=np.concatenate(A[k][3]), wet=np.full(len(P), .1)))


def cati_ahsap_ev():
    m = Cevre("SM_BalikciEvi_Cati_Ahsap"); e = EV; Y, L, zt = cati_iskeleti(m, e); X = e["hx"] + e["sac"] + 4; [pullar(m, M, L, -X, X) for M in Y]
    for M in Y:                                                            # pullarin altindaki kaplama tahtasi: sacaktan bakinca gokyuzu gorunmesin
        n = int(np.ceil((L + 4) / 19)); g = (L + 4) / n; [m.tahta(pt(M, -X + rng.uniform(.5, 2), g * (i + .5) - 1, 12.6), pt(M, X - rng.uniform(.5, 2), g * (i + .5) - 1, 12.6), g - .25, 1.4, yan=M[:3, 1], mat="Kiris", egri=.1, adim=90) for i in range(n)]
    for M, s in zip(Y, (-1, 1)):
        for i in range(4): a, b = -X + i * X / 2, -X + (i + 1) * X / 2; m.tahta(pt(M, a + .3, 7.6 if s > 0 else 9, 18.4), pt(M, b - .3, 7.6 if s > 0 else 9, 18.4), 19, 2.4, yan=M[:3, 1], egri=.5); [m.civi(pt(M, x, 11, 19.7), M[:3, 2], .6) for x in (a + 12, (a + b) / 2, b - 12)]
    boru(m, -90, 62, zt - 62 * e["egim"] + 22); return m


def cati_metal_ev():
    e = EV; m, Y, L, zt = cati_metal("SM_BalikciEvi_Cati_Metal", e, 7.6, 1.0, 84, True); boru(m, -90, 62, zt - 62 * e["egim"] + 20); return m


# ------------------------------------------------------------------ tekne atolyesi / depo
def atolye():
    e = ATO; m = Cevre("SM_Atolye"); C = CEP(e); hx, hy, z0, zd = e["hx"], e["hy"], e["z0"], e["zd"]; gov(m, e); KW, KH = 300, 284
    acik = dict(on=[(0, KW - 14, 0, z0 + KH - 6), (0, 124, zd + 14, zd + 118)], arka=[(-130, 110, z0 + 120, z0 + 220), (130, 110, z0 + 120, z0 + 220)], sag=[(-220, 130, z0 + 130, z0 + 230), (40, 130, z0 + 130, z0 + 230), (290, 100, 0, z0 + 212)], sol=[(-200, 130, z0 + 130, z0 + 230), (60, 130, z0 + 130, z0 + 230), (290, 130, z0 + 130, z0 + 230)])
    for k, (M, y, u) in C.items(): dikme(m, e, M, y, u, [(x, w + 6, a - 4, b + 6) for x, w, a, b in acik[k]])
    egik(m, e, C["on"][0]); egik(m, e, C["arka"][0])
    # beton su basmani: yer yer kirik kenarli bloklar
    for k, (M, y, u) in C.items():
        n = int(2 * y / 100); g = gurultu(16)
        for i in range(n): a, b = -y - 6 + (2 * y + 12) * i / n, -y - 6 + (2 * y + 12) * (i + 1) / n; m.kutu("Beton", (a + .5, b - .5), (-14, 7 + rng.uniform(-.4, .4)), (-40, z0 - 4 + rng.uniform(-.5, .3)), 1.6, M)
    for s in (-1, 1):
        for t in (-1, 1): m.tahta((s * (hx + 4.4), t * (hy - 4), z0 - 4), (s * (hx + 4.4), t * (hy - 4), zd + 4), 16, 3.4, yan=(0, 1, 0), mat="Beyaz", egri=.3, adim=60); m.tahta((s * (hx - 5), t * (hy + 4.4), z0 - 4), (s * (hx - 5), t * (hy + 4.4), zd + 4), 16, 3.4, yan=(1, 0, 0), mat="Beyaz", egri=.3, adim=60)
    F = C["on"][0]
    # surgulu cift kapi: biri az aralik, rayda tekerlekli
    m.kutu("Siyah", (-KW / 2, KW / 2), (.5, 2.4), (z0, z0 + KH), .1, F); m.kutu("Demir", (-hy + 20, hy - 20), (11, 13.4), (z0 + KH + 7, z0 + KH + 15), .5, F); [m.kutu("Demir", (x - 3, x + 3), (3, 12), (z0 + KH + 9, z0 + KH + 13), .4, F) for x in np.linspace(-hy + 28, hy - 28, 9)]
    m.tahta(pt(F, -hy + 17, 7.5, z0 + KH + 20), pt(F, hy - 17, 7.5, z0 + KH + 20), 22, 2.6, yan=M_up(F), mat="Beyaz", egri=.2, adim=60)
    for s, kay in ((-1, 0), (1, 26)):
        c = s * (KW / 4 + .5) + kay; w = KW / 2 + 3; D = F @ T(c, 8.6, z0 - 2); n = 8
        for i in range(n): x = -w / 2 + w * (i + .5) / n; m.tahta(pt(D, x, 0, 1), pt(D, x, 0, KH + 1), w / n - .35, 3.0, yan=F[:3, 0], mat="Kapi", egri=.35, adim=60)
        for z in (12, KH * .5, KH - 10): m.tahta(pt(D, -w / 2, 2.7, z), pt(D, w / 2, 2.7, z), 17, 2.8, yan=M_up(F), mat="Beyaz", egri=.2, adim=60)
        for q in (-1, 1): m.tahta(pt(D, q * (w / 2 - 7.5), 2.8, 3), pt(D, q * (w / 2 - 7.5), 2.8, KH - 1), 15, 2.8, yan=F[:3, 0], mat="Beyaz", egri=.2, adim=60)
        for a, b in ((20, KH * .5 - 8), (KH * .5 + 8, KH - 18)): m.tahta(pt(D, -s * (w / 2 - 14), 2.6, a), pt(D, s * (w / 2 - 14), 2.6, b), 13, 2.4, yan=M_up(F), mat="Beyaz", egri=.2, adim=60)
        for q in (-1, 1): x = q * w * .33; m.kutu("Demir", (x - 3.2, x + 3.2), (3.8, 4.8), (KH - 24, KH + 20), .4, D); m.lathe("Demir", [(0, -2), (6.8, -2), (6.8, -.8), (5.8, -.4), (5.8, .4), (6.8, .8), (6.8, 2), (0, 2)], D @ T(x, 3.4, KH + 19) @ face((0, 0, 0), (0, 1, 0)), 28, .25); [m.bolt(pt(D, x, 4.8, z), F[:3, 1], 1.1) for z in (KH - 18, KH - 6, KH + 16)]
        x = -s * (w / 2 - 22); m.tube("Demir", [pt(D, x, 3.8, 106), pt(D, x, 9, 108), pt(D, x, 9.6, 122), pt(D, x, 9, 136), pt(D, x, 3.8, 138)], 1.2, n=10)
    # kalkandaki yuk kapagi, vinc kirisi, halat ve kanca
    G = F @ T(0, 0, zd + 18)
    for i in range(6): x = -57 + 114 * (i + .5) / 6; m.tahta(pt(G, x, 3.2, 0), pt(G, x, 3.2, 94), 18.6, 2.6, yan=F[:3, 0], mat="Kapi", egri=.3, adim=60)
    for z in (12, 82): m.tahta(pt(G, -56, 5.6, z), pt(G, 56, 5.6, z), 12, 2.4, yan=M_up(F), mat="Beyaz", egri=.2, adim=60); [m.kutu("Demir", (s * 60 - 14 if s > 0 else -64, 64 if s > 0 else -46), (6.8, 7.7), (z - 2, z + 2), .2, G) for s in (-1, 1)]
    for s in (-1, 1): m.tahta(pt(G, s * 63, 3.8, -6), pt(G, s * 63, 3.8, 100), 11, 3.6, yan=F[:3, 0], mat="Beyaz", egri=.2, adim=60)
    for z in (-7, 101): m.tahta(pt(G, -69, 4.4, z), pt(G, 69, 4.4, z), 12, 4.4, yan=M_up(F), mat="Beyaz", egri=.2, adim=60)
    zb = zd + 132; I = fillet([(-6, -10), (6, -10), (6, -8.4), (.9, -8), (.9, 8), (6, 8.4), (6, 10), (-6, 10), (-6, 8.4), (-.9, 8), (-.9, -8), (-6, -8.4)], .3, 2, step=20); m.extrude("Demir", I, hx - 60, hx + 150, .2, np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, zb], [0, 0, 0, 1.]]), seg=1, step=80)
    xk = hx + 122; [m.kutu("Demir", (xk - 8, xk + 8), (s * 7.4 - .7, s * 7.4 + .7), (zb - 22, zb - 4), .4) for s in (-1, 1)]; [m.lathe("Demir", [(0, -1.4), (2.6, -1.4), (2.6, 1.4), (0, 1.4)], T(xk + q * 5, s * 4.6, zb - 7) @ R("x", 90), 18, .3) for s in (-1, 1) for q in (-1, 1)]; m.lathe("Demir", [(0, -8), (1.6, -8), (1.6, 8), (0, 8)], T(xk, 0, zb - 17) @ R("x", 90), 14, .3)
    m.lathe("Kiris", [(0, -3), (8, -3), (8, -2), (6.4, -.8), (6.4, .8), (8, 2), (8, 3), (0, 3)], T(xk, 0, zb - 17) @ R("x", 90), 32, .4); zk = zb - 128; [m.halat([(xk + s * 6.6, 0, zb - 17), (xk + s * 6.0, 0, zb - 60), (xk + s * 4.4, 0, zk + 14)], 1.1, adim=2) for s in (-1, 1)]
    m.lathe("Kiris", [(0, -2.6), (5.4, -2.6), (4.4, -.7), (4.4, .7), (5.4, 2.6), (0, 2.6)], T(xk, 0, zk + 12) @ R("x", 90), 28, .4); [m.kutu("Demir", (xk - 3, xk + 3), (s * 3.6 - .5, s * 3.6 + .5), (zk - 2, zk + 20), .3) for s in (-1, 1)]; m.lathe("Demir", [(0, -4), (1.3, -4), (1.3, 4), (0, 4)], T(xk, 0, zk + 12) @ R("x", 90), 12, .2)
    t = np.linspace(1.5, -np.pi * 1.12, 22); m.tube("Demir", np.concatenate([[(xk, 0, zk + 1), (xk, 0, zk - 5)], np.stack([xk + 7 * np.cos(t), 0 * t, zk - 14 + 7 * np.sin(t)], 1)]), 1.7, n=12, it=1, rfn=lambda s: np.interp(s, [0, s[-1] * .55, s[-1] * .95, s[-1]], [1, 1.15, .6, .15]))
    # tabela, lambalar, yan kapi, pencereler
    m.tahta(pt(F, -150, 11, z0 + KH + 44), pt(F, 150, 11, z0 + KH + 44), 40, 3.4, yan=M_up(F), mat="Beyaz", egri=.15, adim=30, dec=etiket("atolye", pt(F, 0, 12.8, z0 + KH + 44), -F[:3, 0], (0, 0, 1), 236, 37)); [m.bolt(pt(F, x, 12.7, z0 + KH + 44 + z), F[:3, 1], 1.1) for x in (-143, 143) for z in (-13, 13)]
    for x in (-205, 205): b = pt(F, x, 3, z0 + KH + 34); o = F[:3, 1]; m.lathe("Demir", [(0, 0), (6, 0), (6, 1.4), (2, 2.4), (0, 2.4)], face(b, o), 24, .3); m.tube("Demir", [b, b + o * 16 + (0, 0, 6), b + o * 34 + (0, 0, 12), b + o * 46 + (0, 0, 4), b + o * 47 + (0, 0, -8)], 1.2, n=10); q = b + o * 47 + (0, 0, -20); m.lathe("Demir", [(1, 13), (3.4, 13), (4, 8), (17, 0), (17, -.8), (3, 7), (1, 12)], T(*q), 36, .2, closed=True); m.lathe("Isik", [(0, 7), (2.4, 6), (4, 1), (2.8, -3), (0, -4)], T(*q), 18, .8)
    S, O, A = C["sag"][0], C["sol"][0], C["arka"][0]; kapi(m, S, 290, z0 - 4, 92, 208); [pencere(m, M, x, z0 + 130, 130, 100, (4, 3)) for M, x in ((S, -220), (S, 40), (O, -200), (O, 60), (O, 290))]; [pencere(m, A, x, z0 + 120, 110, 100, (3, 3)) for x in (-130, 130)]
    fener(m, pt(S, 220, 4, z0 + 196), S[:3, 1]); kulce(m, pt(S, 150, 4, z0 + 176), S[:3, 1], 15)
    for i, x in enumerate((-40, -78)):                                                                                   # duvara asili lastik usturmacalar
        c = pt(O, x - 30, 15, 62); M = face(c, O[:3, 1], (0, 0, 1)) @ R("z", 20 * i); m.lathe("Lastik", [(17, -9), (30, -9.5), (33, -6), (33, 6), (30, 9.5), (17, 9), (19, 4), (19, -4)], M, 72, 2.2, closed=True, fn=lambda t, z: 1 + (np.abs(z) < 9) * .012 * np.sign(np.sin(t * 36 + z * .7))); m.halat([pt(O, x - 30, 3, 190), pt(O, x - 29, 9, 150), pt(O, x - 30, 15, 97)], 1.2, adim=2)
    return m


M_up = lambda F: F[:3, 2]


def oluk(m, e, L):
    """Yagmur olugu ve inis borusu."""
    a = np.arctan(e["egim"]); X = e["hx"] + e["sac"] + 2; t = np.linspace(np.pi, TAU, 12); r = 7; o = np.concatenate([np.stack([r * np.cos(t), r * np.sin(t)], 1), np.stack([(r - .5) * np.cos(t[::-1]), (r - .5) * np.sin(t[::-1])], 1)]); zt = e["zd"] + e["hy"] * e["egim"]
    for s in (-1, 1):
        y, z = s * (L * np.cos(a) + 6), zt - L * np.sin(a) + 6; m.loft("Galvaniz", [np.column_stack([np.full(len(o), x), o[:, 0] + y, o[:, 1] + z + .8 * np.sin(x * .011 + s)]) for x in np.linspace(-X, X, 12)], caps=(False, False)); x = -e["hx"] + 14
        m.tube("Galvaniz", [(x, y, z - 5), (x, y, z - 16), (x, s * (e["hy"] + 11), z - 44), (x, s * (e["hy"] + 11), z - 60), (x, s * (e["hy"] + 11), 40), (x, s * (e["hy"] + 11), 26), (x - 4, s * (e["hy"] + 24), 16)], 4.2, n=16, it=2, step=14); [m.kutu("Demir", (x - 5, x + 5), (min(s * (e["hy"] + 4), s * (e["hy"] + 12)), max(s * (e["hy"] + 4), s * (e["hy"] + 12))), (q, q + 2.4), .3) for q in (90, 210)]


def cati_metal_atolye(): m, Y, L, zt = cati_metal("SM_Atolye_Cati_Metal", ATO, 19.0, 2.6, 96, False); oluk(m, ATO, L); return m


def cati_ahsap_atolye():
    """Boydan boya tahta + derz citasi."""
    e = ATO; m = Cevre("SM_Atolye_Cati_Ahsap"); Y, L, zt = cati_iskeleti(m, e); X = e["hx"] + e["sac"] + 4; n = 46; w = 2 * X / n
    for M in Y:
        for i in range(n):
            x = -X + w * (i + .5); k = L * rng.uniform(.38, .62) if i % 3 else None
            for a, b, h in ([(-1, L + 7 + rng.uniform(-3, 2), 13.4)] if k is None else [(k - 9, L + 7 + rng.uniform(-3, 2), 13.0), (-1, k, 15.4)]): m.tahta(pt(M, x, a, h + rng.uniform(-.2, .3)), pt(M, x, b, h + rng.uniform(-.2, .3)), w - .5, 2.4, yan=M[:3, 0], egri=.7, adim=50, wet=.1)
            if i: m.tahta(pt(M, x - w / 2, 0, 17.4), pt(M, x - w / 2, L + 5 + rng.uniform(-3, 2), 15.8), 5.6, 2.2, yan=M[:3, 0], egri=.6, adim=60, wet=.1)
        for i in range(5): a, b = -X + i * X * .4, -X + (i + 1) * X * .4; m.tahta(pt(M, a + .3, 9, 20.0), pt(M, b - .3, 9, 20.0), 21, 2.6, yan=M[:3, 1], egri=.4, adim=50)
    oluk(m, e, L); return m


if __name__ == "__main__":
    U = dict(SM_BalikciEvi=balikci, SM_BalikciEvi_Cati_Metal=cati_metal_ev, SM_BalikciEvi_Cati_Ahsap=cati_ahsap_ev, SM_Atolye=atolye, SM_Atolye_Cati_Metal=cati_metal_atolye, SM_Atolye_Cati_Ahsap=cati_ahsap_atolye); U = {k: (lambda f=f, i=i: (tohum(300 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_BalikciEvi=[(-38, 16), (50, 16), (0, 6, 2.0, (230, -40, 170)), (230, 16)], SM_Atolye=[(-35, 16), (48, 16), (0, 8, 1.7, (400, 0, 330)), (215, 16)]))
