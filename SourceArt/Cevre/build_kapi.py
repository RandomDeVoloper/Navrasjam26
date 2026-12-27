"""Su kapisinin kanadi ve bolum sonu isaret diregi.

Kullanim: python build_kapi.py <fbx_klasoru> [onizleme_klasoru] [model,model]
SM_Kapi_Kanat: orijin ortada, tam 80 x 900 x 700 (ARaftGate::LeafSize). Kapanis kenari +Y; sag kanat ayni modelin 180 derece donmusudur.
SM_Isaret_Diregi: orijin su yuzeyi (z = 0), -400 .. 700. Damali levha -X ve +X yonune bakar, merdiven +Y tarafinda.
"""
from cevrekit import *
from build_konteyner import etiket
from build_seviye01 import boru, kaynakli_halka

ISLAK = lambda P: np.clip((45 - P[:, 2]) / 70, 0, .85)                     # su hattinin altinda islak, ustunde kuru
TEKER = [(17, -9.5), (30, -10), (34, -6.5), (34, 6.5), (30, 10), (17, 9.5), (19, 4), (19, -4)]


def levha(m, mat, s, y, z, w, h, x0, x1, r=2.0, **kw):
    """Kanadin s yonundeki yuzune yapisik sac; x0..x1 disari dogru."""
    m.extrude(mat, rrect(w, h, r, 3, 30), x0, x1, .5, face((0, y, z), (s, 0, 0), (0, s, 0)), **kw)


