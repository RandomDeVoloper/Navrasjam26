"""20 ft konteyner seti (A11): normal, pasli (dipten curumus) ve hasarli (ezik, yirtik, kapisi acik).

Kullanim: python build_konteyner.py <fbx_klasoru> [onizleme_klasoru] [model,model]
Orijin tabanin ortasi, kapi +X ucunda. Dis olcu 606 x 244 x 259 cm (ISO 20 ft). Renk "Boya" yuvasindaki MI_Kont_* ile degisir.
"""
from cevrekit import *

HX, HY, HZ = 303.0, 122.0, 259.0
ETIKET = dict(logo=(32, 32, 1216, 288), kod=(1280, 32, 736, 176), agirlik=(1280, 224, 352, 416), plaka=(1664, 224, 352, 224), dikkat=(1664, 480, 352, 160))    # T_CevreEtiket, 2048 px


def etiket(ad, c, ua, va, w, h):
    x, y, a, b = ETIKET[ad]; ua, va, c = (np.asarray(k, float) for k in (ua, va, c))
    return lambda P: np.stack([(x + np.clip((P - c) @ ua / w + .5, 0, 1) * a) / 2048, (y + np.clip(.5 - (P - c) @ va / h, 0, 1) * b) / 2048], 1)


def trapez(L, adim, d, r=.9):
    """Oluklu sac kesiti (x, derinlik), acik cizgi; ortalanmis."""
    n = int(L // adim); a = (L - n * adim) / 2; f = np.array([0, .26, .5, .76]) * adim; pts = [(0, 0)]
    for k in range(n): x = a + k * adim; pts += [(x + f[0] + .12 * adim, 0), (x + f[1] + .12 * adim, d), (x + f[2] + .12 * adim, d), (x + f[3] + .12 * adim, 0)]
    pts.append((L, 0)); p = fillet(pts, r, 2, closed=False, step=9, support=.8); return p - [L / 2, 0]


def sac(m, L, H, adim, d, M, sat=14, kal=.45, dec=None, mat="Boya", delik=None, **kw):
    """Kalinligi olan oluklu levha: yerel X boyunca oluk dizilir, yerel Z yukseklik, +Y dis yuz."""
    p = trapez(L, adim, d); o = np.concatenate([np.column_stack([p[:, 0], -p[:, 1]]), np.column_stack([p[::-1, 0], -p[::-1, 1] - kal])]); z = np.linspace(0, H, sat + 1)
    m.loft(mat, [lift(o, k) for k in z], M, dec=dec, caps=(False, False), **kw)
    if dec is not None: q = m.parts[-1]; k = len(q["P"]) // len(z); assert k * len(z) == len(q["P"]); q["D"] = np.where((np.arange(len(q["P"])) % k >= len(p))[:, None], NO_DECAL, q["D"])                   # yazi yalniz dis yuzde
    if delik is not None:
        q = m.parts[-1]; c = q["P"][q["F"]].mean(1); q["F"] = q["F"][~delik(c)]


def koseli(poly, n=48):
    p = np.asarray(poly, float); q = np.roll(p, -1, 0); t = np.arange(n) / n * TAU
    for a in np.arctan2(p[:, 1], p[:, 0]) % TAU: t[np.argmin(np.abs((t - a + np.pi) % TAU - np.pi))] = a
    d = np.stack([np.cos(t), np.sin(t)], 1); e = q - p; nr = np.stack([e[:, 1], -e[:, 0]], 1); nr /= np.linalg.norm(nr, axis=1, keepdims=True)
    return d * ((nr * p).sum(1) / np.maximum(d @ nr.T, 1e-9)).min(1)[:, None], t


def kose_dokumu(m, sx, sy, sz):
    """Delikli kose dokumu (corner casting)."""
    w = (17.8, 16.2, 11.8); c = np.array([sx * (HX - w[0] / 2 + .6), sy * (HY - w[1] / 2 + .6), w[2] / 2 if sz < 0 else HZ - w[2] / 2]); m.rbox("Siyah", *(k - 2.6 for k in w), T(*c), .2)
    for n, u, a, b, ha, hb in (((sx, 0, 0), (0, 1, 0), w[1], w[2], 4.2, 2.9), ((0, sy, 0), (1, 0, 0), w[0], w[2], 4.6, 2.9), ((0, 0, sz), (1, 0, 0), w[0], w[1], 5.4, 3.2)):
        n = np.array(n, float); half = abs(n @ np.array(w)) / 2; M = face(c + n * (half - 1.5), n, u); o, t = koseli([(-a / 2, -b / 2), (a / 2, -b / 2), (a / 2, b / 2), (-a / 2, b / 2)], 40)
        k = 1 / (np.abs(np.cos(t) / ha) ** 3 + np.abs(np.sin(t) / hb) ** 3) ** (1 / 3); m.frame("Boya", o * .995, np.stack([k * np.cos(t), k * np.sin(t)], 1), 0, 1.5, .4, M, mid=1, seg=2)
    e = np.array([-sx, -sy, -sz]); m.rbox("Boya", 3, w[1], w[2], T(c[0] + e[0] * (w[0] / 2 - 1.5), c[1], c[2]), .3); m.rbox("Boya", w[0], 3, w[2], T(c[0], c[1] + e[1] * (w[1] / 2 - 1.5), c[2]), .3); m.rbox("Boya", w[0], w[1], 2, T(c[0], c[1], c[2] + e[2] * (w[2] / 2 - 1)), .3)


def kapi(m, s, aci=0.0, eksik=False, kod=False):
    """Tek kanat. s = +1: +Y tarafindaki kanat. Mentese ekseni kose dikmesinde."""
    W, H, z0 = 112.5, 224.0, 17.0; M = T(HX - 3.0, s * 115.2, z0) @ R("z", s * aci) @ np.diag([1, -s, 1, 1.0]); P = lambda x, y, z: M @ T(x, y, z); n = M[:3, 0]; W0 = 1.4                              # yerel: x disari, y mentese -> kilit
    f = lambda p: apply(M, np.array([p], float))[0]
    for y0, y1, za, zb in ((W0, W0 + 7, 0, H), (W0 + W - 9, W0 + W - 2, 0, H)): m.kutu("Boya", (-2.4, 2.4), (y0, y1), (za, zb), .5, M)
    for za, zb in ((0, 9), (H - 9, H)): m.kutu("Boya", (-2.2, 2.2), (W0 + 6.6, W0 + W - 8.6), (za, zb), .5, M)
    # yatay oluklu panel
    zc = [9, 18, 22, 58, 62, 70, 74, 110, 114, 122, 126, 162, 166, 174, 178, 206, 210, H - 9]; d = [0, 0, -2.6, -2.6, 0, 0, -2.6, -2.6, 0, 0, -2.6, -2.6, 0, 0, -2.6, -2.6, 0, 0]
    pr = fillet(np.column_stack([np.array(d) + 1.2, zc]), .8, 2, closed=False, step=7, support=.8); o = np.concatenate([pr, pr[::-1] - [.45, 0]]); ys = np.linspace(W0 + 6.8, W0 + W - 8.8, 14)
    dec = None
    if kod: c = f((1.2, W0 + W / 2 - 1, 192 - 0)); ua = np.array([0, 1.0, 0]) ; ua = R("z", s * aci)[:3, :3] @ ua; k1 = etiket("kod", f((0, W0 + W / 2, 188)), ua, (0, 0, 1), 74, 17.7); k2 = etiket("agirlik", f((0, W0 + W / 2, 142)), ua, (0, 0, 1), 47, 55.5); zs = z0 + 168; dec = lambda Q: np.where((Q[:, 2] > zs)[:, None], k1(Q), k2(Q))
    m.loft("Boya", [np.column_stack([o[:, 0], np.full(len(o), y), o[:, 1]]) for y in ys], M, dec=dec, caps=(False, False))
    for a, b in (((0, -.2, -1.2), (0, -.2, H + 1.2)), ((0, W0 + W - .4, -1.2), (0, W0 + W - .4, H + 1.2)), ((0, 0, -1.2), (0, W0 + W, -1.2)), ((0, 0, H + 1.2), (0, W0 + W, H + 1.2))): MM, L = eksen(a, b, (1, 0, 0)); m.extrude("Lastik", rrect(4.6, 2.2, .6, 3, 9), 0, L, .2, M @ MM)
    for z in (22, 78, 146, 202):                                                                                       # menteseler
        m.kutu("Boya", (2.4, 3.4), (-1.5, 15), (z - 5, z + 5), .4, M); m.lathe("Boya", [(0, -7), (1.9, -7), (1.9, 7), (0, 7)], P(2.6, -2.6, z), 20, .3); m.lathe("Galvaniz", [(0, -8), (1.0, -8), (1.0, 8), (0, 8)], P(2.6, -2.6, z), 14, .2); [m.bolt((3.4, y, z + q), (1, 0, 0), .9, "Galvaniz", M=M, rot=y + z) for y in (6, 11.5) for q in (-2.4, 2.4)]
    for j, y in enumerate((W0 + 26, W0 + W - 22)):                                                                     # kilit cubuklari
        if eksik and j == 0: continue
        m.lathe("Galvaniz", [(0, -8.5), (1.75, -8.5), (1.75, H + 8.5), (0, H + 8.5)], P(6.2, y, 0), 14, .3)
        for z, q in ((-7, -1), (H + 7, 1)): m.kutu("Galvaniz", (3.4, 9.2), (y - 3.6, y + 3.6), (z - 1.6, z + 1.6), .5, M); m.kutu("Galvaniz", (3.0, 5.4), (y - 4.6, y + 4.6), (z + q * 1.8 - 1, z + q * 1.8 + 1), .4, M)
        for z in (12, 66, 154, H - 12): m.kutu("Boya", (2.2, 3.6), (y - 5.4, y + 5.4), (z - 3, z + 3), .4, M); m.frame("Boya", circle(3.1, 24), circle(1.95, 24), -2.6, 2.6, .3, P(6.2, y, z)); [m.bolt((3.6, y + k * 4.2, z), (1, 0, 0), .8, "Galvaniz", M=M, rot=z + k) for k in (-1, 1)]
        zk = 92 + j * 7; L = 40 if j == 0 else -40; m.frame("Galvaniz", circle(3.6, 24), circle(1.8, 24), -3, 3, .4, P(6.2, y, zk))
        m.sweep("Galvaniz", apply(M, spline([(8.6, y, zk), (10, y + L * .12, zk), (9.4, y + L * .5, zk - .6), (9.0, y + L * .86, zk - .8), (9.0, y + L, zk - .8)], 3)), fillet([(-1.9, -.65), (1.9, -.65), (1.9, .65), (-1.9, .65)], .4, 2, step=9), up=n)
        m.kutu("Galvaniz", (2.4, 11), (y + L * .8 - 2.2, y + L * .8 + 2.2), (zk - 5.2, zk - 3.4), .4, M); m.kutu("Galvaniz", (2.4, 3.6), (y + L * .8 - 3.4, y + L * .8 + 3.4), (zk - 8, zk + 5), .4, M); m.kutu("Galvaniz", (10.2, 11.2), (y + L * .8 - 2.0, y + L * .8 + 2.0), (zk - 5, zk + 3.6), .3, M)
    if kod: pl = f((2.7, W0 + 82 * 1.0, 40)); m.extrude("Galvaniz", rrect(15, 23, .6, 3, 9), 0, .25, .08, face(f((-1.35, W0 + 52, 40)), n, (0, 0, 1)), dec=etiket("plaka", f((0, W0 + 52, 40)), R("z", s * aci)[:3, :3] @ np.array([0, 1., 0]), (0, 0, 1), 22.6, 14.6))


def govde(ad, sat=10, delikler=None, acilar=(0, 0), eksik=False, adim=None):
    m = Cevre(ad); m.adim = adim; dl = delikler or {}
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1): kose_dokumu(m, sx, sy, sz)
            m.extrude("Boya", fillet([(sx * 303, sy * 122), (sx * 303, sy * (111 if sx < 0 else 115.8)), (sx * 287, sy * (111 if sx < 0 else 115.8)), (sx * 287, sy * 122)][::(1 if sx * sy < 0 else -1)], 1.0, 3, step=20), 11.6, HZ - 11.6, .3, step=10)
    for sy in (-1, 1):
        # alt kiris: forklift cepleri arasinda parca parca
        for a, b in ((-287, -121), (-85, 85), (121, 287)): m.kutu("Boya", (a, b), (min(sy * 121.4, sy * 116.4), max(sy * 121.4, sy * 116.4)), (3.5, 19.5), .5); m.kutu("Boya", (a, b), (min(sy * 121.4, sy * 113), max(sy * 121.4, sy * 113)), (3.5, 4.5), .3)
        for x in (-103, 103):
            for z0, z1 in ((3.5, 5.6), (14.2, 16.2)): m.kutu("Boya", (x - 18.6, x + 18.6), (min(sy * 121.4, sy * 90), max(sy * 121.4, sy * 90)), (z0, z1), .3)
            for q in (-1, 1): m.kutu("Boya", (x + q * 18 - .7, x + q * 18 + .7), (min(sy * 121.4, sy * 90), max(sy * 121.4, sy * 90)), (4, 16), .3)
            m.kutu("Siyah", (x - 17.4, x + 17.4), (min(sy * 92, sy * 90), max(sy * 92, sy * 90)), (5.4, 14.4), .1); m.kutu("Boya", (x - 18.6, x + 18.6), (min(sy * 121.4, sy * 116.4), max(sy * 121.4, sy * 116.4)), (14.4, 19.5), .4)
        m.kutu("Boya", (-287, 287), (min(sy * 121.6, sy * 115.6), max(sy * 121.6, sy * 115.6)), (246.5, 252.5), .8)
        M = np.eye(4); M[:3, 0] = (-sy, 0, 0); M[:3, 1] = (0, sy, 0); M[:3, 3] = (0, sy * 120.6, 19.2)                 # yazi iki yuzde de duz okunur
        ua = (-sy, 0, 0); k1 = etiket("logo", (sy * 40, 0, 148), ua, (0, 0, 1), 380, 90); k2 = etiket("kod", (-sy * 232, 0, 222), ua, (0, 0, 1), 74, 17.7); dec = lambda Q, sy=sy, k1=k1, k2=k2: np.where((Q[:, 0] * -sy > 192)[:, None], k2(Q), k1(Q))
        sac(m, 574.4, 227.6, 27.8, 3.6, M, sat, dec=dec, delik=dl.get(sy))
        for x in (-250, 250): m.kutu("Boya", (x - 13, x + 13), (min(sy * 121.8, sy * 120), max(sy * 121.8, sy * 120)), (232, 241), .5); [m.kutu("Siyah", (x + q * 4 - 1.2, x + q * 4 + 1.2), (min(sy * 122, sy * 121), max(sy * 122, sy * 121)), (234, 239), .2) for q in (-2, -1, 0, 1, 2)]
    M = np.eye(4); M[:3, 0] = (0, 1, 0); M[:3, 1] = (-1, 0, 0); M[:3, 3] = (-301.6, 0, 19.2); sac(m, 222.4, 227.6, 24.6, 4.4, M, sat, dec=etiket("kod", (0, 0, 218), (0, -1, 0), (0, 0, 1), 74, 17.7), delik=dl.get("arka"))
    m.kutu("Boya", (-302.6, -290), (-111, 111), (3.5, 19.5), .6); m.kutu("Boya", (-302.6, -293), (-111, 111), (246.5, 254), .8)
    m.kutu("Boya", (292, 302.6), (-116, 116), (3.0, 14.4), .6); m.kutu("Boya", (290, 302.6), (-116, 116), (243.6, 254.5), .8)
    M = np.eye(4); M[:3, 0] = (1, 0, 0); M[:3, 1] = (0, 0, 1); M[:3, 2] = (0, -1, 0); M[:3, 3] = (0, 118, 254.4); sac(m, 584, 236, 20.9, 1.9, M, sat, delik=dl.get("cati"))
    for i, x in enumerate(np.linspace(-280, 280, 20)):
        if abs(abs(x) - 103) > 20: m.kutu("Boya", (x - 2.2, x + 2.2), (-115, 115), (5, 16.4), .4)
    y = -114.5
    for w in (28.6,) * 8: m.tahta((-290, y + w / 2, 17.9), (290, y + w / 2, 17.9), w - .25, 2.8, yan=(0, 1, 0), mat="Kiris", egri=.2, r=.2, tint=.8, adim=30); y += w
    kapi(m, 1, acilar[0], False, False); kapi(m, -1, acilar[1], eksik, True); return m


