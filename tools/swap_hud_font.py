# swap_hud_font.py: swaps the HUD letters to FlyHUD (Nosifer with the drips cut off).
# it puts the new letters into the same Unreal font asset the HUD already uses,
# so WBP_HUD and the code don't change.
# Run it in Unreal's Cmd box (bottom of the Output Log), then restart Unreal:
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/swap_hud_font.py"

import unreal

STYLE = "/Game/FlyGame/UI/Style"
FACE = "Nosifer_Regular"   # the Font Face asset inside the HUD's Font (old name kept so nothing else breaks)

project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = project + "SourceArt/UI/Fonts/FlyHUD_Regular.ttf"

if not unreal.EditorAssetLibrary.does_asset_exist(STYLE + "/" + FACE):
    unreal.log_error("HUD FONT: " + STYLE + "/" + FACE + " isn't there. run tools/import_hud_kit.py instead")
else:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", STYLE)
    task.set_editor_property("destination_name", FACE)
    task.set_editor_property("automated", True)          # no popup, only the letters change
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    if task.get_editor_property("imported_object_paths"):
        unreal.log_warning("HUD FONT: done, drips are gone. restart Unreal (Cmd+Q, open it again) so the HUD picks it up")
    else:
        unreal.log_error("HUD FONT: import failed, check that " + source + " exists")
