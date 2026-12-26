"""Modul modelleri icin mesh araclari: pahli sekiller, kenar asinmasi + golge hesabi, FBX yazici, onizleme.

Olculer cm, Z yukari. Her kose uc UV tasir:
  UV0 = texture (100 cm = 1 karo, Wood'da 50 cm)
  UV1 = (kenar asinmasi, girinti golgesi); Wood'da M_Raft'in bekledigi (islaklik, ton)
  UV2 = etiket atlasi; Glow'da (isik sirasi 0..1, 0)
"""
import struct, zlib
import numpy as np

TAU = 2 * np.pi
NO_DECAL = (0.004, 0.004)                # atlasin saydam kosesi


# --- donusumler ---
def T(x=0, y=0, z=0):
    m = np.eye(4); m[:3, 3] = (x, y, z); return m


def R(axis, deg):
    a = np.radians(deg); c, s = np.cos(a), np.sin(a); m = np.eye(4)
    i, j = {"x": (1, 2), "y": (2, 0), "z": (0, 1)}[axis]
    m[i, i] = m[j, j] = c; m[i, j] = -s; m[j, i] = s; return m


def S(x, y, z):
    return np.diag([x, y, z, 1.0])


def face(pos, z, x=None):
    """Yerel Z ekseni verilen yone bakan cerceve."""
    z = np.array(z, float); z /= np.linalg.norm(z)
    x = np.array(x if x is not None else ((0, 0, 1) if abs(z[2]) < .9 else (1, 0, 0)), float)
    x -= z * x.dot(z); x /= np.linalg.norm(x); m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, np.cross(z, x), z, pos; return m


def apply(M, P):
    return np.asarray(P, float) @ M[:3, :3].T + M[:3, 3]


# --- 2B sekiller (saat yonunun tersine, kapali) ---
def fillet(pts, r, n=5, closed=True, step=3.0, support=.9):
    """Koseleri yuvarlatir; duz kenarlari boler ve koselerin yanina destek noktasi koyar."""
    p = np.asarray(pts, float); m = len(p); r = np.broadcast_to(r, m).astype(float); seg = []
    for i in range(m):
        if not closed and i in (0, m - 1): seg.append(p[i:i + 1]); continue
        a, b, c = p[i - 1], p[i], p[(i + 1) % m]; u, v = a - b, c - b
        lu, lv = np.linalg.norm(u), np.linalg.norm(v); u, v = u / lu, v / lv
        ang = np.arccos(np.clip(u.dot(v), -1, 1))
        if r[i] < 1e-6 or ang > np.pi - .02: seg.append(p[i:i + 1]); continue
        d = min(r[i] / np.tan(ang / 2), lu * .48, lv * .48); rr = d * np.tan(ang / 2)
        o = b + (u + v) / np.linalg.norm(u + v) * (rr / np.sin(ang / 2)); s, e = b + u * d - o, b + v * d - o
        full = np.arctan2(s[0] * e[1] - s[1] * e[0], s.dot(e)); t = np.linspace(0, full, n + 1)
        seg.append(o + np.stack([s[0] * np.cos(t) - s[1] * np.sin(t), s[0] * np.sin(t) + s[1] * np.cos(t)], 1))
    out = []
    for i in range(m if closed else m - 1):
        a, b = seg[i][-1], seg[(i + 1) % m][0]; out.append(seg[i]); L = np.linalg.norm(b - a)
        if L > support * 3:
            k = max(1, int(np.ceil((L - 2 * support) / step))); t = np.concatenate([[support], np.linspace(support, L - support, k + 1)[1:]]) / L
            out.append(a + (b - a) * t[:, None])
    if not closed: out.append(seg[-1])
    out = np.concatenate(out); keep = np.r_[True, np.linalg.norm(np.diff(out, axis=0), axis=1) > 1e-5]
    out = out[keep]
    return out[:-1] if closed and np.linalg.norm(out[0] - out[-1]) < 1e-5 else out


def rrect(w, h, r=1.0, n=5, step=3.0):
    return fillet([(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)], r, n, step=step)


