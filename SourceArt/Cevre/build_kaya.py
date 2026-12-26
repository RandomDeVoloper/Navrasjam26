"""Kayalik seti (A13) ve fener adasi: kaya_blender.py ciktisina golge/kenar bilgisi ekler, adaya merdiven koyar.

Kullanim: python build_kaya.py <fbx_klasoru> [onizleme_klasoru] [model,model]   (ham npz dosyalari ../ham icinde)
Orijin su yuzeyi (z = 0); kayalar suyun altina iner. Dokusu uc eksenden izdusumlu (M_Kaya), UV0 kullanilmaz.
"""
from cevrekit import *

HAM = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ham")


def tas(m, ad, olcek):
    d = np.load(f"{HAM}/{ad}.npz"); P, F = d["P"].astype(float), d["F"].astype(int); m.parts.append(dict(mat="Tas", P=P, UV=P[:, :2] / 200, F=F, D=np.tile(NO_DECAL, (len(P), 1)), wear=olcek, tint=1.0, wet=np.zeros(len(P)))); return m


def ada():
    m = tas(Cevre("SM_Fener_Adasi"), "Ada", 9.0); n = 17; x0, x1, z0, z1 = 1100.0, 545.0, 30.0, 302.0; rng_ = rng
    for i in range(n):                                                     # basamaklar
        x = x0 + (x1 - x0) * i / (n - 1); z = z0 + (z1 - z0) * i / (n - 1); m.kutu("Beton", (x - 26 + rng_.uniform(-1, 1), x + 22), (-84 + rng_.uniform(-2, 2), 84 + rng_.uniform(-2, 2)), (z - 44, z + rng_.uniform(-.6, .6)), 1.8)
    m.kutu("Beton", (292, 548), (-104, 104), (262, 301), 1.8); m.kutu("Beton", (1096, 1190), (-120, 120), (-80, 24), 2.2)
    for s in (-1, 1):                                                      # demir babalar ve halat korkuluk
        T_ = [(1130, 24)] + [(x0 + (x1 - x0) * k, z0 + (z1 - z0) * k) for k in (.12, .34, .56, .78, 1.0)] + [(420, 301)]; U = []
        for x, z in T_: p = np.array([x, s * 74, z]); m.lathe("Korkuluk", [(0, -10), (4.6, -10), (4.6, .8), (2, 1.8), (2, 92), (3.4, 93), (3.4, 98), (0, 100)], T(*p), 14, .5, step=40); m.lathe("Korkuluk", [(2.0, -1.2), (3.8, -1.2), (3.8, 1.2), (2.0, 1.2)], T(*p) @ T(0, 0, 84) , 14, .3, closed=True); U.append(p + (0, 0, 84))
        for a, b in zip(U, U[1:]): t = np.linspace(0, 1, 14)[:, None]; m.halat(a + (b - a) * t - np.array([0, 0, 1.]) * 13 * (1 - (2 * t - 1) ** 2), 1.7, it=0, adim=2)
    return m


if __name__ == "__main__":
    U = dict(SM_Kaya_Ucurum=lambda: tas(Cevre("SM_Kaya_Ucurum"), "Ucurum", 9.0), SM_Kaya_Orta=lambda: tas(Cevre("SM_Kaya_Orta"), "Orta", 6.0), SM_Kaya_Deniz=lambda: tas(Cevre("SM_Kaya_Deniz"), "Deniz", 5.0), SM_Fener_Adasi=ada); U = {k: (lambda f=f, i=i: (tohum(500 + i), f())[1]) for i, (k, f) in enumerate(U.items())}
    calistir(U, dict(SM_Kaya_Ucurum=[(70, 12), (120, 20)], SM_Kaya_Orta=[(-40, 18), (140, 18)], SM_Kaya_Deniz=[(-40, 22), (140, 22)], SM_Fener_Adasi=[(-25, 18), (60, 30)]))
