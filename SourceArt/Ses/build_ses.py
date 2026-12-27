"""Oyunun mekanik ve fırtına seslerini hesaplar: python build_ses.py  ->  wav/*.wav (48 kHz, 16 bit, mono).

Döngüler tam periyodiktir (gürültü FFT ile üretilir, vuruşlar sona gelince başa sarar), o yüzden dikişsiz döner.
Harpun sesleri kaynak/ klasöründeki CC0 kayıtlardan kurulur. Motorun alt katmanı projedeki SFX_Engine kaydıdır; orta frekansları burada eklenir, yoksa küçük hoparlörde duyulmaz.
"""
import os, wave
import numpy as np

SR = 48000
KOK = os.path.dirname(os.path.abspath(__file__))
R = np.random.default_rng(26)


def sekil(n, f_dB):
    """n örneklik periyodik gürültü; f_dB frekans dizisini genlik katsayısına çevirir."""
    f = np.fft.rfftfreq(n, 1 / SR)
    s = np.fft.irfft((R.normal(size=len(f)) + 1j * R.normal(size=len(f))) * f_dB(f), n)
    return s / np.abs(s).max()


def bant(n, alt, ust, egim=0.0):
    def g(f):
        k = 1 / (1 + (alt / np.maximum(f, 1)) ** 4) / (1 + (f / ust) ** 4)
        return k * np.maximum(f, 20) ** (-egim / 2)
    return sekil(n, g)


def suz(s, alt, ust):
    """Periyodik bant süzgeci: döngüyü bozmaz."""
    f = np.fft.rfftfreq(len(s), 1 / SR)
    return np.fft.irfft(np.fft.rfft(s) / np.sqrt((1 + (alt / np.maximum(f, 1)) ** 6) * (1 + (f / ust) ** 6)), len(s))


