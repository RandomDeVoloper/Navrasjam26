"""Zipkini, baligi ve harpun seslerini Unreal'a alir (editor Python). Baska varliga dokunmaz.

Kullanim: once  python build_harpun.py fbx_seviye01   ve   python ../Ses/build_ses.py
Sonra     editorde Tools > Execute Python Script   (ya da UnrealEditor-Cmd <proje> -run=pythonscript -script=...)
"""
import unreal, os, runpy
A = unreal.EditorAssetLibrary; BURASI = os.path.dirname(os.path.abspath(__file__))
os.environ["CEVRE_FBX"] = os.path.join(BURASI, "fbx_seviye01"); os.environ["CEVRE_AD"] = "SM_Zipkin,SM_Balik"
runpy.run_path(os.path.join(BURASI, "unreal_model.py"))
os.environ["SES_AD"] = "SW_Harpun_At,SW_Harpun_Sapla,SW_Harpun_Ip_Dongu,SW_Suya_Dalis"
runpy.run_path(os.path.join(BURASI, "..", "Ses", "unreal_ses.py"))
