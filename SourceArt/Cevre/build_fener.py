"""Deniz feneri (A14): govde, donen mercek (SM_Fener_Isik), fener odasi cami (SM_Fener_Cam) ve isik huzmesi (SM_Fener_Huzme). Ada build_kaya.py'de.

Kullanim: python build_fener.py <fbx_klasoru> [onizleme_klasoru] [model,model]
Orijin kulenin taban ortasi, kapi +X'te. Isigin orijini donme ekseninde; govdeye gore yuksekligi ISIK_Z.
"""
from cevrekit import *
from build_ev import kapi, pencere, pt

KAT, TABAN, GALERI = 30.0, 36.0, 936.0                                    # tas sirasi, kaide ustu, galeri alti
ISIK_Z = 1112.0
yaricap = lambda z: 166 + 86 * (1 - np.clip((z - TABAN) / (GALERI - TABAN), 0, 1)) ** 1.55


def kule(m):
    """Boyali tas orgu: her tas ayri cikinti yapar, derzler boyanin altinda belli olur."""
    nb, sr = 22, int((GALERI - TABAN) / KAT); dz = [0, .9, 3.2, KAT / 2, KAT - 3.2, KAT - .9]; adim = TAU / nb / 2; th = np.concatenate([k * adim + np.array([-.011, 0, .011, adim * .5]) for k in range(nb * 2)]); yarim = np.repeat(np.arange(nb * 2), 4); derz = np.tile([.35, 1, .35, 0], nb * 2)
    g, g2 = gurultu(60), gurultu(13); bant = [0, 7, 13, 19, 25, sr]
    for b in range(5):
        rows = []
        for s in range(bant[b], bant[b + 1]):
            cik = rng.uniform(-.55, .75, nb)
            for i, d in enumerate(dz + ([KAT] if s == bant[b + 1] - 1 else [])):
                z = TABAN + s * KAT + d; tas = ((yarim + (derz * 0 > 1) + s % 2 + (np.tile([-1, 0, 0, 0], nb * 2))) // 2) % nb; v = derz * ((yarim + s) % 2 == 0); yat = {0: 1, 1: .35, 5: .35, 6: 1}.get(i, 0); k = np.maximum(v, yat)
                r = yaricap(z) + cik[tas] * (1 - k) - k * 1.15 + g(th * 200, z) * .9 + g2(th * 200, z + 400) * .22; rows.append(np.stack([r * np.cos(th), r * np.sin(th), np.full(len(th), z)], 1))
        m.loft("Siva" if b % 2 == 0 else "SivaK", rows, caps=(False, False))


def halka(m, mat, r, z, kal, n=72, k=10):
    t = np.arange(n) / n * TAU; m.sweep(mat, np.stack([r * np.cos(t), r * np.sin(t), np.full(n, z)], 1), circle(kal, k), closed=True)


def govde():
    m = Cevre("SM_Fener_Govde"); kule(m); n = 96
    m.lathe("Beton", [(0, -60), (292, -60), (292, 0), (284, 6), (284, 18), (268, 24), (262, TABAN), (0, TABAN)], None, n, 2.0, step=24)
    # kapi cikintisi: duvari tas, catisi sac, uc basamak
    kx, kw, kh = 316.0, 164.0, 236.0; m.kutu("Siva", (180, kx), (-kw / 2, kw / 2), (18, kh), 2.0); F = T(kx, 0, 0) @ R("z", -90); kapi(m, F, 0, TABAN - 2, 92, 178, True); sec = np.array([(-kw / 2 - 16, kh - 5), (kw / 2 + 16, kh - 5), (kw / 2 + 16, kh + 4), (0, kh + 58), (-kw / 2 - 16, kh + 4)]); Q = np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 1.]])
    m.extrude("Beyaz", fillet(sec, 1.2, 2, step=30), 170, kx + 18, .8, Q, seg=2, step=60); a = np.arctan2(54, kw / 2 + 16)
    for s in (-1, 1):
        d = np.array([0, s * np.cos(a), -np.sin(a)]); u = np.array([0, s * np.sin(a), np.cos(a)]); M = np.eye(4); M[:3, 0] = np.cross(d, u); M[:3, 1] = d; M[:3, 2] = u; M[:3, 3] = (0, 0, kh + 58); x = np.linspace(-1, 1, 130) * 86; o = np.column_stack([x, 1.0 * np.sin(x / 7.6 * TAU) + 2.2]); o = np.concatenate([o, o[::-1] - [0, .4]]); c = 248.0 * (1 if M[0, 0] > 0 else -1); m.loft("Sac", [np.column_stack([o[:, 0] + c, np.full(len(o), y), o[:, 1]]) for y in np.linspace(0, 124, 6)], M, caps=(False, False))
    m.tube("Sac", [(168, 0, kh + 61.5), (kx + 20, 0, kh + 61.5)], 4.2, n=14, it=0, step=40)
    for i in range(3): m.kutu("Beton", (kx - 20, kx + 26 + (2 - i) * 34), (-92 - (2 - i) * 14, 92 + (2 - i) * 14), (-40, 4 + i * 11.5), 1.6)
    # pencereler: denizlik ve soveleriyle
    for z, y in ((250, 62), (430, -58), (610, 40), (330, 178), (560, 196), (760, -150)):
        r = yaricap(z + 45) - 3.0; W = R("z", y) @ T(r, 0, 0) @ R("z", -90); m.kutu("Siva", (-47, 47), (-26, 3.4), (z - 20, z + 116), 1.4, W); pencere(m, W @ T(0, 3.2, 0), 0, z, 48, 82, (2, 3))
    # galeri: silme, payandalar, doseme
    m.lathe("Siva", [(160, GALERI - 40), (170, GALERI - 40), (174, GALERI - 26), (172, GALERI - 12), (186, GALERI), (186, GALERI + 4), (160, GALERI + 4)], None, n, 1.6, closed=True, step=30)
    for k in range(20):
        M = R("z", k * 18 + 9); p = fillet([(166, GALERI - 74), (176, GALERI - 72), (188, GALERI - 46), (212, GALERI - 20), (236, GALERI - 10), (236, GALERI + 3), (166, GALERI + 3)], 3, 3, step=20); m.extrude("Beyaz", p, -7, 7, 1.0, M @ np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0], [0, 0, 0, 1.]]), seg=2, step=20)
    zg = GALERI + 16; m.lathe("Beton", [(0, GALERI + 3), (246, GALERI + 3), (251, GALERI + 6), (251, zg - 2), (248, zg), (0, zg)], None, n, 1.0, step=30); m.lathe("Korkuluk", [(251, GALERI + 5), (253.4, GALERI + 5), (253.4, zg + 5), (251, zg + 5)], None, n, .4, closed=True)
    for k in range(24):
        c, s = np.cos(k * TAU / 24 + .13), np.sin(k * TAU / 24 + .13); m.lathe("Korkuluk", [(0, 0), (5, 0), (5, 1.6), (2.4, 2.6), (2.0, 6), (2.0, 104), (0, 104)], T(240 * c, 240 * s, zg), 12, .4, step=60); m.lathe("Korkuluk", [(0, -3.4), (2.6, -2.6), (3.6, 0), (2.6, 2.6), (0, 3.4)], T(240 * c, 240 * s, zg + 109), 12, 1)
    for z, r in ((106, 2.4), (74, 1.4), (42, 1.4), (12, 1.4)): halka(m, "Korkuluk", 240, zg + z, r, 96)
    # fener odasi: alt duvar, direkler, kubbe
    z1, z2, R0, N = zg + 68, zg + 236, 118.0, 12; M0 = R("z", 15)
    m.extrude("Beyaz", fillet(ngon(R0 + 3, N), 1.4, 2, step=60), zg - 2, z1, .8, M0, seg=2, step=80); m.extrude("Korkuluk", fillet(ngon(R0 + 9, N), 1.6, 2, step=60), z1 - 3, z1 + 5, 1.4, M0, seg=2, step=80); m.extrude("Korkuluk", fillet(ngon(R0 + 9, N), 1.6, 2, step=60), zg - 1, zg + 9, 1.4, M0, seg=2, step=80)
    rk = R0 / np.cos(np.pi / N)
    for k in range(N):
        a = (k + .5) * TAU / N + np.radians(15); b = a + TAU / N; A, B = np.array([rk * np.cos(a), rk * np.sin(a), 0]), np.array([rk * np.cos(b), rk * np.sin(b), 0]); m.lathe("Korkuluk", [(0, z1 + 2), (3.4, z1 + 2), (3.4, z2 + 3), (0, z2 + 3)], T(*A), 14, .4, step=90)
        for q in (1 / 3, 2 / 3): z = z1 + (z2 - z1) * q; m.tube("Korkuluk", [A + (0, 0, z), B + (0, 0, z)], 1.5, n=8, it=0, step=60)
        D = (A + B) / 2; e = D / np.linalg.norm(D); m.rbox("Korkuluk", 24, 15, 1.2, face(D + e * 3 + (0, 0, zg + 36), e, (0, 0, 1)), .3); [m.bolt(D + e * 3.6 + np.array([-e[1], e[0], 0]) * s * 5.6 + (0, 0, zg + 36 + q), e, .8) for s in (-1, 1) for q in (-9.5, 9.5)]
    m.extrude("Korkuluk", fillet(ngon(R0 + 12, N), 2, 2, step=60), z2, z2 + 12, 2, M0, seg=2, step=80); m.lathe("Siyah", [(0, z2 - 1), (R0 - 4, z2 - 1), (R0 - 4, z2 + 2), (0, z2 + 2)], None, 36, .2, step=40)
    kb = keys([(0, 134, z2 + 10), (.12, 131, z2 + 20), (.35, 112, z2 + 48), (.62, 74, z2 + 78), (.84, 36, z2 + 94), (1, 20, z2 + 100)], 18); t = np.arange(N * 6) / (N * 6) * TAU + np.radians(15 + 15); kose = np.cos(np.pi / N) / np.cos((t - np.radians(30) + np.pi / N * 0 + np.pi / N) % (TAU / N) - np.pi / N)
    m.loft("SivaK", [np.stack([r * kose * np.cos(t), r * kose * np.sin(t), np.full(len(t), z)], 1) for _, r, z in kb], caps=(True, True))
    for k in range(N): a = np.radians(30) + k * TAU / N + 0; q = kose.max(); m.tube("SivaK", [(r * 1.0 * np.cos(a), r * 1.0 * np.sin(a), z + .8) for _, r, z in kb], 2.2, n=8, it=1, step=9)
    zt = z2 + 100; m.lathe("Korkuluk", [(0, zt - 4), (22, zt - 4), (22, zt + 3), (15, zt + 5), (15, zt + 22), (27, zt + 24), (27, zt + 28), (17, zt + 36), (6, zt + 46), (0, zt + 47)], None, 36, 1.4); [m.kutu("Siyah", (14.6, 15.4), (-2, 2), (zt + 8, zt + 19), .1, R("z", 36 * k)) for k in range(10)]
    m.lathe("Pirinc", [(0, zt + 44), (4, zt + 46), (9, zt + 54), (4, zt + 62), (0, zt + 63)], None, 28, 3); m.lathe("Demir", [(0, zt + 60), (1.5, zt + 60), (.5, zt + 156), (0, zt + 158)], None, 10, .1, step=60); zr = zt + 104                                                    # paratoner + ruzgar gulu
    for a in (0, 90): m.tube("Demir", [apply(R("z", a), np.array([(-20, 0, zr - 18)]))[0], apply(R("z", a), np.array([(20, 0, zr - 18)]))[0]], .7, n=8, it=0, step=20)
    V = T(0, 0, zr) @ R("z", 35) @ R("x", 90); m.extrude("Pirinc", fillet([(-34, -1.2), (24, -1.2), (24, -6), (40, 0), (24, 6), (24, 1.2), (-34, 1.2)], .3, 2, step=20), -.5, .5, .15, V, seg=1); m.extrude("Pirinc", fillet([(-52, -11), (-30, -7), (-30, 7), (-52, 11), (-44, 0)], .5, 2, step=20), -.4, .4, .12, V, seg=1)
    # govde ustundeki paratoner inis kablosu, galeri kapagi, isik kaidesi
    m.tube("Demir", [(-(yaricap(z) + 3.0) * np.cos(.5), (yaricap(z) + 3.0) * np.sin(.5), z) for z in np.linspace(TABAN, GALERI - 42, 14)], .9, n=6, it=0, step=30)
    m.lathe("Korkuluk", [(0, zg - 1), (52, zg - 1), (52, zg + 6), (30, zg + 10), (26, ISIK_Z - 84), (40, ISIK_Z - 78), (40, ISIK_Z - 72), (0, ISIK_Z - 72)], None, 40, 1.2, step=30); return m


