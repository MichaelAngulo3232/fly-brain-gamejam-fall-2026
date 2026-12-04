# spawn_spots.py: where the banana starts, and where generations 1 and 2 of the flies come in.
# Run it in Unreal's Cmd box (bottom of the Output Log), with Play stopped:
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/spawn_spots.py"
# Safe to run again: it only moves things, it doesn't add anything.
#
#   - the banana (PlayerStart): on top of the kitchen's upper cabinets, looking down the kitchen at the window,
#     so the first thing you see is generation 1 coming in. respawns (a banana lost) start there too
#   - generation 1: right inside the kitchen window. generation 2: right inside the living room window
#     (same numbers as tools/living_room_data.json, so running living_room.py again keeps them)
#   - generation 3 and the boss: in the pantry, unchanged

import json

import unreal

LEVEL = "/Game/FlyGame/Maps/Lvl_Kitchen"

# on the upper cabinets: their top is at z 1150 (x -1800..1800, y 100..500). the banana's capsule is 90 cm half-tall
BANANA_SPOT = unreal.Vector(1200.0, 300.0, 1250.0)
BANANA_YAW = 180.0   # facing -X: down the cabinets toward the kitchen window


def log(msg):
    unreal.log_warning("SPAWN SPOTS: " + msg)


levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
try:
    if levels.is_in_play_in_editor():
        raise RuntimeError("stop Play first, then run this again")
except AttributeError:
    pass

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not world.get_path_name().startswith(LEVEL):
    levels.load_level(LEVEL)

project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA = json.load(open(project + "tools/living_room_data.json"))

level_actors = actors.get_all_level_actors()
by_label = {a.get_actor_label(): a for a in level_actors}

with unreal.ScopedEditorTransaction("Spawn spots"):
    # the banana
    starts = [a for a in level_actors if isinstance(a, unreal.PlayerStart)]
    if not starts:
        log("no PlayerStart in the level: add one (Place Actors > Basic > Player Start), then run this again")
    for start in starts:
        start.set_actor_location(BANANA_SPOT, False, False)
        start.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=BANANA_YAW), False)
        log(f"{start.get_actor_label()}: the banana starts on top of the upper cabinets")
    if len(starts) > 1:
        log(f"there are {len(starts)} PlayerStarts, all moved to the same spot (one is enough)")

    # the flies
    for sp in DATA["spawn_points"]:
        point = by_label.get(sp["name"])
        if point is None:
            log(f"{sp['name']} isn't in the level: run tools/living_room.py first")
            continue
        point.set_actor_location(unreal.Vector(*sp["at"]), False, False)
        point.set_editor_property("radius", float(sp["radius"]))
        log(f"{sp['name']}: at {sp['at']}, spread {sp['radius']} cm")

levels.save_current_level()
log("DONE: saved. hit Play")
