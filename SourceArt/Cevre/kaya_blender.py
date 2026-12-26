"""Kaya bicimleri (Blender 5.3): iki boy kirik blok -> voksel birlestirme -> tabaka cizgileri ve taranmis yuzey puruzu -> sadelestirme.

Kullanim: blender -b --factory-startup -P kaya_blender.py -- <cikti_klasoru> <Ucurum|Orta|Deniz|Ada> <rock_face_03_disp.jpg>
Cikti: <ad>.npz (P: cm, F: ucgen). build_kaya.py bunlari alip golge/asinma hesaplar ve FBX yazar.
"""
import bpy, bmesh, sys, os
import numpy as np

OUT, AD, DISP = sys.argv[sys.argv.index("--") + 1:][:3]
SEED = dict(Ucurum=7, Orta=21, Deniz=33, Ada=52)[AD]; rng = np.random.default_rng(SEED)


def gur3(P, n, seed):
    """3B deger gurultusu, -1..1."""
    g = np.random.default_rng(seed).uniform(-1, 1, (32, 32, 32)); q = P / n; i = np.floor(q).astype(int); f = q - i; f = f * f * (3 - 2 * f); o = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1): o = o + g[(i[:, 0] + a) % 32, (i[:, 1] + b) % 32, (i[:, 2] + c) % 32] * np.abs(1 - a - f[:, 0]) * np.abs(1 - b - f[:, 1]) * np.abs(1 - c - f[:, 2])
    return o


def fbm(P, n, seed, k=4): return sum(gur3(P, n / 2 ** i, seed + i) / 1.9 ** i for i in range(k)) / 1.9


def hucre(P, n, seed):
    """Voronoi: en yakin cekirdege gore (kirik duzlem yuksekligi, sinira uzaklik)."""
    r = np.random.default_rng(seed); J = r.uniform(.1, .9, (16, 16, 16, 3)); D = r.normal(size=(16, 16, 16, 3)); D /= np.linalg.norm(D, axis=-1, keepdims=True); H = r.uniform(-1, 1, (16, 16, 16)); q = P / n; i = np.floor(q).astype(int)
    d1 = np.full(len(P), 9e9); d2 = d1.copy(); y = np.zeros(len(P))
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            for c in (-1, 0, 1):
                k = i + (a, b, c); m = tuple((k % 16).T); v = q - (k + J[m]); d = (v ** 2).sum(1); h = (v * D[m]).sum(1) * 1.1 + H[m] * .55; yk = d < d1; d2 = np.where(yk, d1, np.minimum(d2, d)); y = np.where(yk, h, y); d1 = np.where(yk, d, d1)
    return y, np.sqrt(d2) - np.sqrt(d1)


def blok(c, s, egim=.10, kir=.20):
    """Koseli kirik blok: kaydirilmis 8 kose + birkac pahli kenar; c merkez, s olculer (cm)."""
    k = np.array([(a, b, d) for a in (-.5, .5) for b in (-.5, .5) for d in (-.5, .5)]); p = k * (1 - rng.uniform(0, kir * 1.6, (8, 3))); y = rng.normal(0, .38)
    for _ in range(int(rng.integers(3, 7))):                               # bazi koseler kopmus: kose yerine uc nokta
        q = int(rng.integers(len(p))); v = p[q]; r = rng.uniform(.18, .62, 3); p = np.concatenate([np.delete(p, q, 0), [v * (1 - r[0], 1, 1), v * (1, 1 - r[1], 1), v * (1, 1, 1 - r[2])]])
    a, b = rng.normal(0, egim * 1.7, 2); R = np.array([[np.cos(y), -np.sin(y), 0], [np.sin(y), np.cos(y), 0], [0, 0, 1]]) @ np.array([[1, 0, a], [0, 1, b], [-a, -b, 1]]); return (p * s) @ R.T + c


def cogalt(B, oran=(.28, .55), kac=5, yassi=.6):
    """Her blogun yuzune yari gomulu kucuk bloklar: ikinci boy kirik."""
    U = []
    for p in B:
        c, e = p.mean(0), np.ptp(p, 0)
        for _ in range(kac): n = rng.normal(size=3) * (1, 1, .7); n /= np.abs(n).max(); s = e * rng.uniform(*oran, 3) * (1, 1, yassi); U.append(blok(c + n * (e / 2 - s * rng.uniform(.28, .5)) * .98, s, .08, .24))
    return B + U


