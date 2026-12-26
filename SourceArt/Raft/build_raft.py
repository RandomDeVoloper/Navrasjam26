"""Gercekci sal modeli ureteci (SM_Raft.fbx + kutuk ucu texture'lari).

Kullanim: python build_raft.py <texture_klasoru> <rope_disp.jpg> <cikti_klasoru>
Olculer cm, Z yukari. Kutukler ve guverte tahtalari X, kirisler Y yonunde.
UV0 = texture, UV1 = (islaklik, renk tonu); materyal ikisini de okur.
Texture'lar CC0: Poly Haven (brown_planks_09, rough_wood, bark_brown_02), ambientCG (Rope001).
"""
import struct, sys, zlib
import numpy as np
from PIL import Image

TEX, ROPE_DISP, OUT = sys.argv[1:4]
rng = np.random.default_rng(26)
TAU = 2 * np.pi

# --- olculer ---
HALF_X, HALF_Y = 485.0, 444.5            # salin yarim boyu ve eni (L_Sercu'daki Tahta: 971 x 890)
LOG_Y = np.linspace(-425, 425, 10)
BEAM_X = [-450, -300, -150, 0, 150, 300, 450]   # 150 cm aralik = texture'daki civi sirasinin araligi
BEAM_W, BEAM_H, NOTCH = 13.0, 10.0, 4.0
BOARD_T, DECK_HALF_Y, DECK_HALF_X = 4.5, 403.0, 479.0
ROPE_R, TURNS = 1.25, 3                  # halat yaricapi, her bagdaki sarim sayisi
# brown_planks_09 icindeki tahta derzleri (2048 px uzerinden) ve civi sutunu
SEAMS = [146, 454, 715, 1015, 1320, 1641, 1899, 2194]
NAIL_U, TILE_CM = 0.797, 150.0


def load_gray(path):
    im = Image.open(path)
    a = np.asarray(im.convert("RGB") if im.mode == "RGBA" else im).astype(float)
    a = a if a.ndim == 2 else a[..., 0]
    return (a - a.min()) / (a.max() - a.min())


def sample(tex, u, v):
    """Tekrarlanan bilineer ornekleme."""
    h, w = tex.shape
    x, y = (u % 1) * w - .5, (v % 1) * h - .5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    g = lambda j, i: tex[j % h, i % w]
    return (g(y0, x0) * (1 - fx) + g(y0, x0 + 1) * fx) * (1 - fy) + (g(y0 + 1, x0) * (1 - fx) + g(y0 + 1, x0 + 1) * fx) * fy


def noise(n, period=None):
    """Yumusak 2B gurultu fonksiyonu dondurur, deger araligi yaklasik -1..1."""
    g = rng.uniform(-1, 1, (64, 64))
    def f(x, y=0.0):
        x, y = np.broadcast_arrays(np.asarray(x, float) / n, np.asarray(y, float) / n)
        xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
        s = lambda t: t * t * (3 - 2 * t)
        fx, fy = s(x - xi), s(y - yi)
        q = lambda a, b: g[(yi + b) % 64, (xi + a) % 64]
        return (q(0, 0) * (1 - fx) + q(1, 0) * fx) * (1 - fy) + (q(0, 1) * (1 - fx) + q(1, 1) * fx) * fy
    return f


parts = {k: [] for k in ("Deck", "Beam", "Bark", "EndGrain", "Rope")}


def add(mat, P, UV, F, tint, wet, weld=None):
    """Parcayi ekler. weld: normal hesabinda ayni sayilacak kose indeksleri."""
    P = np.asarray(P, float); w = np.arange(len(P)) if weld is None else weld
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    N = np.zeros_like(P)
    for i in range(3):
        np.add.at(N, w[F[:, i]], fn)
    N = N[w]; N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    C = np.stack([np.clip(np.broadcast_to(wet, len(P)), 0, 1), np.broadcast_to(tint, len(P))], 1)
    parts[mat].append((P, N, np.asarray(UV, float), C, F, w))


def tube_faces(ns, nr):
    """ns kesit, her kesitte nr nokta (ilk ve son nokta ust uste)."""
    a = (np.arange(ns - 1)[:, None] * nr + np.arange(nr - 1)).ravel()
    F = np.concatenate([np.stack([a, a + 1, a + nr + 1], 1), np.stack([a, a + nr + 1, a + nr], 1)])
    w = np.arange(ns * nr).reshape(ns, nr).copy(); w[:, -1] = w[:, 0]
    return F, w.ravel()