def isik():
    """Fresnel mercek: iki yone bakan bogagoz panel, ust-alt prizma halkalari, pirinc kafes."""
    m = Cevre("SM_Fener_Isik"); r0 = 46.0; m.lathe("Pirinc", [(0, -71), (38, -71), (38, -64), (r0 + 4, -62), (r0 + 4, -57), (0, -57)], None, 56, .8); m.lathe("Pirinc", [(0, 57), (r0 + 4, 57), (r0 + 4, 61), (26, 70), (8, 74), (0, 74)], None, 56, .8)
    m.lathe("Isik", [(0, -16), (6, -16), (9, -4), (9, 6), (6, 14), (0, 16)], None, 24, 2.5); m.lathe("Pirinc", [(0, -58), (3, -58), (3, -16), (0, -16)], None, 16, .3)
    for s in (0, 180):                                                                                                 # bogagoz: ic ice prizma halkalari
        M = R("z", s) @ T(r0 - 5, 0, 0) @ R("y", 90); m.lathe("Mercek", [(0, 0), (11, 0), (11, 2.5), (8, 5.4), (4, 6.8), (0, 7.2)], M, 48, .3)
        for k in range(7): a = 11.6 + k * 4.2; m.lathe("Mercek", [(a, 0), (a + 3.8, 0), (a + 3.8, 1.2), (a, 5.6 - k * .15)], M, 64, .15, closed=True)
        for a in (11.3, 41.4): m.lathe("Pirinc", [(a - .5, -.6), (a + .7, -.6), (a + .7, 3.0), (a - .5, 3.0)], M, 64, .2, closed=True)
        for q in np.arange(6) * 60: m.kutu("Pirinc", (11.6, 41.4), (-.7, .7), (-.8, 1.0), .2, M @ R("z", q + 30))
    for sy in (-1, 1):                                                                                                 # yanlarda yatay prizmalar
        t = np.linspace(-.62, .62, 26) + sy * np.pi / 2
        for k in range(11): z = -50 + k * 10; o = np.array([(-2.6, -4.6), (1.0, -4.6), (4.2, 0), (1.0, 4.6), (-2.6, 4.6)]); m.loft("Mercek", [np.stack([(r0 + o[:, 0]) * np.cos(a), (r0 + o[:, 0]) * np.sin(a), z + o[:, 1]], 1) for a in t])
        for a in (t[0] - .03, t[-1] + .03): m.kutu("Pirinc", (r0 - 4, r0 + 4.4), (-1.3, 1.3), (-57, 57), .4, R("z", np.degrees(a)))
    return m