def rrectn(w, h, r, n=5, k=6):
    """rrect gibi, ama nokta sayisi olcuden bagimsiz (loft icin): kosede n+1, kenarda k ara nokta."""
    t = np.linspace(0, np.pi / 2, n + 1); f = np.r_[.06, np.linspace(.06, .94, k)[1:-1], .94]; out = []
    for i, (cx, cy) in enumerate(((w / 2 - r, h / 2 - r), (-w / 2 + r, h / 2 - r), (-w / 2 + r, -h / 2 + r), (w / 2 - r, -h / 2 + r))):
        a = np.stack([cx + r * np.cos(t + i * np.pi / 2), cy + r * np.sin(t + i * np.pi / 2)], 1); out.append(a)
        nx, ny = ((-w / 2 + r, h / 2), (-w / 2, -h / 2 + r), (w / 2 - r, -h / 2), (w / 2, h / 2 - r))[i]; out.append(a[-1] + (np.array([nx, ny]) - a[-1]) * f[:, None])
    return np.concatenate(out)


def circle(r, n=48, a0=0.0):
    t = np.arange(n) / n * TAU + a0; return np.stack([r * np.cos(t), r * np.sin(t)], 1)


def ngon(r, k, a0=0.0):
    """r = duz kenara uzaklik."""
    return circle(r / np.cos(np.pi / k), k, a0)


