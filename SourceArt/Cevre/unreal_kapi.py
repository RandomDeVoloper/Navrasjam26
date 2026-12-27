"""Kapi kanadini ve bitis diregini Unreal'a alir (editor Python). Baska modele dokunmaz.

Kullanim: once  python build_kapi.py fbx_seviye01
Sonra     editorde Tools > Execute Python Script   (Kapi kapaliyken; modeli RaftGate.cpp kullanir)
"""
import unreal, os, runpy
A = unreal.EditorAssetLibrary; BURASI = os.path.dirname(os.path.abspath(__file__)); MESH = "/Game/CtrlDrift/Art/Meshes/Cevre"
os.environ["CEVRE_FBX"] = os.path.join(BURASI, "fbx_seviye01"); os.environ["CEVRE_AD"] = "SM_Kapi_Kanat,SM_Isaret_Diregi"
runpy.run_path(os.path.join(BURASI, "unreal_model.py"))
# Hareket eden kanat sala duz bir kutuyla carpar: sal lastiklere, civatalara takilmaz.
k = A.load_asset(f"{MESH}/SM_Kapi_Kanat"); S = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem); S.remove_collisions(k); S.add_simple_collisions(k, unreal.ScriptCollisionShapeType.BOX)
k.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT); A.save_loaded_asset(k); unreal.log_warning(f"NAVX kanat kutu carpisma {S.get_simple_collision_count(k)}")
