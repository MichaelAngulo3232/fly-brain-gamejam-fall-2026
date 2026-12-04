# import_banana_icon.py: brings in the HUD's banana life icon (T_BananaLife, rendered from Will's banana model by
# tools/render_icon_banana.py + tools/make_banana_icon.py) into Content/FlyGame/UI/Style, with the HUD picture settings.
# Run it in Unreal's Cmd box (bottom of the Output Log):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/import_banana_icon.py"
# Doesn't touch any other asset. Safe to run again.

import unreal

STYLE = "/Game/FlyGame/UI/Style"
assets = unreal.EditorAssetLibrary


def log(msg):
    unreal.log_warning("BANANA ICON: " + msg)


project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
task = unreal.AssetImportTask()
task.set_editor_property("filename", project + "SourceArt/UI/Textures/T_BananaLife.png")
task.set_editor_property("destination_path", STYLE)
task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True)
task.set_editor_property("save", True)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

# full quality, no blurry smaller copies (same settings as the other HUD pictures)
icon = assets.load_asset(STYLE + "/T_BananaLife")
if icon:
    icon.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    icon.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    icon.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    assets.save_loaded_asset(icon)
    log("all set. hit Play: the banana bunch sits on the ripeness bar")
else:
    log("couldn't import SourceArt/UI/Textures/T_BananaLife.png. did the zip unpack?")
