"""Cevre setini L_AnaMenu limanina dizer (editor Python). Yeniden calistirilabilir: once kendi koydugu "Cevre_" aktorlerini siler.

Kullanim: UnrealEditor-Cmd <proje> -run=pythonscript -script=unreal_yerlesim.py
Solda (menu goruntusunde): ahsap iskele, iki balikci evi, kayalar, fener adasi. Sagda: rihtim, konteynerler, iki atolye. Salin yolu (y -20490..-19150) bos kalir.
"""
import unreal, os
L = lambda *a: unreal.log_warning("NAVX " + " ".join(str(x) for x in a)); A = unreal.EditorAssetLibrary; E = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); MESH, MAT = "/Game/CtrlDrift/Art/Meshes/Cevre", "/Game/CtrlDrift/Art/Materials/Cevre"
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/CtrlDrift/Maps/L_AnaMenu"); eski = [a for a in E.get_all_level_actors() if a.get_actor_label().startswith("Cevre_")]; L("silinen", len(eski)); D = 95.0; yeni, say = [], {}
silinen = [a.get_outermost() for a in eski]; [E.destroy_actor(a) for a in eski]


def koy(ad, x, y, z=D, yaw=0.0, s=1.0, boya=None, uzak=False):
    m = A.load_asset(f"{MESH}/SM_{ad}"); assert m, ad; a = E.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw)); isle(a, ad, uzak); a.set_actor_scale3d(unreal.Vector(s, s, s)); c = a.static_mesh_component; c.set_static_mesh(m)
    if boya: c.set_material(m.get_material_index("Boya"), A.load_asset(f"{MAT}/MI_Kont_{boya}"))
    return a


def isle(a, ad, uzak): say[ad] = say.get(ad, 0) + 1; a.set_actor_label(f"Cevre_{ad}_{say[ad]}"); a.set_editor_property("is_spatially_loaded", not uzak); yeni.append(a)


# --- sol: ahsap iskele ---
for x in (-32100, -31500, -30900): koy("Iskele_Uzun", x, -20600)
koy("Iskele_Zemin", -30500, -20600); koy("Iskele_Rampa", -30200, -20600); koy("Iskele_Uzun", -30500, -21000, yaw=90); koy("Iskele_Uzun", -30500, -21600, yaw=-90); koy("Iskele_Zemin", -30500, -22000, yaw=90)
for cx in (-30100, -32560): [koy("Iskele_Uzun", cx, y, yaw=k) for y, k in ((-21200, 0), (-21400, 180), (-21600, 0))]
for y in (-20800, -21000): koy("Iskele_Zemin", -32300, y, yaw=90)                # ikinci eve gecit; ev menude basligin arkasina dusmesin diye solda
for i, x in enumerate((-30100, -29500, -28900)): koy("Iskele_Uzun", x, -22000, yaw=180 * (i % 2))
for x in range(-32100, -30650, 200): koy("Iskele_Korkuluk", x, -20694)
for x in range(-30300, -28650, 200): koy("Iskele_Korkuluk", x, -22094)
for x in range(-29700, -28650, 200): koy("Iskele_Korkuluk", x, -21906)
for x, y, k in ((-32416, -20490, 20), (-31200, -20484, 150), (-30384, -20484, 80), (-32184, -20716, 200), (-30616, -22116, 40), (-30384, -20760, 300), (-28585, -21884, 10), (-28585, -22116, 95)): koy("Iskele_Direk", x, y, yaw=k)
# --- balikci evleri: biri metal, biri ahsap catili ---
for x, c in ((-30190, "Metal"), (-32620, "Ahsap")): koy("BalikciEvi", x, -21440, D + 1, 90); koy("BalikciEvi_Cati_" + c, x, -21440, D + 1, 90)
# --- fener adasi ve fener ---
koy("Fener_Adasi", -27420, -22000, 70, 180, uzak=True); f = E.spawn_actor_from_class(unreal.load_class(None, "/Script/NAVRASJAM.Lighthouse"), unreal.Vector(-27420, -22000, 368), unreal.Rotator(0, 0, 180)); isle(f, "Fener", True)
# --- kayalar ---
for x, y, z, k, s in ((-32050, -23080, 0, 180, 1.0), (-30450, -23260, -40, 171, .92), (-29000, -23330, -90, 197, .78)): koy("Kaya_Ucurum", x, y, z, k, s, uzak=True)
for x, y, z, k, s in ((-31350, -22380, 0, 40, 1.0), (-29750, -22680, -20, 120, .9), (-32560, -22120, 0, 205, 1.0), (-27250, -18150, 0, 60, 1.25)): koy("Kaya_Orta", x, y, z, k, s)
for x, y, z, k, s in ((-29560, -20960, 5, 0, 1.0), (-29180, -21180, -10, 130, .8), (-31450, -21750, 0, 75, 1.0), (-31750, -21150, 5, 220, .9), (-28850, -21420, 5, 300, 1.1), (-27420, -18640, 0, 20, 1.0), (-31900, -22250, 10, 160, 1.2)): koy("Kaya_Deniz", x, y, z, k, s)
# --- sag: iskele + rihtim ---
for x in (-31700, -31100, -30500): koy("Iskele_Uzun", x, -19050)
koy("Iskele_Uzun", -30700, -18650, yaw=90)
for x, y, k in ((-32016, -19166, 30), (-30184, -19166, 160), (-32016, -18934, 250), (-30184, -18934, 70), (-30816, -18420, 0), (-30584, -18420, 190)): koy("Iskele_Direk", x, y, yaw=k)
for x in (-31900, -31700, -31500, -31300, -31100, -30900): koy("Iskele_Korkuluk", x, -18956)
for x in range(-31200, -27900, 800): koy("Rihtim_On", x, -18050, D, 180); [koy("Rihtim", x, y, D) for y in (-17450, -16850)]
# --- konteynerler ---
U = D + 259.0
for x, y, z, k, b in ((-31250, -16790, D, 0, "Mavi"), (-30600, -16800, D, 180, "Yesil"), (-29930, -16790, D, 1, "Gri"), (-31230, -16800, U, 181, "Sari"), (-30270, -16795, U, 0, "Turuncu"), (-31380, -17560, D, -90, "Kirmizi")): koy("Konteyner", x, y, z, k, boya=b)
koy("Konteyner_Hasarli", -30640, -17620, D, -79); koy("Konteyner_Pasli", -29960, -17600, D, -95)
# --- atolyeler ---
for x, c in ((-28980, "Metal"), (-28100, "Ahsap")): koy("Atolye", x, -17150, D + 24, -90); koy("Atolye_Cati_" + c, x, -17150, D + 24, -90)

# --- limani yuruyerek gezebilmek icin: sal akintiyla uzaklasinca oyuncu 25 m yerine 140 m'de geri alinir (yalniz bu harita) ---
oyuncu = next(a for a in E.get_all_level_actors() if a.get_actor_label() == "Oyuncu"); eskisi = oyuncu.get_editor_property("StrandDistance"); oyuncu.modify(); oyuncu.set_editor_property("StrandDistance", 14000.0); L("Oyuncu StrandDistance", eskisi, "->", oyuncu.get_editor_property("StrandDistance"), oyuncu.get_outermost().get_name()); silinen.append(oyuncu.get_outermost())

P = [a.get_outermost() for a in yeni]; ok = unreal.EditorLoadingAndSavingUtils.save_packages(P + silinen, False); L("aktor", len(yeni), "paket", len(set(p.get_name() for p in P)), "kayit", ok, P[0].get_name()); L(say); L("BITTI")
