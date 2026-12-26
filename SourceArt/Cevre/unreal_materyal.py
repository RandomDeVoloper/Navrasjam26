"""Cevre materyalleri (Unreal editor Python): texture'lari alir, M_Cevre, M_Kaya, M_CevreIsik, M_FenerCam, M_FenerHuzme ve MI_* orneklerini kurar.

Kullanim: UnrealEditor-Cmd <proje> -run=pythonscript -script=unreal_materyal.py   (CEVRE_TEX = build_cevre_textures.py cikti klasoru)
Yeniden calistirmadan once Content/CtrlDrift/Art/Materials/Cevre/M_*.uasset silinmeli: motor, var olan materyalin dugumlerini silerken cokuyor.
"""
import unreal, os
L = lambda *a: unreal.log_warning("NAVX " + " ".join(str(x) for x in a)); A = unreal.EditorAssetLibrary; ML = unreal.MaterialEditingLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
TEX, MAT, ART = "/Game/CtrlDrift/Art/Textures/Cevre", "/Game/CtrlDrift/Art/Materials/Cevre", "/Game/CtrlDrift/Art"; SRC = os.environ["CEVRE_TEX"]

# --- texture'lar ---
for ad in ("T_Kaya_BC", "T_Kaya_N", "T_Kaya_ORM", "T_Yosun_BC", "T_Yosun_N", "T_Siva_BC", "T_Siva_N", "T_CevreEtiket"):
    t = unreal.AssetImportTask(); t.filename = f"{SRC}/{ad}.png"; t.destination_path = TEX; t.destination_name = ad; t.automated = t.replace_existing = True; t.save = False; AT.import_asset_tasks([t]); x = A.load_asset(f"{TEX}/{ad}"); C = unreal.TextureCompressionSettings
    n, o = ad.endswith("_N"), ad.endswith("_ORM"); x.set_editor_property("compression_settings", C.TC_NORMALMAP if n else C.TC_MASKS if o else C.TC_BC7 if ad == "T_CevreEtiket" else C.TC_DEFAULT); x.set_editor_property("srgb", not (n or o)); x.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if n else unreal.TextureGroup.TEXTUREGROUP_WORLD); A.save_loaded_asset(x)