def kanat():
    m = Cevre("SM_Kapi_Kanat"); W, H, UST = 450.0, 350.0, 282.0
    # celik cerceve
    for z0, z1 in ((-H, -H + 32), (UST - 32, UST)):
        m.kutu("Petrol", (-26, 26), (-W, W - 14), (z0 + 3, z1 - 3), 1.5)
        for z in (z0, z1 - 4): m.kutu("Petrol", (-31, 31), (-W, W - 14), (z, z + 4), 1)
    for y0, y1 in ((-W, -W + 32), (W - 46, W - 14)):
        m.kutu("Petrol", (-26, 26), (y0 + 2, y1 - 2), (-H + 30, UST - 30), 1.5)
        for y in (y0, y1 - 4): m.kutu("Petrol", (-31, 31), (y, y + 4), (-H + 30, UST - 30), 1)
        for z in np.arange(-240, 240, 80.0): m.kutu("Petrol", (-30, 30), (y0 + 3, y1 - 3), (z - 2, z + 2), .6)
    m.kutu("Lastik", (-15, 15), (W - 18, W), (-H + 4, UST - 2), 5); [m.kutu("Demir", (-17, 17), (W - 20, W - 12), (z - 5, z + 5), 1) for z in np.arange(-300, 270, 95.0)]        # kapanis contasi
    # iki yuzde dik kalaslar
    y0, y1 = -W + 32, W - 46; n = 38; g = (y1 - y0) / n
    for s in (-1, 1):
        for i in range(n): m.tahta((s * 12, y0 + g * (i + .5), -H + 31), (s * 12 + rng.uniform(-.8, .8), y0 + g * (i + .5), UST - 31), g - rng.uniform(.5, 1.6), 9, yan=(0, 1, 0), adim=36, wet=ISLAK, r=.9)
        for z in (186, 60, -70, -205):                                     # yatay baglama kirisleri, sac pul ve civatalar
            m.tahta((s * 24, y0 + 1, z), (s * 24, y1 - 1, z), 26, 14, mat="Kiris", yan=(0, 0, 1), wet=ISLAK, r=1.2, adim=45)
            for y in np.linspace(y0 + 30, y1 - 30, 7): levha(m, "Demir", s, y, z, 17, 17, 30.5, 32.2, 1.5); m.bolt((s * 32.2, y, z), (s, 0, 0), 3.2, rot=y)
            for y in (y0, y1): q = y + (7 if y < 0 else -7); m.kutu("Petrol", tuple(sorted((s * 17, s * 33))), (q - 7, q + 7), (z - 17, z + 17), 1)
        # tabela: cerceveli sac, uzerinde asinmis yazi
        levha(m, "Demir", s, 0, 123, 344, 92, 17, 20.5); levha(m, "Petrol", s, 0, 123, 332, 80, 20, 22.5, dec=etiket("logo", (0, 0, 123), (0, s, 0), (0, 0, 1), 290, 68.7)); [m.bolt((s * 22.4, y, z), (s, 0, 0), 2.4, rot=y) for y in (-157, -52, 52, 157) for z in (90, 156)]
        # capraz gergiler: ucunda sac, ortasinda gergi vidasi
        for k in (-1, 1):
            a, b = np.array([s * 34.5, k * 398 - 7, 238.]), np.array([s * 34.5, k * 196 - 7, -62.]); boru(m, "Demir", a, b, 2.6, 14); c, d = a + (b - a) * .36, a + (b - a) * .50; M, L = eksen(c, d)
            m.lathe("Turuncu", [(0, 0), (4.6, 2), (4.6, L - 2), (0, L)], M, 6, .6, step=20)
            for p, w in ((a, 44), (b, 34)): levha(m, "Petrol", s, p[1], p[2] - (6 if p[2] > 0 else 0), w, w, 30.5, 33.2, 5); [m.bolt((s * 33.2, p[1] + u, p[2] - (6 if p[2] > 0 else 0) + v), (s, 0, 0), 2.4) for u in (-w * .33, w * .33) for v in (-w * .33, w * .33)]
        # su hattinda asili lastikler
        for i, y in enumerate((-330, -118, 104, 316)):
            m.lathe("Lastik", TEKER, face((s * 27.6, y, 6 + 3 * (i % 2)), (s, 0, 0), (0, 0, 1)) @ R("z", 23 * i), 64, 2.2, closed=True, fn=lambda t, z: 1 + (np.abs(z) < 9) * .012 * np.sign(np.sin(t * 32 + z * .7)))
            for u in (-9, 9): m.halat([(s * 32, y + u, 74), (s * 34.4, y + u, 60), (s * 34, y + u * .8, 42), (s * 27, y + u * .6, 27)], 1.5, adim=2.4)
            m.tube("Demir", [(s * 30, y - 12, 70), (s * 35, y - 12, 70), (s * 35, y + 12, 70), (s * 30, y + 12, 70)], 1.6, n=10, step=4)
        # ust kirise uyari seridi, civatalar, kenar usturmacalari
        m.kutu("Beyaz", tuple(sorted((s * 25.5, s * 27))), (-W + 6, W - 20), (UST - 27, UST - 5), .3)
        for y in np.arange(-W + 30, W - 50, 48.0): m.extrude("Turuncu", fillet([(-22, -10.8), (2, -10.8), (22, 10.8), (-2, 10.8)], .6, 2, step=12), 26.6, 27.8, .2, face((0, y, UST - 16), (s, 0, 0), (0, s, 0)))
        for y in np.arange(-W + 24, W - 20, 68.0): m.bolt((s * 28.4, y, UST), (0, 0, 1), 2.6, rot=y); m.bolt((s * 28.4, y, UST - 32), (0, 0, -1), 2.4, rot=y)
        for y in (-W + 16, W - 30): m.kutu("Lastik", tuple(sorted((s * 29, s * 40))), (y - 11, y + 11), (-130, 150), 4); [m.bolt((s * 39.0, y, z), (s, 0, 0), .9) for z in (-90, 10, 110)]
    # ustte disli ray, kaldirma kulaklari, uyari lambalari
    m.kutu("Demir", (-10, 10), (-W + 40, W - 60), (UST - .5, UST + 6), 1)
    for y in np.arange(-W + 50, W - 66, 20.0): m.loft("Demir", [lift(rrectn(w, d, .8, 2, 3), z) for w, d, z in ((17, 12, UST + 5), (17, 11, UST + 7), (16, 6.5, UST + 16), (15, 5.5, UST + 17))], T(0, y, 0))
    for y in (-240, 226):
        for x in (-21, 21): m.frame("Turuncu", rrectn(34, 40, 12, 5, 4), rrectn(15, 15, 7.4, 5, 4), -2.4, 2.4, 1, face((x, y, UST + 18), (1, 0, 0), (0, 1, 0)))
    for y in (-W + 20, W - 36):
        K = T(0, y, UST); m.kutu("Petrol", (-17, 17), (y - 14, y + 14), (UST - 1, UST + 7), 1.5); m.lathe("Demir", [(0, 5), (13, 5), (11, 20), (0, 20)], K, 32, 1); m.lathe("Isik", [(0, 18), (10.5, 19), (11.5, 34), (9, 48), (0, 52)], K, 32, 2)
        for a in np.arange(6) * TAU / 6: boru(m, "Demir", (13 * np.cos(a), y + 13 * np.sin(a), UST + 14), (13 * np.cos(a), y + 13 * np.sin(a), UST + 54), 1.2, 8)
        m.tube("Demir", [(13 * np.cos(t), y + 13 * np.sin(t), UST + 36) for t in np.arange(28) / 28 * TAU], 1.1, n=8, it=0, closed=True, step=3); m.lathe("Turuncu", [(0, 52), (16, 52), (13, 60), (4, 67), (0, 68)], K, 32, 1.4)
    return m