def foil(chord, thick, n=40, x0=0.0):
    """Simetrik kanat kesiti; burun +X, kuyruk -X. x0 = burnun yeri."""
    t = np.linspace(0, np.pi, n // 2 + 1); x = (1 - np.cos(t)) / 2
    y = 5 * thick / chord * (.2969 * np.sqrt(x) - .126 * x - .3516 * x ** 2 + .2843 * x ** 3 - .0986 * x ** 4) * chord
    up = np.stack([x0 - x * chord, y], 1); return np.concatenate([up, (up * [1, -1])[-2:0:-1]])


def inset(o, d):
    a, b = np.roll(o, 1, 0), np.roll(o, -1, 0); e1, e2 = o - a, b - o
    n1 = np.stack([-e1[:, 1], e1[:, 0]], 1); n2 = np.stack([-e2[:, 1], e2[:, 0]], 1)
    n1 /= np.linalg.norm(n1, axis=1, keepdims=True); n2 /= np.linalg.norm(n2, axis=1, keepdims=True)
    n = n1 + n2; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return o + n * (d / np.maximum((n * n1).sum(1), .5))[:, None]


def lift(o, z=0.0):
    return np.column_stack([o, np.broadcast_to(z, len(o))])


def spline(p, it=3, closed=False):
    """Chaikin ile yumusatma."""
    p = np.array(p, float)
    for _ in range(it):
        q = np.concatenate([p, p[:1]]) if closed else p
        c = np.stack([q[:-1] * .75 + q[1:] * .25, q[:-1] * .25 + q[1:] * .75], 1).reshape(-1, p.shape[1])
        p = c if closed else np.concatenate([p[:1], c, p[-1:]])
    return p


def keys(tab, n):
    """Anahtar satirlari (ilk sutun t) Catmull-Rom ile n satira cikarir."""
    k = np.asarray(tab, float); t = np.linspace(k[0, 0], k[-1, 0], n); i = np.clip(np.searchsorted(k[:, 0], t, "right") - 1, 0, len(k) - 2)
    d = np.gradient(k, k[:, 0], axis=0); h = (k[i + 1, 0] - k[i, 0])[:, None]; s = ((t - k[i, 0]) / h[:, 0])[:, None]
    out = (2 * s ** 3 - 3 * s ** 2 + 1) * k[i] + (s ** 3 - 2 * s ** 2 + s) * h * d[i] + (-2 * s ** 3 + 3 * s ** 2) * k[i + 1] + (s ** 3 - s ** 2) * h * d[i + 1]
    out[:, 0] = t; return out


class Model:
    def __init__(self, name):
        self.name, self.parts = name, []

    # --- temel ---
    def add(self, mat, P, UV, F, M=None, dec=None, wear=1.0, tint=1.0):
        P = np.asarray(P, float)
        area = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1); F = F[area > 1e-7]
        vol = np.einsum("ij,ij->i", P[F[:, 0]] - P.mean(0), np.cross(P[F[:, 1]] - P.mean(0), P[F[:, 2]] - P.mean(0))).sum()
        if M is not None:
            P = apply(M, P); vol *= np.sign(np.linalg.det(M[:3, :3]))
        if vol < 0: F = F[:, ::-1]
        D = np.tile(NO_DECAL, (len(P), 1)) if dec is None else np.asarray(dec(P) if callable(dec) else dec, float)
        self.parts.append(dict(mat=mat, P=P, UV=np.asarray(UV, float), F=F, D=np.broadcast_to(D, (len(P), 2)), wear=wear, tint=tint))

    def loft(self, mat, L, M=None, caps=(True, True), ring=False, uv=1.0, **kw):
        """Ayni sayida noktali kapali halkalari birbirine baglar. ring: son halka ilkine baglanir."""
        L = np.asarray(L, float)
        if ring: L = np.concatenate([L, L[:1]])
        ns, n = L.shape[:2]; X = np.concatenate([L, L[:, :1]], 1); n1 = n + 1
        per = np.linalg.norm(np.diff(X, axis=1), axis=2); u = np.r_[0, np.cumsum(per[per.sum(1).argmax()])] * uv / 100
        v = np.r_[0, np.cumsum(np.linalg.norm(np.diff(X, axis=0), axis=2).mean(1))] * uv / 100
        P = [X.reshape(-1, 3)]; UV = [np.stack(np.meshgrid(u, v), -1).reshape(-1, 2)]
        a = (np.arange(ns - 1)[:, None] * n1 + np.arange(n)).ravel()
        F = [np.stack([a, a + 1, a + n1 + 1], 1), np.stack([a, a + n1 + 1, a + n1], 1)]; base = ns * n1
        for on, r, flip in ((caps[0] and not ring, L[0], True), (caps[1] and not ring, L[-1], False)):
            if not on: continue
            c = r.mean(0); rad = np.linalg.norm(r - c, axis=1)
            if rad.max() < .02: continue
            q = r - c; nrm = np.cross(q, np.roll(q, -1, 0)).sum(0); nrm /= np.linalg.norm(nrm) + 1e-12
            ax = np.array([1., 0, 0]) if abs(nrm[0]) < .8 else np.array([0, 1., 0]); ax -= nrm * ax.dot(nrm); ax /= np.linalg.norm(ax); ay = np.cross(nrm, ax)
            sup = np.clip(1 - 1.0 / max(rad.mean(), 1e-6), .5, .97); rows = [1, sup] + [k for k in np.linspace(sup, 0, max(2, int(rad.max() / 3) + 1))[1:-1]]
            C = np.concatenate([c + q * k for k in rows] + [c[None]]); m = len(rows); i = np.arange(n); j = (i + 1) % n; f = []
            for k in range(m - 1):
                f += [np.stack([k * n + i, k * n + j, (k + 1) * n + j], 1), np.stack([k * n + i, (k + 1) * n + j, (k + 1) * n + i], 1)]
            f.append(np.stack([(m - 1) * n + i, (m - 1) * n + j, np.full(n, m * n)], 1)); f = np.concatenate(f)
            P.append(C); UV.append(np.stack([C @ ax, C @ ay], 1) * uv / 100); F.append((f[:, ::-1] if flip else f) + base); base += len(C)
        self.add(mat, np.concatenate(P), np.concatenate(UV), np.concatenate(F), M, **kw)

    # --- hazir sekiller ---
    def extrude(self, mat, o, z0, z1, b=.4, M=None, seg=3, step=6.0, **kw):
        """2B kesiti z0..z1 arasinda uzatir, alt ve ust kenari pahlar."""
        t = np.linspace(0, np.pi / 2, seg + 1); h = z1 - z0; b = min(b, h * .49); sup = min(.9, max(0, h / 2 - b) * .8)
        prof = [(b * (1 - np.sin(a)), z0 + b * (1 - np.cos(a))) for a in t]
        lo, hi = z0 + b + sup, z1 - b - sup
        if sup > .05: prof += [(0, z) for z in np.linspace(lo, hi, max(1, int((hi - lo) / step)) + 1)]
        prof += [(b * (1 - np.sin(a)), z1 - b * (1 - np.cos(a))) for a in t[::-1]]
        self.loft(mat, [lift(inset(o, d) if d > 1e-9 else o, z) for d, z in prof], M, **kw)

    def frame(self, mat, o, i, z0, z1, b=.4, M=None, seg=3, mid=2, **kw):
        """Delikli plaka: o dis, i ic kesit (ayni sayida nokta)."""
        t = np.linspace(0, np.pi / 2, seg + 1); L = []; h = z1 - z0; b = min(b, h * .49)
        q = lambda a: (b * (1 - np.sin(a)), b * (1 - np.cos(a)))
        L += [lift(inset(o, q(a)[0]), z0 + q(a)[1]) for a in t] + [lift(inset(o, q(a)[0]), z1 - q(a)[1]) for a in t[::-1]]
        A, B = L[-1], lift(inset(i, -b), z1); w = np.linalg.norm(A - B, axis=1).mean(); s = np.clip(.9 / w, .02, .3)
        ks = np.r_[s, np.linspace(s, 1 - s, mid + 1)[1:]]
        L += [A * (1 - k) + B * k for k in ks]
        L += [lift(inset(i, -q(a)[0]), z1 - q(a)[1]) for a in t] + [lift(inset(i, -q(a)[0]), z0 + q(a)[1]) for a in t[::-1]]
        A, B = L[-1], L[0]; L += [A * (1 - k) + B * k for k in ks]
        self.loft(mat, L, M, ring=True, **kw)

    def rbox(self, mat, sx, sy, sz, M=None, b=.5, rc=None, step=4.0, **kw):
        """Merkezi orijinde pahli kutu."""
        self.extrude(mat, rrect(sx, sy, max(rc or b, b * 1.05), 4, step), -sz / 2, sz / 2, b, M, **kw)

    def lathe(self, mat, prof, M=None, n=48, r=.3, fn=None, closed=False, step=3.0, **kw):
        """(yaricap, z) profilini Z ekseni etrafinda dondurur. fn(aci, z) yaricap carpani."""
        p = fillet(prof, r, 4, closed=closed, step=step); t = np.arange(n) / n * TAU
        k = np.ones((len(p), n)) if fn is None else np.stack([np.broadcast_to(fn(t, z), n) for z in p[:, 1]])
        L = np.stack([p[:, :1] * np.cos(t) * k, p[:, :1] * np.sin(t) * k, np.broadcast_to(p[:, 1:], (len(p), n))], -1)
        self.loft(mat, L, M, caps=(False, False), ring=closed, **kw)

    def sweep(self, mat, path, sec, M=None, up=(0, 0, 1), closed=False, scale=None, **kw):
        """2B kesiti yol boyunca tasir (burkulma yok)."""
        C = np.asarray(path, float); D = (np.roll(C, -1, 0) - np.roll(C, 1, 0)) if closed else np.gradient(C, axis=0)
        D /= np.linalg.norm(D, axis=1, keepdims=True); up = np.array(up, float); n = up - D[0] * up.dot(D[0])
        if np.linalg.norm(n) < .1: n = np.cross(D[0], (1, 0, 0) if abs(D[0][0]) < .8 else (0, 1, 0))
        L = []
        for i, (c, d) in enumerate(zip(C, D)):
            n = n - d * n.dot(d); n /= np.linalg.norm(n); s = sec if scale is None else sec * scale[i]
            L.append(c + s[:, :1] * np.cross(n, d) + s[:, 1:] * n)
        self.loft(mat, L, M, ring=closed, **kw)

    def tube(self, mat, path, r, M=None, n=14, it=3, step=1.5, closed=False, rfn=None, **kw):
        """Yuvarlak boru/kablo. rfn(s) = yol uzunluguna gore yaricap carpani."""
        p = spline(path, it, closed) if it else np.asarray(path, float); q = np.concatenate([p, p[:1]]) if closed else p
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]; k = np.linspace(0, s[-1], max(3, int(s[-1] / step)) + 1)
        C = np.stack([np.interp(k, s, q[:, i]) for i in range(3)], 1); scale = np.ones(len(k)) if rfn is None else rfn(k)
        if closed: C, scale = C[:-1], scale[:-1]
        elif rfn is None:                                                       # yuvarlatilmis uclar
            e = min(r * .35, s[-1] * .2); C = np.concatenate([C[:1], C[:1] + (C[1] - C[0]) / np.linalg.norm(C[1] - C[0]) * e, C[1:-1], C[-1:] - (C[-1] - C[-2]) / np.linalg.norm(C[-1] - C[-2]) * e, C[-1:]])
            scale = np.r_[.7, 1, scale[1:-1], 1, .7]
        self.sweep(mat, C, circle(r, n), M, closed=closed, scale=scale, **kw)

    def bolt(self, pos, d, s=1.0, mat="Steel", washer=True, M=None, rot=17.0):
        """Alti kose basli civata; s = basin yaricapi."""
        m = face(pos, d) @ R("z", rot); m = m if M is None else M @ m; z = 0
        if washer: self.lathe(mat, [(0, 0), (s * 1.5, 0), (s * 1.5, s * .22), (0, s * .22)], m, 20, s * .08); z = s * .2
        hexa = fillet(ngon(s * .95, 6), s * .12, 2, step=9, support=9)
        self.extrude(mat, hexa, z, z + s * .75, s * .14, m, seg=2)
        self.lathe(mat, [(0, z), (s * .55, z), (s * .55, z + s * 1.05), (0, z + s * 1.05)], m, 14, s * .12)

    def weld(self, path, r=.45, M=None, mat="Dark", closed=False):
        """Kaynak dikisi: tirtikli ince boru."""
        self.tube(mat, path, r, M, 8, 0 if closed else 1, .28, closed, rfn=lambda s: 1 + .16 * np.sin(s * TAU / .9))

    def merge(self, other, M=None):
        for p in other.parts:
            q = dict(p)
            if M is not None: q["P"] = apply(M, p["P"])
            self.parts.append(q)
        return self


