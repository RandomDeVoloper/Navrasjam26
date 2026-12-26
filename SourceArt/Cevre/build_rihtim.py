"""Beton rihtim modulu: konteyner ve atolyenin ustunde durdugu 800 x 600 parca; kaziklar suya iner.

Kullanim: python build_rihtim.py <fbx_klasoru> [onizleme_klasoru]
Orijin ust yuzun ortasi (z = 0). Deniz tarafi -Y: celik kose, lastik usturmaca ve baba yalniz o kenarda.
"""
from cevrekit import *


def rihtim(on=True):
    m = Cevre("SM_Rihtim_On" if on else "SM_Rihtim"); d = .6; y0 = -286 if on else -300 + d
    m.kutu("Beton", (-400 + d, 400 - d), (y0, 300 - d), (-46, 0), 1.6); [m.kutu("Beton", (-400, 400), (y - 26, y + 26), (-92, -44), 2.0) for y in (-210, 0, 210)]
    for x in (-270, 0, 270):
        for y in (-210, 0, 210): m.lathe("Beton", [(0, -330), (24, -330), (24, -90), (0, -90)], T(x, y, 0), 28, 1.0, step=30)
    if not on: return m
    m.kutu("Beton", (-400 + d, 400 - d), (-300, -284), (-74, -1.0), 1.4); m.kutu("Demir", (-399, 399), (-301.6, -276), (-1.4, .8), .4); m.kutu("Demir", (-399, 399), (-302, -300), (-24, .8), .4)                # on perde + kose celigi
    [m.bolt((x, -302, -14), (0, -1, 0), 1.3) for x in np.arange(-370, 371, 74)]
    for x in (-250, 20, 285):                                              # zincir yerine halatla asili lastikler
        M = face((x, -314, -52), (0, -1, 0), (0, 0, 1)) @ R("z", x); m.lathe("Lastik", [(17, -10), (31, -10.5), (34, -7), (34, 7), (31, 10.5), (17, 10), (19, 4), (19, -4)], M, 72, 2.2, closed=True, fn=lambda t, z: 1 + (np.abs(z) < 9) * .012 * np.sign(np.sin(t * 36 + z * .7)))
        for s in (-1, 1): m.halat([(x + s * 5, -292, 2), (x + s * 5, -304.5, 1), (x + s * 6, -309, -20), (x + s * 7, -314, -34)], 1.5, adim=2)
        m.lathe("Demir", [(5, -1.2), (7.6, -1.2), (7.6, 1.2), (5, 1.2)], T(x, -290, 1.6), 24, .5, closed=True)
    m.lathe("Demir", [(0, 0), (24, 0), (24, 2.4), (14, 4), (11.5, 9), (11, 26), (17, 32), (18, 38), (13, 44), (0, 46)], T(-115, -246, 0), 40, 1.6, step=8); [m.bolt((-115 + 19.5 * np.cos(a), -246 + 19.5 * np.sin(a), 2.4), (0, 0, 1), 1.4) for a in np.arange(6) * TAU / 6]
    m.sarim((-115, -246, 0), 12.6, 11, 3, 1.9); return m


if __name__ == "__main__":
    calistir(dict(SM_Rihtim_On=lambda: (tohum(600), rihtim(True))[1], SM_Rihtim=lambda: (tohum(601), rihtim(False))[1]), dict(SM_Rihtim_On=[(-60, 22), (-75, 14, 2.6, (-60, -290, -10))], SM_Rihtim=[(30, 20)]))
