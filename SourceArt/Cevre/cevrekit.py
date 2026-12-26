"""Cevre modelleri icin araclar: modkit'in ustune ahsap parcalar, buyuk olcek golge hesabi ve FBX cikisi.

Olculer cm, Z yukari, +X on. Unreal'a girerken Y isareti doner (sag el -> sol el), yazilar duz okunur.
UV kanallari:
  UV0 = texture. Dogal ahsapta M_Raft'in bekledigi olcek (Tahta 150 cm, Kiris 50 cm, Kutuk/Halat kendi olcegi), digerlerinde 100 cm = 1 karo
  UV1 = dogal ahsap ve halatta (islaklik, ton); digerlerinde (kenar asinmasi, girinti golgesi)
  UV2 = etiket atlasi (T_CevreEtiket); etiketsiz yerde atlasin saydam kosesi
"""
import os, sys
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Modules"))
from modkit import *                                                       # noqa: F401,F403
import modkit

DOGAL = {"Tahta", "Kiris", "Kutuk", "UcDamar", "Halat"}                    # M_Raft ailesi
SEAMS = np.array([146, 454, 715, 1015, 1320, 1641, 1899, 2194])           # T_RaftDeck icindeki gercek tahtalar
rng = np.random.default_rng(41)
SINIR = 450000                                                             # model basina ucgen siniri


def tohum(n):
    """Her modelin rastgeleligi kendi tohumundan gelir: biri degisince digerleri ayni kalir."""
    rng.bit_generator.state = np.random.default_rng(n).bit_generator.state; return rng


def gurultu(n, seed=None):
    """Yumusak 2B gurultu, yaklasik -1..1. n = dalga boyu (cm)."""
    g = (rng if seed is None else np.random.default_rng(seed)).uniform(-1, 1, (64, 64))

    def f(x, y=0.0):
        x, y = np.broadcast_arrays(np.asarray(x, float) / n, np.asarray(y, float) / n); xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
        s = lambda t: t * t * (3 - 2 * t); fx, fy = s(x - xi), s(y - yi); q = lambda a, b: g[(yi + b) % 64, (xi + a) % 64]
        return (q(0, 0) * (1 - fx) + q(1, 0) * fx) * (1 - fy) + (q(0, 1) * (1 - fx) + q(1, 1) * fx) * fy
    return f


def eksen(a, b, yan=None):
    """a'dan b'ye bakan cerceve: yerel Z = boy, yerel X = genislik yonu."""
    a, b = np.asarray(a, float), np.asarray(b, float); d = b - a
    if yan is None: yan = (0, 0, 1) if abs(d[2]) < np.linalg.norm(d) * .9 else (1, 0, 0)
    return face(a, d, yan), float(np.linalg.norm(d))


