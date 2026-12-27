"""Level 01'in eksik modelleri: samandira, bariyer kolu, varil, gemi enkazi, vinc, capa, jenerator, kasa, halat yigini, can simidi, bayrak.

Kullanim: python build_seviye01.py <fbx_klasoru> [onizleme_klasoru] [model,model]
Hareketli parcalar ayri modeldir: SM_Vinc_Tambur kendi X ekseninde doner, SM_Jenerator_Cekirdek parlar, SM_Bariyer_Kol samandiranin Z ekseninde doner.
Yuzen modellerin orijini su yuzeyidir (z = 0), yerde duranlarinki tabanin ortasi, capaninki asildigi halkadir.
"""
from cevrekit import *
from build_ev import simit

RENK.update(Petrol=(.03, .17, .19), Enerji=(.05, .85, .95), Turuncu=(.5, .115, .018), Pasli=(.22, .09, .055))
TAMBUR = (0.0, 0.0, 128.0)                                                 # vinc orijininden tambur miline


def boru(m, mat, a, b, r, n=16, wet=0.0): m.tube(mat, [a, (np.add(a, b) / 2), b], r, n=n, it=0, step=40, wet=wet)


def kaynakli_halka(m, mat, r, h, z, kal=2.0, M=None, n=48): m.lathe(mat, [(r - .5, z), (r + kal, z), (r + kal, z + h), (r - .5, z + h)], M, n, .5, closed=True, step=20)


def samandira():
    m = Cevre("SM_Samandira"); n = 64
    m.lathe("Demir", [(0, -118), (30, -118), (84, -58), (84, -52), (0, -52)], None, n, 4, step=14)
    m.lathe("Samandira", [(0, -54), (90, -54), (100, -40), (100, 26), (88, 40), (0, 40)], None, n, 7, step=12)
    m.lathe("Beyaz", [(98, -6), (101.2, -6), (101.2, 16), (98, 16)], None, n, .8, closed=True, step=20)
    m.lathe("Lastik", [(97, 22), (104, 20), (107, 27), (104, 34), (95, 35)], None, n, 2, closed=True, step=20)
    for i in range(8): a = i * TAU / 8; m.bolt((80 * np.cos(a), 80 * np.sin(a), 40), (0, 0, 1), 3, rot=i * 13)
    for i in range(4):                                                     # kaldirma kulaklari
        a = i * TAU / 4 + TAU / 16; d = np.array([np.cos(a), np.sin(a), 0]); t = np.array([-d[1], d[0], 0]); c = d * 62 + (0, 0, 39); m.tube("Demir", [c - t * 9, c - t * 9 + (0, 0, 14), c + t * 9 + (0, 0, 14), c + t * 9], 2.2, n=12)
    for mat, z0, z1, r0, r1 in (("Samandira", 38, 128, 46, 38), ("Beyaz", 128, 172, 38, 34), ("Samandira", 172, 214, 34, 30)): m.lathe(mat, [(0, z0), (r0, z0), (r1, z1), (0, z1)], None, 48, .6, step=14)
    for z, r in ((40, 47), (72, 43.5), (112, 40), (126, 38.6), (170, 34.6)): kaynakli_halka(m, "Demir", r, 4.5, z, 2.4)
    m.lathe("Demir", [(0, 212), (43, 212), (43, 217), (0, 217)], None, 48, 1)                                             # lamba tablasi
    m.lathe("Demir", [(0, 216), (17, 216), (14, 228), (0, 228)], None, 32, 1); m.lathe("Isik", [(0, 226), (14, 227), (16, 240), (14, 258), (7, 266), (0, 268)], None, 32, 2)
    for i in range(6): a = i * TAU / 6; q = lambda r, z: (r * np.cos(a), r * np.sin(a), z); m.tube("Samandira", [q(37, 216), q(38, 250), q(34, 276), q(12, 290)], 1.9, n=10)
    m.tube("Samandira", [(37.6 * np.cos(t), 37.6 * np.sin(t), 246) for t in np.arange(36) / 36 * TAU], 1.6, n=10, it=0, closed=True, step=4)
    m.lathe("Samandira", [(0, 286), (15, 286), (13, 293), (4, 298), (0, 299)], None, 32, 1.5)
    for z in range(54, 206, 26):                                           # merdiven
        r = 46 - (z - 38) * .092; m.tube("Demir", [(-r + 2, -13, z), (-r - 11, -13, z), (-r - 11, 13, z), (-r + 2, 13, z)], 1.5, n=10)
    zincir(m, [(0, 0, -116 - 11.0 * i) for i in range(7)], 8.5); return m


def zincir(m, P, b, mat="Demir"):
    """Merkezleri P'de olan bakla dizisi; b = baklanin yari boyu."""
    P = np.asarray(P, float); D = np.gradient(P, axis=0)
    for i, (p, d) in enumerate(zip(P, D)):
        M = face(p, d) @ R("z", 90 * (i % 2)); t = np.arange(20) / 20 * TAU; k = np.stack([b * .52 * np.sign(np.cos(t)) * np.abs(np.cos(t)) ** .7, 0 * t, b * np.sign(np.sin(t)) * np.abs(np.sin(t)) ** .8], 1)
        m.tube(mat, apply(M, k), b * .2, n=8, it=0, closed=True, step=b * .3)


