# show_weapons.py: lays the fly swatter and salt gun on the kitchen counter so you can look at them,
# and points the editor camera at them.
# Run it in Unreal's Cmd box (bottom of the Output Log):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/show_weapons.py"
# If the weapons aren't imported yet, it runs tools/weapon_props.py first.
# Safe to run again: if you already moved them, they stay where you put them. Ctrl+Z undoes it.
#
# spot: the open counter space between the thawing chicken and the cutting board, near the front edge.
# both point at the back wall. the swatter lies flat with its strap hanging off the front edge,
# the salt gun lies on its left side with the SALT plate facing up.

import unreal

LEVEL = "/Game/FlyGame/Maps/Lvl_Kitchen"
ART_DIR = "/Game/FlyGame/Weapons/Art"
COUNTER_TOP = 0.0
# label: mesh, location (cm), rotation. the swatter tips 1.3 degrees nose down so the pommel
# and the far end of the head both touch the counter
SHOW = {
    "Weapon_FlySwatter": ("SM_FlySwatter", (-265.0, -433.0, COUNTER_TOP + 3.4), (0.0, -1.28, 82.0)),
    "Weapon_SaltGun":    ("SM_SaltGun",    (-185.0, -330.0, COUNTER_TOP + 6.0), (-90.0, 0.0, 97.0)),
}
CAMERA = (unreal.Vector(-220.0, -640.0, 140.0), unreal.Rotator(roll=0.0, pitch=-27.0, yaw=89.0))

assets = unreal.EditorAssetLibrary
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def log(msg):
    unreal.log_warning("SHOW WEAPONS: " + msg)


if not all(assets.does_asset_exist(ART_DIR + "/" + mesh) for mesh, _, _ in SHOW.values()):
    log("weapons not imported yet, running weapon_props.py first")
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    exec(open(project + "tools/weapon_props.py").read(), {"__name__": "__main__"})

world = editor.get_editor_world()
if not world.get_path_name().startswith(LEVEL):
    levels.load_level(LEVEL)

by_label = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
placed, kept = [], []
with unreal.ScopedEditorTransaction("Show weapons"):
    for label, (mesh_name, loc, (roll, pitch, yaw)) in SHOW.items():
        mesh = assets.load_asset(ART_DIR + "/" + mesh_name)
        box = mesh.get_bounding_box()
        if box.max.x < -box.min.x:                  # the import turned it around: turn it back
            roll, pitch, yaw = -roll, -pitch, yaw + 180.0
        actor = by_label.get(label)
        if actor is not None:                       # already there: just refresh the mesh, keep your spot
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            comp.modify()
            comp.set_static_mesh(mesh)
            kept.append(label)
            continue
        actor = actors.spawn_actor_from_object(mesh, unreal.Vector(*loc),
                                               unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
        actor.set_actor_label(label)
        actor.set_folder_path("Kitchen/Weapons")
        placed.append(label)

editor.set_level_viewport_camera_info(*CAMERA)
levels.save_current_level()
log(f"placed {placed}, left where you put them {kept}. camera is looking at them")
