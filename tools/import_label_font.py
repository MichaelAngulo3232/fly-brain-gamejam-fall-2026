# import_label_font.py: brings in the lab-label font (Courier Prime Bold + Regular, for the specimen tag on the brain picture)
# into Content/FlyGame/UI/Fonts, and the kill counter icon (T_FlyKill) into Content/FlyGame/UI/Style.
# Run it in Unreal's Cmd box (bottom of the Output Log):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/import_label_font.py"
# Unreal asks about each font (twice): click Yes both times (that makes the Font assets the tag uses).
# Doesn't touch any other asset. Safe to run again.

import unreal

FONTS = "/Game/FlyGame/UI/Fonts"     # its own folder: the HUD font lives in UI/Style, they must not mix
STYLE = "/Game/FlyGame/UI/Style"
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("LABEL FONT: " + msg)


project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
files = [
    (project + "SourceArt/UI/Textures/T_FlyKill.png", STYLE, True),
    # not automated: Unreal asks to make each Font, say Yes
    (project + "SourceArt/UI/Fonts/CourierPrime_Bold.ttf", FONTS, False),
    (project + "SourceArt/UI/Fonts/CourierPrime_Regular.ttf", FONTS, False),
]
tasks = []
for path, folder, automated in files:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", automated)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tasks.append(task)
tools.import_asset_tasks(tasks)

# the icon: full quality, no blurry smaller copies (same settings as the HUD bar pictures)
icon = assets.load_asset(STYLE + "/T_FlyKill")
if icon:
    icon.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    icon.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    icon.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    assets.save_loaded_asset(icon)

# check what's there now
fonts = [p.split("/")[-1].split(".")[0] for p in assets.list_assets(FONTS, recursive=True, include_folder=False)
         if isinstance(assets.load_asset(p), unreal.Font)]
has_bold = any("CourierPrime_Bold" in f for f in fonts)
has_regular = any("CourierPrime_Regular" in f for f in fonts)
missing = [name for name, ok in (("Courier Prime Bold font", has_bold), ("Courier Prime Regular font", has_regular),
                                 ("T_FlyKill", bool(icon))) if not ok]
if missing:
    log(f"still missing: {missing}. if the font is missing, run this again and click Yes when it asks about the font")
else:
    log("all set. hit Play: the specimen tag on the brain picture is in Courier Prime, and the kill counter has its icon")