def cap(ring, center, uv_fn, tint, wet, outward, ring_uv=None):
    """Kesit ucunu kapatir: ic ice halkalar, hafif puruzlu yuzey."""
    n = len(ring) - 1; ring = ring[:n]; rows = [ring * k + center * (1 - k) for k in (1, .97, .8, .6, .4, .2)]
    P = np.concatenate(rows + [center[None]]); m = len(rows)
    P[n:] += outward * noise(6)(P[n:, 1] + 90, P[n:, 2])[:, None] * .25
    i = np.arange(n); j = (i + 1) % n; F = []
    for k in range(m - 1):
        a, b = k * n, (k + 1) * n
        F += [np.stack([a + i, a + j, b + j], 1), np.stack([a + i, b + j, b + i], 1)]
    F.append(np.stack([(m - 1) * n + i, (m - 1) * n + j, np.full(n, m * n)], 1)); F = np.concatenate(F)
    if np.dot(np.cross(P[F[0, 1]] - P[F[0, 0]], P[F[0, 2]] - P[F[0, 0]]), outward) < 0:
        F = F[:, ::-1]
    add("EndGrain", P, uv_fn(P), F, tint, wet)


def wet_mask(z, extra=0.0):
    """Su hatti civari islak: asagisi 1, guvertede 0."""
    return np.clip((36.0 - z) / 12.0 + extra, 0, 1)


def box_loop(w, h, r, step):
    """Koseleri yuvarlatilmis dikdortgen kesit, saat yonunun tersine. (nokta, kose mesafesi)"""
    pts = []
    def edge(a, b):
        n = max(2, int(np.hypot(*(np.subtract(b, a))) / step)); t = np.linspace(0, 1, n + 1)
        t = np.unique(np.concatenate([t, [.03, .97]]))
        return [np.add(a, np.multiply(np.subtract(b, a), k)) for k in t]
    x, y = w / 2, h / 2
    def arc(cx, cy, a0):
        return [(cx + r * np.cos(a), cy + r * np.sin(a)) for a in np.linspace(a0, a0 + np.pi / 2, 5)[1:-1]]
    pts += edge((x, -y + r), (x, y - r)) + arc(x - r, y - r, 0)
    pts += edge((x - r, y), (-x + r, y)) + arc(-x + r, y - r, np.pi / 2)
    pts += edge((-x, y - r), (-x, -y + r)) + arc(-x + r, -y + r, np.pi)
    pts += edge((-x + r, -y), (x - r, -y)) + arc(x - r, -y + r, 1.5 * np.pi)
    pts.append(pts[0]); return np.array(pts)


def end_uv(scale, off):
    t = rng.uniform(0, TAU); c, s = np.cos(t), np.sin(t)                # her uc farkli donuk
    def f(P):
        y, z = (P[:, 1] - off[0]) / scale, (P[:, 2] - off[1]) / scale
        return np.stack([y * c - z * s + .5, y * s + z * c + .5], 1)
    return f


# --- kutukler ---
bark = load_gray(f"{TEX}/bark_brown_02_disp.png").reshape(128, 16, 128, 16).mean((1, 3))   # ince detay normal map'te
log_info = {}
for li, y0 in enumerate(LOG_Y):
    outer = abs(y0) > 420
    R = 16.6 if outer else rng.uniform(15.2, 16.4)
    x = np.linspace(-HALF_X - rng.uniform(-2, .3), HALF_X + rng.uniform(-2, .3), 278); th = np.linspace(0, TAU, 53)
    X, T = np.meshgrid(x, th, indexing="ij"); nr, bend = noise(38), noise(120)
    taper = 1 + (-1) ** li * X / HALF_X * .035
    lump = nr(X, 5 * np.cos(T) * 7) * .5 + nr(X + 400, 5 * np.sin(T) * 7) * .5
    u, v = T / TAU + li * .37, X / 100 + li * .61
    d = sample(bark, u, v) - .5
    edge = np.clip((np.abs(x[[0, -1]]).min() - np.abs(X)) / 3.5, 0, 1)                      # uclarda kabuk asinmis
    r = (R * taper + lump * .8 + d * 1.7) * (.93 + .07 * edge)
    cy, cz = y0 + bend(x + li * 300)[:, None] * 1.6, 17.0
    P = np.stack([X, cy + r * np.cos(T), cz + r * np.sin(T)], -1)
    F, w = tube_faces(len(x), len(th)); tint = rng.uniform(.8, 1.05)
    wet = wet_mask(P[..., 2], nr(X * 2, T * 20) * .3)
    add("Bark", P.reshape(-1, 3), np.stack([u, v], -1).reshape(-1, 2), F, tint, wet.ravel(), w)
    log_info[y0] = (R, cz)
    for k, s in ((0, -1), (-1, 1)):
        c = np.array([P[k, 0, 0] + s * .4, cy[k, 0], cz])
        cap(P[k], c, end_uv(2.12 * R, (cy[k, 0], cz)), rng.uniform(.75, .95), wet_mask(c[2]) * .8, np.array([s, 0, 0.]))