def normal(): return govde("SM_Konteyner")


def pasli():
    g, g2 = gurultu(9), gurultu(34); kur = lambda k: (lambda c: (g(c[:, 0] + c[:, 1] + 500 * k, c[:, 2]) * .5 + g2(c[:, 0] + c[:, 1] + 900 * k, c[:, 2] * 1.6)) > .16 + np.clip((c[:, 2] - 24) / 34, 0, 9))   # dipten yukari curume
    m = govde("SM_Konteyner_Pasli", 28, {1: kur(1), -1: kur(2), "arka": kur(3)}, (0, 3.5), True, 30)
    dal = gurultu(150); return m.buk(lambda P: P + np.stack([0 * P[:, 0], np.sign(P[:, 1]) * -np.clip(np.abs(P[:, 1]) - 95, 0, 30) / 30 * np.clip(1 - (P[:, 0] / 290) ** 2, 0, 1) * np.sin(np.clip(P[:, 2] / HZ, 0, 1) * np.pi) * (1.6 + 2.2 * dal(P[:, 0] + 700, P[:, 2] + np.sign(P[:, 1]) * 300)), -np.clip(P[:, 2] - 240, 0, 20) / 20 * np.clip(1 - (P[:, 0] / 290) ** 2, 0, 1) * np.clip(1 - (P[:, 1] / 116) ** 2, 0, 1) * (3.5 + 2.5 * dal(P[:, 0] + 100, P[:, 1]))], 1))