def cam():
    m = Cevre("SM_Fener_Cam"); zg = GALERI + 16; z1, z2, N = zg + 72, zg + 236, 12; rk = 117.0 / np.cos(np.pi / N)
    for k in range(N):
        a = (k + .5) * TAU / N + np.radians(15); b = a + TAU / N; A, B = np.array([rk * np.cos(a), rk * np.sin(a)]), np.array([rk * np.cos(b), rk * np.sin(b)]); P = np.array([(*A, z1), (*B, z1), (*B, z2), (*A, z2)]); m.yuz("CamSaydam", P, np.array([(0, 0), (.6, 0), (.6, 1.6), (0, 1.6)]), np.array([(0, 1, 2), (0, 2, 3)]), (*((A + B) / 2), 0))
    return m


def huzme():
    """Isik huzmesi: iki yone acilan uclari acik koni. UV0.x merkezden uca 0-1 (malzeme bununla soner)."""
    m = Cevre("SM_Fener_Huzme"); n, sr, boy = 40, 8, 5200.0; t = np.arange(n + 1) / n * TAU; F = np.array([[a, a + 1, a + n + 2, a, a + n + 2, a + n + 1] for k in range(sr) for a in k * (n + 1) + np.arange(n)]).reshape(-1, 3)
    for s in (-1, 1): k = np.linspace(0, 1, sr + 1); X = 36 + k * boy; r = 34 + k * 330; P = np.concatenate([np.stack([np.full(n + 1, s * x), s * q * np.cos(t), q * np.sin(t)], 1) for x, q in zip(X, r)]); m.yuz("Huzme", P, np.column_stack([np.repeat(k, n + 1), np.tile(t / TAU, sr + 1)]), F, (s * boy / 2, 0, 0))
    return m


if __name__ == "__main__":
    U = dict(SM_Fener_Govde=govde, SM_Fener_Isik=isik, SM_Fener_Cam=cam, SM_Fener_Huzme=huzme); U = {k: (lambda f=f, i=i: (tohum(400 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Fener_Govde=[(-35, 12), (-30, 14, 3.2, (0, 0, 1080)), (-28, 12, 3.0, (200, 0, 150)), (60, 25, 4.5, (0, 0, 1000))], SM_Fener_Isik=[(25, 15), (80, 15)], SM_Fener_Cam=[(20, 10)], SM_Fener_Huzme=[(20, 10)]))