def bariyer():
    """Kol +X yonunde 18,5 m; samandiranin orijininde doner."""
    m = Cevre("SM_Bariyer_Kol"); L = 1850.0
    m.frame("Demir", circle(52, 48), circle(43.5, 48), 80, 108, 1.2); [m.bolt((52 * np.cos(a), 52 * np.sin(a), 94), (np.cos(a), np.sin(a), 0), 3) for a in np.arange(2, 7) * TAU / 8]
    for s in (-1, 1): m.kutu("Demir", (40, 104), (s * 24 - 3, s * 24 + 3), (76, 112), 1)
    x = np.linspace(66, L - 40, 13)
    for i, (a, b) in enumerate(zip(x, x[1:])):                             # cizgili ana boru
        mat = ("Samandira", "Beyaz")[i % 2]; m.lathe(mat, [(0, 0), (17, 0), (17, b - a), (0, b - a)], T(a, 0, 94) @ R("y", 90), 36, .4, step=24)
        kaynakli_halka(m, "Demir", 17, 6, -3, 2.2, T(a, 0, 94) @ R("y", 90), 36)
    ust = lambda q: 134 - 18 * (q / L)
    boru(m, "Demir", (72, 0, ust(72)), (L - 60, 0, ust(L - 60)), 5.5)
    for i, a in enumerate(np.linspace(80, L - 70, 17)[:-1]): b = a + (L - 150) / 16; boru(m, "Demir", (a, 0, 108), ((a + b) / 2, 0, ust(a)), 3, 10); boru(m, "Demir", ((a + b) / 2, 0, ust(a)), (b, 0, 108), 3, 10)
    for c in (690, 1290, L - 60):                                          # kolu tasiyan yuzdurucular
        for s in (-1, 1):
            M = T(c - 62, s * 48, 14) @ R("y", 90); m.lathe("Samandira", [(0, 0), (22, 0), (30, 10), (30, 114), (22, 124), (0, 124)], M, 36, 4, step=14); [kaynakli_halka(m, "Demir", 30, 6, z, 1.6, M, 36) for z in (28, 90)]
            for q in (-31, 31): boru(m, "Demir", (c + q, s * 48, 42), (c + q, s * 10, 90), 4, 12)
    m.lathe("Lastik", [(0, 0), (22, 0), (26, 6), (26, 30), (18, 40), (0, 42)], T(L - 42, 0, 94) @ R("y", 90), 36, 4, step=10)
    m.lathe("Demir", [(0, 0), (7, 0), (7, 10), (0, 10)], T(L - 62, 0, 116), 24, 1); m.lathe("Isik", [(0, 9), (6.5, 9), (7.5, 18), (5, 25), (0, 27)], T(L - 62, 0, 116), 24, 1.2)
    return m


def varil():
    m = Cevre("SM_Varil"); g, g2 = gurultu(30), gurultu(12); r, h = 29.0, 88.0
    p = [(0, 2.2), (r - 2, 2.2), (r - 1.6, 0), (r + .9, 0), (r + .9, 2.4), (r, 3.2)]
    for z in (30, 58): p += [(r, z - 3), (r + 1.7, z - .8), (r + 1.7, z + .8), (r, z + 3)]
    p += [(r, h - 3.2), (r + .9, h - 2.4), (r + .9, h), (r - 1.6, h), (r - 2, h - 2.2), (0, h - 2.2)]
    m.lathe("Turuncu", p, None, 72, .5, step=2.2)
    band = [(r - .3, 33.4), (r + .28, 33.4), (r + .28, 54.6), (r - .3, 54.6)]; m.lathe("Beyaz", band, None, 72, .1, closed=True, step=2.2)
    for x, y, k in ((15, 4, 3.4), (-17, -6, 2.2)): m.lathe("Galvaniz", [(0, h - 2.4), (k + 1, h - 2.4), (k + 1, h - 1.2), (k, h - .8), (k, h + .5), (0, h + .5)], T(x, y, 0), 24, .2); m.kutu("Galvaniz", (x - k * .8, x + k * .8), (y - .5, y + .5), (h + .3, h + 1.2), .2)

    def ez(P):                                                             # iki gocuk ve hafif carpiklik
        Q = P.copy()
        for c, w, d in (((25, 14, 44), (22, 22, 17), 7.0), ((-20, -21, 70), (20, 20, 14), 4.5), ((4, -29, 16), (17, 17, 11), 3.0)):
            c = np.array(c, float); n = np.array([c[0], c[1], 0]) / np.hypot(c[0], c[1]); k = np.clip(1 - (((P - c) / w) ** 2).sum(1), 0, 1) ** 1.5; Q -= (k * d * (1 + .25 * g2(P[:, 0] + P[:, 1], P[:, 2])))[:, None] * n
        rr = 1 + .010 * g(P[:, 0] + 60, P[:, 1] + P[:, 2] * .7); Q[:, 0] *= rr; Q[:, 1] *= rr; return Q
    return m.buk(ez)