LOG_TOP = 17.0 + 16.2
BEAM_Z = LOG_TOP - NOTCH + BEAM_H / 2

# --- kirisler ---
for bi, x0 in enumerate(BEAM_X):
    loop = box_loop(BEAM_W, BEAM_H, 1.1, 3.0); y = np.linspace(-HALF_Y, HALF_Y, 160)
    per = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(loop, axis=0), axis=1))])
    wob, sag = noise(17), noise(90)
    P = np.zeros((len(y), len(loop), 3)); k = 1 + wob(y[:, None], per[None] * .8) * .035
    P[..., 0] = x0 + loop[:, 0] * k + sag(y + bi * 200)[:, None] * 1.0
    P[..., 1] = y[:, None]
    P[..., 2] = BEAM_Z + loop[:, 1] * k
    UV = np.stack(np.broadcast_arrays(per[None] / 50 + bi * .31, y[:, None] / 50 + bi * .47), -1)
    F, w = tube_faces(len(y), len(loop))
    add("Beam", P.reshape(-1, 3), UV.reshape(-1, 2), F[:, ::-1], rng.uniform(.8, 1.0), wet_mask(P[..., 2], .15).ravel(), w)
    for j, s in ((0, -1), (-1, 1)):
        c = P[j, :-1].mean(0)
        cap(P[j], c, lambda Q: np.stack([(Q[:, 0] - x0) / 40 + .5, (Q[:, 2] - BEAM_Z) / 40 + .72], 1), .85, .25, np.array([0, s, 0.]))

