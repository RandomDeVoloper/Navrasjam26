"""Cevre setini L_Sercu'ya dizer (editor Python). Yeniden calistirilabilir: once kendi koydugu "Cevre_" aktorlerini siler.

Kullanim: UnrealEditor-Cmd <proje> -run=pythonscript -script=unreal_yerlesim_sercu.py
Liman taslagindaki gri kutularin (Cube6..Cube18) yerine depolar, evler ve konteynerler gelir. Kutular silinmez:
gorunurlugu ve carpismasi kapatilir, "TaslakGizli" etiketi alir. Geri acmak icin: GERI_AC = True yapip calistir.
Yuksek ahsap platform ekip taslagindaki gibi kalir. Salin yolu (y -21000..-19000) bos kalir.
"""
import math

GERI_AC = False
GRI = ["Cube%d" % i for i in range(6, 19)]
KUZEY, BATI, ALCAK = 488.0, 425.0, 95.0       # platformlarin ve su seviyesindeki iskelenin ust yuzeyi
RENK = ("Mavi", "Kirmizi", "Gri", "Yesil", "Turuncu", "Mavi", "Sari", "Kirmizi", "Gri", "Turuncu", "Yesil")
KAT = 259.0                                    # konteyner yuksekligi

# kose platformu: s kiyi boyunca, t kiyidan iceri (orta sira 0, su kenari -1350)
KOSE, BOY = (-36865.0, -23035.0), -40.4
U = (math.cos(math.radians(BOY)), math.sin(math.radians(BOY)))
SUYA = BOY + 90.0


def kose(s, t): return KOSE[0] + s * U[0] + t * U[1], KOSE[1] + s * U[1] - t * U[0]


