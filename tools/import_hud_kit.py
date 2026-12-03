# import_hud_kit.py: brings the HUD kit (FlyHUD font + the 2 bar pictures) into Content/FlyGame/UI/Style,
# where the game looks for them when it restyles Beth's HUD.
# Run it in Unreal's Cmd box (bottom of the Output Log):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/import_hud_kit.py"
# When Unreal asks about the font, click Yes (that makes the Font asset the HUD uses).
# Doesn't touch any other asset. Safe to run again.

import unreal

STYLE = "/Game/FlyGame/UI/Style"
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("HUD KIT: " + msg)


project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
files = [
    (project + "SourceArt/UI/Textures/T_RipenessFill.png", True, ""),
    (project + "SourceArt/UI/Textures/T_HungerFill.png", True, ""),
    # FlyHUD = Nosifer without the drips. asset keeps the old name so the HUD's Font stays the same.
    # not automated: Unreal asks to make the Font, say Yes
    (project + "SourceArt/UI/Fonts/FlyHUD_Regular.ttf", False, "Nosifer_Regular"),
]
tasks = []
for path, automated, name in files:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    if name:
        task.set_editor_property("destination_name", name)
    task.set_editor_property("destination_path", STYLE)
    task.set_editor_property("automated", automated)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tasks.append(task)
tools.import_asset_tasks(tasks)

# pictures for UI: full quality, no blurry smaller copies
for name in ("T_RipenessFill", "T_HungerFill"):
    tex = assets.load_asset(STYLE + "/" + name)
    if tex:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        assets.save_loaded_asset(tex)

# check what's there now
found = {"font": False, "T_RipenessFill": False, "T_HungerFill": False}
for path in assets.list_assets(STYLE, recursive=True, include_folder=False):
    asset = assets.load_asset(path)
    short = path.split("/")[-1].split(".")[0]
    if isinstance(asset, unreal.Font):
        found["font"] = True
    if short in found:
        found[short] = True
missing = [k for k, ok in found.items() if not ok]
if missing:
    log(f"still missing: {missing}. if the font is missing, run this again and click Yes when it asks about the font")
else:
    log("all set. hit Play and the HUD gets the new look")
