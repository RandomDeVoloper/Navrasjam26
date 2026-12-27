"""Kurtarma dalgasinin su materyalini (M_Dalga) yoksa olusturur. ARescueWave kullanir. Editorde Tools > Execute Python Script."""
import unreal
A, ML = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary; YER, AD = "/Game/CtrlDrift/Art/Ocean", "M_Dalga"
if not A.does_asset_exist(f"{YER}/{AD}"):
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(AD, YER, unreal.Material, unreal.MaterialFactoryNew()); P = unreal.MaterialProperty
    r = ML.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0); r.set_editor_property("constant", unreal.LinearColor(.002, .014, .030, 1)); b = ML.connect_material_property(r, "", P.MP_BASE_COLOR)
    for deger, yer, y in ((.12, P.MP_ROUGHNESS, 150), (.4, P.MP_SPECULAR, 250)):
        k = ML.create_material_expression(m, unreal.MaterialExpressionConstant, -300, y); k.set_editor_property("r", deger); ML.connect_material_property(k, "", yer)
    ML.recompile_material(m); A.save_loaded_asset(m); unreal.log_warning(f"DALGA {AD} olustu, renk baglandi: {b}")