# --- guverte ---
DECK_Z = BEAM_Z + BEAM_H / 2 + BOARD_T / 2 - .3
px_cm = TILE_CM / 2048
y, order, count = -DECK_HALF_Y, [], 0
grime, grime2, fray = noise(85), noise(23), noise(9)              # tahtadan tahtaya devam eden lekeler
while True:
    s = int(rng.integers(7))
    if order and s == order[-1]: continue
    wdt = (SEAMS[s + 1] - SEAMS[s]) * px_cm
    if y + wdt > DECK_HALF_Y + 6: break
    order.append(s)
    # tahtalar en fazla ~6 m: ekler hep bir kirisin ustune gelir ve komsu siralarda kayar
    cuts = [(-150,), (150,), (0,), (-300, 150), (-150, 300), (-300, 0), (0, 300)][(count * 3 + int(rng.integers(2))) % 7]
    edges = [-DECK_HALF_X, *cuts, DECK_HALF_X]
    spans = [(a + (.35 if i else 0), b - (.35 if i < len(edges) - 2 else 0)) for i, (a, b) in enumerate(zip(edges, edges[1:]))]
    for si, (xa, xb) in enumerate(spans):
        st = s if si == 0 else int(rng.integers(7))
        xa2 = xa + (rng.uniform(-4, 4) if xa <= -DECK_HALF_X else 0); xb2 = xb + (rng.uniform(-4, 4) if xb >= DECK_HALF_X else 0)
        loop = box_loop(wdt - .2, BOARD_T, .7, 3.0); ends = np.array([0, .5, 1.2, 2.2, 3.6])
        x = np.concatenate([xa2 + ends, np.linspace(xa2 + 6, xb2 - 6, int((xb2 - xa2) / 12)), xb2 - ends[::-1]])
        a, b, cr = noise(26), noise(140), noise(4)
        yc, off = y + wdt / 2, count * 137.0
        half = (wdt - .2) / 2; t = loop[:, 0] / half
        # uclarda kose daha cok asinir, tahta hafif bombeli ve egri durur
        nearest = np.minimum(x - x[0], x[-1] - x); worn = np.exp(-nearest / 2.2)[:, None]
        yaw = rng.normal(0, .0016); lift = rng.uniform(-.25, .35)
        P = np.zeros((len(x), len(loop), 3))
        jag = cr(loop[:, 0] * 1.0 + off, loop[:, 1]) * .9
        P[..., 0] = x[:, None] + jag[None] * worn * np.where(x[:, None] < x.mean(), -1, 1)
        nick = a(x[:, None] + off, np.sign(loop[:, 0])[None] * 40.0) * .35
        P[..., 1] = yc + loop[:, 0] * (1 - .03 * worn) + nick * np.abs(t) ** 6 + (x[:, None] - x.mean()) * yaw
        P[..., 2] = DECK_Z + lift + loop[:, 1] * (1 - .12 * worn) + (t ** 2 - .4) * rng.uniform(-.1, .45) + b(x + off)[:, None] * .45
        # UV: ust yuz texture'daki gercek tahtanin icine oturur; yan yuzler kenardan iceri aynalanir
        v0, v1 = (SEAMS[st] + 14) / 2048, (SEAMS[st + 1] - 14) / 2048
        depth = np.maximum(BOARD_T / 2 - loop[:, 1], 0) * (np.abs(t) > .9)
        tv = np.clip((t + 1) / 2, 0, 1); inset = depth / wdt
        tv = np.where(t > .9, tv - inset, np.where(t < -.9, tv + inset, tv))
        if rng.random() < .5: tv = 1 - tv
        u = NAIL_U + (1 if rng.random() < .5 else -1) * (x - BEAM_X[0]) / TILE_CM
        UV = np.stack(np.broadcast_arrays(u[:, None], (v0 + tv * (v1 - v0))[None]), -1)
        F, w = tube_faces(len(x), len(loop)); tint = float(np.clip(rng.normal(.95, .2), .55, 1.35))
        damp = np.clip((np.abs(yc) - 320) / 120, 0, .5) + np.clip((np.abs(x) - 390) / 120, 0, .5)[:, None] + a(x[:, None] * .5 + off, t[None] * 9) * .35 - .12
        wet = np.where(P[..., 2] < DECK_Z, .5, np.clip(damp, 0, .75))
        stain = 1 + .24 * grime(P[..., 0] + 900, P[..., 1] + 900) + .13 * grime2(P[..., 0] + 900, P[..., 1] + 900)
        dirt = np.clip(np.abs(t)[None] ** 5 * (.32 + .25 * fray(P[..., 0] + 900, P[..., 1] + 900)) + worn * .3, 0, .6)
        add("Deck", P.reshape(-1, 3), UV.reshape(-1, 2), F, (tint * stain * (1 - dirt)).ravel(), wet.ravel(), w)
        for j, sg in ((0, -1), (-1, 1)):
            c = P[j, :-1].mean(0); o = rng.uniform(.25, .4)
            cap(P[j], c, lambda Q, o=o: np.stack([(Q[:, 1] - yc) / 52 + .5, (Q[:, 2] - DECK_Z) / 52 + .5 - o], 1), tint * .8, .2, np.array([sg, 0, 0.]))
    y += wdt + rng.uniform(.6, 1.7); count += 1
print("guverte sirasi:", count, "bitis y:", round(y, 1))

# --- halat baglari ---
rope_d = load_gray(ROPE_DISP)


def smooth(pts, it=3):
    p = np.array(pts, float)
    for _ in range(it):
        p = np.concatenate([p[:1], np.stack([p[:-1] * .75 + p[1:] * .25, p[:-1] * .25 + p[1:] * .75], 1).reshape(-1, 3), p[-1:]])
    return p


def rope(pts, tint, wet_extra=.0):
    p = smooth(pts); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    q = np.arange(0, s[-1], 1.0); C = np.stack([np.interp(q, s, p[:, i]) for i in range(3)], 1)
    T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True)
    n = np.cross(T[0], [0, 0, 1.]); n = n if np.linalg.norm(n) > .1 else np.cross(T[0], [1., 0, 0]); N = np.zeros_like(C)
    for i in range(len(C)):                                             # paralel tasima, burkulma yok
        n = n - T[i] * n.dot(T[i]); n /= np.linalg.norm(n); N[i] = n
    B = np.cross(T, N); th = np.linspace(0, TAU, 11)
    u, v = np.meshgrid(q / 16.4, th / TAU * 3 / 7, indexing="ij")       # cevrede 3 kol = 3 kollu halat
    r = ROPE_R * (.80 + .30 * sample(rope_d, u, v)); r[:, -1] = r[:, 0]
    P = C[:, None] + r[..., None] * (np.cos(th)[None, :, None] * N[:, None] + np.sin(th)[None, :, None] * B[:, None])
    F, w = tube_faces(len(C), len(th))
    add("Rope", P.reshape(-1, 3), np.stack([u, v], -1).reshape(-1, 2), F, tint, wet_mask(P[..., 2], wet_extra).ravel(), w)


