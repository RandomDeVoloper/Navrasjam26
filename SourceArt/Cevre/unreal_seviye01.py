"""Level 01'in yeni modellerini Unreal'a alir (editor Python). Var olan model ve materyallere dokunmaz.

Kullanim: once  python build_seviye01.py <fbx_klasoru>
Sonra     editorde Tools > Execute Python Script   (FBX'ler SourceArt/Cevre/fbx_seviye01 icinde, ya da CEVRE_FBX = fbx klasoru)
Uc yeni materyal ornegini, yagmur ve simsek materyallerini (AStormZone kullanir) yoksa olusturur, sonra modelleri unreal_model.py ile alir.
"""
import unreal, os, runpy
A, ML = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary; MAT = "/Game/CtrlDrift/Art/Materials/Cevre"; BURASI = os.path.dirname(os.path.abspath(__file__))
YENI = ("Samandira", "Bariyer_Kol", "Varil", "Gemi_Enkazi", "Vinc", "Vinc_Tambur", "Capa", "Jenerator", "Jenerator_Cekirdek", "Ahsap_Kasa", "Halat_Yigini", "Can_Simidi", "Bayrak")
ORNEK = dict(
    MI_Cev_Petrol=("M_Cevre", dict(PaintColor=(.020, .120, .130), Peel=.13, EdgeWear=.45, StreakAmount=.7, DirtAmount=.5, PaintRoughness=.46, StreakPeel=.16)),
    MI_Cev_BeyazMetal=("M_Cevre", dict(PaintColor=(.60, .59, .54), Peel=.12, EdgeWear=.4, StreakAmount=.8, DirtAmount=.5, PaintRoughness=.48, StreakPeel=.16)),
    MI_Cev_Enerji=("M_CevreIsik", dict(Color=(.01, .10, .12), Glow=(.03, .75, 1.0), GlowStrength=4.0, Roughness=.12)))
for ad, (ana, deger) in ORNEK.items():
    if A.does_asset_exist(f"{MAT}/{ad}"): continue
    i = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ad, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); ML.set_material_instance_parent(i, A.load_asset(f"{MAT}/{ana}"))
    for k, v in deger.items():
        if isinstance(v, tuple): ML.set_material_instance_vector_parameter_value(i, k, unreal.LinearColor(*v, 1))
        else: ML.set_material_instance_scalar_parameter_value(i, k, v)
    ML.update_material_instance(i); A.save_loaded_asset(i)
def isikli(ad, renk, saydam=None):
    """Isik almayan duz renk; ornekli (instanced) mesh'lerde kullanilir."""
    if A.does_asset_exist(f"{MAT}/{ad}"): return
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ad, MAT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("used_with_instanced_static_meshes", True)
    e = ML.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0); e.set_editor_property("constant", unreal.LinearColor(*renk, 1)); ML.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if saydam is not None:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT); o = ML.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 200); o.set_editor_property("r", saydam); ML.connect_material_property(o, "", unreal.MaterialProperty.MP_OPACITY)
    ML.recompile_material(m); A.save_loaded_asset(m)
isikli("M_Yagmur", (1.1, 1.25, 1.35), .5); isikli("M_Simsek", (22, 28, 40))
os.environ.setdefault("CEVRE_FBX", os.path.join(BURASI, "fbx_seviye01"))          # ayarlanmadiysa zip buraya acilir
eksik = [k for k in YENI if not os.path.exists(os.path.join(os.environ["CEVRE_FBX"], f"SM_{k}.fbx"))]; assert not eksik, f"once build_seviye01.py calismali, eksik: {eksik}"
os.environ["CEVRE_AD"] = ",".join("SM_" + k for k in YENI); runpy.run_path(os.path.join(BURASI, "unreal_model.py"))