def isaret():
    m = Cevre("SM_Isaret_Diregi")
    # kazik ve usturmaca kalaslari
    m.lathe("Pasli", [(0, -400), (48, -400), (48, 150), (0, 150)], None, 56, 1, step=30); m.lathe("Demir", [(40, 146), (60, 146), (60, 153), (40, 153)], None, 56, 1, closed=True, step=20); m.lathe("Demir", [(34, 154), (60, 154), (60, 161), (34, 161)], None, 56, 1, closed=True, step=20)
    for a in np.arange(12) * TAU / 12: d = np.array([np.cos(a), np.sin(a), 0]); m.bolt(d * 54 + (0, 0, 161), (0, 0, 1), 3.4, rot=a * 40); m.bolt(d * 54 + (0, 0, 146), (0, 0, -1), 3.2)
    for i in range(9):
        a = i * TAU / 9; d, t = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0]); u = rng.uniform(112, 134); m.tahta(d * 55.5 + (0, 0, -210), d * 55.5 + (0, 0, u), 27, 13, mat="Kiris", yan=t, wet=ISLAK, r=1.6, adim=22, asinma=1.8)
        [m.bolt(d * 63.4 + (0, 0, z), d, 2.8, rot=i * 20) for z in (-26, 98)]
    for z in (-32, 92): m.sweep("Demir", np.stack([62.6 * np.cos(np.arange(90) / 90 * TAU), 62.6 * np.sin(np.arange(90) / 90 * TAU), np.full(90, z + 6.)], 1), rrectn(1.8, 12, .5, 2, 3), up=(0, 0, 1), closed=True)
    m.sarim((0, 0), 62, 34, 6, 2.7, wet=.25); m.halat([(60, 22, 48), (68, 14, 40), (69, 10, 16), (67, 8, -8), (69, 5, -30)], 2.4, adim=3, wet=.4)
    # boyali govde
    Z = np.linspace(161, 552, 6); rad = lambda z: 43 - (z - 161) / 391 * 9
    for i, (a, b) in enumerate(zip(Z, Z[1:])):
        m.lathe(("Turuncu", "Beyaz")[i % 2], [(0, a), (rad(a), a), (rad(b), b), (0, b)], None, 64, .4, step=16)
        if i: kaynakli_halka(m, "Demir", rad(a), 5, a - 2.5, 2.2, n=64)
    for i in range(8): a = (i + .5) * TAU / 8; d = np.array([np.cos(a), np.sin(a), 0]); F = np.eye(4); F[:3, 0] = d; F[:3, 1] = (0, 0, 1); F[:3, 2] = np.cross(d, (0, 0, 1)); F[:3, 3] = (0, 0, 161) - F[:3, 2] * 1.5; m.extrude("Turuncu", fillet([(40, 0), (57, 0), (57, 5), (42, 38), (40, 38)], 1, 2, step=14), 0, 3, .5, F)
    # damali bitis levhasi, iki yone bakar
    for s in (-1, 1):
        F = face((s * 58, 0, 432), (s, 0, 0), (0, s, 0)); m.kutu("Demir", (-73, 73), (-49, 49), (-3, 0), .8, F); m.frame("Turuncu", rrectn(152, 104, 5, 4, 8), rrectn(140, 92, 2, 4, 8), -4.5, 4, 1, F)
        for i in range(6):
            for j in range(4): x, y = -69 + 23 * i, -46 + 23 * j; m.kutu(("Beyaz", "Siyah")[(i + j) % 2], (x + .3, x + 22.7), (y + .3, y + 22.7), (-.4, 1.4), .3, F, step=30)
        for y in (-40, 40):
            for z in (400, 464): boru(m, "Demir", (s * 30, y * .7, z), (s * 55, y, z), 3, 12)
        [m.bolt(apply(F, np.array([(x, y, 4.)]))[0], (s, 0, 0), 2.4) for x in (-73, 73) for y in (-49, 0, 49)]
    for z in (400, 464): kaynakli_halka(m, "Demir", rad(z), 9, z - 4.5, 3.2, n=64)
    # merdiven
    for x in (-19, 19): m.tube("Galvaniz", [(x, 58, 20), (x, 66, 60), (x, 64, 170), (x, 58, 420), (x, 56, 560), (x, 56, 640)], 2.4, n=12, step=16)
    for z in np.arange(44, 556, 27.0): y = float(np.interp(z, (60, 170, 420, 560), (66, 64, 58, 56))); boru(m, "Galvaniz", (-19, y, z), (19, y, z), 1.7, 10)
    for z in (190, 330, 500): y = float(np.interp(z, (60, 170, 420, 560), (66, 64, 58, 56))); [boru(m, "Demir", (x, y, z), (x * .8, rad(z) - 6, z), 1.8, 10) for x in (-19, 19)]
    # platform ve korkuluk
    m.lathe("Demir", [(20, 550), (88, 550), (88, 558), (20, 558)], None, 72, 1, closed=True, step=16); m.lathe("Galvaniz", [(20, 557), (84, 557), (84, 560), (20, 560)], None, 72, .5, closed=True, step=8, fn=lambda t, z: 1 + 0 * t)
    for i in range(8): a = (i + .5) * TAU / 8; d = np.array([np.cos(a), np.sin(a), 0]); F = np.eye(4); F[:3, 0] = d; F[:3, 1] = (0, 0, 1); F[:3, 2] = np.cross(d, (0, 0, 1)); F[:3, 3] = (0, 0, 550) - F[:3, 2] * 1.5; m.extrude("Petrol", fillet([(32, 0), (32, -46), (37, -46), (84, -5), (84, 0)], 1, 2, step=14), 0, 3, .5, F)
    acik = np.radians(np.linspace(112, 428, 60))                           # merdivenin geldigi yerde korkuluk acik
    for z, r in ((604, 2.0), (640, 2.5)): m.tube("Turuncu", np.stack([83 * np.cos(acik), 83 * np.sin(acik), np.full(60, z)], 1), r, n=12, it=0, step=7)
    for a in np.linspace(acik[0], acik[-1], 9): d = np.array([np.cos(a), np.sin(a), 0]) * 83; boru(m, "Turuncu", d + (0, 0, 557), d + (0, 0, 641), 2.3, 12); m.lathe("Demir", [(0, 0), (6, 0), (6, 3), (0, 3)], T(d[0] * .985, d[1] * .985, 559.5), 20, .6)
    # fener
    m.lathe("Petrol", [(0, 559), (30, 559), (30, 566), (22, 574), (20, 596), (28, 602), (28, 608), (0, 608)], None, 48, 1.5, step=10); m.lathe("Isik", [(0, 607), (19, 607), (21, 626), (19, 648), (0, 650)], None, 48, 2, step=5, fn=lambda t, z: 1 + .02 * np.sin(z * 1.1))
    for a in np.arange(6) * TAU / 6: boru(m, "Demir", (25 * np.cos(a), 25 * np.sin(a), 606), (25 * np.cos(a), 25 * np.sin(a), 652), 1.5, 10)
    m.tube("Demir", [(25 * np.cos(t), 25 * np.sin(t), 629) for t in np.arange(40) / 40 * TAU], 1.3, n=8, it=0, closed=True, step=4)
    m.lathe("Turuncu", [(0, 650), (32, 650), (33, 655), (22, 668), (8, 676), (0, 677)], None, 48, 1.5, step=8); m.lathe("Demir", [(0, 675), (4, 675), (3, 688), (5, 690), (5, 697), (0, 700)], None, 24, 1)
    m.tube("Lastik", [(22, 8, 566), (30, 12, 563), (34, 6, 550), (36, -4, 520), (38, -12, 470), (41, -16, 300), (44, -18, 166)], 1.8, n=10, step=10); m.kutu("Petrol", (38, 54), (-28, -6), (176, 214), 2); m.kutu("Isik", (53.4, 54.6), (-20, -14), (200, 206), .3)
    return m


U = dict(SM_Kapi_Kanat=kanat, SM_Isaret_Diregi=isaret)
if __name__ == "__main__":
    U = {k: (lambda f=f, i=i: (tohum(800 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Kapi_Kanat=[(28, 12), (-28, 12, 2.4, (40, 250, 170)), (12, 14, 2.6, (40, -60, 90)), (70, 25, 3.0, (0, 380, 270))], SM_Isaret_Diregi=[(205, 10), (60, 15), (200, 12, 2.6, (0, 0, 540)), (30, 14, 2.6, (0, 0, 80))]))