# --- koselere yazilan bilgiler ---
def finish(model, around=()):
    """Parcalari birlestirir; normal, kenar asinmasi ve golge hesaplar. around: golge yapan komsu modeller."""
    slots = list(dict.fromkeys(p["mat"] for p in model.parts)); out = []; base = 0; wbase = 0
    for p in model.parts:
        P, F = p["P"], p["F"]; _, w = np.unique(np.round(P * 500).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); m = w.max() + 1
        Pw = np.zeros((m, 3)); Pw[w] = P; fw = w[F]; N = np.zeros((m, 3)); fn = np.cross(Pw[fw[:, 1]] - Pw[fw[:, 0]], Pw[fw[:, 2]] - Pw[fw[:, 0]])
        for i in range(3): np.add.at(N, fw[:, i], fn)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        E = np.concatenate([fw[:, [0, 1]], fw[:, [1, 2]], fw[:, [2, 0]]]); E = np.concatenate([E, E[:, ::-1]]); d = Pw[E[:, 1]] - Pw[E[:, 0]]
        k = ((N[E[:, 1]] - N[E[:, 0]]) * d).sum(1) / np.maximum((d ** 2).sum(1), 1e-6); K = np.zeros(m); np.maximum.at(K, E[:, 0], k)
        edge = np.clip(K * .55, 0, 1); cnt = np.bincount(E[:, 0], minlength=m); edge = np.maximum(edge, np.bincount(E[:, 0], edge[E[:, 1]], m) / np.maximum(cnt, 1) * .9)
        out.append(dict(P=Pw, N=N, F=fw + wbase, C=F + base, UV=p["UV"], D=p["D"], w=w + wbase, edge=np.clip(edge * p["wear"], 0, 1), E=E + wbase,
                        mat=np.full(len(F), slots.index(p["mat"])), wood=np.full(m, p["mat"] == "Wood"), tint=np.full(m, p["tint"], float))); base += len(P); wbase += m
    g = lambda k: np.concatenate([o[k] for o in out]); P, N, F, w = g("P"), g("N"), g("F"), g("w"); ao = occlusion(P, N, F, around); E = g("E"); cnt = np.maximum(np.bincount(E[:, 0], minlength=len(P)), 1)
    for _ in range(2): ao = .4 * ao + .6 * np.bincount(E[:, 0], ao[E[:, 1]], len(P)) / cnt
    edge, wood = g("edge"), g("wood"); a = np.where(wood, 0, edge); b = np.where(wood, g("tint") * (.35 + .65 * ao) * (1 + .25 * edge), ao)
    return dict(name=model.name, slots=slots, P=P, N=N, F=F, corner=g("C"), UV0=g("UV"), UV1=np.stack([a, b], 1)[w], UV2=g("D"), w=w, mat=g("mat"), ao=ao, edge=edge)


