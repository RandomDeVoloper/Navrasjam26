"""Malzeme duzeltmeleri. Bir kez calistirilir; ikinci kez calisirsa zaten duzeltilmis olani atlar.

1) M_Yagmur: yakin damla ekrani kalin beyaz cubuklarla kapatmasin.
2) Megascans kutugu: "cloth" golgeleme modeli pakette golgede simsiyah cikiyordu, standart Megascans malzemesine gecer.
"""
import unreal
def yagmur():
    M=unreal.MaterialEditingLibrary; P=unreal.MaterialProperty; m=unreal.load_asset('/Game/CtrlDrift/Art/Materials/Cevre/M_Yagmur')
    # Yakin damla ekrani kalin beyaz cubuklarla kapatmasin: 1,5 m'den yakinda gorunmez, 9 m'de tam gorunur.
    def n(s,x,y,**k):
        e=M.create_material_expression(m,s,x,y)
        for a,b in k.items(): e.set_editor_property(a,b)
        return e
    renk=M.get_material_property_input_node(m,P.MP_EMISSIVE_COLOR); renk.set_editor_property("constant",unreal.LinearColor(.62,.72,.80,1)); assert isinstance(M.get_material_property_input_node(m,P.MP_OPACITY),unreal.MaterialExpressionConstant); d=n(unreal.MaterialExpressionPixelDepth,-1100,250)
    c=n(unreal.MaterialExpressionSubtract,-900,250,const_b=150.0); b=n(unreal.MaterialExpressionDivide,-700,250,const_b=750.0); s=n(unreal.MaterialExpressionSaturate,-500,250); k=n(unreal.MaterialExpressionMultiply,-300,250,const_b=.5)
    for x,y in ((d,c),(c,b),(b,s),(s,k)): assert M.connect_material_expressions(x,'',y,'A' if y is not s else '')
    assert M.connect_material_property(renk,'',P.MP_EMISSIVE_COLOR) and M.connect_material_property(k,'',P.MP_OPACITY)
    M.recompile_material(m); print('kayit',unreal.EditorAssetLibrary.save_loaded_asset(m))
if isinstance(unreal.MaterialEditingLibrary.get_material_property_input_node(unreal.load_asset('/Game/CtrlDrift/Art/Materials/Cevre/M_Yagmur'),unreal.MaterialProperty.MP_OPACITY),unreal.MaterialExpressionConstant): yagmur()

E=unreal.MaterialEditingLibrary; A=unreal.EditorAssetLibrary; T=unreal.MaterialParameterAssociation.GLOBAL_PARAMETER if hasattr(unreal,"MaterialParameterAssociation") else None
std=unreal.load_asset("/Game/MSPresets/M_MS_Default_Material/M_MS_Default_Material")
for y in ("Oak_Tree_Log_wd0oddjbw/MI_Oak_Tree_Log_wd0oddjbw_2K",):
    mi=unreal.load_asset("/Game/Megascans/3D_Assets/"+y)
    d={str(v.parameter_info.name):v.parameter_value for v in mi.get_editor_property("texture_parameter_values")}
    print(mi.get_name(), mi.get_editor_property("parent").get_name(), {k:(v.get_name() if v else None) for k,v in d.items()}, [(str(v.parameter_info.name),round(v.parameter_value,2)) for v in mi.get_editor_property("scalar_parameter_values")])
    if mi.get_editor_property("parent")==std: continue
    E.set_material_instance_parent(mi,std)
    if d.get("DRF"): E.set_material_instance_texture_parameter_value(mi,"DR",d["DRF"])
    E.update_material_instance(mi); print("  yeni", mi.get_editor_property("parent").get_name(), {str(v.parameter_info.name):v.parameter_value.get_name() for v in mi.get_editor_property("texture_parameter_values") if v.parameter_value}, A.save_loaded_asset(mi))