def plan():
    P, sayac = [], [0]

    def koy(ad, x, y, z, yaw=0.0, s=1.0, zemin="su", **k): P.append(dict(ad=ad, x=x, y=y, z=z, yaw=yaw, s=s if isinstance(s, tuple) else (s, s, s), zemin=zemin, **k))

    def yigin(x, y, z, yaw, kat):              # ust uste konteyner: renk sirayla, arada pasli, hafif kaciklik
        for i in range(kat):
            n = sayac[0]; sayac[0] += 1; sap = ((n * 7) % 5 - 2) * .5; don = 180 * (n * 3 % 2)
            ek = {} if n % 5 == 3 else dict(boya=RENK[n % len(RENK)])
            koy("Konteyner" if ek else "Konteyner_Pasli", x + sap * 6, y - sap * 5, z + i * KAT, yaw + don + sap, zemin="guverte" if i == 0 else "ust", **ek)

    def atolye(x, y, z, yaw, cati, s=1.3):
        for ad in ("Atolye", "Atolye_Cati_" + cati): koy(ad, x, y, z + 24 * s, yaw, s, "guverte")

    def ev(x, y, z, yaw, cati, s=1.15):
        for ad in ("BalikciEvi", "BalikciEvi_Cati_" + cati): koy(ad, x, y, z + 1, yaw, s, "guverte")

    # --- kose: konteyner duvari (Cube13 yerine) ve onundeki daginik yigin (Cube14..18 yerine) ---
    for i, (on, arka) in enumerate(((1, 2), (2, 4), (3, 4), (2, 3), (4, 4), (3, 4), (2, 3))):
        s = -1150 + 640 * i + (260 if i > 3 else 0)
        yigin(*kose(s, 640), KUZEY, BOY, on); yigin(*kose(s + 20, 915), KUZEY, BOY, arka)
    koy("Konteyner_Hasarli", *kose(1500, -150), KUZEY, SUYA - 22, zemin="guverte")
    koy("Konteyner_Pasli", *kose(2150, -60), KUZEY, SUYA + 14, zemin="guverte"); koy("Konteyner", *kose(2455, -40), KUZEY, SUYA + 10, zemin="guverte", boya="Yesil")
    koy("Konteyner", *kose(2290, -80), KUZEY + KAT, SUYA - 13, zemin="ust", boya="Sari")
    # --- kuzey platformu: iki depo (Cube12), iki balikci evi (Cube7), bir depo (Cube6, 8), aralarda konteynerler (Cube9, 10) ---
    atolye(-34420, -27750, KUZEY, 74, "Metal"); atolye(-33060, -27850, KUZEY, 90, "Ahsap"); atolye(-29420, -27800, KUZEY, 94, "Metal")
    ev(-31260, -27200, KUZEY, 88, "Metal"); ev(-30490, -27230, KUZEY, 93, "Ahsap")
    for x, y, yaw, kat in ((-32270, -27700, 90, 2), (-31990, -27730, 90, 3), (-28460, -27900, 90, 3), (-28180, -27880, 90, 2), (-27620, -26150, 97, 2), (-28620, -25950, 24, 1)): yigin(x, y, KUZEY, yaw, kat)
    for i, kat in enumerate((3, 4, 2, 4, 3, 4, 3, 2, 4, 3)): yigin(-33500 + 645 * i, -29250, KUZEY, 0, kat)
    # --- bati platformu ---
    atolye(-39850, -17250, BATI, 8, "Ahsap"); ev(-39350, -18650, BATI, 16, "Metal"); yigin(-38900, -20250, BATI, 62, 2); yigin(-39500, -19700, BATI, 58, 1)
    # --- kenar korkuluklari ve babalar ---
    for i in range(27): koy("Iskele_Korkuluk", *kose(-1250 + 205 * i, -1195), KUZEY, BOY, zemin="guverte")
    for i in range(26):
        x = -32300 + 204 * i
        if abs(x + 31500) > 190: koy("Iskele_Korkuluk", x, -24965, KUZEY, zemin="guverte")
    for i in range(20): koy("Iskele_Korkuluk", -37330, -20750 + 204 * i, BATI, 90, zemin="guverte")
    for z in (KUZEY, KUZEY - 430):              # tek direk suya yetmiyor: ikincisi altina eklenir
        for i in range(6): koy("Iskele_Direk", *kose(-1150 + 1025 * i, -1390), z, 60 * i); koy("Iskele_Direk", -32200 + 1000 * i, -24740, z, 75 * i)
    # --- su seviyesindeki iskele: platformdan uc rampa, sonra fener adasina uzanan kol ---
    egim = (KUZEY + 4 - ALCAK) / 300.0
    for i in range(3):
        y, z = -24760 + 400 * i, KUZEY + 4 - 100 * egim * i
        koy("Iskele_Rampa", -31500, y + 200, z, 90, (1, 1, egim))
        for x in (-31610, -31390): koy("Iskele_Direk", x, y + 30, z, 40 * i); koy("Iskele_Direk", x, y + 30, z - 440, 40 * i)
    for y in (-23260, -22660): koy("Iskele_Uzun", -31500, y, ALCAK, 90)
    koy("Iskele_Zemin", -31500, -22260, ALCAK)
    for i, x in enumerate((-32500, -31900, -31100, -30500, -29900, -29300)): koy("Iskele_Uzun", x, -22260, ALCAK, 180 * (i % 2))
    for x in range(-31300, -29000, 204): koy("Iskele_Korkuluk", x, -22354, ALCAK)
    for x in (-32700, -32496, -32292, -32088, -31884): koy("Iskele_Korkuluk", x, -22354, ALCAK)
    for x, y, k in ((-32816, -22144, 20), (-32816, -22376, 110), (-31900, -22144, 200), (-30900, -22144, 150), (-29985, -22144, 80), (-29040, -22144, 10), (-29040, -22376, 95), (-31616, -23560, 300), (-31384, -23560, 40)): koy("Iskele_Direk", x, y, ALCAK, k)
    # --- fener adasi: iskelenin ucunda ---
    koy("Fener_Adasi", -27820, -22260, 70, 180, uzak=True); koy("Fener", -27820, -22260, 368, 180, uzak=True)
    # --- buyuk kayaliklar: guney sigligi ve platformun dogu ucu ---
    for x, y, z, k, s in ((-30300, -15850, -30, -6, 1.0), (-26950, -15650, -60, 9, .95), (-23500, -15900, -70, -14, .85), (-25750, -26500, -60, 172, .95)): koy("Kaya_Ucurum", x, y, z, k, s, "kaya", uzak=True)
    # --- liman kiyisi ---
    for x, y, z, k, s in ((-36150, -18250, 0, 60, 1.1), (-33700, -16650, -10, 205, 1.0), (-28650, -16900, -20, 120, 1.0), (-25000, -16900, 0, 40, .9), (-29300, -24150, -20, 300, .9), (-26200, -23300, 0, 160, 1.0), (-23600, -23000, 0, 20, 1.1)): koy("Kaya_Orta", x, y, z, k, s, "kaya")
    for x, y, z, k, s in ((-35950, -17150, 5, 0, 1.1), (-36150, -18850, 0, 130, .9), (-32750, -16450, 5, 75, 1.2), (-31100, -17150, 0, 220, .9), (-29700, -17200, 5, 300, 1.0), (-27300, -17000, 0, 20, 1.1), (-30200, -23900, -5, 160, 1.0), (-28300, -23750, 5, 250, 1.2), (-33300, -23700, -10, 95, 1.0), (-26250, -21450, 0, 45, .9), (-24500, -22600, 5, 10, 1.0)): koy("Kaya_Deniz", x, y, z, k, s, "kaya")
    koy("Konteyner_Hasarli", -31750, -16850, -60, 28, zemin="kaya", pitch=-9.0, roll=14.0)       # karaya vurmus
    # --- yol boyunca, akinti bolgelerinin disindaki sigliklar ---
    for x, y, z, k, s in ((-20000, -21600, 0, 60, .9), (-15000, -21000, -10, 210, 1.0), (-11200, -23600, 0, 100, 1.2), (-10000, -18200, -10, 330, 1.0), (-5600, -19400, 0, 45, .9), (-1500, -24700, 0, 190, 1.1), (1200, -16800, 0, 20, 1.2), (6200, -23700, 0, 260, .9), (14400, -22400, 20, 150, 1.0), (12800, -18200, 0, 80, 1.0)): koy("Kaya_Orta", x, y, z, k, s, "kaya")
    for x, y, z, k, s in ((-19400, -21350, 5, 15, 1.0), (-13400, -21750, 0, 200, 1.2), (-8800, -18900, 5, 310, 1.0), (-5600, -24500, 0, 70, 1.1), (-4400, -19450, 5, 120, .9), (13200, -22750, 0, 250, 1.1), (17000, -18450, 5, 0, 1.0)): koy("Kaya_Deniz", x, y, z, k, s, "kaya")
    koy("Konteyner_Pasli", -10900, -23450, -120, 152, zemin="kaya", pitch=7.0, roll=-11.0)
    return P


