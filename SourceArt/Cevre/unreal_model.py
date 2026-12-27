"""Cevre modellerini Unreal'a alir (editor Python): Nanite acik, carpisma modelin kendisi, slotlar MI_* materyallerine bagli.

Kullanim: UnrealEditor-Cmd <proje> -run=pythonscript -script=unreal_model.py   (CEVRE_FBX = fbx klasoru, CEVRE_AD = istege bagli virgullu model listesi)
Once unreal_materyal.py calismis olmali.
"""
import unreal, os, glob
L = lambda *a: unreal.log_warning("NAVX " + " ".join(str(x) for x in a)); A = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
MESH, MAT = "/Game/CtrlDrift/Art/Meshes/Cevre", "/Game/CtrlDrift/Art/Materials/Cevre"; SRC = os.environ["CEVRE_FBX"]; SEC = [x for x in os.environ.get("CEVRE_AD", "").split(",") if x]
ORTAK = {k: "MI_Cev_" + k for k in ("Tahta", "Kiris", "Kutuk", "UcDamar", "Halat", "Demir", "Siyah", "Lastik", "Galvaniz", "Beton", "Cam", "Isik", "Ag", "Samandira", "Kirmizi", "Balik", "Sac", "Korkuluk", "Pirinc", "Mercek")}
ORTAK.update(Beyaz="MI_Ahsap_Beyaz", Kapi="MI_Ahsap_Kapi", Duvar="MI_Ahsap_Turkuaz", Kumas="MI_Kumas_Kirmizi", KumasB="MI_Kumas_Beyaz", Siva="MI_Siva_Beyaz", SivaK="MI_Siva_Kirmizi", CamSaydam="M_FenerCam", Huzme="M_FenerHuzme", Tas="MI_Kaya", Boya="MI_Kont_Kirmizi", Turuncu="MI_Kont_Turuncu", Pasli="MI_Kont_Pasli", Petrol="MI_Cev_Petrol", Enerji="MI_Cev_Enerji")
OZEL = dict(SM_Konteyner_Pasli=dict(Boya="MI_Kont_Pasli"), SM_Konteyner_Hasarli=dict(Boya="MI_Kont_Hasarli"), SM_Atolye=dict(Duvar="MI_Ahsap_Kiremit", Kapi="MI_Ahsap_KapiYesil"))
OZEL.update({k: dict(Beyaz="MI_Cev_BeyazMetal") for k in ("SM_Samandira", "SM_Bariyer_Kol", "SM_Varil", "SM_Kapi_Kanat", "SM_Isaret_Diregi", "SM_Balik")}, SM_Gemi_Enkazi=dict(Beyaz="MI_Cev_BeyazMetal", Kirmizi="MI_Kont_Kirmizi"))      # sac ustune boya: altindan ahsap degil pas cikar
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")

for yol in sorted(glob.glob(SRC + "/SM_*.fbx")):
    ad = os.path.basename(yol)[:-4]
    if SEC and ad not in SEC: continue
    ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_materials = ui.import_textures = ui.import_as_skeletal = False; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH; ui.automated_import_should_detect_type = False
    d = ui.static_mesh_import_data; d.combine_meshes = True; d.auto_generate_collision = d.generate_lightmap_u_vs = False; d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS; d.build_nanite = ad not in ("SM_Fener_Cam", "SM_Fener_Huzme")
    t = unreal.AssetImportTask(); t.filename = yol; t.destination_path = MESH; t.destination_name = ad; t.automated = t.replace_existing = True; t.save = False; t.options = ui; t.factory = unreal.FbxFactory(); AT.import_asset_tasks([t]); m = A.load_asset(f"{MESH}/{ad}"); S = {**ORTAK, **OZEL.get(ad, {})}; slot = []
    for i, k in enumerate(m.get_editor_property("static_materials")): n = str(k.get_editor_property("material_slot_name")); x = A.load_asset(f"{MAT}/{S[n]}"); assert x, n; m.set_material(i, x); slot.append(n)
    b = m.get_editor_property("body_setup"); b.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE); s = m.get_bounding_box(); A.save_loaded_asset(m); e = s.max.subtract(s.min) if hasattr(s.max, "subtract") else s.max - s.min
    L(ad, "ucgen", m.get_num_triangles(0), "nanite", m.get_editor_property("nanite_settings").get_editor_property("enabled"), "boyut", round(e.x), round(e.y), round(e.z), "z", round(s.min.z), round(s.max.z), slot)
L("BITTI")