def hasarli():
    g = gurultu(11); C = np.array([70.0, 122.0, 118.0]); el = lambda c: ((c[:, 0] - C[0]) / 46) ** 2 + ((c[:, 2] - C[2]) / 34) ** 2 + g(c[:, 0], c[:, 2]) * .55
    m = govde("SM_Konteyner_Hasarli", 36, {1: lambda c: el(c) < .72, "cati": lambda c: (((c[:, 0] + 150) / 40) ** 2 + ((c[:, 1] + 40) / 30) ** 2 + g(c[:, 0], c[:, 1]) * .6) < .6}, (104, 9), True, 18)
    ez = [((-190, 122, 150), (105, 70, 95), (0, -26, 0)), ((-303, -60, 120), (60, 85, 90), (22, 0, 0)), ((40, -122, 90), (150, 60, 80), (0, 19, 0)), ((210, -122, 185), (70, 50, 55), (0, 15, 0)), ((-60, 20, 259), (170, 95, 40), (0, 0, -20))]

    def fn(P):
        Q = P.copy(); b = np.linalg.norm((P - (-303, 122, 259)) / (150, 110, 120), axis=1); k = np.clip(1 - b, 0, 1) ** 1.5; Q += k[:, None] * np.array([30, -34, -52.0]); Q += (k * np.sin(P[:, 0] * .16 + P[:, 2] * .11) * 4)[:, None] * np.array([.4, -.8, .3])        # ezilmis ust kose
        for c, r, v in ez: d = np.sqrt((((P - c) / r) ** 2).sum(1)); e = np.clip(1 - d, 0, 1); e = e * e * (3 - 2 * e); Q += e[:, None] * np.array(v, float); Q += (e * (1 - e) * 4 * g(P[:, 0] * .5 + 300, P[:, 2] * .5 + P[:, 1]) * 2.6)[:, None] * np.sign(np.array(v, float))
        e = el(P); y = np.clip(1.55 - e, 0, 1) * (np.abs(P[:, 1] - 119) < 5); Q[:, 1] += y ** 2 * (13 + 7 * g(P[:, 0] * 1.4 + 90, P[:, 2] * 1.4)); Q[:, 2] += y ** 2 * 5 * np.sign(P[:, 2] - C[2])                          # yirtigin disa kivrilan kenari
        return Q
    return m.buk(fn)


if __name__ == "__main__":
    U = dict(SM_Konteyner=normal, SM_Konteyner_Pasli=pasli, SM_Konteyner_Hasarli=hasarli); U = {k: (lambda f=f, i=i: (tohum(200 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Konteyner=[(35, 20), (215, 20), (12, 12, 2.4, (300, 0, 130)), (60, 10, 3.5, (290, 100, 30))], SM_Konteyner_Pasli=[(35, 20), (75, 5, 2.2, (-120, 120, 50))], SM_Konteyner_Hasarli=[(55, 18), (130, 25), (20, 14, 1.8, (260, 40, 130)), (235, 20)]))