def yerlestir():
    import unreal
    A, E = unreal.EditorAssetLibrary, unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    MESH, MAT = "/Game/CtrlDrift/Art/Meshes/Cevre", "/Game/CtrlDrift/Art/Materials/Cevre"
    L = lambda *a: unreal.log_warning("NAVX " + " ".join(str(x) for x in a))
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/ThirdPerson/L_Sercu")
    hepsi = E.get_all_level_actors(); eski = [a for a in hepsi if a.get_actor_label().startswith("Cevre_")]
    paket = [a.get_outermost() for a in eski]; [E.destroy_actor(a) for a in eski]; L("silinen", len(eski))

    gri = [a for a in hepsi if a.get_actor_label() in GRI and a.get_class().get_name() == "StaticMeshActor"]
    assert len(gri) == len(GRI), "gri kutu sayisi %d, beklenen %d" % (len(gri), len(GRI))
    for a in gri:
        a.modify(); c = a.static_mesh_component; c.modify(); c.set_visibility(GERI_AC)
        a.set_actor_enable_collision(GERI_AC)  # bilesenin carpisma ayari acilista mesh'ten geri geliyor, aktorunki kalici
        a.set_editor_property("tags", [t for t in a.tags if str(t) != "TaslakGizli"] + ([] if GERI_AC else ["TaslakGizli"])); paket.append(a.get_outermost())
    L("gri kutu", len(gri), "gorunur" if GERI_AC else "gizli")

    say, yeni = {}, []
    for p in plan():
        ad = p["ad"]; say[ad] = say.get(ad, 0) + 1
        sinif = unreal.load_class(None, "/Script/NAVRASJAM.Lighthouse") if ad == "Fener" else unreal.StaticMeshActor
        a = E.spawn_actor_from_class(sinif, unreal.Vector(p["x"], p["y"], p["z"]), unreal.Rotator(p.get("roll", 0.0), p.get("pitch", 0.0), p["yaw"]))
        a.set_actor_label("Cevre_%s_%d" % (ad, say[ad])); a.set_folder_path("Cevre/" + ad.split("_")[0]); a.set_editor_property("is_spatially_loaded", not p.get("uzak", False)); yeni.append(a)
        if ad == "Fener": continue
        m = A.load_asset(MESH + "/SM_" + ad); assert m, ad
        a.set_actor_scale3d(unreal.Vector(*p["s"])); c = a.static_mesh_component; c.set_static_mesh(m)
        if p.get("boya"): c.set_material(m.get_material_index("Boya"), A.load_asset(MAT + "/MI_Kont_" + p["boya"]))
    ok = unreal.EditorLoadingAndSavingUtils.save_packages([a.get_outermost() for a in yeni] + paket, False)
    L("aktor", len(yeni), "kayit", ok); L(say); L("BITTI")


try:
    import unreal  # noqa: F401
    EDITOR = True
except ImportError:
    EDITOR = False
if EDITOR: yerlestir()