def occlusion(P, N, F, around=(), h=1.0, reach=22.0, rays=72):
    """Voksel uzerinde isin yuruterek girinti golgesi (1 = acik, 0 = kapali)."""
    rng = np.random.default_rng(3); tri = [P[F]] + [m[0][m[1]] for m in around]; tri = np.concatenate(tri)
    lo, hi = P.min(0) - reach - 2, P.max(0) + reach + 2; dim = np.ceil((hi - lo) / h).astype(int); occ = np.zeros(dim + 1, bool)
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) / 2; idx = np.repeat(np.arange(len(tri)), np.ceil(area / h ** 2 * 6).astype(int) + 1)
    a, b = rng.random((2, len(idx))); s = a + b > 1; a[s], b[s] = 1 - a[s], 1 - b[s]; t = tri[idx]
    q = np.floor((t[:, 0] + (t[:, 1] - t[:, 0]) * a[:, None] + (t[:, 2] - t[:, 0]) * b[:, None] - lo) / h).astype(int)
    q = q[((q >= 0) & (q < dim)).all(1)]; occ[tuple(q.T)] = True
    i = np.arange(rays) + .5; z = 1 - 2 * i / rays; ph = i * 2.399963; D = np.stack([np.sqrt(1 - z * z) * np.cos(ph), np.sqrt(1 - z * z) * np.sin(ph), z], 1)
    num, den = np.zeros(len(P)), np.zeros(len(P)); O = (P + N * 1.5 * h - lo) / h; steps = np.r_[np.arange(.6, 6, 1), np.arange(6.5, reach, 1.7)]
    for d in D:
        c = N @ d; v = np.nonzero(c > .08)[0]; den[v] += c[v]; live = v
        for s in steps:
            q = (O[live] + d * s).astype(int); hit = occ[tuple(q.T)]; num[live[hit]] += c[live[hit]] * (1 - s / reach); live = live[~hit]
    return np.clip(1 - 1.15 * num / np.maximum(den, 1e-6), 0, 1)