class Cevre(Model):
    """Model + ahsap/halat/cati parcalari. Parcalara 'wet' (islaklik fonksiyonu) eklenir."""

    adim = None                                                            # bukulecek modelde kutularin bolunme araligi

    def add(self, mat, P, UV, F, M=None, wet=0.0, **kw):
        super().add(mat, P, UV, F, M, **kw); p = self.parts[-1]
        p["wet"] = np.broadcast_to(np.asarray(wet(p["P"]) if callable(wet) else wet, float), len(p["P"]))

    def loft(self, mat, L, M=None, caps=(True, True), ring=False, uv=1.0, **kw):
        """modkit.loft, ama kapaklar uc halkadan olusur (buyuk duz yuzler icin)."""
        L = np.asarray(L, float); super().loft(mat, L, M, caps=(False, False), ring=ring, uv=uv, **kw)
        for on, r, o in ((caps[0] and not ring, L[0], L[1]), (caps[1] and not ring, L[-1], L[-2])):
            c = r.mean(0); rad = np.linalg.norm(r - c, axis=1)
            if not on or rad.max() < .02: continue
            n = len(r); i = np.arange(n); j = (i + 1) % n; k = np.clip(1 - 1.0 / rad.mean(), .5, .97); Q = np.concatenate([r, c + (r - c) * k, c[None]])
            F = np.concatenate([np.stack([i, j, n + j], 1), np.stack([i, n + j, n + i], 1), np.stack([n + i, n + j, np.full(n, 2 * n)], 1)]); nr = np.cross(r - c, np.roll(r - c, -1, 0)).sum(0); nr /= np.linalg.norm(nr) + 1e-12
            nr = nr if nr @ (c - o.mean(0)) >= 0 else -nr; ax = np.eye(3)[np.abs(nr).argmin()]; ax = ax - nr * ax.dot(nr); ax /= np.linalg.norm(ax); ay = np.cross(nr, ax)
            nw = nr if M is None else np.linalg.inv(M[:3, :3]).T @ nr; self.yuz(mat, Q, np.stack([Q @ ax, Q @ ay], 1) * uv / 100, F, nw, M, **kw)

    def bolt(self, pos, d, s=1.0, mat="Demir", washer=True, M=None, rot=17.0):
        """Alti kose civata, modkit'tekinin sade hali."""
        m = face(pos, d) @ R("z", rot); m = m if M is None else M @ m; z = 0.0
        if washer: self.loft(mat, [lift(circle(s * r, 14), q) for r, q in ((1.5, -.1), (1.5, s * .16), (1.38, s * .22))], m, caps=(False, True)); z = s * .2
        h = ngon(s * .95, 6); self.loft(mat, [lift(h * k, q) for k, q in ((1, z), (1, z + s * .58), (.86, z + s * .75))], m, caps=(False, True)); self.loft(mat, [lift(circle(s * r, 8), q) for r, q in ((.55, z + s * .7), (.5, z + s * 1.05))], m, caps=(False, True))

    # --- ahsap ---
    def tahta(self, a, b, w, t, yan=None, mat="Tahta", r=.5, tint=None, egri=1.0, wet=0.0, adim=14.0, uc=None, asinma=1.0, **kw):
        """Tek bir tahta/kalas. a->b boy, w = yerel X genisligi (yan yonu), t = kalinlik.
        Hafif egri, kenari yipranmis; uclarda damar gorunur. Dogal ahsapta UV gercek tahtanin icine oturur."""
        M, L = eksen(a, b, yan); dogal = mat in DOGAL
        tint = float(np.clip(rng.normal(.95, .14), .6, 1.3)) if tint is None else tint * float(rng.uniform(.9, 1.1))
        r = min(r, t * .42, w * .42); o = rrectn(w, t, r, 3, max(3, int(w / 5))) if dogal else rrectn(w, t, r, 2, 3)
        s = np.unique(np.concatenate([[0, .25, .9, 2.0], np.linspace(3.2, L - 3.2, max(2, int(L / adim))), [L - 2.0, L - .9, L - .25, L]])) if L > 9 else np.linspace(0, L, 4)
        uz = np.minimum(s, L - s); worn = np.exp(-uz / 1.1) * .5 * asinma                                                # uclar yuvarlanmis
        bow, cup, nick, faz = gurultu(max(60, L * .6)), rng.uniform(-.02, .05) * egri, gurultu(9), rng.uniform(0, 500)
        k = 1 - (worn * r * 1.6)[:, None] / np.array([w / 2, t / 2])[None]
        X = o[None, :, 0] * k[:, None, 0]; Y = o[None, :, 1] * k[:, None, 1]; q = o[:, 0] / (w / 2)
        X = X + nick(s[:, None] + faz, np.sign(o[:, 0])[None] * 40) * np.abs(q)[None] ** 5 * min(.35, w * .03) * asinma + bow(s + faz)[:, None] * .35 * egri
        Y = Y + (q ** 2 - .35)[None] * cup * w * .25 + bow(s + faz + 900)[:, None] * .3 * egri
        P = np.stack([X, Y, np.broadcast_to(s[:, None], X.shape)], -1); P = np.concatenate([P, P[:, :1]], 1); n1 = P.shape[1]; ns = len(s)
        per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.concatenate([o, o[:1]]), axis=0), axis=1))]
        if mat == "Tahta":                                                                                              # u boyunca damar, v tahtanin kendi seridi
            j = int(rng.integers(7)); v0, v1 = (SEAMS[j] + 14) / 2048, (SEAMS[j + 1] - 14) / 2048; ox, oy = np.append(o[:, 0], o[0, 0]), np.append(o[:, 1], o[0, 1])
            tv = np.clip(ox / w + .5, 0, 1); d = np.clip(t / 2 - np.abs(oy), 0, None) * (np.abs(ox) > w / 2 - r * 1.05); tv = np.where(tv > .5, tv - d / w, tv + d / w)
            u = rng.uniform(0, 1) + s / 150 * rng.choice([-1, 1]); UV = np.stack(np.broadcast_arrays(u[:, None], (v0 + tv * (v1 - v0))[None]), -1)
        elif dogal: UV = np.stack(np.broadcast_arrays(per[None] / 50 + rng.uniform(0, 1), s[:, None] / 50 + rng.uniform(0, 1)), -1)
        else: UV = np.stack(np.broadcast_arrays(per[None] / 100 + rng.uniform(0, 1), s[:, None] / 100 + rng.uniform(0, 1)), -1)
        i = (np.arange(ns - 1)[:, None] * n1 + np.arange(n1 - 1)).ravel(); F = np.concatenate([np.stack([i, i + 1, i + n1 + 1], 1), np.stack([i, i + n1 + 1, i + n1], 1)])
        st = tint * (1 + .10 * nick(P[..., 2] * .25 + faz, P[..., 0] * .5)) if dogal else tint
        self.add(mat, P.reshape(-1, 3), UV.reshape(-1, 2), F, M, tint=st.ravel() if dogal else st, wet=wet, **kw)
        for e, z in ((0, -1), (-1, 1)):                                                                                  # uc damarlari
            ring = P[e, :-1]; c = ring.mean(0); n = len(ring); i = np.arange(n); j = (i + 1) % n; Q = np.concatenate([ring, c + (ring - c) * .55, c[None]])
            f = np.concatenate([np.stack([i, j, n + j], 1), np.stack([i, n + j, n + i], 1), np.stack([n + i, n + j, np.full(n, 2 * n)], 1)])
            f = f if z > 0 else f[:, ::-1]; h = rng.uniform(.3, .5); uvq = np.stack([Q[:, 0] / 52 + .5, Q[:, 1] / 52 + h], 1)
            m2 = (uc or "UcDamar") if dogal else mat; self._cap(m2, Q, uvq if dogal else Q[:, :2] / 100, f, M, z, tint * .8, wet, **kw)

    def _cap(self, mat, Q, uv, f, M, z, tint, wet, **kw):
        """Kapali olmayan yuz: hacim yonu yerine normal yonu bilinir."""
        self._yuz(mat, apply(M, Q), uv, f, M[:3, 2] * z, tint, wet, **kw)

    def _yuz(self, mat, P, uv, f, yon, tint, wet, **kw):
        fn = np.cross(P[f[:, 1]] - P[f[:, 0]], P[f[:, 2]] - P[f[:, 0]]).sum(0)
        if fn @ np.asarray(yon, float) < 0: f = f[:, ::-1]
        a = np.linalg.norm(np.cross(P[f[:, 1]] - P[f[:, 0]], P[f[:, 2]] - P[f[:, 0]]), axis=1); f = f[a > 1e-7]; dec = kw.get("dec")
        D = np.tile(NO_DECAL, (len(P), 1)) if dec is None else np.asarray(dec(P) if callable(dec) else dec, float)
        self.parts.append(dict(mat=mat, P=P, UV=np.asarray(uv, float), F=f, D=np.broadcast_to(D, (len(P), 2)), wear=kw.get("wear", 1.0), tint=tint,
                               wet=np.broadcast_to(np.asarray(wet(P) if callable(wet) else wet, float), len(P))))

    def yuz(self, mat, Q, UV, F, n, M=None, **kw):
        """Acik yuzey (kapali hacim degil); n = bakmasi gereken yon."""
        P = np.asarray(Q, float) if M is None else apply(M, Q); tint = kw.pop("tint", 1.0); wet = kw.pop("wet", 0.0); self._yuz(mat, P, UV, np.asarray(F), n, tint, wet, **kw)

    def kutuk(self, a, b, r0, r1, wet=0.0, tint=None, kabuk=True, tepe=.0, n=40, adim=6.0):
        """Kabuklu yuvarlak direk; r0 altta, r1 ustte. tepe = ust ucun pahi."""
        M, L = eksen(a, b); ns = max(6, int(L / adim)); s = np.r_[np.linspace(0, L - max(tepe, 1.2), ns), L - max(tepe, 1.2) * .5, L]; th = np.linspace(0, TAU, n + 1)
        nb, nl, bd = gurultu(26), gurultu(7), gurultu(150); f = rng.uniform(0, 900); S, A = np.meshgrid(s, th, indexing="ij"); r = r0 + (r1 - r0) * S / L
        lump = nb(S + f, 9 * np.cos(A) * 2.5) + nb(S + f + 300, 9 * np.sin(A) * 2.5); rid = nl(S * .22 + f, np.minimum(A, TAU - A) * r0 * 1.0) * (1.0 if kabuk else .25)
        R0 = r * (1 + lump * .022) + rid * r0 * .025; R0[-1] -= max(tepe, .6); R0[:, -1] = R0[:, 0]
        P = np.stack([R0 * np.cos(A) + bd(S + f) * r0 * .05, R0 * np.sin(A) + bd(S + f + 500) * r0 * .05, S], -1); UV = np.stack([A / TAU * max(1, round(TAU * r0 / 95 * 2) / 2 * 2), S / 100 + f], -1) if kabuk else np.stack([A / TAU * max(1, round(TAU * r0 / 50)), S / 50 + f], -1)
        n1 = n + 1; i = (np.arange(len(s) - 1)[:, None] * n1 + np.arange(n)).ravel(); F = np.concatenate([np.stack([i, i + 1, i + n1 + 1], 1), np.stack([i, i + n1 + 1, i + n1], 1)])
        tint = rng.uniform(.8, 1.05) if tint is None else tint; self.add("Kutuk" if kabuk else "Kiris", P.reshape(-1, 3), UV.reshape(-1, 2), F, M, tint=tint, wet=wet)
        for e, z in ((0, -1), (-1, 1)):
            ring = P[e, :-1]; c = ring.mean(0); rows = [c + (ring - c) * k for k in (1, .8, .55, .3)]; Q = np.concatenate(rows + [c[None]]); Q[n:, 2] += z * gurultu(8)(Q[n:, 0] + 90, Q[n:, 1]) * .25; i = np.arange(n); j = (i + 1) % n; ff = []
            for k in range(3): ff += [np.stack([k * n + i, k * n + j, (k + 1) * n + j], 1), np.stack([k * n + i, (k + 1) * n + j, (k + 1) * n + i], 1)]
            ff.append(np.stack([3 * n + i, 3 * n + j, np.full(n, 4 * n)], 1)); self._cap("UcDamar", Q, (Q[:, :2] - c[:2]) / (2.1 * r0) + .5, np.concatenate(ff), M, z, tint * .95, wet)

    def halat(self, pts, r=1.4, tint=1.0, wet=0.0, it=3, kapali=False, adim=None):
        """Uc kollu burma halat (geometrisi de burgulu)."""
        p = spline(pts, it, kapali) if it else np.asarray(pts, float); q = np.concatenate([p, p[:1]]) if kapali else p
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]; k = np.linspace(0, s[-1], max(4, int(s[-1] / (adim or r * 1.0))) + 1); C = np.stack([np.interp(k, s, q[:, i]) for i in range(3)], 1)
        D = np.gradient(C, axis=0); D /= np.maximum(np.linalg.norm(D, axis=1, keepdims=True), 1e-9); n = np.cross(D[0], (0, 0, 1.)); n = n if np.linalg.norm(n) > .1 else np.cross(D[0], (1., 0, 0)); N = np.zeros_like(C)
        for i in range(len(C)): n = n - D[i] * n.dot(D[i]); n /= np.linalg.norm(n); N[i] = n
        B = np.cross(D, N); th = np.linspace(0, TAU, 13); lay = r * 7.2; R0 = r * (.86 + .15 * np.abs(np.cos((th[None] - k[:, None] / lay * TAU) * 1.5)))
        P = C[:, None] + R0[..., None] * (np.cos(th)[None, :, None] * N[:, None] + np.sin(th)[None, :, None] * B[:, None]); UV = np.stack(np.broadcast_arrays(k[:, None] / (r * 13), th[None] / TAU * 3 / 7), -1); n1 = 13
        i = (np.arange(len(C) - 1)[:, None] * n1 + np.arange(12)).ravel(); F = np.concatenate([np.stack([i, i + 1, i + n1 + 1], 1), np.stack([i, i + n1 + 1, i + n1], 1)])
        self.add("Halat", P.reshape(-1, 3), UV.reshape(-1, 2), F, tint=tint, wet=wet)

    def sarim(self, c, r, z0, tur, hr=1.4, **kw):
        """Direge sarilmis halat turlari."""
        t = np.linspace(0, tur * TAU, int(tur * 22)); f = rng.uniform(0, TAU); g = gurultu(1.7); R0 = r + hr * .85 + g(t) * .12
        self.halat(np.stack([c[0] + R0 * np.cos(t + f), c[1] + R0 * np.sin(t + f), z0 + t / TAU * hr * 2.02 + g(t + 50) * .22], 1), hr, it=0, **kw)

    def kutu(self, mat, x, y, z, b=.4, M=None, step=60.0, **kw):
        """Eksenlere paralel kutu; x, y, z = (alt, ust)."""
        c = [(a[0] + a[1]) / 2 for a in (x, y, z)]; d = np.array([a[1] - a[0] for a in (x, y, z)], float); i = int(d.argmax())      # en uzun eksen boyunca uzat: kapaklar kucuk kalir
        D = [R("y", 90), R("x", -90), np.eye(4)][i]; e = np.abs(D[:3, :3].T @ d); b = min(b, min(d) * .3); step = self.adim or step
        self.extrude(mat, rrect(e[0], e[1], b * 1.05, 2, step), -e[2] / 2, e[2] / 2, b, (T(*c) if M is None else M @ T(*c)) @ D, seg=2, step=step, **kw)

    def civi(self, pos, n=(0, 0, 1), r=.55, mat="Demir"):
        self.lathe(mat, [(0, -.2), (r, -.2), (r * .9, .12), (0, .22)], face(pos, n), 10, .05)

    def buk(self, fn):
        """Butun modeli bicimlendirir (ezik, bukulme)."""
        for p in self.parts: p["P"] = fn(p["P"])
        return self