for y0 in (LOG_Y[0], LOG_Y[-1]):
    R, cz = log_info[y0]; Rr = R + 1.0 + ROPE_R
    for x0 in BEAM_X:
        ztop = BEAM_Z + BEAM_H / 2 + ROPE_R * .9; d = ROPE_R * 2.05; pts = []; jit = lambda: rng.normal(0, .18, 3)
        for k in range(TURNS):
            a, b = BEAM_W / 2 + ROPE_R + k * d, 4.2 + k * d
            f = np.arccos(np.clip(b / Rr, -1, .99)); arc = np.linspace(f, -np.pi - f, 15)
            pts += [(x0 - a * .8, y0 + b, ztop) + jit(), (x0, y0 + b, ztop + .15) + jit(), (x0 + a * .8, y0 + b, ztop) + jit()]
            pts += [np.array((x0 + a, y0 + Rr * np.cos(t), cz + Rr * np.sin(t))) + jit() * .5 for t in arc]
            pts += [(x0 + a * .8, y0 - b, ztop) + jit(), (x0, y0 - b, ztop + .15) + jit(), (x0 - a * .8, y0 - b, ztop) + jit()]
            pts += [np.array((x0 - a, y0 + Rr * np.cos(t), cz + Rr * np.sin(t))) + jit() * .5 for t in arc[::-1] * 1.0]
        # bogma turlari: kiris ile kutuk arasinda bagi sikan yatay sarim
        for k in range(2):
            zz = BEAM_Z - 1.5 + k * d * .95; ax, by = BEAM_W / 2 + TURNS * d + .6, 4.2 + TURNS * d + .4
            pts += [(x0 + ax * np.sign(np.cos(t)) * abs(np.cos(t)) ** .55, y0 + by * np.sign(np.sin(t)) * abs(np.sin(t)) ** .55, zz + .1 * t) for t in np.linspace(np.pi, 3 * np.pi, 22)]
        o = np.sign(y0); e = np.array(pts[-1]); pts += [e + (-2, o * 2, 2.0), e + (-6, o * 1, 1.0), e + (-11, -o * 1, -2.5), e + (-15, 0, -4.5)]
        rope(pts, rng.uniform(.8, 1.0), -.1)

# --- kutuk ucu texture'lari (halkalar + radyal catlaklar) ---
S = 1024; gy, gx = np.mgrid[0:S, 0:S] / S - .5
gx, gy = gx - .035, gy + .025                                           # oz tam ortada olmaz
rad, ang = np.hypot(gx, gy), np.arctan2(gy, gx); n1, n2, n3 = noise(.25), noise(.05), noise(.006)
fib = noise(.05)(ang * 1.6 + 9, rad * .12)                              # merkezden disari lif izi
rr = rad * (1 + .07 * n1(gx + 1, gy + 1)) + .0022 * n2(gx + 1, gy + 1)
ph = rr * 40 + .9 * noise(.09)(rr, 0 * rr); ring = (ph % 1) ** 3
crack = np.zeros((S, S))
for k, a in enumerate(np.linspace(-np.pi, np.pi, 11, endpoint=False) + rng.uniform(-.22, .22, 11)):
    da = np.angle(np.exp(1j * (ang - a - .05 * n1(rad + a, 0 * rad) - .012 * n2(rad * 3 + a, 0 * rad))))
    main = k % 4 == 0; r0 = .02 if main else rng.uniform(.1, .3); r1 = rng.uniform(.42, .52)
    width = (.0065 if main else .0032) * np.clip((rad - r0) / .12, .12, 1)
    crack = np.maximum(crack, np.clip(1.4 - np.abs(da) * rad / width, 0, 1) * (np.cos(da) > 0) * (rad > r0) * np.clip((r1 - rad) / .05, 0, 1))