def duzle(s, sure=0.25):
    """Yavaş ses düzeyi dalgalanmasını giderir (periyodik); döngünün tekrarı belli olmasın."""
    n = int(sure * SR); p = np.fft.irfft(np.fft.rfft(s ** 2) * np.fft.rfft(np.r_[np.ones(n) / n, np.zeros(len(s) - n)]), len(s))
    return s / np.sqrt(np.maximum(np.roll(p, -n // 2), 1e-9))


def cinla(modlar, sure, sertlik=0.0008):
    """Vurulan cisim: (Hz, sönme sn, genlik) kipleri ve vuruşun kendisi."""
    t = np.arange(int(sure * SR)) / SR
    s = sum(a * np.exp(-t / d) * np.sin(2 * np.pi * f * t + R.uniform(0, 6.28)) for f, d, a in modlar)
    return s * (1 - np.exp(-t / sertlik)) + 0.5 * R.normal(size=len(t)) * np.exp(-t / 0.003)


def ekle(hedef, s, an, kazanc=1.0):
    """s'yi hedefe an saniyesinde ekler; sona taşan kısım başa sarar."""
    i = (int(an * SR) + np.arange(len(s))) % len(hedef)
    np.add.at(hedef, i, s * kazanc)


def yumusat(s, bas=0.002, son=0.05):
    b, e = int(bas * SR), int(son * SR)
    s = s.copy(); s[:b] *= np.linspace(0, 1, b); s[-e:] *= np.linspace(1, 0, e) ** 2
    return s


def yaz(ad, s, rms_dB, tepe_dB=-3.0):
    """Etkin sesi (sessiz yerler sayılmaz) rms_dB'ye getirir; tepeleri yumuşakça sınırlar."""
    s = s - s.mean()
    ses = np.abs(s) > np.abs(s).max() * 0.02
    s = s * 10 ** (rms_dB / 20) / np.sqrt((s[ses] ** 2).mean())
    tavan = 10 ** (tepe_dB / 20)
    s = np.where(np.abs(s) > tavan * 0.7, np.sign(s) * (tavan * 0.7 + tavan * 0.3 * np.tanh((np.abs(s) - tavan * 0.7) / (tavan * 0.3))), s)
    os.makedirs(os.path.join(KOK, "wav"), exist_ok=True)
    with wave.open(os.path.join(KOK, "wav", ad + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((s * 32767).astype("<i2").tobytes())
    print(f"{ad:20s} {len(s) / SR:5.2f} sn  tepe {20 * np.log10(np.abs(s).max()):5.1f} dB")


def motor():
    n = 4 * SR
    s, tikirti = np.zeros(n), np.zeros(n)
    ates = 128  # 4 sn'de 128 ateşleme: iki silindirli küçük dıştan takma motor, ~960 devir
    for i in range(ates):
        guc = (1.0 if i % 2 else 0.8) * R.uniform(0.85, 1.1)
        ses = cinla([(88, .022, 1.0), (176, .016, .8), (330, .010, .65), (610, .007, .45), (1150, .004, .28), (2100, .002, .12)], .09, .0006)
        ekle(s, ses, (i + R.normal(0, .045)) * 4 / ates % 4, guc)
        ekle(tikirti, bant(int(.02 * SR), 1300, 5000) * np.exp(-np.arange(int(.02 * SR)) / SR / .004), (i + .4 + R.normal(0, .06)) * 4 / ates % 4, R.uniform(.3, 1.0))
    s /= np.abs(s).max()
    # Suyun içindeki egzoz: her ateşlemede açılan fokurtu.
    t = np.arange(n) / SR; darbe = np.exp(-((t * ates / 4) % 1) * 3.2)
    su = bant(n, 280, 1500, 1.0) * (.25 + darbe) * (1 + .3 * np.sin(2 * np.pi * 1.25 * t) + .2 * np.sin(2 * np.pi * 3.5 * t + 1))
    su /= np.abs(su).max()
    with wave.open(os.path.join(KOK, "..", "..", "Content", "Sfx", "SFX_Engine.wav")) as w:
        w.setpos(30 * w.getframerate()); k = np.frombuffer(w.readframes(5 * w.getframerate()), "<i2").reshape(-1, w.getnchannels()).mean(1) / 32768
    k = np.interp(np.arange(5 * SR) * 44100 / SR, np.arange(len(k)), k)
    g = np.linspace(0, 1, SR); kayit = k[:n].copy(); kayit[:SR] = k[:SR] * np.sqrt(g) + k[n:n + SR] * np.sqrt(1 - g)
    kayit = duzle(kayit); kayit /= np.abs(kayit).max()
    s = np.tanh(2.2 * suz(s, 70, 6000))  # doygunluk ortalara harmonik ekler: küçük hoparlörde de duyulur
    yaz("SW_Motor_Dongu", suz(duzle(s / np.abs(s).max() + .75 * su + .40 * kayit + .32 * tikirti / np.abs(tikirti).max()), 85, 9000), -20)


def surtunme(sure, alt, ust, bas=0.02, son=0.04):
    n = int(sure * SR); return yumusat(bant(n, alt, ust) * (1 + .6 * bant(n, 20, 60)), bas, son)


def vuruntu(modlar, sure, tok, kir):
    """Demirin ahşap sala vurması: kısa çınlama, küt gövde ve dağınık şakırtı, birlikte doymuş."""
    n = int(sure * SR); t = np.arange(n) / SR
    s = cinla([(f, d * .5, a) for f, d, a in modlar], sure, .001)
    s = s / np.abs(s).max() + tok * bant(n, 180, 700) * np.exp(-t / .035) * 1.6 + kir * bant(n, 900, 4200) * np.exp(-t / .022) * 1.6
    return np.tanh(1.6 * s)


def fren():
    metal = [(410, .03, .7), (905, .035, .6), (1630, .025, .6), (2870, .016, .5), (4300, .010, .3)]
    kunt = [(168, .07, 1.0), (265, .06, .9), (520, .05, .6), (1080, .03, .3), (2050, .02, .15)]
    s = np.zeros(int(.8 * SR))
    for i, an in enumerate((.004, .085, .155, .22, .28, .335)):
        ekle(s, vuruntu([(f * R.uniform(.95, 1.05), d, a) for f, d, a in metal], .12, .35, .8), an, .32 + .05 * i)
    ekle(s, surtunme(.40, 500, 3200), .01, .28)
    ekle(s, vuruntu(kunt, .35, 1.0, .5), .405, 1.0)
    yaz("SW_Fren_Cek", yumusat(suz(s, 70, 7500), .001, .15), -17)
    s = np.zeros(int(.65 * SR))
    ekle(s, vuruntu(metal, .15, .4, .9), .004, .65)
    ekle(s, surtunme(.26, 350, 2600, .01, .03), .02, .32)
    ekle(s, vuruntu([(f * 1.12, d, a) for f, d, a in kunt], .32, 1.0, .6), .255, .9)
    yaz("SW_Fren_Birak", yumusat(suz(s, 70, 7500), .001, .15), -18)


def kapi():
    n = 6 * SR
    t = np.arange(n) / SR; adim = .55 + .45 * np.sin(2 * np.pi * t * 27 / 6) ** 2
    s = .30 * bant(n, 60, 420, 1.4) + .30 * bant(n, 380, 1500, .8) * adim + .10 * bant(n, 1500, 5000, .6) * adim
    zincir = [(430, .020, .7), (780, .014, .8), (1490, .010, .6), (2390, .008, .5), (3650, .006, .4)]
    for i in range(27):  # makaradan geçen halkalar
        ses = cinla([(f * R.uniform(.92, 1.08), d, a) for f, d, a in zincir], .22)
        ekle(s, ses, (i + R.normal(0, .10)) * 6 / 27 % 6, .12 * R.uniform(.5, 1.0))
    for an, sure, f0, f1 in ((.4, 1.7, 41, 63), (3.1, .8, 58, 40)):  # ahşap gıcırtısı: yapış-kay darbeleri
        t = 0.0
        while t < sure:
            u = t / sure
            ses = cinla([(230, .02, 1.0), (480, .014, .7), (860, .009, .5), (1500, .005, .25)], .08)
            ekle(s, ses, (an + t) % 6, .085 * np.sin(np.pi * u) * R.uniform(.5, 1.1))
            t += R.uniform(.75, 1.3) / (f0 + (f1 - f0) * u)
    yaz("SW_Kapi_Dongu", suz(s, 60, 9000), -21)

    s = np.zeros(int(2.1 * SR))
    ekle(s, cinla([(58, .22, .7), (92, .20, .9), (171, .15, .9), (262, .11, .8), (410, .08, .6), (690, .05, .35)], 1.5, .002), .003, 1.0)
    n = int(.6 * SR); u = np.arange(n) / SR  # ahşabın ezilmesi, ardından sürgü ve zincirin sarsılması
    ekle(s, bant(n, 160, 900) * np.exp(-u / .07), .003, 2.2)
    for an, k in ((.06, .5), (.13, .38), (.19, .3), (.30, .2), (.44, .12)):
        ekle(s, vuruntu(zincir, .3, .2, .8), an, k)
    s = np.tanh(1.5 * s / np.abs(s).max())
    su = bant(int(1.9 * SR), 250, 3000, 1.0); u = np.arange(len(su)) / SR
    ekle(s, su * (1 - np.exp(-u / .08)) * np.exp(-u / .5), .05, .30)
    yaz("SW_Kapi_Dur", yumusat(suz(s, 40, 7000), .001, .4), -18)


def jenerator():
    n = 4 * SR; t = np.arange(n) / SR
    s = sum(a * np.sin(2 * np.pi * f * t + R.uniform(0, 6.28)) for f, a in ((50, .5), (100, 1.0), (150, .35), (200, .5), (300, .3), (400, .16), (600, .10), (1200, .035)))
    s *= 1 + .06 * np.sin(2 * np.pi * 1.5 * t) + .04 * np.sin(2 * np.pi * 4 * t)
    yaz("SW_Jenerator_Dongu", s / np.abs(s).max() + .55 * bant(n, 180, 1400, 1.2) * (1 + .25 * np.sin(2 * np.pi * 25 * t)) + .16 * bant(n, 1500, 6000, .6), -21)


def gok():
    for no, (sure, catlak, gecikme, yanki) in enumerate(((7.0, 1.0, .0, 1.6), (8.0, .35, .12, 2.7), (6.5, .6, .05, .9)), 1):
        n = int(sure * SR); t = np.arange(n) / SR; s = np.zeros(n)
        for k in range(18):  # yarılmanın uzak ve yakın parçaları ayrı ayrı ulaşır; ikinci öbek yamaçtan döner
            an = max(gecikme + (abs(R.normal(0, .9)) if k < 11 else yanki + R.normal(0, .35)), 0); d = R.uniform(.3, 1.0); u = np.maximum(t - an, 0)
            s += bant(n, 45, R.uniform(260, 750), 1.0) * (1 - np.exp(-u / .04)) * np.exp(-u / d) * R.uniform(.35, 1.0) * np.exp(-an / 2.6)
        s = np.tanh(1.8 * s / np.abs(s).max())
        for _ in range(12):  # çatırtı: yumuşak ataklı, gürlemenin içine doğru sönen yırtılma
            an = gecikme + R.uniform(0, .5); u = np.maximum(t - an, 0)
            s += catlak * .20 * bant(n, 350, 3200, .9) * (1 - np.exp(-u / .003)) * np.exp(-u / R.uniform(.04, .30))
        for _ in range(26):  # yırtılmanın keskin ucu
            an = gecikme + R.uniform(0, .38) ** 1.3; u = np.maximum(t - an, 0)
            s += catlak * .34 * bant(n, 900, 6500, .5) * (1 - np.exp(-u / .0008)) * np.exp(-u / R.uniform(.008, .05)) * R.uniform(.3, 1.0)
        s += .30 * bant(n, 250, 1400, .9) * (1 - np.exp(-t / .12)) * np.exp(-t / 1.9)
        yaz(f"SW_Gok_{no}", yumusat(suz(s, 60, 9000), .002, 1.5), -18)


def yagmur():
    n = 12 * SR; t = np.arange(n) / SR
    bora = 1 + .14 * np.sin(2 * np.pi * t / 12 + .7) + .08 * np.sin(2 * np.pi * t / 4 + 2.1)
    s = .26 * bant(n, 1100, 9000, .8) * (1 + .10 * np.sin(2 * np.pi * t / 3)) + .42 * bant(n, 130, 900, 1.2) * bora
    su, tahta = np.zeros(n), np.zeros(n)
    for _ in range(2600):  # suya düşen ince damlalar
        f = R.uniform(1800, 6500); ekle(su, cinla([(f, .0025, 1.0), (f * 1.6, .0015, .4)], .015, .0002), R.uniform(0, 12), R.uniform(.05, 1.0) ** 2)
    for _ in range(520):  # güverteye düşen iri damlalar
        ekle(tahta, cinla([(R.uniform(600, 1500), .008, 1.0), (R.uniform(240, 480), .014, .7)], .06, .0004), R.uniform(0, 12), R.uniform(.1, 1.0) ** 2)
    yaz("SW_Yagmur_Dongu", suz(s + .95 * su / np.abs(su).max() + .80 * tahta / np.abs(tahta).max(), 90, 11000), -22)


def kayit(ad, bas, son):
    """kaynak/ klasöründeki gerçek kaydın bas-son saniyeleri arası, tepesi 1 (lisans: kaynak/LISANS.txt)."""
    with wave.open(os.path.join(KOK, "kaynak", ad + ".wav")) as w:
        s = np.frombuffer(w.readframes(w.getnframes()), "<i2") / 32768
    s = s[int(bas * SR):int(son * SR)]
    return s / np.abs(s).max()


def esitle(s, sure, oran=.85):
    """Kaydın yavaş düzey değişimini giderir."""
    h = int(sure * SR)
    p = np.cumsum(np.r_[0.0, np.pad(s ** 2, h // 2, mode="reflect")]); p = (p[h:] - p[:-h])[:len(s)] / h
    return s / np.sqrt(p + 1e-7) ** oran


def harpun():
    # atış: savurma kaydı ve tiz havası, sapın avuca yüklenen kütlesi, arkasından boşalan ipin lif sürtünmesi (ötmesi süzülür)
    n = int(1.15 * SR); t = np.arange(n) / SR; s = np.zeros(n)
    ekle(s, yumusat(kayit("savurma", .20, .75), .02, .2), 0, 1.0)
    s += .35 * bant(n, 2200, 9000, .4) * np.exp(-((t - .135) / .042) ** 2)
    ekle(s, cinla([(118, .045, 1.0), (205, .035, .8), (390, .015, .4)], .2, .002), .03, .22)
    ip = suz(kayit("ip_bosalma", .30, 1.22), 1500, 12000); ip = esitle(ip, .15) * np.linspace(1, .4, len(ip)) ** 1.5
    ekle(s, yumusat(ip / np.abs(ip).max(), .06, .35), .17, .55)
    ekle(s, yumusat(kayit("halat_yuk_1", .10, .95), .01, .3), .20, .40)
    yaz("SW_Harpun_At", yumusat(suz(s, 80, 15000), .004, .10), -18)

    # saplanma: demirin betona vurması, taşın yarılıp dökülmesi, altında ağırlık ve sapın kısa titremesi
    n = int(.9 * SR); t = np.arange(n) / SR
    s = .40 * np.sin(2 * np.pi * (82 * t + 2.2 * (1 - np.exp(-t / .02)))) * (1 - np.exp(-t / .0008)) * np.exp(-t / .055)
    demir = kayit("cekic_beton", .168, .50); ekle(s, yumusat(demir + 1.6 * suz(demir, 2500, 14000), .001, .15), 0, .8)
    ekle(s, cinla([(2380, .045, 1.0), (3710, .035, .8), (5240, .022, .6), (7130, .014, .4)], .3, .0003), 0, .10)  # demir ucun çınlaması
    ekle(s, yumusat(kayit("tas_dusme", 1.375, 1.86), .001, .15), .004, .80)
    kir = suz(R.normal(size=n), 700, 7000) * (np.abs(suz(R.normal(size=n), 15, 60)) ** 2); s += .35 * kir / np.abs(kir).max() * (1 - np.exp(-t / .02)) * np.exp(-t / .16)  # ufalanan taş
    s += .16 * cinla([(148, .11, 1.0), (311, .07, .6), (466, .05, .4)], .9, .001)[:n] * (.6 + .4 * np.sin(2 * np.pi * 22 * t))
    yaz("SW_Harpun_Sapla", yumusat(suz(s, 55, 15000), .0005, .2), -17)

    # gergin ip: kayan halatın lif sürtünmesi (alttaki ötme süzülür), üstünde yük binen halatın çıtırtısı; başı sonuna karışır, dikişsiz döner
    s = esitle(suz(kayit("ip_kayma", .60, 5.40), 1100, 11000), .4, 1.0); s = .22 * s / np.sqrt((s ** 2).mean())
    c = esitle(suz(kayit("halat_gergin", .2, 5.0), 700, 11000), .6, .8); s += .20 * c / np.sqrt((c ** 2).mean())
    h = int(.5 * SR); g = np.sin(np.linspace(0, np.pi / 2, h)); dongu = s[h:].copy(); dongu[-h:] = dongu[-h:] * g[::-1] + s[:h] * g
    for ad, an, hiz, guc in (("halat_yuk_1", .15, 1.0, 1.0), ("halat_yuk_2", 1.75, .9, .8), ("halat_yuk_1", 2.55, .88, .9)):
        k = kayit(ad, .04, 1.05 if ad.endswith("2") else 1.85); k = np.interp(np.arange(0, len(k) - 1, hiz), np.arange(len(k)), k); ekle(dongu, yumusat(k, .01, .05), an, guc)
    yaz("SW_Harpun_Ip_Dongu", suz(dongu, 130, 14000), -23)

    # suya dalış: iri bir cismin suya düşme kaydı ve altında dalan gövdenin derinliği
    n = int(1.6 * SR); t = np.arange(n) / SR; su = kayit("suya_dusme", .29, 1.89)
    s = .25 * np.sin(2 * np.pi * (105 * t + 1.6 * (1 - np.exp(-t / .03)))) * (1 - np.exp(-t / .003)) * np.exp(-t / .07)
    ekle(s, yumusat(esitle(su, .25, .35), .002, .8), 0, 1.0 / np.abs(esitle(su, .25, .35)).max())
    yaz("SW_Suya_Dalis", yumusat(suz(s, 70, 15000), .001, .4), -20)


for f in (motor, fren, kapi, jenerator, gok, yagmur, harpun):
    f()