# --- FBX (binary 7.4) ---
class _L(int): pass
class _Raw(bytes): pass


def _prop(v):
    if isinstance(v, _L): return b"L" + struct.pack("<q", v)
    if isinstance(v, int): return b"I" + struct.pack("<i", v)
    if isinstance(v, float): return b"D" + struct.pack("<d", v)
    if isinstance(v, _Raw): return b"R" + struct.pack("<I", len(v)) + v
    if isinstance(v, (str, bytes)):
        v = v.encode() if isinstance(v, str) else v; return b"S" + struct.pack("<I", len(v)) + v
    a = np.asarray(v); t, d = (b"d", "<f8") if a.dtype.kind == "f" else (b"i", "<i4"); z = zlib.compress(a.astype(d).tobytes(), 3)
    return t + struct.pack("<III", a.size, 1, len(z)) + z


def _node(pos, name, props=(), kids=()):
    pr = b"".join(_prop(p) for p in props); head = 13 + len(name); body = b""
    for k in kids: body += _node(pos + head + len(pr) + len(body), *k)
    if kids or not props: body += bytes(13)
    return struct.pack("<IIIB", pos + head + len(pr) + len(body), len(props), len(pr), len(name)) + name.encode() + pr + body


def write_fbx(f, path):
    name, mats, F, corner = f["name"], f["slots"], f["F"], f["corner"].ravel(); poly = F.ravel().copy(); poly[2::3] = ~poly[2::3]; me = "modkit.py"
    layer = lambda kind, i, mapping, ref, *arr, n="": (kind, (i,), [("Version", (101,)), ("Name", (n,)), ("MappingInformationType", (mapping,)), ("ReferenceInformationType", (ref,))] + [(a, (b,)) for a, b in arr])
    P70 = lambda *rows: ("Properties70", (), [("P", r) for r in rows]); GEO, MODEL = _L(1001), _L(1002)
    flip = lambda t: np.stack([t[:, 0], 1 - t[:, 1]], 1).ravel()
    uvs = [layer("LayerElementUV", i, "ByPolygonVertex", "IndexToDirect", ("UV", flip(f[k])), ("UVIndex", corner), n=k) for i, k in enumerate(("UV0", "UV1", "UV2"))]
    first = ("Layer", (0,), [("Version", (100,))] + [("LayerElement", (), [("Type", (t,)), ("TypedIndex", (0,))]) for t in ("LayerElementNormal", "LayerElementUV", "LayerElementSmoothing", "LayerElementMaterial")])
    rest = [("Layer", (i,), [("Version", (100,)), ("LayerElement", (), [("Type", ("LayerElementUV",)), ("TypedIndex", (i,))])]) for i in (1, 2)]
    geo = [("Vertices", (f["P"].ravel(),)), ("PolygonVertexIndex", (poly,)), ("GeometryVersion", (124,)), layer("LayerElementNormal", 0, "ByPolygonVertex", "Direct", ("Normals", f["N"][F.ravel()].ravel())), *uvs,
           layer("LayerElementSmoothing", 0, "ByPolygon", "Direct", ("Smoothing", np.ones(len(F), int))), layer("LayerElementMaterial", 0, "ByPolygon", "IndexToDirect", ("Materials", f["mat"])), first, *rest]
    integer = lambda n, v: (n, "int", "Integer", "", v)
    tree = [("FBXHeaderExtension", (), [("FBXHeaderVersion", (1003,)), ("FBXVersion", (7400,)), ("EncryptionType", (0,)),
                ("CreationTimeStamp", (), [("Version", (1000,)), ("Year", (1970,)), ("Month", (1,)), ("Day", (1,)), ("Hour", (10,)), ("Minute", (0,)), ("Second", (0,)), ("Millisecond", (0,))]), ("Creator", (me,))]),
            ("FileId", (_Raw.fromhex("28b32aebb624ccc2bfc8b02aa92bfcf1"),)), ("CreationTime", ("1970-01-01 10:00:00:000",)), ("Creator", (me,)),
            ("GlobalSettings", (), [("Version", (1000,)), P70(integer("UpAxis", 2), integer("UpAxisSign", 1), integer("FrontAxis", 1), integer("FrontAxisSign", -1), integer("CoordAxis", 0), integer("CoordAxisSign", 1), ("UnitScaleFactor", "double", "Number", "", 1.0))]),
            ("Documents", (), [("Count", (1,)), ("Document", (_L(9001), "", "Scene"), [("RootNode", (_L(0),))])]), ("References", ()),
            ("Definitions", (), [("Version", (100,)), ("Count", (2 + len(mats),))] + [("ObjectType", (t,), [("Count", (c,))]) for t, c in (("Geometry", 1), ("Model", 1), ("Material", len(mats)))]),
            ("Objects", (), [("Geometry", (GEO, name.encode() + b"\0\1Geometry", "Mesh"), geo), ("Model", (MODEL, name.encode() + b"\0\1Model", "Mesh"), [("Version", (232,)), P70(("Lcl Scaling", "Lcl Scaling", "", "A", 1.0, 1.0, 1.0))])]
                + [("Material", (_L(2000 + i), m.encode() + b"\0\1Material", ""), [("Version", (102,)), ("ShadingModel", ("lambert",)), P70(("DiffuseColor", "Color", "", "A", .5, .5, .5))]) for i, m in enumerate(mats)]),
            ("Connections", (), [("C", ("OO", MODEL, _L(0))), ("C", ("OO", GEO, MODEL))] + [("C", ("OO", _L(2000 + i), MODEL)) for i in range(len(mats))])]
    out = b"Kaydara FBX Binary  \0\x1a\0" + struct.pack("<I", 7400)
    for n in tree: out += _node(len(out), *n)
    out += bytes(13) + bytes.fromhex("fabcab09d0c8d466b176fb831cf7267e") + bytes(4)
    out += bytes(16 - len(out) % 16) + struct.pack("<I", 7400) + bytes(120) + bytes.fromhex("f85a8c6adef5d97eece90ce3758f290b")
    with open(path, "wb") as fh: fh.write(out)