def birlestir(bloklar, voksel):
    bm = bmesh.new()
    for p in bloklar:
        v = [bm.verts.new(q) for q in p]; r = bmesh.ops.convex_hull(bm, input=v); bmesh.ops.delete(bm, geom=[g for g in r["geom_interior"] if isinstance(g, bmesh.types.BMVert)], context="VERTS")
    me = bpy.data.meshes.new("k"); bm.to_mesh(me); bm.free(); ob = bpy.data.objects.new("k", me); bpy.context.collection.objects.link(ob); bpy.context.view_layer.objects.active = ob; m = ob.modifiers.new("r", "REMESH"); m.mode = "VOXEL"; m.voxel_size = voksel; m.use_smooth_shade = True; bpy.ops.object.modifier_apply(modifier="r")
    return ob


def oku(ob): P = np.empty(len(ob.data.vertices) * 3, np.float32); ob.data.vertices.foreach_get("co", P); N = np.empty_like(P); ob.data.vertices.foreach_get("normal", N); return P.reshape(-1, 3).astype(float), N.reshape(-1, 3).astype(float)
def yaz(ob, P): ob.data.vertices.foreach_set("co", P.astype(np.float32).ravel()); ob.data.update()


def tarama():
    im = bpy.data.images.load(DISP); im.colorspace_settings.name = "Non-Color"; w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(h, w, 4)[::-1, :, 0]; k = w // 512; a = a[:512 * k, :512 * k].reshape(512, k, 512, k).mean((1, 3)); a = (a - a.mean()) / a.std(); return a


def ornek(t, u, v): n = t.shape[0]; x, y = (u % 1) * n - .5, (v % 1) * n - .5; i, j = np.floor(x).astype(int), np.floor(y).astype(int); fx, fy = x - i, y - j; g = lambda b, a: t[b % n, a % n]; return (g(j, i) * (1 - fx) + g(j, i + 1) * fx) * (1 - fy) + (g(j + 1, i) * (1 - fx) + g(j + 1, i + 1) * fx) * fy


def yipranma(ob, bukum, puruz, katman=0.0, kat_boy=60.0, duz=None):
    """Bloklari hafif buker, tabaka cizgileri ve taramadaki yuzey puruzunu ekler (M_Kaya ile ayni izdusum, 270 cm)."""
    P, N = oku(ob); t = tarama(); W = np.abs(N) ** 4; W /= W.sum(1, keepdims=True); q = P / 270.0; d = ornek(t, q[:, 1], -q[:, 2]) * W[:, 0] + ornek(t, q[:, 0], -q[:, 2]) * W[:, 1] + ornek(t, q[:, 0], -q[:, 1]) * W[:, 2]; d = np.clip(d, -2.2, 2.2) * puruz
    d += fbm(P, 45, 80, 3) * puruz * .8
    if katman: z = P[:, 2] + P[:, 0] * .09 - P[:, 1] * .05 + fbm(P, 260, 90, 2) * kat_boy * .45; f = (z / kat_boy) % 1; d -= (1 - np.abs(N[:, 2]) ** 2) * katman * np.clip(1 - np.minimum(f, 1 - f) / .07, 0, 1) * (gur3(P, 130, 95) > -.25)
    P = P + N * d[:, None] + np.stack([fbm(P, bukum * 9, 50, 2), fbm(P, bukum * 9, 60, 2), fbm(P, bukum * 9, 70, 2) * .5], 1) * bukum
    if duz is not None: P = duz(P)
    yaz(ob, P)


def sade(ob, hedef):
    ob.data.calc_loop_triangles(); n = len(ob.data.loop_triangles); m = ob.modifiers.new("t", "TRIANGULATE"); bpy.ops.object.modifier_apply(modifier="t"); print("SADE", n, "->", hedef)
    if n > hedef: m = ob.modifiers.new("d", "DECIMATE"); m.ratio = hedef / n; bpy.ops.object.modifier_apply(modifier="d")