# --- koselere yazilan bilgiler ---
def golge(P, N, tri, h, reach=20.0, rays=48):
    """Voksel uzerinde girinti golgesi; h = voksel boyu (cm), reach = voksel sayisi."""
    r = np.random.default_rng(3); pad = (reach + 3) * h; lo, hi = P.min(0) - pad, P.max(0) + pad; dim = np.ceil((hi - lo) / h).astype(int) + 1; occ = np.zeros(dim, bool)
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) / 2; idx = np.repeat(np.arange(len(tri)), np.minimum(np.ceil(area / h ** 2 * 5).astype(int) + 1, 400000))
    for part in np.array_split(idx, max(1, len(idx) // 3000000)):
        a, b = r.random((2, len(part))); s = a + b > 1; a[s], b[s] = 1 - a[s], 1 - b[s]; t = tri[part]; q = np.floor((t[:, 0] + (t[:, 1] - t[:, 0]) * a[:, None] + (t[:, 2] - t[:, 0]) * b[:, None] - lo) / h).astype(int)
        q = q[((q >= 0) & (q < dim)).all(1)]; occ[tuple(q.T)] = True
    i = np.arange(rays) + .5; z = 1 - 2 * i / rays; ph = i * 2.399963; D = np.stack([np.sqrt(1 - z * z) * np.cos(ph), np.sqrt(1 - z * z) * np.sin(ph), z], 1); num, den = np.zeros(len(P)), np.zeros(len(P))
    O = (P + N * 1.6 * h - lo) / h; steps = np.r_[np.arange(.6, 6, 1), np.arange(6.5, reach, 2.0)]; occ = occ.ravel(); st = np.array([dim[1] * dim[2], dim[2], 1])
    for d in D:
        c = N @ d; v = np.nonzero(c > .08)[0]; den[v] += c[v]
        for s in steps:
            hit = occ[(O[v] + d * s).astype(int) @ st]; k = v[hit]; num[k] += c[k] * (1 - s / reach); v = v[~hit]
    return np.clip(1 - 1.15 * num / np.maximum(den, 1e-6), 0, 1)


def bitir(m, h=None, around=()):
    """modkit.finish'in cevre surumu: dogal ahsap icin (islaklik, ton), digerleri icin (asinma, golge)."""
    slots = list(dict.fromkeys(p["mat"] for p in m.parts)); out = []; base = wbase = 0
    for p in m.parts:
        P, F = p["P"], p["F"]; _, w = np.unique(np.round(P * 200).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); n = w.max() + 1; Pw = np.zeros((n, 3)); Pw[w] = P; fw = w[F]
        ok = (fw[:, 0] != fw[:, 1]) & (fw[:, 1] != fw[:, 2]) & (fw[:, 0] != fw[:, 2]); fw, F = fw[ok], F[ok]; N = np.zeros((n, 3)); fn = np.cross(Pw[fw[:, 1]] - Pw[fw[:, 0]], Pw[fw[:, 2]] - Pw[fw[:, 0]])
        for i in range(3): np.add.at(N, fw[:, i], fn)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12); E = np.concatenate([fw[:, [0, 1]], fw[:, [1, 2]], fw[:, [2, 0]]]); E = np.concatenate([E, E[:, ::-1]]); d = Pw[E[:, 1]] - Pw[E[:, 0]]
        k = ((N[E[:, 1]] - N[E[:, 0]]) * d).sum(1) / np.maximum((d ** 2).sum(1), 1e-6); K = np.zeros(n); np.maximum.at(K, E[:, 0], k); edge = np.clip(K * .55, 0, 1); cnt = np.bincount(E[:, 0], minlength=n)
        edge = np.maximum(edge, np.bincount(E[:, 0], edge[E[:, 1]], n) / np.maximum(cnt, 1) * .9); ti = np.zeros(n); ti[w] = p["tint"]; we = np.zeros(n); we[w] = p.get("wet", 0.0)
        out.append(dict(P=Pw, N=N, F=fw + wbase, C=F + base, UV=p["UV"], D=p["D"], w=w + wbase, edge=np.clip(edge * p["wear"], 0, 1), E=E + wbase, mat=np.full(len(F), slots.index(p["mat"])), wood=np.full(n, p["mat"] in DOGAL), tint=ti, wet=we)); base += len(P); wbase += n
    g = lambda k: np.concatenate([o[k] for o in out]); P, N, F, w = g("P"), g("N"), g("F"), g("w"); h = h or max(1.0, (np.prod(np.ptp(P, 0) + 40) / 9e6) ** (1 / 3)); tri = np.concatenate([P[F]] + [a["P"][a["F"]] for a in around])
    ao = golge(P, N, tri, h); E = g("E"); cnt = np.maximum(np.bincount(E[:, 0], minlength=len(P)), 1); ao = .4 * ao + .6 * np.bincount(E[:, 0], ao[E[:, 1]], len(P)) / cnt
    edge, wood = g("edge"), g("wood"); a = np.where(wood, np.clip(g("wet"), 0, 1), edge); b = np.where(wood, g("tint") * (.32 + .68 * ao) * (1 + .22 * edge), ao)
    return dict(name=m.name, slots=slots, P=P, N=N, F=F, corner=g("C"), UV0=g("UV"), UV1=np.stack([a, b], 1)[w], UV2=g("D"), w=w, mat=g("mat"), ao=ao, edge=edge)


# --- onizleme ---
RENK = dict(Siva=(.70, .69, .64), SivaK=(.45, .035, .025), Korkuluk=(.05, .06, .065), Mercek=(.55, .75, .70), CamSaydam=(.5, .65, .7), Beton=(.36, .35, .33), Tahta=(.30, .23, .16), Kiris=(.24, .17, .11), Kutuk=(.12, .08, .055), UcDamar=(.42, .30, .18), Halat=(.45, .36, .22), Demir=(.10, .09, .085), Galvaniz=(.45, .47, .48), Boya=(.42, .10, .05), BoyaB=(.04, .28, .26), Beyaz=(.68, .67, .62), Kirmizi=(.45, .03, .02),
            Siyah=(.02, .02, .022), Cam=(.03, .05, .06), Lastik=(.03, .03, .03), Isik=(1., .75, .35), Kumas=(.5, .05, .06), KumasB=(.7, .66, .58), Tas=(.27, .27, .26), Sac=(.40, .42, .43), Pirinc=(.6, .4, .13), Ag=(.10, .22, .20), Samandira=(.75, .20, .03), Sari=(.7, .4, .03), Balik=(.35, .40, .42), Duvar=(.05, .27, .26), Kapi=(.36, .07, .04))


def ciz(m, az=35.0, el=22.0, zoom=1.0, center=None, size=(640, 540), etiketler=None):
    """Derinlik tamponlu hizli onizleme; ucgenler parca parca islendigi icin az bellek ister."""
    W, H = size; a, e = np.radians(az), np.radians(el); f = -np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)]); r = np.cross(f, (0, 0, 1)); r /= np.linalg.norm(r); u = np.cross(r, f); P, N = m["P"], m["N"]
    x, y = P @ r, P @ u; s = min(W / np.ptp(x), H / np.ptp(y)) * .94 * zoom; cx, cy = ((x.max() + x.min()) / 2, (y.max() + y.min()) / 2) if center is None else (np.dot(center, r), np.dot(center, u)); X = np.stack([(x - cx) * s + W / 2, H / 2 - (y - cy) * s, P @ f], 1)
    F, C, mt = m["F"], m["corner"], m["mat"]; T3 = X[F]; k = (N[F].mean(1) @ f < .3) & (T3[..., 0].max(1) > 0) & (T3[..., 0].min(1) < W) & (T3[..., 1].max(1) > 0) & (T3[..., 1].min(1) < H); F, C, mt, T3 = F[k], C[k], mt[k], T3[k]
    zb = np.full(W * H, np.inf, np.float32); img = np.ones((W * H, 3), np.float32) * (.30, .34, .39); L = -f * .35 + u * .8 - r * .45; L /= np.linalg.norm(L); rg = np.random.default_rng(1); col = np.array([RENK.get(k, (.6, .6, .6)) for k in m["slots"]]); hv = L - f; hv /= np.linalg.norm(hv)
    n = np.ceil(np.abs((T3[:, 1, 0] - T3[:, 0, 0]) * (T3[:, 2, 1] - T3[:, 0, 1]) - (T3[:, 1, 1] - T3[:, 0, 1]) * (T3[:, 2, 0] - T3[:, 0, 0])) * 2.6).astype(int) + 1; cut = np.searchsorted(np.cumsum(n), np.arange(1, n.sum() // 400000 + 1) * 400000)
    for part in np.split(np.arange(len(F)), cut):
        i = np.repeat(part, n[part]); b = rg.random((len(i), 2)); q = b.sum(1) > 1; b[q] = 1 - b[q]; w = np.column_stack([1 - b.sum(1), b])[..., None]; p = (T3[i] * w).sum(1); px, py = p[:, 0].astype(int), p[:, 1].astype(int); ok = (p[:, 0] >= 0) & (px < W) & (p[:, 1] >= 0) & (py < H); i, w, p = i[ok], w[ok], p[ok]; pix = py[ok] * W + px[ok]
        o = np.argsort(-p[:, 2], kind="stable"); i, w, p, pix = i[o], w[o], p[o], pix[o]; t = np.full(W * H, -1); t[pix] = np.arange(len(pix)); v = np.nonzero(t >= 0)[0]; v = v[p[t[v], 2] < zb[v]]; j = t[v]; i, w = i[j], w[j]; zb[v] = p[j, 2]
        nn = (N[F[i]] * w).sum(1); nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9); ao = (m["ao"][F[i]] * w[..., 0]).sum(1); ed = (m["edge"][F[i]] * w[..., 0]).sum(1)[:, None]; c = col[mt[i]]
        if etiketler is not None: uv = (m["UV2"][C[i]] * w).sum(1); D = etiketler[np.clip((uv[:, 1] * etiketler.shape[0]).astype(int), 0, etiketler.shape[0] - 1), np.clip((uv[:, 0] * etiketler.shape[1]).astype(int), 0, etiketler.shape[1] - 1)]; c = c * (1 - D[:, 3:]) + D[:, :3] * D[:, 3:]
        c = c * (1 - .3 * ed) + .25 * ed; img[v] = c * (.28 + .85 * np.clip(nn @ L, 0, 1))[:, None] * (.25 + .75 * ao[:, None]) + (.25 * np.clip(nn @ hv, 0, 1) ** 40)[:, None]
    return (np.clip(img, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8).reshape(H, W, 3)


def calistir(uret, setler, tohum0=100):
    """Komut satiri: <cikti_klasoru> [onizleme_klasoru] [model,model]"""
    from PIL import Image
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); on = sys.argv[2] if len(sys.argv) > 2 else None; sec = sys.argv[3].split(",") if len(sys.argv) > 3 else list(uret); done = {}
    for n in sec:
        m = uret[n](); u = sum(len(p["F"]) for p in m.parts); assert u < SINIR, f"{n}: {u} ucgen, sinir {SINIR}"; f = done[n] = bitir(m); write_fbx(f, f"{out}/{n}.fbx"); lo, hi = f["P"].min(0), f["P"].max(0)
        print(f"{n:26s} ucgen {len(f['F']):7d}  boyut {np.round(hi - lo).astype(int)}  alt {lo[2]:.0f} ust {hi[2]:.0f}  {f['slots']}", flush=True)
    if on:
        os.makedirs(on, exist_ok=True); yol = os.path.join(out, "..", "tex", "T_CevreEtiket.png"); et = None
        if os.path.exists(yol): et = np.asarray(Image.open(yol).convert("RGBA").resize((1024, 1024))).astype(np.float32) / 255; et[..., :3] **= 2.2
        for n in sec:
            v = setler.get(n, [(-40, 22), (140, 18)]); im = [Image.fromarray(ciz(done[n], *k, etiketler=et)) for k in v]
            o = Image.new("RGB", (640 * min(2, len(im)), 540 * ((len(im) + 1) // 2))); [o.paste(k, (i % 2 * 640, i // 2 * 540)) for i, k in enumerate(im)]; o.save(f"{on}/{n}.jpg", quality=88)