# --- hizli onizleme (Unreal'a gerek kalmadan bicim kontrolu) ---
def render(items, colors, az=35.0, el=22.0, size=(700, 700), decal=None, zoom=1.0, center=None):
    """items: [(finish sonucu, 4x4 konum)]. Ucgenleri noktalara boler, derinlik tamponuyla cizer."""
    W, H = size; a, e = np.radians(az), np.radians(el); f = -np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)]); r = np.cross(f, (0, 0, 1)); r /= np.linalg.norm(r); u = np.cross(r, f)
    al = np.concatenate([apply(M, m["P"]) for m, M in items]); x, y = al @ r, al @ u; s = min(W / np.ptp(x), H / np.ptp(y)) * .94 * zoom
    cx, cy = ((x.max() + x.min()) / 2, (y.max() + y.min()) / 2) if center is None else (np.dot(center, r), np.dot(center, u))
    depth = np.full(W * H, np.inf); img = np.ones((W * H, 3)) * (.30, .34, .39); rng = np.random.default_rng(1); L = -f * .35 + u * .8 - r * .45; L /= np.linalg.norm(L)
    for m, M in items:
        P, N = apply(M, m["P"]), m["N"] @ np.linalg.inv(M[:3, :3]); F, C = m["F"], m["corner"]; keep = (N[F].mean(1) @ f) < .25; F, C, mt = F[keep], C[keep], m["mat"][keep]
        t = P[F]; ar = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) / 2 * s * s; i = np.repeat(np.arange(len(F)), np.ceil(ar * 6).astype(int) + 1)
        b = rng.random((len(i), 2)); q = b.sum(1) > 1; b[q] = 1 - b[q]; w = np.column_stack([1 - b.sum(1), b])[..., None]
        p = (t[i] * w).sum(1); n = (N[F[i]] * w).sum(1); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        px, py = ((p @ r - cx) * s + W / 2).astype(int), (H / 2 - (p @ u - cy) * s).astype(int); d = p @ f; ok = (px >= 0) & (px < W) & (py >= 0) & (py < H); pix = (py * W + px)[ok]
        col = np.array([colors.get(k, (.6, .6, .6)) for k in m["slots"]])[mt[i]]; ao = (m["ao"][F[i]] * w[..., 0]).sum(1); ed = (m["edge"][F[i]] * w[..., 0]).sum(1)
        if decal is not None:
            uv = (m["UV2"][C[i]] * w).sum(1); D = decal[np.clip((uv[:, 1] * decal.shape[0]).astype(int), 0, decal.shape[0] - 1), np.clip((uv[:, 0] * decal.shape[1]).astype(int), 0, decal.shape[1] - 1)]
            g = np.array([k == "Glow" for k in m["slots"]])[mt[i]]; al2 = np.where(g, 0, D[:, 3])[:, None]; col = col * (1 - al2) + D[:, :3] * al2
        col = col * (1 - .35 * ed[:, None]) + .35 * ed[:, None] * .85; hv = L - f; hv /= np.linalg.norm(hv)
        c = col * (.28 + .85 * np.clip(n @ L, 0, 1))[:, None] * (.25 + .75 * ao[:, None]) + (.35 * np.clip(n @ hv, 0, 1) ** 40)[:, None]; c, d = c[ok], d[ok]
        o = np.argsort(-d, kind="stable"); zb = np.full(W * H, np.inf); zb[pix[o]] = d[o]; cb = np.zeros((W * H, 3)); cb[pix[o]] = c[o]; q = zb < depth; depth[q] = zb[q]; img[q] = cb[q]
    return (np.clip(img, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8).reshape(H, W, 3)