def en_buyuk(P, F):
    """Kopuk kirintilari atar."""
    e = np.arange(len(P)); a = np.concatenate([F[:, 0], F[:, 1]]); b = np.concatenate([F[:, 1], F[:, 2]])
    while True:
        o = e.copy(); np.minimum.at(e, a, e[b]); np.minimum.at(e, b, e[a]); e = e[e]
        if (o == e).all(): break
    u, c = np.unique(e[F[:, 0]], return_counts=True); k = np.isin(e[F[:, 0]], u[c > 400]); F = F[k]; v = np.unique(F); r = np.zeros(len(P), int); r[v] = np.arange(len(v)); return P[v], r[F]


bpy.ops.object.select_all(action="SELECT"); bpy.ops.object.delete()
if AD == "Ucurum":                                                         # ~15 x 9 x 10 m, +Y dik yuz (Unreal'da -Y)
    def sutun(x0, x1, on, geri, tepe):
        """Alttan uste incelen, kosesi kirik dikey kaya kutlesi; on = alt on yuz, geri = ustte ne kadar geriye yattigi."""
        o = (x0 + x1) / 2; P = []
        for k, z in ((0, -320), (.33, tepe * .33), (.66, tepe * .68), (1, tepe)):
            for x in (x0, x1): c = o + (x - o) * (1.10 - .24 * k); P += [(c + rng.uniform(-22, 22), on - geri * k ** 1.3 + rng.uniform(-34, 24), z + rng.uniform(-50, 30) * (k > 0)), (c + rng.uniform(-22, 22), -400 + 170 * k + rng.uniform(-40, 40), z + rng.uniform(-60, 40) * (k > 0))]
        return np.array(P)
    B, cik, x = [], [], -720.0
    while x < 660:
        w = rng.uniform(190, 400); o = (x + w / 2) / 720; tepe = 930 * (1 - .42 * abs(o + .12) ** 1.7) * rng.uniform(.86, 1.06); on = 260 - 130 * o ** 2 + rng.uniform(-70, 55); geri = rng.uniform(120, 200); B.append(sutun(x - 30, x + w + 30, on, geri, tepe))
        for _ in range(4):                                                 # on yuze yari gomulu cikintilar: raf ve dikey kirik
            k = rng.uniform(.02, .86); e = np.array((rng.uniform(.45, 1.0) * w, rng.uniform(130, 230), rng.uniform(110, 330) * (1 - .4 * k))); cik.append(blok((x + w * rng.uniform(.25, .75), on - geri * k ** 1.3 - e[1] * rng.uniform(.18, .38), tepe * k), e, .05, .16))
        if rng.uniform() < .8: cik.append(blok((x + w * rng.uniform(.3, .7), on - geri - 130, tepe - rng.uniform(5, 45)), (w * rng.uniform(.5, .9), rng.uniform(170, 260), rng.uniform(70, 130)), .08, .24))
        x += w * .86
    for x in (-800, 800): B.append(sutun(x - 130, x + 130, 60, 160, rng.uniform(260, 420)))
    dip = [blok((x + rng.uniform(-60, 60), rng.uniform(250, 400), rng.uniform(-150, -20)), rng.uniform(120, 270, 3), .22, .25) for x in np.linspace(-760, 760, 14)]
    ob = birlestir(B + cogalt(cik, (.25, .5), 2, .8) + cogalt(dip, kac=2), 6.8); m = ob.modifiers.new("s", "SMOOTH"); m.factor = .5; m.iterations = 2; bpy.ops.object.modifier_apply(modifier="s"); yipranma(ob, 26, 3.6, 5.5, 96); sade(ob, 240000)
elif AD == "Orta":                                                         # ~4.5 m
    B = [blok((0, 0, 60), (330, 270, 330), .16, .24), blok((-120, 40, 40), (230, 240, 260), .12), blok((130, -30, 10), (240, 230, 220), .15), blok((60, 100, -20), (260, 180, 190), .15), blok((-130, -80, -10), (200, 200, 170), .2), blok((200, 70, -50), (150, 170, 130), .25), blok((-10, -120, 20), (220, 140, 210), .15), blok((-220, 70, -60), (120, 140, 110), .3)]
    ob = birlestir(cogalt(B, (.3, .6), 5, .8), 3.2); yipranma(ob, 8, 1.9, 2.6, 58); sade(ob, 90000)
