"""Level 01'i L_Sercu'ya dizer (SEVIYE_01_PLANI.md). Editor acikken calisir: Tools > Execute Python Script.

Once: unreal_seviye01.py ile modeller alinmis, C++ derlenmis olmali. Eksik varsa betik haritaya dokunmadan durur ve soyler.
Yeniden calistirilabilir: once kendi koydugu "S01_" aktorlerini siler. Haritayi KAYDETMEZ: bak, begenirsen File > Save All.
Tek Ctrl+Z hepsini geri alir. Ekibin aktorlerinden yalniz sunlar degisir: CurrentZone_L04_B'nin yeri, RaftGate_L03 / L04 yazilari,
eski fenerin (SM_Fener_Govde, SM_Fener_Isik) gorunurlugu; silinen yoktur.
"""
import math, random

HARITA, MESH, MAT = "/Game/ThirdPerson/L_Sercu", "/Game/CtrlDrift/Art/Meshes/Cevre", "/Game/CtrlDrift/Art/Materials/Cevre"
KUTUK = "/Game/Megascans/3D_Assets/Oak_Tree_Log_wd0oddjbw/S_Oak_Tree_Log_wd0oddjbw_lod3_Var1"
RIHTIM, ISKELE = 95.0, 95.0                                                # beton rihtim ve ahsap iskelenin ust yuzeyi (su 0)
CAPA, MAKARA_Z, SEREN = (24350.0, -20000.0, 60.0), 1790.0, (23300.0, -18700.0)   # capanin halkasi, makaranin yuksekligi, vinc direginin yeri

BARIYER = ((-14043, -17850, 0.0), (-9947, -20718, 0.5))                    # x, y, faz; kol akisa dik (akis yaw -35)
AKINTI = (("Yaklasma_L03", 18400, -20000, 0, 3500, 1900, 120), ("Uzun_L04", 41000, -20000, 0, 8500, 2200, 150),
          ("YanlisKol_L04", 56500, -22000, 180, 3200, 1500, 220), ("Cikis_L04", 60300, -19300, 0, 2200, 2600, 150))
DOGRU_KOL = (56500, -18000, 3200, 1500, 180)                               # CurrentZone_L04_B buraya tasinir
KONTEYNER = ((-500, -20350, 35, "Kirmizi"), (2300, -18650, -20, "Mavi"), (3100, -22700, 60, "Turuncu"), (900, -19100, 80, "Yesil"))
KUTUKLER = ((1500, -22750, 15), (700, -20050, -40), (-200, -18300, 70), (2900, -19150, 10), (3950, -21650, -25), (-1000, -23700, 50))
VARIL = ((250, -22900), (1900, -19700), (2500, -22000), (3700, -18500), (-900, -19400), (3600, -23500))
SAMANDIRA = ((36000, -20900), (39500, -19000), (43000, -21000), (46500, -19000))


