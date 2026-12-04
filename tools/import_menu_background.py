# import_menu_background.py: brings the main menu art (SourceArt/UI/Textures/T_MainMenuBackground.png, 1920x1080)
# into Content/FlyGame/UI/Style, with the same picture settings as the HUD. The main menu (FlyMainMenu) shows it.
# Run it in Unreal's Cmd box (bottom of the Output Log):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/import_menu_background.py"
# Doesn't touch any other asset. Safe to run again (run it again after replacing the .png to update the menu).

import unreal

STYLE = "/Game/FlyGame/UI/Style"
NAME = "T_MainMenuBackground"
assets = unreal.EditorAssetLibrary


def log(msg):
    unreal.log_warning("MENU BACKGROUND: " + msg)


project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
task = unreal.AssetImportTask()
task.set_editor_property("filename", project + "SourceArt/UI/Textures/" + NAME + ".png")
task.set_editor_property("destination_path", STYLE)
task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True)
task.set_editor_property("save", True)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

# full quality, no blurry smaller copies (UserInterface2D, UI group, no mipmaps: same as the other HUD pictures)
art = assets.load_asset(STYLE + "/" + NAME)
if art:
    art.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    art.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    art.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    assets.save_loaded_asset(art)
    log("all set. open Lvl_Title and hit Play to see the menu")
else:
    log("couldn't import SourceArt/UI/Textures/" + NAME + ".png. did the zip unpack?")
