# make_boss_fly.py: makes BP_BossFly (a copy of BP_DodgerFly, so it keeps the fly model, switched over to the
# BossFly C++ class) and puts it in the FlySpawner's Boss Fly Class in the open level, then saves both.
# Run it in Unreal's Cmd box (bottom of the Output Log), with Lvl_Kitchen open and the game NOT playing:
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/make_boss_fly.py"
# Safe to run again: it reuses BP_BossFly if it's already there.

import unreal

SOURCE = "/Game/FlyGame/Flies/BP_DodgerFly"
TARGET = "/Game/FlyGame/Flies/BP_BossFly"
assets = unreal.EditorAssetLibrary
blueprints = unreal.BlueprintEditorLibrary


def log(msg):
    unreal.log_warning("BOSS FLY: " + msg)


def make():
    boss_class = unreal.load_class(None, "/Script/fruit_fly_game.BossFly")
    if not boss_class:
        log("the BossFly C++ class isn't there. quit Unreal, run the Build.sh command, open it again, then run this")
        return

    # the Blueprint: a copy of the dodger, switched to the boss class
    if assets.does_asset_exist(TARGET):
        bp = assets.load_asset(TARGET)
        log("BP_BossFly is already there, updating it")
    else:
        bp = assets.duplicate_asset(SOURCE, TARGET)
        if not bp:
            log("couldn't copy " + SOURCE)
            return
    blueprints.reparent_blueprint(bp, boss_class)
    blueprints.compile_blueprint(bp)

    # the boss's numbers, in case BP_DodgerFly had its own values for these
    boss = unreal.get_default_object(blueprints.generated_class(bp))
    for name, value in (("max_health", 30.0), ("bite_damage", 0.5), ("brain_file_name", "boss.bin"),
                        ("loom_strength", 0.8), ("dive_chance", 0.0), ("remove_after_death", 8.0)):
        try:
            boss.set_editor_property(name, value)
        except Exception as error:
            log(f"couldn't set {name}: {error}")
    assets.save_loaded_asset(bp, False)
    log("BP_BossFly saved in Content/FlyGame/Flies")

    # the spawner in the open level: send the boss with the last generation
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    spawners = [a for a in actors if a.get_class().get_name() == "FlySpawner"]
    if not spawners:
        log("no FlySpawner in the open level. open Lvl_Kitchen and run this again")
        return
    for spawner in spawners:
        spawner.set_editor_property("boss_fly_class", blueprints.generated_class(bp))
        log(f"{spawner.get_actor_label()}: Boss Fly Class = BP_BossFly, comes with generation "
            f"{spawner.get_editor_property('boss_generation')}")
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    log("all set. level saved. hit Play (to skip to the boss: FlySpawner > Spawner|Boss > Boss Generation = 1)")


make()
