"""build_ses.py'nin ürettiği wav'ları /Game/CtrlDrift/Audio/Mekanik altına alır. Editörün içinde çalışır.

SES_AD ortam değişkeni verilirse (virgüllü liste) yalnız o sesleri alır.
"""
import os, unreal

KOK = os.path.join(unreal.SystemLibrary.get_project_directory(), "SourceArt/Ses/wav")
YER = "/Game/CtrlDrift/Audio/Mekanik"
SINIF = unreal.load_asset("/Game/Audio/Mix/SC_SFX")
SEC = [x for x in os.environ.get("SES_AD", "").split(",") if x]

isler = []
for ad in sorted(os.listdir(KOK)):
    if ad.endswith(".wav") and (not SEC or ad[:-4] in SEC):
        t = unreal.AssetImportTask()
        t.filename, t.destination_path, t.automated, t.replace_existing, t.save = os.path.join(KOK, ad), YER, True, True, False
        isler.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(isler)
for t in isler:
    ses = unreal.load_asset(f"{YER}/{os.path.basename(t.filename)[:-4]}")
    ses.set_editor_property("looping", ses.get_name().endswith("_Dongu"))
    if SINIF:
        ses.set_editor_property("sound_class_object", SINIF)
    unreal.EditorAssetLibrary.save_loaded_asset(ses, only_if_is_dirty=False)
    print(ses.get_path_name(), round(ses.get_editor_property("duration"), 2), ses.get_editor_property("looping"))