class G:
    """Materyal grafigi icin kisa yazim: dugumler (ifade, cikis adi) ikilisidir, sayilar sabite cevrilir."""
    def __init__(s, ad, **oz):
        p = f"{MAT}/{ad}"
        assert not A.does_asset_exist(p), p + " zaten var, once dosyasini sil"; s.m = AT.create_asset(ad, MAT, unreal.Material, unreal.MaterialFactoryNew()); s.n = 0
        for k, v in oz.items(): s.m.set_editor_property(k, v)

    def e(s, tip, cikis="", /, **oz):
        x = ML.create_material_expression(s.m, getattr(unreal, "MaterialExpression" + tip), -2400 + (s.n // 14) * 220, (s.n % 14) * 150); s.n += 1
        for k, v in oz.items(): x.set_editor_property(k, v)
        return (x, cikis)

    def d(s, v): return v if isinstance(v, tuple) and hasattr(v[0], "get_name") else s.e("Constant", r=float(v)) if isinstance(v, (int, float)) else s.e("Constant3Vector", constant=unreal.LinearColor(*v, 1))
    def bag(s, x, /, **g):
        for k, v in g.items(): v = s.d(v); assert ML.connect_material_expressions(v[0], v[1], x[0], k), (type(x[0]).__name__, k)
        return x

    def S(s, ad, v): return s.e("ScalarParameter", parameter_name=ad, default_value=float(v))
    def V(s, ad, v): return s.e("VectorParameter", parameter_name=ad, default_value=unreal.LinearColor(*v, 1))
    def ikili(s, tip, a, b): return s.bag(s.e(tip), A=a, B=b)
    def car(s, *a):
        r = a[0]
        for b in a[1:]: r = s.ikili("Multiply", r, b)
        return r
    def top(s, *a):
        r = a[0]
        for b in a[1:]: r = s.ikili("Add", r, b)
        return r
    def cik(s, a, b): return s.ikili("Subtract", a, b)
    def karis(s, a, b, t): return s.bag(s.e("LinearInterpolate"), A=a, B=b, Alpha=t)
    def sat(s, a): x = s.e("Saturate"); s.d(a); ML.connect_material_expressions(a[0], a[1], x[0], ""); return x
    def tek(s, tip, a, /, **oz): x = s.e(tip, **oz); assert ML.connect_material_expressions(a[0], a[1], x[0], ""), tip; return x
    def us(s, a, p): return s.bag(s.e("Power"), Base=a, Exp=p)
    def maske(s, a, k): return s.tek("ComponentMask", a, r="r" in k, g="g" in k, b="b" in k, a="a" in k)
    def ekle(s, a, b): return s.bag(s.e("AppendVector"), A=a, B=b)
    def tex(s, ad, yol, uv, tip="COLOR"): x = s.e("TextureSampleParameter2D", parameter_name=ad, texture=A.load_asset(yol), sampler_type=getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + tip)); s.bag(x, UVs=uv); return x[0]
    def uv(s, i): return s.e("TextureCoordinate", coordinate_index=i)
    def son(s, **g):
        P = dict(renk="BASE_COLOR", metal="METALLIC", puruz="ROUGHNESS", normal="NORMAL", ao="AMBIENT_OCCLUSION", isima="EMISSIVE_COLOR", saydam="OPACITY", parlak="SPECULAR")
        for k, v in g.items(): v = s.d(v); assert ML.connect_material_property(v[0], v[1], getattr(unreal.MaterialProperty, "MP_" + P[k])), k
        ML.layout_material_expressions(s.m); ML.recompile_material(s.m); A.save_loaded_asset(s.m); return s.m


T_ = f"{ART}/Textures"; MASK, NRM = f"{T_}/Modules/T_Module_M", f"{T_}/Modules/T_Module_N"


def su(g, renk, puruz, yos=True):
    """Dunya yuksekligine gore su hatti: islak, koyu ve yosunlu bant."""
    z = g.maske(g.e("WorldPosition"), "b"); w = g.car(g.sat(g.tek("OneMinus", g.sat(g.ikili("Divide", g.cik(z, g.S("WetZ", 45)), 55)))), g.S("WetAmount", 1)); r = g.karis(renk, g.car(renk, g.V("WetTint", (.42, .47, .40))), w); return r, g.karis(puruz, .22, g.car(w, .8)), w


# --- M_Cevre: boya + altindaki pas/ahsap/siva, akinti izi, kir, etiket ---
g = G("M_Cevre", used_with_nanite=True); uv = g.car(g.uv(0), g.S("UVScale", 1)); wp = g.e("WorldPosition"); wx, wy, wz = (g.maske(wp, k) for k in "rgb"); u1 = g.uv(1); edge, ao = g.maske(u1, "r"), g.maske(u1, "g")
m1 = g.tex("MaskTex", MASK, uv, "MASKS" if A.load_asset(MASK).get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_MASKS else "LINEAR_COLOR"); tip = m1.get_editor_property("sampler_type"); ms = "MASKS" if tip == unreal.MaterialSamplerType.SAMPLERTYPE_MASKS else "LINEAR_COLOR"
yan = g.top(wx, g.car(wy, .83)); m2 = g.tex("MaskTex", MASK, g.ekle(g.car(yan, .0019), g.car(wz, .0021)), ms); m3 = g.tex("MaskTex", MASK, g.ekle(g.car(yan, .0061), g.car(wz, .00042)), ms); R = lambda x: (x, "R"); B = lambda x: (x, "B"); GG = lambda x: (x, "G")
sira = g.top(g.car(R(m1), .62), g.car(R(m2), .38)); esik = g.top(g.car(g.S("Peel", .12), g.top(.35, g.car(B(m2), 1.3))), g.car(g.S("EdgeWear", .4), edge, g.top(.45, B(m1))), g.car(g.S("StreakPeel", .1), g.us(B(m3), 3))); fark = g.cik(esik, sira)
dec = g.tex("DecalTex", f"{TEX}/T_CevreEtiket", g.uv(2)); soyuk = g.car(g.sat(g.car(fark, g.S("PeelSharp", 14))), g.cik(1, g.car((dec, "A"), g.S("DecalProtect", .85)))); hale = g.sat(g.car(g.top(fark, g.S("HaloWidth", .10)), 6)); boya = g.car(g.V("PaintColor", (.4, .05, .03)), g.top(1, g.car(g.cik(B(m2), .5), g.S("Fade", .5))), g.top(.86, g.car(ao, .14)))
boya = g.karis(boya, (dec, ""), g.car((dec, "A"), g.S("DecalAmount", 1), .93)); boya = g.karis(boya, g.car(boya, g.V("RustStain", (.55, .30, .16))), g.car(hale, g.S("HaloAmount", .8)))
aki = g.car(g.us(B(m3), 2.4), g.S("StreakAmount", .5), g.top(.4, B(m1))); boya = g.karis(boya, g.car(boya, g.V("StreakColor", (.45, .34, .25))), g.sat(aki)); kir = g.sat(g.car(g.top(g.car(g.tek("OneMinus", ao), 1.25), g.car(g.us(B(m1), 3), .55)), g.S("DirtAmount", .5))); boya = g.karis(boya, g.V("DirtColor", (.10, .085, .065)), g.car(kir, .7))
uu = g.car(uv, g.S("UnderScale", 1)); alt = g.tex("UnderTex", f"{T_}/Modules/T_ModuleRust_BC", uu); altr = g.car((alt, ""), g.V("UnderTint", (.60, .47, .42)), g.top(.55, g.car(ao, .45))); renk = g.karis(boya, altr, soyuk)
pr = g.top(g.S("PaintRoughness", .5), g.car(g.cik(B(m1), .5), .22), g.car(kir, .25)); pr = g.karis(pr, g.S("UnderRoughness", .85), soyuk); mt = g.karis(g.car(g.S("PaintMetallic", 0), g.tek("OneMinus", kir)), g.S("UnderMetallic", .1), soyuk)
n1 = (g.tex("NormalTex", NRM, uv, "NORMAL"), ""); n2 = (g.tex("UnderNormalTex", f"{T_}/Modules/T_ModuleRust_N", uu, "NORMAL"), ""); nn = g.karis(g.karis((0, 0, 1), n1, g.S("NormalStrength", .8)), g.karis((0, 0, 1), n2, g.S("UnderNormal", 1)), soyuk)
renk, pr, w = su(g, renk, pr); g.son(renk=renk, metal=mt, puruz=pr, normal=nn, ao=ao); L("M_Cevre", g.n)

# --- M_Kaya: uc eksenden izdusumlu tas, ustte yosun, su hattinda islak ---
g = G("M_Kaya", used_with_nanite=True, tangent_space_normal=False); u1 = g.uv(1); edge, ao = g.maske(u1, "r"), g.maske(u1, "g"); wp = g.e("WorldPosition"); vn = g.e("VertexNormalWS")
wx, wy, wz = (g.maske(wp, k) for k in "rgb"); ag = g.us(g.tek("Abs", vn), 5); ag = g.ikili("Divide", ag, g.bag(g.e("DotProduct"), A=ag, B=(1, 1, 1))); ax, ay, az = (g.maske(ag, k) for k in "rgb"); eks = lambda a: g.car(a, -1); D3 = ((wy, eks(wz)), (wx, eks(wz)), (wx, eks(wy)))
orn = lambda ad, yol, boy, tip: [g.tex(ad, yol, g.ikili("Divide", g.ekle(a, b), boy), tip) for a, b in D3]


def izd(ad, yol, boy, tip="COLOR"): t = orn(ad, yol, boy, tip); return g.top(*[g.car((x, ""), w) for x, w in zip(t, (ax, ay, az))])


def izn(ad, yol, boy, guc):
    """Dunya uzayinda normal sapmasi: her izdusumun U ve V yonu bir dunya ekseni."""
    X, Y, Z = orn(ad, yol, boy, "NORMAL"); r, y = (lambda q: (q, "R")), (lambda q: (q, "G")); return g.car(g.ekle(g.ekle(g.top(g.car(r(Y), ay), g.car(r(Z), az)), g.cik(g.car(r(X), ax), g.car(y(Z), az))), eks(g.top(g.car(y(X), ax), g.car(y(Y), ay)))), guc)


RS = g.S("RockSize", 270); b1 = izd("RockTex", f"{TEX}/T_Kaya_BC", RS); b2 = izd("RockTex", f"{TEX}/T_Kaya_BC", g.S("MacroSize", 1150)); orm = izd("RockORM", f"{TEX}/T_Kaya_ORM", RS, "MASKS"); nr = g.tek("Normalize", g.top(vn, izn("RockNormal", f"{TEX}/T_Kaya_N", RS, g.S("RockNormalStrength", 1.1))))
mac = g.maske(b2, "g"); renk = g.car(b1, g.V("RockTint", (1.5, 1.45, 1.36)), g.top(.35, g.car(mac, 1.65)), g.top(1, g.car(edge, .45)), g.top(.42, g.car(ao, .58)))
yb = izd("MossTex", f"{TEX}/T_Yosun_BC", 160); yn = g.tek("Normalize", g.top(vn, izn("MossNormal", f"{TEX}/T_Yosun_N", 160, 1.0))); ny = g.maske(nr, "b"); vz = g.maske(vn, "b"); oa = g.maske(orm, "r")
ym = g.sat(g.car(g.cik(g.top(g.car(vz, .65), g.car(ny, .35), g.car(g.cik(mac, .4), .9), g.car(g.cik(1, oa), .35)), g.S("MossStart", .62)), 6)); ym = g.car(ym, g.sat(g.ikili("Divide", g.cik(wz, g.S("MossZ", 130)), 120)), g.S("MossAmount", 1)); renk = g.karis(renk, g.car(yb, g.V("MossTint", (1.15, 1.2, .72))), ym)
pr = g.karis(g.maske(orm, "g"), .95, ym); z = g.cik(wz, g.car(mac, 40)); alg = g.car(g.sat(g.tek("OneMinus", g.sat(g.ikili("Divide", g.cik(z, 25), 70)))), .75); renk = g.karis(renk, g.car(renk, g.V("AlgaeTint", (.42, .50, .30))), alg); renk, pr, w = su(g, renk, pr)
g.son(renk=renk, puruz=pr, normal=g.tek("Normalize", g.karis(nr, yn, ym)), ao=g.car(ao, g.top(.3, g.car(oa, .7))), metal=0); L("M_Kaya", g.n)

# --- isik/cam ve saydam cam ---
g = G("M_CevreIsik", used_with_nanite=True); g.son(renk=g.V("Color", (.02, .02, .02)), puruz=g.S("Roughness", .08), metal=0, isima=g.car(g.V("Glow", (1, .62, .25)), g.S("GlowStrength", 1), g.top(.55, g.car(g.maske(g.uv(1), "g"), .45)))); L("M_CevreIsik", g.n)
g = G("M_FenerCam", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE); f = g.e("Fresnel"); g.son(renk=(.55, .66, .68), puruz=.04, metal=0, saydam=g.karis(.10, .55, f), parlak=.8); L("M_FenerCam", g.n)

g = G("M_FenerHuzme", blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)                # isik huzmesi: uca ve kenara dogru soner, suya ve kameraya yakin yumusar
yz = g.us(g.tek("OneMinus", g.bag(g.e("Fresnel", exponent=1.0, base_reflect_fraction=0.0))), 1.6); uzak = g.us(g.tek("OneMinus", g.sat(g.maske(g.uv(0), "r"))), 1.8); yakin = g.sat(g.ikili("Divide", g.e("PixelDepth"), 900)); df = g.e("DepthFade", opacity_default=1.0, fade_distance_default=160.0)
g.son(isima=g.car(g.V("Color", (1, .80, .50)), g.S("Strength", .6), yz, uzak, yakin, df)); L("M_FenerHuzme", g.n)


def mi(ad, ana, tex=None, **k):
    p = f"{MAT}/{ad}"; i = A.load_asset(p) if A.does_asset_exist(p) else AT.create_asset(ad, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); ana = A.load_asset(ana if ana.startswith("/") else f"{MAT}/{ana}"); ML.set_material_instance_parent(i, ana); ML.clear_all_material_instance_parameters(i)
    S, V = [str(x) for x in ML.get_scalar_parameter_names(ana)], [str(x) for x in ML.get_vector_parameter_names(ana)]
    for a, v in k.items():
        if isinstance(v, (tuple, list)): assert a in V, (ad, a); ML.set_material_instance_vector_parameter_value(i, a, unreal.LinearColor(*v, 1))
        else: assert a in S, (ad, a); ML.set_material_instance_scalar_parameter_value(i, a, float(v))
    for a, v in (tex or {}).items(): ML.set_material_instance_texture_parameter_value(i, a, A.load_asset(v))
    ML.update_material_instance(i); A.save_loaded_asset(i)


C = "M_Cevre"; AHSAP = dict(UnderTex=f"{T_}/T_RaftBeam_BC", UnderNormalTex=f"{T_}/T_RaftBeam_N"); SIVA = dict(UnderTex=f"{TEX}/T_Siva_BC", UnderNormalTex=f"{TEX}/T_Siva_N")
for ad, r in dict(Kirmizi=(.33, .030, .018), Mavi=(.018, .085, .20), Yesil=(.022, .125, .065), Sari=(.52, .27, .022), Gri=(.25, .27, .28), Turuncu=(.50, .115, .018)).items(): mi("MI_Kont_" + ad, C, PaintColor=r, Peel=.13, EdgeWear=.42, StreakAmount=.75, DirtAmount=.55, PaintRoughness=.46, HaloAmount=.85, StreakPeel=.16)
mi("MI_Kont_Pasli", C, PaintColor=(.20, .075, .045), Peel=.62, EdgeWear=.8, StreakAmount=1.3, StreakPeel=.55, DirtAmount=.8, PaintRoughness=.7, HaloWidth=.2, HaloAmount=1, Fade=.9, DecalAmount=.8, PeelSharp=8); mi("MI_Kont_Hasarli", C, PaintColor=(.028, .105, .165), Peel=.30, EdgeWear=1.0, StreakAmount=1.0, StreakPeel=.3, DirtAmount=.7, PaintRoughness=.58, HaloWidth=.14, HaloAmount=1)
mi("MI_Cev_Demir", C, PaintColor=(.055, .05, .047), Peel=.42, EdgeWear=.5, PaintMetallic=.6, PaintRoughness=.52, DirtAmount=.5, StreakAmount=.4); mi("MI_Cev_Galvaniz", C, PaintColor=(.42, .44, .45), Peel=.10, EdgeWear=.25, PaintMetallic=.9, PaintRoughness=.42, DirtAmount=.7, StreakAmount=.6)
mi("MI_Cev_Sac", C, PaintColor=(.36, .38, .385), Peel=.34, EdgeWear=.12, PaintMetallic=.75, PaintRoughness=.45, DirtAmount=.55, StreakAmount=.9, StreakPeel=.5, HaloWidth=.22, HaloAmount=.9, Fade=.7); mi("MI_Cev_Pirinc", C, PaintColor=(.58, .36, .11), Peel=0, EdgeWear=0, PaintMetallic=1, PaintRoughness=.28, DirtAmount=.8, StreakAmount=.2, WetAmount=0)
mi("MI_Cev_Siyah", C, PaintColor=(.008, .008, .009), Peel=0, EdgeWear=0, PaintRoughness=.85, DirtAmount=0, StreakAmount=0); mi("MI_Cev_Lastik", C, PaintColor=(.018, .018, .018), Peel=0, EdgeWear=0, PaintRoughness=.75, DirtAmount=.55, StreakAmount=.3); mi("MI_Cev_Korkuluk", C, PaintColor=(.018, .032, .032), Peel=.12, EdgeWear=.5, PaintRoughness=.40, DirtAmount=.35, StreakAmount=.4, HaloAmount=.9)
for ad, r, k in (("Turkuaz", (.032, .195, .185), {}), ("Kiremit", (.255, .050, .030), {}), ("Beyaz", (.56, .55, .49), dict(Peel=.12, EdgeWear=.4, DirtAmount=.45, StreakAmount=.35)), ("Kapi", (.30, .038, .024), dict(Peel=.15)), ("KapiYesil", (.030, .085, .062), dict(Peel=.15))): mi("MI_Ahsap_" + ad, C, AHSAP, **{**dict(PaintColor=r, Peel=.17, EdgeWear=.5, UnderScale=2, UnderTint=(.62, .60, .58), PaintRoughness=.62, UnderMetallic=0, StreakAmount=.55, DirtAmount=.6, RustStain=(.72, .66, .58), HaloAmount=.6, Fade=.7), **k})
for ad, r in (("Beyaz", (.60, .59, .54)), ("Kirmizi", (.37, .024, .016))): mi("MI_Siva_" + ad, C, SIVA, PaintColor=r, Peel=.11, EdgeWear=.2, UnderTint=(.62, .60, .56), UnderScale=.7, PaintRoughness=.58, UnderMetallic=0, StreakAmount=.45, DirtAmount=.45, RustStain=(.80, .74, .66), HaloAmount=.6, Fade=.45)
mi("MI_Cev_Beton", C, SIVA, Peel=3, EdgeWear=0, UnderTint=(.40, .395, .375), UnderScale=.6, UnderMetallic=0, UnderRoughness=.88, DirtAmount=.5)
for ad, r in (("Kirmizi", (.42, .022, .022)), ("Beyaz", (.62, .58, .48))): mi("MI_Kumas_" + ad, C, PaintColor=r, Peel=0, EdgeWear=0, StreakPeel=0, PaintRoughness=.92, NormalStrength=.15, DirtAmount=.5, StreakAmount=.6, WetAmount=0, Fade=.5)
for ad, r, p in (("Ag", (.045, .13, .115), .9), ("Samandira", (.62, .115, .014), .55), ("Kirmizi", (.40, .025, .018), .5), ("Balik", (.20, .235, .245), .35)): mi("MI_Cev_" + ad, C, PaintColor=r, Peel=0, EdgeWear=0, StreakPeel=0, PaintRoughness=p, NormalStrength=.4, DirtAmount=.45, StreakAmount=.3, WetAmount=0)
mi("MI_Cev_Cam", "M_CevreIsik", Color=(.012, .016, .018), Glow=(1, .55, .20), GlowStrength=.02, Roughness=.07); mi("MI_Cev_Isik", "M_CevreIsik", Color=(.6, .5, .3), Glow=(1, .66, .30), GlowStrength=5, Roughness=.3); mi("MI_Cev_Mercek", "M_CevreIsik", Color=(.32, .46, .43), Glow=(1, .80, .48), GlowStrength=.35, Roughness=.05)
mi("MI_Kaya", "M_Kaya"); M_ = f"{ART}/Materials/"
for ad, ana, r in (("Tahta", "MI_RaftDeck", (.62, .64, .66)), ("Kiris", "MI_RaftBeam", (.70, .71, .72)), ("Kutuk", "MI_RaftBark", (.95, .95, .95)), ("UcDamar", "MI_RaftLogEnd", (.75, .76, .78)), ("Halat", "MI_RaftRope", (1, 1, 1))): mi("MI_Cev_" + ad, M_ + ana, ColorTint=r, DynamicWet=0)
L("BITTI")