def duragan():
    """StaticMeshActor'ler: bolge, ad, x, y, z, yaw, olcek."""
    P = []; k = lambda b, ad, x, y, z=0.0, yaw=0.0, s=1.0: P.append((b, ad, x, y, z, yaw, s if isinstance(s, tuple) else (s, s, s)))
    a = math.radians(-35)
    for x, y, _ in BARIYER: [k("2_Akinti", "Kaya_Orta", x - q * 1650 * math.sin(a), y + q * 1650 * math.cos(a), -10, 40 + 170 * q, 1.3) for q in (-1, 1)]
    k("3_Enkaz", "Gemi_Enkazi", 1400, -24050, 0, 20)
    for x in (25600, 27750, 29900, 32050): d = (x // 50) % 13 - 6; k("4_Capa", "Kaya_Ucurum", x, -17450, -70, d, 1.5); k("4_Capa", "Kaya_Ucurum", x, -22550, -70, 180 + d, 1.5)
    for x, y in ((18000, -17600), (20500, -22300), (16800, -22200), (21400, -17500)): k("4_Capa", "Kaya_Orta", x, y, -10, x % 360, 1.4)
    for x, y in ((26500, -19750), (28500, -20250), (30500, -19750)):                              # +-500 / +-1000 olcusunde sal ikinci kapida takiliyordu
        for q in (-1, 1): k("4_Capa", "Iskele_Direk", x, y + q * 1200, 250, x % 360 + 90 * q, 2.0); k("4_Capa", "Iskele_Direk", x + 260, y + q * 1290, 170, x % 311, 2.0)
    k("4_Capa", "Rihtim_On", 22750, -18600, RIHTIM, 180); k("4_Capa", "Vinc", 22750, -18600, RIHTIM, 180)
    k("4_Capa", "Iskele_Direk", *SEREN, 1250, 30, (1.6, 1.6, 4.6))                                       # capanin asildigi direk; sereni ayri konur
    for x in (50350, 51150): k("5_Firtina", "Rihtim_On", x, -18700, RIHTIM, 180)
    k("5_Firtina", "Jenerator", 50350, -18700, RIHTIM, 180)
    for ad in ("Atolye", "Atolye_Cati_Metal"): k("5_Firtina", ad, 51160, -18680, RIHTIM + 18, 180, .75)
    for x, y in ((37000, -18200), (40500, -21900), (44500, -18000), (47500, -22000)): k("5_Firtina", "Kaya_Orta", x, y, -10, x % 360, 1.5)
    for i, x in enumerate((55300, 56500, 57700)): k("5_Firtina", "Kaya_Ucurum", x, -20000, -60, 180 * (i % 2), .8)
    for x in (54300, 56500, 58700): k("5_Firtina", "Kaya_Ucurum", x, -16250, -70, 0, 1.5); k("5_Firtina", "Kaya_Ucurum", x, -23750, -70, 180, 1.5)
    return P


def yerlestir():
    import unreal
    V, V2, Rot, ML = unreal.Vector, unreal.Vector2D, unreal.Rotator, unreal.MathLibrary
    A, E, S = unreal.EditorAssetLibrary, unreal.get_editor_subsystem(unreal.EditorActorSubsystem), unreal.SystemLibrary
    uyari = []; L = lambda *a: unreal.log("S01 " + " ".join(map(str, a)))

    def W(*a): uyari.append(" ".join(map(str, a))); unreal.log_warning("S01 " + uyari[-1])

    # --- on kosullar: eksik varsa haritaya dokunmadan dur ---
    adlar = sorted({p[1] for p in duragan()} | {"Samandira", "Bariyer_Kol", "Varil", "Konteyner", "Vinc_Tambur", "Capa", "Jenerator_Cekirdek", "Ahsap_Kasa", "Halat_Yigini", "Can_Simidi", "Bayrak", "Iskele_Uzun", "Iskele_Zemin"})
    eksik = [n for n in adlar if not A.does_asset_exist(f"{MESH}/SM_{n}")] + [n for n in ("M_Yagmur", "M_Simsek") if not A.does_asset_exist(f"{MAT}/{n}")]
    assert not eksik, f"Once unreal_seviye01.py calismali. Eksik: {eksik}"
    eksik = [n for n in ("SwingBarrier", "RaftGateProp", "StormZone", "FinishZone") if not hasattr(unreal, n)]
    assert not eksik, f"C++ derlenmemis. Eksik sinif: {eksik}"
    U, LS = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem), unreal.EditorLoadingAndSavingUtils
    if U.get_editor_world().get_path_name().split(".")[0] != HARITA:
        assert not LS.get_dirty_map_packages(), "Acik haritada kaydedilmemis degisiklik var. Kaydet, sonra yeniden calistir."
        assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(HARITA), HARITA
    try:                                                                   # World Partition: kapali bolgeler de yuklensin
        B = unreal.WorldPartitionBlueprintLibrary; d = B.get_actor_descs(); d = d[-1] if isinstance(d, tuple) else d
        if d: B.load_actors([x.get_editor_property("guid") for x in d])
    except Exception as e: W("World Partition bolgeleri yuklenemedi, elle yukle:", e)
    dunya = U.get_editor_world(); hepsi = {a.get_actor_label(): a for a in E.get_all_level_actors()}
    GEREK = ("RaftGate_L03", "RaftGate_L04", "CurrentZone_L04_B", "SM_Fener_Govde", "SM_Fener_Adasi"); eksik = [n for n in GEREK if n not in hepsi]
    assert not eksik, f"Haritada bulunamadi: {eksik}. World Partition penceresinde tum bolgeleri yukle, yeniden calistir."
    L03, L04, KOL = (hepsi[n] for n in GEREK[:3]); say = {}

    def koy(sinif, bolge, ad, x, y, z=0.0, rot=None, uzak=None):
        a = E.spawn_actor_from_class(sinif, V(x, y, z), rot or Rot(0, 0, 0)); assert a, ad
        say[ad] = say.get(ad, 0) + 1; a.set_actor_label(f"S01_{ad}_{say[ad]}"); a.set_folder_path("Seviye01/" + bolge)
        if uzak is not None: a.set_editor_property("is_spatially_loaded", uzak)
        return a

    def mesh(bolge, ad, x, y, z, rot, s=(1, 1, 1), m=None):
        a = koy(unreal.StaticMeshActor, bolge, ad, x, y, z, rot); a.set_actor_scale3d(V(*s)); a.static_mesh_component.set_static_mesh(m or A.load_asset(f"{MESH}/SM_{ad}")); return a

    def ayar(a, **k): [a.set_editor_property(n, v) for n, v in k.items()]
    # baska aktore bakan aktor, baktigiyla ayni yukleme ayarinda olmali
    yuk = lambda a: a.get_editor_property("is_spatially_loaded")

    def yuzen(bolge, ad, x, y, yaw, boy, ust, m=None, boya=None):
        """FloatingDock: boy = kutu (cm), ust = tepesinin sudan yuksekligi."""
        a = koy(unreal.FloatingDock, bolge, ad, x, y, ust, Rot(0, 0, yaw)); c = a.get_editor_property("body"); m = m or A.load_asset(f"{MESH}/SM_{ad}"); c.set_static_mesh(m)
        if boya: c.set_material(m.get_material_index("Boya"), A.load_asset(f"{MAT}/MI_Kont_{boya}"))
        ayar(a, size=V(*boy), freeboard=ust); return a

    def kutu(m): b = m.get_bounding_box(); return b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z

    def isin(x, y, z0, z1):
        h = S.line_trace_single(dunya, V(x, y, z0), V(x, y, z1), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        if not h: return None, None
        t = h.to_tuple(); return (t[9].get_actor_label() if t[9] else ""), t[5].z

    with unreal.ScopedEditorTransaction("Seviye 01 yerlesimi"):
        eski = [a for n, a in hepsi.items() if n.startswith("S01_")]; [E.destroy_actor(a) for a in eski]; L("silinen eski", len(eski))
        for b, ad, x, y, z, yaw, s in duragan(): mesh(b, ad, x, y, z, Rot(0, 0, yaw), s)

        # --- 2 akinti ---
        for x, y, faz in BARIYER: ayar(koy(unreal.SwingBarrier, "2_Akinti", "Bariyer", x, y, 0, Rot(0, 0, -35)), phase=faz)
        # --- 3 enkaz ---
        m = A.load_asset(f"{MESH}/SM_Konteyner"); kx, ky, kz = (1.3 * v for v in kutu(m))
        for x, y, yaw, boya in KONTEYNER: yuzen("3_Enkaz", "Konteyner", x, y, yaw, (kx, ky, kz), kz * .38, m, boya)
        m = A.load_asset(KUTUK); assert m, KUTUK
        o = kutu(m); uzun = o.index(max(o)); f = 700 / o[uzun]; o = [v * f for v in o]
        for x, y, yaw in KUTUKLER:
            if uzun < 2: yuzen("3_Enkaz", "Kutuk", x, y, yaw - 90 * uzun, o, o[2] * .35, m)
            else: mesh("3_Enkaz", "Kutuk", x, y, 0, ML.make_rot_from_z(V(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)), (f, f, f), m)
        m = A.load_asset(f"{MESH}/SM_Varil"); o = kutu(m)
        for i, (x, y) in enumerate(VARIL): yuzen("3_Enkaz", "Varil", x, y, 47 * i, [1.2 * v for v in o], 45, m)
        # --- 4 capa: vinc tamburu, sereni ve capa ---
        ortak = dict(uzak=yuk(L03)); t = koy(unreal.RaftGateProp, "4_Capa", "Vinc_Tambur", 22750, -18600, RIHTIM + 128, Rot(0, 0, 180), **ortak); t.get_editor_property("part").set_static_mesh(A.load_asset(f"{MESH}/SM_Vinc_Tambur")); ayar(t, turns=6.0, gate=L03)
        dx, dy = CAPA[0] - SEREN[0], CAPA[1] - SEREN[1]; n = math.hypot(dx, dy); dx, dy = dx / n, dy / n; k = (n + 180) / 452; g = n + 80 - 330 * k       # direk modeli orijinden -330..122
        mesh("4_Capa", "Iskele_Direk", SEREN[0] + dx * g, SEREN[1] + dy * g, MAKARA_Z, ML.make_rot_from_z(V(-dx, -dy, 0)), (.9, .9, k))
        c = koy(unreal.RaftGateProp, "4_Capa", "Capa", *CAPA, Rot(0, 0, 90), **ortak); c.get_editor_property("part").set_static_mesh(A.load_asset(f"{MESH}/SM_Capa"))
        # halat noktalari aktorun yerel uzayinda: yaw 90 oldugu icin (x, y) -> (y, -x)
        tx, ty = 22750 - CAPA[0], -18600 - CAPA[1]; ayar(c, travel=V(0, 0, 1400), rope=True, pulley=V(0, 0, MAKARA_Z - 30 - CAPA[2]), drum=V(ty, -tx, RIHTIM + 128 + 50 - CAPA[2]), gate=L03)
        # --- 5 firtina ---
        c = koy(unreal.RaftGateProp, "5_Firtina", "Jenerator_Cekirdek", 50350, -18700, RIHTIM, Rot(0, 0, 180), uzak=yuk(L04)); c.get_editor_property("part").set_static_mesh(A.load_asset(f"{MESH}/SM_Jenerator_Cekirdek")); ayar(c, glow=True, gate=L04)
        m = A.load_asset(f"{MESH}/SM_Samandira"); o = kutu(m); ust = m.get_bounding_box().max.z
        for i, (x, y) in enumerate(SAMANDIRA): yuzen("5_Firtina", "Samandira", x, y, 70 * i, o, ust, m)
        ayar(koy(unreal.StormZone, "5_Firtina", "Firtina", 49250, -20000, uzak=False), half_size=V2(11250, 6000))
        for ad, x, y, yaw, hx, hy, hiz in AKINTI: ayar(koy(unreal.CurrentZone, "Akintilar", ad, x, y, 0, Rot(0, 0, yaw), uzak=yuk(KOL)), half_size=V2(hx, hy), speed=float(hiz))
        KOL.modify(); KOL.set_actor_location(V(DOGRU_KOL[0], DOGRU_KOL[1], KOL.get_actor_location().z), False, True); ayar(KOL, half_size=V2(*DOGRU_KOL[2:4]), speed=float(DOGRU_KOL[4]))
        L03.modify(); L04.modify(); ayar(L03, open_text="Vinç çapayı kaldırıyor. Sala dön"); ayar(L04, open_text="Jeneratör çalışıyor. Sala dön", done_text="Batarya geri döndü. Fenerin iskelesine yanaş")

        # --- 6 final: donen fener, kiyiya iskele, bitis ---
        e = hepsi["SM_Fener_Govde"]; p, s = e.get_actor_location(), e.get_actor_scale3d(); a = koy(unreal.Lighthouse, "6_Final", "Fener", p.x, p.y, p.z, e.get_actor_rotation(), uzak=False); a.set_actor_scale3d(s)
        for n in ("SM_Fener_Govde", "SM_Fener_Isik"):
            if n in hepsi: q = hepsi[n]; q.modify(); q.static_mesh_component.modify(); q.static_mesh_component.set_visibility(False); q.set_actor_enable_collision(False)
        bx, by = 61000.0, -19300.0; ada = hepsi["SM_Fener_Adasi"].get_actor_location(); dx, dy = ada.x - bx, ada.y - by; n = math.hypot(dx, dy); dx, dy = dx / n, dy / n; kiyi = None
        for i in range(400):                                               # salin cikisindan adaya dogru, sudan ilk cikan kara
            ad, z = isin(bx + dx * 50 * i, by + dy * 50 * i, 6000, 5)
            if ad == "SM_Fener_Adasi": kiyi = (bx + dx * 50 * i, by + dy * 50 * i); break
        if not kiyi: kiyi = (63900.0, -17500.0); W("kiyi isinla bulunamadi, plandaki yer kullanildi; 6_Final iskelesini elle kaydir")
        L("kiyi", *map(round, kiyi)); yaw = math.degrees(math.atan2(dy, dx)); u = lambda r, t=0: (kiyi[0] - dx * r - dy * t, kiyi[1] - dy * r + dx * t)       # r: kiyidan denize, t: yana
        for r in (150, 750): mesh("6_Final", "Iskele_Uzun", *u(r), ISKELE, Rot(0, 0, yaw))
        mesh("6_Final", "Iskele_Zemin", *u(1150), ISKELE, Rot(0, 0, yaw))
        for r in (460, 1270): [mesh("6_Final", "Iskele_Direk", *u(r, t), ISKELE, Rot(0, 0, yaw + r + t)) for t in (-120, 120)]
        lamba = hepsi.get("ART_Harbor_Lantern_Dock1"); lm = lamba.static_mesh_component.static_mesh if lamba and hasattr(lamba, "static_mesh_component") else None
        for r, t in ((1200, 75), (560, -75)):
            x, y = u(r, t)
            if lm: ls = lamba.get_actor_scale3d(); mesh("6_Final", "Lamba", x, y, ISKELE - lm.get_bounding_box().min.z * ls.z, Rot(0, 0, yaw), (ls.x, ls.y, ls.z), lm)
            a = koy(unreal.PointLight, "6_Final", "LambaIsigi", x, y, ISKELE + 110); q = a.point_light_component; q.set_mobility(unreal.ComponentMobility.MOVABLE); q.set_cast_shadows(False); q.set_light_color(unreal.LinearColor(1, .72, .4)); q.set_attenuation_radius(1500)
        if not lm: W("liman lambasi bulunamadi, final iskelesine yalniz isik kondu")
        ayar(koy(unreal.FinishZone, "6_Final", "Bitis", *u(1800), uzak=yuk(L04)), radius=1200.0, last_gate=L04)

        # --- 1 liman: platformlarin kenarina yakin, ustu acik ve duz yerlere kucuk esya ---
        rng = random.Random(26); dolu = []; zemin = [n for n in ("SM_Iskele_Uzun2", "SM_Iskele_Uzun3") if n in hepsi]

        def yer(cap):
            for _ in range(1500):
                if not zemin: return None
                n = rng.choice(zemin); o, h = hepsi[n].get_actor_bounds(False); pay = rng.uniform(cap + 60, cap + 330); q = rng.randrange(4)
                x = o.x + (rng.uniform(-1, 1) * (h.x - cap - 60) if q < 2 else (h.x - pay) * (1 if q == 2 else -1)); y = o.y + (rng.uniform(-1, 1) * (h.y - cap - 60) if q > 1 else (h.y - pay) * (1 if q == 1 else -1))
                if math.hypot(x + 35128, y + 19850) < 900 or any(math.hypot(x - a, y - b) < cap + c + 40 for a, b, c in dolu): continue       # sala binis yeri acik kalir
                T = [isin(x, y, 1500, 0)] + [isin(x + cap * 1.15 * math.cos(i * math.pi / 4), y + cap * 1.15 * math.sin(i * math.pi / 4), 1500, 0) for i in range(8)]      # sik halka: ince direge degmesin
                if any(t[0] != n for t in T) or max(t[1] for t in T) - min(t[1] for t in T) > 8: continue
                dolu.append((x, y, cap)); return x, y, max(t[1] for t in T)

        for ad, adet, cap in (("Bayrak", 1, 30), ("Ahsap_Kasa", 8, 78), ("Halat_Yigini", 4, 85), ("Varil", 3, 34)):
            for i in range(adet):
                p = yer(cap)
                if not p: W(f"limanda yer bulunamadi: {ad} {adet - i} adet"); break
                mesh("1_Liman", ad, *p, Rot(0, 0, 0 if ad == "Bayrak" else rng.uniform(0, 360)))
                if ad == "Ahsap_Kasa" and i < 2: mesh("1_Liman", "Can_Simidi", p[0], p[1], p[2] + 94, Rot(90, 0, 0))                # kasanin ustunde yatik
    L("aktor", sum(say.values()), say)
    unreal.EditorDialog.show_message("Seviye 01", f"{sum(say.values())} aktör kondu. Harita KAYDEDİLMEDİ: bak, beğenirsen File > Save All.\n\n" + ("Uyarılar:\n- " + "\n- ".join(uyari) if uyari else "Uyarı yok."), unreal.AppMsgType.OK)


try:
    import unreal  # noqa: F401
    EDITOR = True
except ImportError: EDITOR = False
if EDITOR: yerlestir()
elif __name__ == "__main__":
    for p in duragan(): print(p)