grit = n3(gx + 1, gy + 1); heart = np.clip(1 - rad / .3, 0, 1)
h = .55 - .3 * ring - .9 * crack + .1 * grit + .08 * fib
base = np.array([.56, .455, .34]) * (1 - .55 * ring[..., None]) * (1 + (.16 * n1(gx * 2 + 2, gy * 2) + .1 * grit + .12 * fib - .22 * heart)[..., None])
base *= (1 - .88 * crack[..., None]) * np.clip(1.1 - 4.5 * np.clip(rad - .40, 0, 1)[..., None], .35, 1)
Image.fromarray((np.clip(base, 0, 1) * 255).astype("uint8")).save(f"{OUT}/log_end_diff.png")
dx, dy = np.gradient(h, axis=1) * 9, np.gradient(h, axis=0) * 9
nn = np.stack([-dx, -dy, np.ones_like(h)], -1); nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
Image.fromarray(((nn * .5 + .5) * 255).astype("uint8")).save(f"{OUT}/log_end_nor_dx.png")
arm = np.stack([1 - .7 * crack, np.clip(.82 + .1 * grit, 0, 1), np.zeros_like(h)], -1)
Image.fromarray((arm * 255).astype("uint8")).save(f"{OUT}/log_end_arm.png")

# --- FBX (binary 7.4) ---
allP = np.concatenate([p[0] for v in parts.values() for p in v]); lo, hi = allP.min(0), allP.max(0); mid = (lo + hi) / 2
print("boyut cm:", np.round(hi - lo, 1), "merkez:", np.round(mid, 1))
P, N, U, C, F, W, M, base = [], [], [], [], [], [], [], 0
for mi, (name, lst) in enumerate(parts.items()):
    vol = sum(np.einsum("ij,ij->i", p[f[:, 0]], np.cross(p[f[:, 1]], p[f[:, 2]])).sum() / 6 for p, *_, f, _ in lst)
    print(f"{name:9s} ucgen {sum(len(q[4]) for q in lst):7d}  isaretli hacim {vol / 1000:.0f} dm3 (pozitif = yuzler disari bakiyor)")
    for p, n, uv, c, f, w in lst:
        P.append(p - mid); N.append(n); U.append(uv); C.append(c); F.append(f + base); W.append(w + base)
        M.append(np.full(len(f), mi)); base += len(p)
P, N, U, C, F, W, M = map(np.concatenate, (P, N, U, C, F, W, M))
used, W = np.unique(W, return_inverse=True)                             # dikis noktalari tek kose olur
corner = F.ravel(); poly = W[corner].copy(); poly[2::3] = ~poly[2::3]
print("toplam ucgen:", len(F), "kose:", len(used))
flip = lambda t: np.stack([t[:, 0], 1 - t[:, 1]], 1)                    # Unreal V eksenini ters cevirir


class L(int): pass                                                      # 64 bit tam sayi
class Raw(bytes): pass


def prop(v):
    if isinstance(v, L): return b"L" + struct.pack("<q", v)
    if isinstance(v, int): return b"I" + struct.pack("<i", v)
    if isinstance(v, float): return b"D" + struct.pack("<d", v)
    if isinstance(v, Raw): return b"R" + struct.pack("<I", len(v)) + v
    if isinstance(v, (str, bytes)):
        v = v.encode() if isinstance(v, str) else v
        return b"S" + struct.pack("<I", len(v)) + v
    a = np.asarray(v); t, d = (b"d", "<f8") if a.dtype.kind == "f" else (b"i", "<i4")
    z = zlib.compress(a.astype(d).tobytes(), 3)
    return t + struct.pack("<III", a.size, 1, len(z)) + z


def node(pos, name, props=(), kids=()):
    """FBX dugumunu bayta cevirir; pos dugumun dosyadaki baslangici."""
    pr = b"".join(prop(p) for p in props); head = 13 + len(name); body = b""
    for k in kids:
        body += node(pos + head + len(pr) + len(body), *k)
    if kids or not props: body += bytes(13)
    return struct.pack("<IIIB", pos + head + len(pr) + len(body), len(props), len(pr), len(name)) + name.encode() + pr + body


def layer(kind, idx, mapping, ref, *arrays, name=""):
    return (kind, (idx,), [("Version", (101,)), ("Name", (name,)), ("MappingInformationType", (mapping,)), ("ReferenceInformationType", (ref,))] + [(n, (a,)) for n, a in arrays])