def enkaz():
    """Kopmus bas taraf: 26 m, sancaga yatik, burnu havada. Su hatti z = 0."""
    m = Cevre("SM_Gemi_Enkazi"); L, B, H = 2600.0, 400.0, 760.0; g, g2, g3 = gurultu(170), gurultu(60), gurultu(260)
    # x: 0 kopuk uc, L burun. v: 0 omurga, 1 kupeste
    def yan(x, v):
        u = np.clip(x / L, 0, 1); en = B * (1 - np.clip((u - .42) / .58, 0, 1) ** 2.3); dolgun = .30 + .95 * np.clip((u - .3) / .7, 0, 1); y = en * np.sin(np.clip(v, 0, 1) * np.pi / 2) ** dolgun
        z = H * (v ** 1.55) * (1 + .22 * u ** 2.4) + 90 * np.clip((u - .8) / .2, 0, 1) ** 2 * (1 - v); return y, z
    burun = lambda x, v: x + 210 * (np.clip(x / L, 0, 1) ** 4) * (v - .45)
    def nok(x, v, s, ic=0.0): y, z = yan(x, v); return np.stack([burun(x, v), s * np.maximum(y - ic, .6), z + ic * .25], -1)
    X = np.linspace(0, L, 116); V = np.array([0, .16, .30, .43, .55, .66, .77, .88, 1.0])
    kopuk = lambda z, s: 150 + 120 * g(z * 1.1, s * 300) + 75 * g2(z, s * 120) + (z / H) * 190 * (1 if s > 0 else -.3)
    delikler = [(620, 1, 470, 190, 120), (1290, 1, 250, 130, 95), (980, -1, 520, 220, 110), (1750, -1, 330, 120, 85), (420, -1, 210, 170, 120)]

    def yirt(c, s):
        z = c[:, 2]; e = c[:, 0] < kopuk(z, s)
        for x, q, zz, a, b in delikler:
            if q == s: e |= ((c[:, 0] - x) / a) ** 2 + ((z - zz) / b) ** 2 < 1 + .5 * g2(c[:, 0], z) + .2 * g(c[:, 0], z)
        return e
    for s in (-1, 1):
        for j, (a, b) in enumerate(zip(V, V[1:])):                         # her sac sirasi ayri levha, alttakinin ustune biner
            v = np.linspace(a, b + .008, 9); dis = [nok(X, np.full_like(X, k), s, -1.6 * (j % 2)) for k in v]; ic = [nok(X, np.full_like(X, k), s, 4.0 - 1.6 * (j % 2)) for k in v[::-1]]; hal = np.stack(dis + ic, 1)
            m.loft("Kirmizi" if j < 3 else ("Beyaz" if j == 3 else "Pasli" if j < 7 else "Petrol"), hal, None, caps=(False, False)); q = m.parts[-1]; F = q["F"][~yirt(q["P"][q["F"]].mean(1), s)]
            icte = ((F % (hal.shape[1] + 1)) >= len(v)).any(1); m.parts.append(dict(q, mat="Pasli", F=F[icte])); q["F"] = F[~icte]                      # ic yuz boyasiz
        for x in np.arange(230, L * .93, 215):                             # dis kaynak bantlari ve ic postalar
            v = np.linspace(.04, .985, 34)
            for ic, w, k, mat in ((-3.2, 9, 1.6, "Pasli"), (17, 9, 26, "Demir")):
                P = nok(np.full_like(v, x), v, s, ic); kop = yirt(P, s); i = 0
                while i < len(v):
                    if kop[i]: i += 1; continue
                    e = i
                    while e < len(v) and not kop[e]: e += 1
                    if e - i > 3: m.sweep(mat, P[i:e], fillet([(-w / 2, -k / 2), (w / 2, -k / 2), (w / 2, k / 2), (-w / 2, k / 2)], .5, 1, step=30, support=2), up=(0, s, .01), caps=(True, True))
                    i = e
        # kupeste kapagi ve lomboz
        x = np.linspace(430, L * .985, 90); P = nok(x, np.ones_like(x), s, 2); P = P[~yirt(P - (0, 0, 8), s)]; m.tube("Demir", P, 7, n=12, it=0, step=22)
        for x in (1500, 1690, 1880, 2070): y, z = yan(x, .80); d = nok(np.array([x + 6., x - 6.]), np.array([.8, .8]), s); t = d[0] - d[1]; n = np.cross(t, (0, 0, 1)) * (1 if s < 0 else -1); n[2] = -.12 * np.linalg.norm(n); n = n * np.sign(n[1] * s); F = face(nok(np.array([float(x)]), np.array([.8]), s)[0], n); m.frame("Demir", circle(23, 36), circle(16, 36), -2, 6, 1, F); m.lathe("Siyah", [(0, 1), (17, 1), (17, 3), (0, 3)], F, 32, .3)
    boru_ = nok(np.linspace(260, L, 60), np.zeros(60), 1); boru_[:, 1] = 0; m.tube("Demir", boru_ - (0, 0, 4), 11, n=12, it=0, step=30)                   # omurga
    vv = np.linspace(0, 1, 26); m.tube("Pasli", np.stack([burun(np.full(26, L), vv), 0 * vv, yan(np.full(26, L), vv)[1]], 1), 12, n=14, it=0, step=22)
    # guverte: enine kirisler, ustunde tek tek tahta (kimi eksik)
    zg = lambda x: yan(x, .90)[1]
    for x in np.arange(445, L * .9, 107.5): y = float(yan(x, .90)[0]) - 10; z = float(zg(x)); m.kutu("Demir", (x - 5, x + 5), (-y, y), (z - 24, z - 7), 1)
    for y in np.arange(-370, 371, 21.0):
        x = 330 + 160 * g2(y * 2, 40) + rng.uniform(-30, 60)
        while x < L * .93:
            u = x + rng.uniform(150, 330)
            uy = min(u, L * .95)
            while uy > x and float(yan(uy, .90)[0]) - 14 < abs(y) + 10: uy -= 12
            if uy - x > 40 and rng.uniform() > .16 + .35 * (x < 760): m.tahta((x, y, float(zg(x)) - 3), (uy - 1.5, y, float(zg(uy)) - 3), 19.5, 5, yan=(0, 1, 0), adim=60)
            if uy < u: break
            x = u
    # ust yapi: yarisi yikilmis kaptan kosku
    z0 = float(zg(1050)); k0, k1, ky = 820.0, 1240.0, 215.0
    for a, b, w0, w1 in (((k1, -ky), (k1, ky), 0, 1), ((k0 + 120, ky), (k1, ky), 0, 0), ((k0, -ky), (k1, -ky), 0, 0)):
        a, b = np.array(a), np.array(b); LL = np.linalg.norm(b - a); d = (b - a) / LL; M = np.eye(4); M[:2, 0] = d; M[:2, 1] = (-d[1], d[0]); M[:3, 3] = (*a, z0)
        m.kutu("Beyaz", (0, LL), (-2.5, 2.5), (0, 108), 1, M); m.kutu("Beyaz", (0, LL), (-2.5, 2.5), (196, 236), 1, M); n = max(3, int(LL // 95))
        for i in range(n + 1): c = np.clip(i * LL / n, 9, LL - 9); m.kutu("Beyaz", (c - 9, c + 9), (-3.2, 3.2), (104, 200), 1, M)
        for z in (4, 106, 196): m.kutu("Demir", (-2, LL + 2), (-4.5, 4.5), (z - 3, z + 3), .8, M)
        [m.bolt(apply(M, np.array([(x, s * 2.6, 60)]))[0], M[:3, 1] * s, 2.2) for x in np.arange(30, LL - 10, 60) for s in (-1, 1)]
    M = T((k0 + k1) / 2 + 20, 18, z0 + 244) @ R("x", -7) @ R("y", -5); m.kutu("Pasli", (-235, 245), (-245, 245), (-5, 5), 1.5, M); [m.kutu("Demir", (-235, 245), (y - 4, y + 4), (-16, -4), .8, M) for y in (-160, 0, 160)]
    # egik direk, vinc kolu, gergi halatlari, irgat, babalar
    a, b = np.array([1560., 0, float(zg(1560)) - 20]), np.array([1410., 85, float(zg(1560)) + 640]); m.lathe("Turuncu", [(0, 0), (17, 0), (11, 660), (0, 660)], eksen(a, b)[0], 32, 1, step=40); y1 = a + (b - a) * .74
    boru(m, "Turuncu", y1 - (0, 130, 25), y1 + (0, 130, 25), 6.5); m.lathe("Demir", [(0, 0), (30, 0), (30, 22), (19, 24), (0, 24)], T(1560, 0, float(zg(1560)) - 4), 32, 2)
    for x, y, k in ((2230, 150, .93), (2230, -150, .93), (1260, 330, .8)): c = np.array([x, y, float(zg(x)) + 4]); q = a + (b - a) * k; t = np.linspace(0, 1, 22)[:, None]; m.tube("Demir", q + (c - q) * t - np.array([0, 0, 1.]) * 34 * (1 - (2 * t - 1) ** 2), 2.0, n=8, it=0, step=30)
    z = float(zg(2050)); m.kutu("Demir", (1990, 2110), (-70, 70), (z - 4, z + 10), 1.5); m.lathe("Petrol", [(0, -92), (24, -92), (30, -86), (20, -74), (20, -30), (34, -26), (34, 26), (20, 30), (20, 74), (30, 86), (24, 92), (0, 92)], T(2050, 0, z + 48) @ R("x", 90), 36, 2, step=12); [m.kutu("Petrol", (2020, 2080), (s * 52 - 6, s * 52 + 6), (z + 4, z + 66), 2) for s in (-1, 1)]
    for x, y in ((1840, 235), (1840, -235), (700, 330), (700, -330)):
        z = float(zg(x)); m.kutu("Demir", (x - 42, x + 42), (y - 15, y + 15), (z - 3, z + 3), .8); [m.lathe("Demir", [(0, 0), (9, 0), (9, 30), (13, 33), (13, 38), (0, 40)], T(x + q, y, z), 24, 1.5, step=10) for q in (-24, 24)]
    for s in (-1, 1):                                                      # capa loca borusu, korkuluk kalintilari
        p = nok(np.array([2330.]), np.array([.82]), s)[0]; m.lathe("Demir", [(12, -14), (26, -14), (30, -4), (30, 8), (22, 14), (14, 10)], face(p, (.35, s, -.1)), 32, 3, closed=True, step=9)
        x = np.arange(1330, L * .95, 118); P = nok(x, np.ones_like(x), s, 3)
        for i, p in enumerate(P.copy()):
            eg = rng.uniform(-9, 9, 2); u = p + (eg[0], eg[1] - s * 4, 88); P[i] = u; boru(m, "Beyaz", p, u, 2.6, 10)
        m.tube("Beyaz", P, 2.4, n=10, it=0, step=30); m.tube("Beyaz", P - (0, 0, 40), 2.0, n=8, it=0, step=30)
    [p.__setitem__("P", p["P"] - (L * .46, 0, 0)) for p in m.parts]
    M = T(0, 0, -205) @ R("x", 17) @ R("y", -11); m.buk(lambda P: apply(M, P))
    for p in m.parts: p["wet"] = np.zeros(len(p["P"]))
    return m


def vinc():
    """Ayaklik 480 x 380. Tambur ayri model, mili X yonunde ve z = 128'de; halat -Y yonune cikar."""
    m = Cevre("SM_Vinc"); tz = TAMBUR[2]
    for y in (-150, 150): m.kutu("Petrol", (-240, 240), (y - 14, y + 14), (6, 32), 2); m.kutu("Petrol", (-240, 240), (y - 26, y + 26), (0, 6), 1); m.kutu("Petrol", (-240, 240), (y - 26, y + 26), (30, 35), 1); [m.bolt((x, y + s * 20, 6), (0, 0, 1), 3) for x in (-215, -70, 70, 215) for s in (-1, 1)]
    for x in (-225, -128, 128, 225): m.kutu("Petrol", (x - 11, x + 11), (-150, 150), (8, 30), 1.5)
    for y in np.arange(-126, 127, 21.0): m.tahta((-238, y, 33), (238, y, 33), 19.5, 5, yan=(0, 1, 0), adim=40)
    for s in (-1, 1):                                                      # yan duvarlar: ucgen kesitli sac, takviye, yatak
        x = s * 128; o = fillet([(-128, 0), (128, 0), (46, 112), (28, 136), (-28, 136), (-46, 112)], (4, 4, 10, 16, 16, 10), 4, step=16); M = np.array([[0, 0, 1, x - 5], [1, 0, 0, 0], [0, 1, 0, 34], [0, 0, 0, 1.0]])
        m.extrude("Petrol", o, 0, 10, 1.4, M)
        for q in (-1, 1): a, b = np.array([x + s * 5, q * 112, 40]), np.array([x + s * 5, q * 34, 146]); m.tahta(a, b, 9, 16, yan=(0, 1, .7 * q), mat="Petrol", r=1, egri=0, adim=60)
        Y = T(x - 5 if s < 0 else x + 5, 0, tz) @ R("y", 90 * s); m.lathe("Turuncu", [(0, 0), (38, 0), (38, 9), (27, 12), (27, 26), (18, 30), (0, 30)], Y, 48, 1.5, step=10); [m.bolt(apply(Y, np.array([(32.5 * np.cos(a), 32.5 * np.sin(a), 9)]))[0], (s, 0, 0), 3) for a in np.arange(6) * TAU / 6]
    for y, z in ((-112, 60), (112, 60)): boru(m, "Demir", (-126, y, z), (126, y, z), 6)
    # disli kutusu ve elektrik motoru (+X)
    m.kutu("Turuncu", (160, 212), (-52, 74), (35, tz + 46), 5); [m.kutu("Turuncu", (156, 216), (-58, 80), (z, z + 7), 1.5) for z in (70, 112)]; [m.bolt((213, y, z), (1, 0, 0), 2.6) for y in (-40, 11, 62) for z in (52, 94, 150)]
    M = T(186, 74, 90) @ R("x", -90); m.lathe("Petrol", [(0, 0), (30, 0), (30, 12), (33, 12), (33, 84), (30, 84), (28, 100), (0, 104)], M, 72, 2, fn=lambda t, z: 1 + .035 * np.sign(np.sin(t * 18)) * ((z > 14) & (z < 82)), step=8); m.kutu("Petrol", (172, 200), (90, 142), (120, 138), 2); m.kutu("Petrol", (166, 206), (96, 150), (35, 62), 2)
    # fren kasnagi ve kolu (-X)
    M = T(-164, 0, tz) @ R("y", -90); m.lathe("Demir", [(0, 0), (60, 0), (60, 18), (52, 20), (50, 8), (16, 8), (16, 24), (0, 24)], M, 64, 1.5, step=10); a = np.radians(np.linspace(-150, 150, 40)); m.sweep("Lastik", apply(M, np.stack([62 * np.cos(a), 62 * np.sin(a), np.full(40, 9.)], 1)), rrect(13, 3, .8, 2, 9), up=(-1, 0, 0))
    m.tube("Demir", [(-186, -92, 36), (-186, -98, 120), (-186, -122, 214)], 4, n=14, step=20); m.lathe("Samandira", [(0, 0), (6.5, 0), (7.5, 14), (6, 28), (0, 30)], eksen((-186, -120, 205), (-186, -128, 240))[0], 24, 1.5); m.kutu("Demir", (-198, -174), (-106, -78), (34, 48), 2); boru(m, "Demir", (-186, -95, 84), (-172, -56, 96), 3)
    # kumanda kutusu, lamba diregi, kablolar
    m.kutu("Petrol", (-228, -176), (96, 134), (35, 150), 3); m.kutu("Demir", (-222, -182), (93, 97), (92, 142), 1); [m.lathe(k, [(0, 0), (4, 0), (4, 4), (0, 5.5)], face((x, 93, 128), (0, -1, 0)), 20, .6) for x, k in ((-212, "Isik"), (-201, "Kirmizi"), (-190, "Galvaniz"))]
    boru(m, "Demir", (-202, 124, 150), (-202, 124, 312), 5); m.tube("Demir", [(-202, 124, 310), (-202, 122, 330), (-202, 92, 336), (-202, 70, 330)], 4.4, n=12, step=6); m.lathe("Demir", [(0, 0), (6, 0), (24, -16), (22, -17), (0, -8)], T(-202, 70, 332), 36, .5); m.lathe("Isik", [(0, -8), (10, -9), (11, -18), (6, -25), (0, -27)], T(-202, 70, 332), 28, 2)
    m.tube("Lastik", [(-180, 120, 60), (-120, 150, 46), (40, 152, 42), (150, 160, 50), (186, 150, 78)], 2.6, n=10, step=6); return m


def tambur():
    m = Cevre("SM_Vinc_Tambur"); M = R("y", 90); r = 48.0
    m.lathe("Demir", [(0, -122), (13, -122), (13, 122), (0, 122)], M, 32, 1.5, step=40); m.lathe("Petrol", [(0, -96), (r, -96), (r, 96), (0, 96)], M, 56, 1, step=24)
    for s in (-1, 1):
        m.lathe("Turuncu", [(12, s * 94), (86, s * 94), (90, s * 97), (90, s * 104), (86, s * 107), (12, s * 107)][::s], M, 72, 2, closed=True, step=10)
        for i in range(8): a = i * TAU / 8; d = np.array([0, np.cos(a), np.sin(a)]); m.tahta(d * 20 + (s * 110, 0, 0), d * 82 + (s * 110, 0, 0), 6, 9, yan=(1, 0, 0), mat="Turuncu", r=.8, egri=0, adim=40)
        m.lathe("Demir", [(0, s * 106), (24, s * 106), (24, s * 117), (0, s * 117)], M, 40, 1.5); [m.bolt((s * 117, 18 * np.cos(a), 18 * np.sin(a)), (s, 0, 0), 2.2) for a in np.arange(6) * TAU / 6]
    hr = 4.0
    for k, (x0, x1) in enumerate(((-89, 89), (-85, 60))):                  # iki kat sarili halat
        tur = (x1 - x0) / (hr * 2.03); t = np.linspace(0, tur * TAU, int(tur * 34)); R0 = r + hr * (.95 + 1.8 * k) + gurultu(2.5)(t) * .25; x = x0 + (x1 - x0) * t / t[-1]; m.halat(np.stack([x if k == 0 else -x, R0 * np.cos(t), R0 * np.sin(t)], 1), hr, it=0, tint=1 - .06 * k)
    return m


def capa():
    """Orijin ustteki halka; capa asagi dogru 330 cm."""
    m = Cevre("SM_Capa"); t = np.arange(40) / 40 * TAU; m.tube("Demir", np.stack([24 * np.cos(t), 0 * t, 24 * np.sin(t) - 24], 1), 5, n=16, it=0, closed=True, step=4)
    sek = [lift(rrectn(w, d, 5, 3, 4), z) for z, w, d in ((-30, 24, 20), (-36, 30, 24), (-66, 30, 24), (-80, 25, 20), (-180, 29, 23), (-270, 37, 28), (-304, 44, 32))]; m.loft("Demir", sek)
    m.frame("Demir", circle(16, 32), circle(8, 32), -11, 11, 2, T(0, 0, -40) @ R("x", 90))
    m.kutuk((0, -118, -74), (0, 0, -74), 9.5, 14, kabuk=False, n=28, tepe=2); m.kutuk((0, 118, -74), (0, 0, -74), 9.5, 14, kabuk=False, n=28, tepe=2)   # agac cipo
    for y in (-88, -36, 36, 88): q = 14 - abs(y) * .038; m.lathe("Demir", [(q - 1, -4), (q + 1.6, -4), (q + 1.6, 4), (q - 1, 4)], T(0, y, -74) @ R("x", 90), 32, .5, closed=True)
    m.kutu("Demir", (-20, 20), (-18, 18), (-92, -57), 3)
    for s in (-1, 1):                                                      # kollar ve tirnaklar
        a = np.radians(np.linspace(0, 68, 26)); C = np.stack([s * 150 * np.sin(a), 0 * a, -165 - 145 * np.cos(a)], 1); m.sweep("Demir", C, rrectn(36, 27, 6, 3, 4), up=(0, 1, 0), scale=np.linspace(1.15, .45, 26))
        e, d = C[-1], C[-1] - C[-3]; d /= np.linalg.norm(d); ic = np.cross(d, (0, 1, 0)) * s; ic *= np.sign(-ic[0] * s); F = np.eye(4); F[:3, 0] = (0, 1, 0); F[:3, 1] = d; F[:3, 2] = np.cross((0, 1, 0), d); F[:3, 3] = e - d * 46 + ic * 9
        m.extrude("Demir", fillet([(-15, -34), (15, -34), (44, 6), (0, 84), (-44, 6)], (6, 6, 8, 5, 8), 4, step=9), -4.5, 4.5, 2.2, F)
        m.sweep("Demir", np.stack([C[-1] + d * k for k in np.linspace(-4, 26, 6)]), rrectn(15, 13, 3, 3, 3), up=(0, 1, 0), scale=np.linspace(1, .25, 6))
    return m


def jenerator():
    """Kizak 440 x 320, direk dahil 640 cm yuksek. Parlayan cekirdek ayri model, ayni orijinde."""
    m = Cevre("SM_Jenerator")
    for y in (-140, 140): m.kutu("Petrol", (-220, 220), (y - 13, y + 13), (0, 24), 2)
    for x in (-205, 0, 205): m.kutu("Petrol", (x - 12, x + 12), (-140, 140), (2, 22), 1.5)
    m.kutu("Galvaniz", (-216, 216), (-150, 150), (22, 28), 1)
    c = (10, -20); K = T(c[0], c[1], 0); m.lathe("Turuncu", [(0, 27), (104, 27), (104, 52), (92, 66), (80, 70), (0, 70)], K, 72, 4, step=12); m.lathe("Petrol", [(82, 66), (90, 66), (90, 82), (82, 82)], K, 72, 1.5, closed=True, step=20)
    for z in (300, 316): kaynakli_halka(m, "Petrol", 80, 9, z, 9, K, 72)
    m.lathe("Turuncu", [(0, 306), (82, 306), (96, 318), (96, 352), (78, 368), (34, 372), (30, 392), (0, 394)], K, 72, 4, step=12); [m.bolt((c[0] + 97 * np.cos(a), c[1] + 97 * np.sin(a), 335), (np.cos(a), np.sin(a), 0), 3.4) for a in np.arange(12) * TAU / 12]
    for i in range(6): a = (i + .5) * TAU / 6; p = np.array([c[0] + 86 * np.cos(a), c[1] + 86 * np.sin(a), 0]); boru(m, "Demir", p + (0, 0, 66), p + (0, 0, 312), 4.2, 14)
    for z in (148, 226): m.tube("Demir", [(c[0] + 86 * np.cos(t), c[1] + 86 * np.sin(t), z) for t in np.arange(60) / 60 * TAU], 2.6, n=10, it=0, closed=True, step=8)
    # sol: kumanda kabini, gunes paneli
    m.kutu("Petrol", (-212, -106), (-70, 120), (28, 232), 3); m.kutu("Petrol", (-206, -112), (-74, -69), (44, 218), 1.5); m.kutu("Galvaniz", (-122, -118), (-80, -73), (120, 146), 1); [m.kutu("Siyah", (-196, -136), (-75.5, -73), (z, z + 4), .4) for z in range(60, 108, 9)]
    m.kutu("Siyah", (-194, -126), (-76, -73), (158, 202), .8); [m.lathe(k, [(0, 0), (4, 0), (4, 3), (0, 4.5)], face((x, -74, 146), (0, -1, 0)), 20, .6) for x, k in ((-190, "Isik"), (-178, "Kirmizi"), (-166, "Galvaniz"))]; m.lathe("Galvaniz", [(0, 0), (13, 0), (13, 3), (11, 4), (0, 3)], face((-160, -75.5, 180), (0, -1, 0)), 32, .5)
    P = T(-160, 24, 262) @ R("x", 24); m.kutu("Galvaniz", (-74, 74), (-118, 118), (-3, 3), 1, P)
    for i in range(3):
        for j in range(5): m.kutu("Cam", (-71 + 47.6 * i, -71 + 47.6 * i + 45), (-115 + 46.2 * j, -115 + 46.2 * j + 44), (2.6, 4), .3, P)
    for x in (-205, -115): boru(m, "Demir", (x, 105, 230), (x, 108, 296), 3); boru(m, "Demir", (x, -52, 230), (x, -60, 222), 3)
    # sag: iki turuncu aku kutusu, kablolar
    for y in (-92, 40):
        m.kutu("Turuncu", (132, 210), (y - 48, y + 48), (28, 128), 4); m.kutu("Demir", (128, 214), (y - 51, y + 51), (100, 108), 1.2); m.kutu("Siyah", (209, 212), (y - 32, y + 32), (48, 88), .6); m.kutu("Isik", (211, 213), (y - 26, y + 26), (76, 81), .4)
        for q in (-20, 20): m.lathe("Galvaniz", [(0, 127), (7, 127), (6, 140), (0, 141)], T(170, y + q, 0), 24, 1); m.tube("Lastik", [(170, y + q, 138), (168, y + q, 168), (130, (y + q) * .7 - 6, 172), (112, (y + q) * .55 - 9, 120), (96, (y + q) * .45 - 11, 62)], 3.6, n=12, step=5)
    for z in (60, 96): m.tube("Pirinc", [(-108, 30, z), (-92, 34, z), (-80, 24, z), (-66, 12, z - 12), (-52, 8, 56)], 4.4, n=14, step=5)
    # arka: kafes direk, carki ve lambasi
    q = lambda i, z: np.array([60 + (1, 1, -1, -1)[i] * (34 - z * .032), 112 + (1, -1, -1, 1)[i] * (34 - z * .032), z])
    Z = np.linspace(28, 560, 8)
    for i in range(4):
        boru(m, "Demir", q(i, 24), q(i, 566), 4.2, 12); j = (i + 1) % 4
        for k, (a, b) in enumerate(zip(Z, Z[1:])): boru(m, "Demir", q(i, b), q(j, b), 2.4, 8); boru(m, "Demir", *((q(i, a), q(j, b)) if k % 2 else (q(j, a), q(i, b))), 2.2, 8)
    m.kutu("Petrol", (32, 88), (84, 140), (562, 570), 1.5); m.lathe("Demir", [(0, 568), (13, 568), (11, 582), (0, 582)], T(60, 112, 0), 32, 1); m.lathe("Isik", [(0, 581), (12, 581), (14, 596), (11, 614), (0, 622)], T(60, 112, 0), 32, 2); m.lathe("Turuncu", [(0, 618), (18, 618), (15, 628), (4, 640), (0, 641)], T(60, 112, 0), 32, 1.5); [boru(m, "Demir", (60 + 15.5 * np.cos(a), 112 + 15.5 * np.sin(a), 576), (60 + 15.5 * np.cos(a), 112 + 15.5 * np.sin(a), 620), 1.4, 8) for a in np.arange(5) * TAU / 5]
    W = T(60, 66, 470) @ R("x", 90); t = np.arange(72) / 72 * TAU; m.tube("Turuncu", apply(W, np.stack([66 * np.cos(t), 66 * np.sin(t), 0 * t], 1)), 5, n=14, it=0, closed=True, step=6); m.lathe("Turuncu", [(0, -10), (13, -10), (13, 12), (0, 14)], W, 32, 1.5); boru(m, "Demir", (60, 60, 470), (60, 100, 470), 5)
    for a in np.arange(8) * TAU / 8: boru(m, "Turuncu", *apply(W, np.array([(11 * np.cos(a), 11 * np.sin(a), 0), (64 * np.cos(a), 64 * np.sin(a), 0)])), 2.8, 10)
    m.tube("Lastik", [(c[0], c[1], 390), (c[0], c[1] + 8, 418), (38, 60, 424), (48, 84, 400)], 6, n=14, step=5); return m


def cekirdek():
    m = Cevre("SM_Jenerator_Cekirdek"); K = T(10, -20, 0); m.lathe("Enerji", [(0, 68), (76, 68), (76, 312), (0, 312)], K, 72, 2, step=30)
    y = [(16, 62), (-34, -8), (-5, -8), (-18, -62), (34, 14), (5, 14)]; o = fillet(np.array(y, float), .8, 2, step=8)
    for a in (-90, 30, 150): d = np.array([np.cos(np.radians(a)), np.sin(np.radians(a)), 0]); m.extrude("Isik", o, 0, 6, .8, face(np.array([10, -20, 190.]) + d * 73, d, (-d[1], d[0], 0)))   # simsek isareti
    return m


def kasa():
    m = Cevre("SM_Ahsap_Kasa"); hx, hy, H = 60.0, 45.0, 84.0
    m.kutu("Siyah", (-hx + 5, hx - 5), (-hy + 5, hy - 5), (8, H - 5), .5)
    for y in (-30, 0, 30): m.tahta((-hx, y, 3.5), (hx, y, 3.5), 11, 7, mat="Kiris", yan=(0, 1, 0))
    for s in (-1, 1):
        for i in range(5):
            z = 7 + 15.3 * (i + .5); m.tahta((-hx + 1, s * (hy - 3), z), (hx - 1, s * (hy - 3), z), 14.6, 3.2, yan=(0, 0, 1)); m.tahta((s * (hx - 3), -hy + 5, z), (s * (hx - 3), hy - 5, z), 14.6, 3.2, yan=(0, 0, 1))
        for x in (-hx + 7, hx - 7): m.tahta((x, s * (hy + .2), 6), (x, s * (hy + .2), H - 1), 12, 3.4, mat="Kiris", yan=(1, 0, 0)); [m.civi((x + q, s * (hy + 2.0), z), (0, s, 0), .8) for q in (-3, 3) for z in (14, 30, 45, 60, 76)]
        m.tahta((-hx + 13, s * (hy + .2), 14), (hx - 13, s * (hy + .2), 74), 11, 3.2, mat="Kiris", yan=(0, 0, 1))
        for y in (-hy + 8, hy - 8): m.tahta((s * (hx + .2), y, 6), (s * (hx + .2), y, H - 1), 11, 3.4, mat="Kiris", yan=(0, 1, 0)); [m.civi((s * (hx + 2.0), y + q, z), (s, 0, 0), .8) for q in (-3, 3) for z in (14, 45, 76)]
        m.halat([(s * (hx + 1), -19, 58), (s * (hx + 5), -19, 57), (s * (hx + 8), -10, 46), (s * (hx + 8), 10, 46), (s * (hx + 5), 19, 57), (s * (hx + 1), 19, 58)], 1.6); [m.halat([(s * (hx - 1), y, 58), (s * (hx + 3.4), y, 58)], 2.6, it=0) for y in (-19, 19)]
    for i in range(6): y = -hy + 1 + 14.7 * (i + .5); m.tahta((-hx - 2, y, H), (hx + 2, y, H), 14.0, 3.6, yan=(0, 1, 0)); [m.civi((x, y + q, H + 1.8), (0, 0, 1), .75) for x in (-hx + 6, hx - 6) for q in (-4, 4)]
    for x in (-hx, hx):
        for y in (-hy, hy):
            sx, sy = np.sign(x), np.sign(y); m.kutu("Demir", tuple(sorted((x + sx * 2.4, x - sx * 13))), tuple(sorted((y + sy * 2.4, y + sy * 1.6))), (H - 15, H + 2.2), .2); m.kutu("Demir", tuple(sorted((x + sx * 2.4, x + sx * 1.6))), tuple(sorted((y + sy * 2.4, y - sy * 13))), (H - 15, H + 2.2), .2); m.kutu("Demir", tuple(sorted((x + sx * 2.4, x - sx * 13))), tuple(sorted((y + sy * 2.4, y - sy * 13))), (H + 1.8, H + 2.6), .2)
    return m


def halat_yigini():
    m = Cevre("SM_Halat_Yigini"); hr = 3.0; L = []; f = 0.0
    for k in range(6):                                                     # kat kat kangal; her kat disaridan iceri ya da iceriden disari
        n = 4 if k < 4 else 3; t = np.linspace(0, n * TAU, n * 44, endpoint=False); q = t / t[-1]; r = 30 + (n - 1) * hr * 2.05 * (q if k % 2 else 1 - q) + gurultu(1.8)(t) * .9; a = t + f; L.append(np.stack([r * np.cos(a) + rng.uniform(-1.5, 1.5), r * np.sin(a) + rng.uniform(-1.5, 1.5), hr + k * hr * 1.85 + gurultu(2.2)(t + 9) * .4], 1)); f += n * TAU
    m.halat(np.concatenate(L), hr, it=1, adim=4.0); z = 6 * hr * 1.85 + hr
    m.halat([(33, 0, z - 6), (28, 18, z), (6, 30, z + 1), (-24, 24, z), (-46, 14, z - 8), (-57, 8, 14), (-64, 4, hr), (-82, -8, hr), (-94, -30, hr), (-80, -48, hr), (-62, -46, hr), (-60, -62, hr), (-78, -76, hr)], hr, adim=4.0); m.sarim((-78, -76), .1, 1.4, 2, 1.0)
    return m


def can_simidi():
    m = Cevre("SM_Can_Simidi"); simit(m, (0, 0, 0), (0, 1, 0), 30.0); return m


def bayrak():
    m = Cevre("SM_Bayrak"); H = 620.0; m.kutuk((0, 0, 0), (3, 1, H), 8.5, 5.0, kabuk=False, n=28, tepe=2, adim=20); m.lathe("Pirinc", [(0, 0), (5, 0), (5, 3), (3, 5), (8, 11), (8, 14), (0, 21)], T(3, 1, H - 1), 28, 2)
    m.kutu("Demir", (-24, 24), (-24, 24), (0, 4), 1); [m.bolt((x, y, 4), (0, 0, 1), 2.4) for x in (-17, 17) for y in (-17, 17)]; m.lathe("Demir", [(8, 3), (14, 3), (11, 26), (8.6, 26)], None, 32, .8, closed=True, step=8)
    x = np.linspace(0, 1, 52); z = np.linspace(0, 1, 26); g = gurultu(.30); X, Z = np.meshgrid(x, z, indexing="ij")
    P = np.stack([9 + 250 * X, 26 * np.sin(X * 8.5 + Z * 1.3) * X ** .7 + 9 * g(X * 1.4, Z) * X, H - 24 - 170 * (1 - Z) * (1 - .30 * X) - 34 * X ** 1.7 + 8 * np.sin(X * 6)], -1)      # uca dogru daralir, ruzgarda dalgalanir
    ucu = 14 * np.abs(gurultu(.09)(z)) ; P[-1, :, 0] -= ucu; P[-2, :, 0] -= ucu * .5
    N = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1)); N /= np.linalg.norm(N, axis=2, keepdims=True); m.loft("Kumas", np.concatenate([P, (P + N * .7)[:, ::-1]], 1))
    for k in (.03, .97): e = P[0, int(k * 25)]; m.halat([(8, 0, e[2] + 1), (10, 3, e[2]), (4, 9, e[2]), (-6, 6, e[2] + 1), (-7, -5, e[2]), (2, -7, e[2] + 1), (9, -2, e[2])], 1.0, adim=1.4)
    m.tube("Halat", [(-7.5, 0, 90), (-6.5, 0, 300), (-3, 0, H - 14)], .8, n=8, it=0, step=30); m.halat([(-8, -2, 96), (-12, -4, 88), (-8, 4, 80), (-12, 2, 72), (-8, -3, 64), (-10, 0, 48)], .9, adim=1.4); m.kutu("Demir", (-14, -7), (-2, 2), (66, 98), .8); return m


U = dict(SM_Samandira=samandira, SM_Bariyer_Kol=bariyer, SM_Varil=varil, SM_Gemi_Enkazi=enkaz, SM_Vinc=vinc, SM_Vinc_Tambur=tambur, SM_Capa=capa, SM_Jenerator=jenerator, SM_Jenerator_Cekirdek=cekirdek, SM_Ahsap_Kasa=kasa, SM_Halat_Yigini=halat_yigini, SM_Can_Simidi=can_simidi, SM_Bayrak=bayrak)
if __name__ == "__main__":
    U = {k: (lambda f=f, i=i: (tohum(700 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Gemi_Enkazi=[(-60, 22), (60, 22), (165, 18), (-20, 55)], SM_Vinc=[(-55, 24), (130, 24)], SM_Jenerator=[(-60, 20), (120, 20)], SM_Bariyer_Kol=[(-70, 18), (-60, 25, 5, (100, 0, 90))]))