elif AD == "Deniz":                                                        # suyun yaladigi basik, kosesi yumusamis kayalar, ~2.8 m
    B = [blok((0, 0, -10), (200, 150, 150), .15), blok((70, 25, 5), (130, 140, 130), .2), blok((-80, -20, -20), (140, 130, 110), .2), blok((20, -80, -30), (120, 100, 90), .25), blok((140, -40, -50), (100, 90, 70), .3), blok((-130, 60, -55), (90, 100, 60), .3)]
    ob = birlestir(cogalt(B, (.35, .65), 3, .8), 2.0); m = ob.modifiers.new("s", "SMOOTH"); m.factor = .5; m.iterations = 7; bpy.ops.object.modifier_apply(modifier="s"); yipranma(ob, 6, 1.3, 1.2, 34); sade(ob, 60000)
else:                                                                      # fener adasi: ust duzluk z = 300, +X'te merdiven yolu
    UST = 300.0; B = [blok((0, 0, 40), (1180, 1120, 480), .01, .06), blok((40, 60, 0), (1320, 940, 400), .02, .1)]
    for r, z, s, adim in ((700, -10, 330, .33), (600, 165, 270, .36), (860, -110, 280, .27)):
        for a in np.arange(0, 2 * np.pi, adim):
            aa = a + rng.uniform(-.09, .09); rr = r * rng.uniform(.9, 1.1)
            if abs((aa + np.pi) % (2 * np.pi) - np.pi) < (.25 if z > -50 else .13): continue                                            # merdivenin iki yani acik
            b = blok((0, 0, 0), rng.uniform(.75, 1.2, 3) * s * (1, 1.1, .85), .07, .2); b = b @ np.array([[np.cos(aa), np.sin(aa), 0], [-np.sin(aa), np.cos(aa), 0], [0, 0, 1]]); B.append(b + (rr * np.cos(aa), rr * .92 * np.sin(aa), z + rng.uniform(-45, 35)))
    B = cogalt(B[2:], (.28, .6), 3, .8) + B[:2] + [blok((700, 0, 10), (560, 330, 260), .01, .05), blok((980, 0, -110), (420, 380, 230), .02, .1)] + cogalt([blok((1130 * np.cos(a), 1060 * np.sin(a), -110), rng.uniform(120, 260, 3), .25, .3) for a in np.linspace(.45, 5.8, 13)], kac=2)

    def duz(P):
        Q = P.copy(); r = np.hypot(P[:, 0], P[:, 1] * 1.05); k = np.clip((610 - r) / 90, 0, 1); t = UST - 6 + fbm(P, 120, 9, 3) * 9; ust = P[:, 2] > UST - 70; Q[:, 2] = np.where(ust, P[:, 2] * (1 - k) + t * k, P[:, 2]); Q[:, 2] = np.minimum(Q[:, 2], UST + 8 + np.clip(r - 560, 0, 400) * .30)
        y = np.clip((150 - np.abs(P[:, 1])) / 45, 0, 1) * (P[:, 0] > 430); sev = np.interp(P[:, 0], [430, 560, 1090, 1300], [UST - 8, UST - 14, 28, -60]) + fbm(P, 60, 12, 2) * 5; Q[:, 2] = np.where((P[:, 2] > sev - 60), Q[:, 2] * (1 - y) + np.minimum(Q[:, 2], sev) * y, Q[:, 2]); return Q
    ob = birlestir(B, 8.0); yipranma(ob, 11, 3.0, 4.0, 82, duz); sade(ob, 230000)

ob.data.calc_loop_triangles(); P, _ = oku(ob); F = np.empty(len(ob.data.loop_triangles) * 3, np.int32); ob.data.loop_triangles.foreach_get("vertices", F); P, F = en_buyuk(P, F.reshape(-1, 3)); np.savez_compressed(f"{OUT}/{AD}.npz", P=P, F=F); print("KAYA", AD, len(P), len(F), np.round(P.min(0)), np.round(P.max(0)))