P70 = lambda *rows: ("Properties70", (), [("P", r) for r in rows])
GEO, MODEL = L(1001), L(1002); mats = list(parts)
uvs = [layer("LayerElementUV", i, "ByPolygonVertex", "IndexToDirect", ("UV", flip(a).ravel()), ("UVIndex", corner), name=n) for i, (a, n) in enumerate(((U, "UVMap"), (C, "IslakTon")))]
geo = [("Vertices", (P[used].ravel(),)), ("PolygonVertexIndex", (poly,)), ("GeometryVersion", (124,)),
       layer("LayerElementNormal", 0, "ByPolygonVertex", "Direct", ("Normals", N[corner].ravel())), *uvs,
       layer("LayerElementSmoothing", 0, "ByPolygon", "Direct", ("Smoothing", np.ones(len(F), int))),
       layer("LayerElementMaterial", 0, "ByPolygon", "IndexToDirect", ("Materials", M)),
       ("Layer", (0,), [("Version", (100,))] + [("LayerElement", (), [("Type", (t,)), ("TypedIndex", (0,))]) for t in ("LayerElementNormal", "LayerElementUV", "LayerElementSmoothing", "LayerElementMaterial")]),
       ("Layer", (1,), [("Version", (100,)), ("LayerElement", (), [("Type", ("LayerElementUV",)), ("TypedIndex", (1,))])])]
integer = lambda n, v: (n, "int", "Integer", "", v)
tree = [
    ("FBXHeaderExtension", (), [("FBXHeaderVersion", (1003,)), ("FBXVersion", (7400,)), ("EncryptionType", (0,)),
        ("CreationTimeStamp", (), [("Version", (1000,)), ("Year", (1970,)), ("Month", (1,)), ("Day", (1,)), ("Hour", (10,)), ("Minute", (0,)), ("Second", (0,)), ("Millisecond", (0,))]), ("Creator", ("build_raft.py",))]),
    # FBX SDK bu kimligi dosya sonundaki imza ile karsilastirir; ucu birlikte sabit
    ("FileId", (Raw.fromhex("28b32aebb624ccc2bfc8b02aa92bfcf1"),)), ("CreationTime", ("1970-01-01 10:00:00:000",)), ("Creator", ("build_raft.py",)),
    ("GlobalSettings", (), [("Version", (1000,)), P70(integer("UpAxis", 2), integer("UpAxisSign", 1), integer("FrontAxis", 1), integer("FrontAxisSign", -1), integer("CoordAxis", 0), integer("CoordAxisSign", 1), ("UnitScaleFactor", "double", "Number", "", 1.0))]),
    ("Documents", (), [("Count", (1,)), ("Document", (L(9001), "", "Scene"), [("RootNode", (L(0),))])]), ("References", ()),
    ("Definitions", (), [("Version", (100,)), ("Count", (2 + len(mats),))] + [("ObjectType", (t,), [("Count", (c,))]) for t, c in (("Geometry", 1), ("Model", 1), ("Material", len(mats)))]),
    ("Objects", (), [("Geometry", (GEO, b"SM_Raft\0\1Geometry", "Mesh"), geo),
                     ("Model", (MODEL, b"SM_Raft\0\1Model", "Mesh"), [("Version", (232,)), P70(("Lcl Scaling", "Lcl Scaling", "", "A", 1.0, 1.0, 1.0))])]
                    + [("Material", (L(2000 + i), m.encode() + b"\0\1Material", ""), [("Version", (102,)), ("ShadingModel", ("lambert",)), P70(("DiffuseColor", "Color", "", "A", .5, .5, .5))]) for i, m in enumerate(mats)]),
    ("Connections", (), [("C", ("OO", MODEL, L(0))), ("C", ("OO", GEO, MODEL))] + [("C", ("OO", L(2000 + i), MODEL)) for i in range(len(mats))]),
]
out = b"Kaydara FBX Binary  \0\x1a\0" + struct.pack("<I", 7400)
for n in tree: out += node(len(out), *n)
out += bytes(13) + bytes.fromhex("fabcab09d0c8d466b176fb831cf7267e") + bytes(4)
out += bytes(16 - len(out) % 16) + struct.pack("<I", 7400) + bytes(120) + bytes.fromhex("f85a8c6adef5d97eece90ce3758f290b")
open(f"{OUT}/SM_Raft.fbx", "wb").write(out); print("FBX", len(out) // 1024, "KB")
