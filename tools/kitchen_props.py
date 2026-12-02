# kitchen_props.py: swaps the gray counter shapes in Lvl_Kitchen for the real props,
# plus the faucet and the gas stovetop, makes the sink steel, and swaps the white grapple balls
# for the real objects (same idea as grapple_handles.py did for the cabinets).
# Run it in Unreal's Cmd box (bottom of the Output Log), with Lvl_Kitchen open:
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/kitchen_props.py"
# Safe to run again (re-imports the FBX files and re-places the props).
#
# what it does:
#   1. imports <project>/SourceArt/Kitchen/SM_*.fbx into Content/FlyGame/Environment/Props
#      (made in Blender by tools/blender_kitchen_props.py, already the right size, pivot at the bottom)
#   2. gives each mesh a simple box collision so the banana can stand on it, and turns Nanite off
#   3. makes one material, M_KitchenProp (Color, Roughness, Metallic), plus an instance per color
#   4. finds each gray shape in the level by its name (CuttingBoard, Toaster, ...) and swaps
#      in the real mesh: same spot, sitting on the counter, scale 1, front facing the room
#   5. sink walls and floor get the same steel as the salt shaker and toaster
#   6. grapple: deletes the 3 white balls, tags KnifeBlock, PaperTowels and Faucet "Grapple"
#      (BP_Grapple sticks to whatever tagged thing it hits)
#   7. saves everything. Ctrl+Z undoes the level part.

import os

import unreal

PROPS_DIR = "/Game/FlyGame/Environment/Props"
LEVEL = "/Game/FlyGame/Maps/Lvl_Kitchen"
PROPS = ["CuttingBoard", "KnifeBlock", "Toaster", "CoffeeMug", "FruitBowl",
         "SaltShaker", "PaperTowels", "CerealBox", "Faucet", "Cooktop", "GasBurner"]

# level actor label(s) -> mesh, new label, extra tags
SWAPS = [
    (("CuttingBoard",), "CuttingBoard", None, []),
    (("KnifeBlock",), "KnifeBlock", None, ["Grapple"]),
    (("Toaster",), "Toaster", None, []),
    (("CoffeeMug",), "CoffeeMug", None, []),
    (("FruitBowl",), "FruitBowl", None, []),
    (("SaltShaker",), "SaltShaker", None, []),
    (("PaperTowels",), "PaperTowels", None, ["Grapple"]),
    (("CerealBox",), "CerealBox", None, []),
    (("Faucet", "FaucetPost"), "Faucet", "Faucet", ["Grapple"]),
    (("Cooktop",), "Cooktop", None, []),
    (("Burner1",), "GasBurner", None, []),
    (("Burner2",), "GasBurner", None, []),
    (("Burner3",), "GasBurner", None, []),
    (("Burner4",), "GasBurner", None, []),
]
DELETE = ["FaucetArm", "Grapple_PaperTowels", "Grapple_KnifeBlock", "Grapple_Faucet"]
SINK_PREFIX = "Sink_"

# slot name: (linear color, roughness, metallic). same values the Blender preview used
COLORS = {
    "Wood":         ((0.32, 0.16, 0.06), 0.55, 0.0),
    "WoodDark":     ((0.13, 0.065, 0.025), 0.6, 0.0),
    "Steel":        ((0.62, 0.63, 0.65), 0.28, 1.0),
    "BlackPlastic": ((0.015, 0.015, 0.017), 0.45, 0.0),
    "MugRed":       ((0.50, 0.05, 0.04), 0.25, 0.0),
    "Coffee":       ((0.035, 0.015, 0.008), 0.08, 0.0),
    "BowlBlue":     ((0.06, 0.17, 0.42), 0.22, 0.0),
    "AppleRed":     ((0.30, 0.012, 0.015), 0.3, 0.0),
    "AppleGreen":   ((0.30, 0.55, 0.05), 0.35, 0.0),
    "Orange":       ((0.80, 0.20, 0.01), 0.6, 0.0),
    "Stem":         ((0.10, 0.06, 0.02), 0.7, 0.0),
    "Leaf":         ((0.06, 0.25, 0.03), 0.5, 0.0),
    "Paper":        ((0.88, 0.88, 0.85), 0.85, 0.0),
    "Cardboard":    ((0.42, 0.27, 0.13), 0.85, 0.0),
    "SaltGlass":    ((0.80, 0.82, 0.85), 0.12, 0.0),
    "CerealRed":    ((0.62, 0.04, 0.03), 0.6, 0.0),
    "CerealWhite":  ((0.90, 0.89, 0.85), 0.6, 0.0),
    "CerealYellow": ((0.95, 0.62, 0.03), 0.5, 0.0),
    "CerealBlue":   ((0.05, 0.20, 0.60), 0.4, 0.0),
    "Enamel":       ((0.02, 0.02, 0.022), 0.22, 0.0),
    "CastIron":     ((0.03, 0.03, 0.03), 0.7, 0.0),
    "BurnerMetal":  ((0.22, 0.22, 0.23), 0.5, 1.0),
}

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(msg):
    unreal.log_warning("KITCHEN PROPS: " + msg)


# ---- 1. import ----
project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
src = project + "SourceArt/Kitchen/"
tasks = []
for name in PROPS:
    fbx = src + "SM_" + name + ".fbx"
    if not os.path.exists(fbx):
        log("missing " + fbx)
        continue
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", PROPS_DIR)
    task.set_editor_property("automated", True)          # no dialogs
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tasks.append(task)
tools.import_asset_tasks(tasks)
log(f"imported {len(tasks)} FBX files")


def find_mesh(name):
    want = "SM_" + name
    found = []
    for path in assets.list_assets(PROPS_DIR, recursive=True, include_folder=False):
        short = path.split("/")[-1].split(".")[0]
        if short == want or short.startswith(want + "_"):
            asset = assets.load_asset(path)
            if isinstance(asset, unreal.StaticMesh):
                found.append(asset)
    found.sort(key=lambda m: (m.get_name() != want, m.get_name()))
    return found[0] if found else None


meshes = {name: find_mesh(name) for name in PROPS}
missing = [n for n, m in meshes.items() if m is None]
if missing:
    raise RuntimeError(f"couldn't find these meshes in {PROPS_DIR}: {missing}")

# ---- 2. collision and Nanite ----
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
shapes = getattr(unreal, "ScriptCollisionShapeType", None) or getattr(unreal, "ScriptingCollisionShapeType")
for name, mesh in meshes.items():
    sme.remove_collisions(mesh)
    hulls = False
    if name == "Faucet":   # a box would wall off the sink under the arch, so follow the shape
        try:
            hulls = sme.set_convex_decomposition_collisions(mesh, 12, 16, 100000)
        except Exception as e:
            log(f"(faucet shaped collision failed, using a box: {e})")
    if not hulls:
        sme.add_simple_collisions(mesh, shapes.BOX)
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        if nanite.get_editor_property("enabled"):
            nanite.set_editor_property("enabled", False)
            mesh.set_editor_property("nanite_settings", nanite)
    except Exception as e:
        log(f"(couldn't check Nanite on {name}: {e})")

# ---- 3. materials ----
master_path = PROPS_DIR + "/M_KitchenProp"
if assets.does_asset_exist(master_path):
    master = assets.load_asset(master_path)
    mel.delete_all_material_expressions(master)
else:
    master = tools.create_asset("M_KitchenProp", PROPS_DIR, unreal.Material, unreal.MaterialFactoryNew())
color = mel.create_material_expression(master, unreal.MaterialExpressionVectorParameter, -400, -100)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -400, 100)
rough.set_editor_property("parameter_name", "Roughness")
rough.set_editor_property("default_value", 0.5)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
metal = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -400, 250)
metal.set_editor_property("parameter_name", "Metallic")
metal.set_editor_property("default_value", 0.0)
mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
mel.recompile_material(master)
assets.save_loaded_asset(master)

instances = {}
for slot, (rgb, r, m) in COLORS.items():
    name = "MI_Prop_" + slot
    path = PROPS_DIR + "/" + name
    if assets.does_asset_exist(path):
        mi = assets.load_asset(path)
    else:
        mi = tools.create_asset(name, PROPS_DIR, unreal.MaterialInstanceConstant,
                                unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", r)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", m)
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    instances[slot] = mi


def flame_material():
    """blue gas flame: glows, fades out at the tips, and each little flame dances on its own
    (tips bob up and down and brighten/dim together, a bit out of step with their neighbors)"""
    path = PROPS_DIR + "/M_GasFlame"
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset("M_GasFlame", PROPS_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    def node(cls, x, y, **props):
        n = mel.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def link(a, b, pin=""):
        mel.connect_material_expressions(a, "", b, pin)

    color = node(unreal.MaterialExpressionVectorParameter, -900, -300,
                 parameter_name="FlameColor", default_value=unreal.LinearColor(0.15, 0.45, 1.0, 1.0))
    bright = node(unreal.MaterialExpressionScalarParameter, -900, -100, parameter_name="Brightness", default_value=6.0)
    speed = node(unreal.MaterialExpressionScalarParameter, -1300, 350, parameter_name="DanceSpeed", default_value=7.0)
    height = node(unreal.MaterialExpressionScalarParameter, -500, 650, parameter_name="DanceHeight", default_value=4.0)

    # V: 0 at the base of each flame, 1 at the tip
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1300, 100)
    v = node(unreal.MaterialExpressionComponentMask, -1100, 100, r=False, g=True, b=False, a=False)
    fade = node(unreal.MaterialExpressionOneMinus, -900, 100)
    link(uv, v)
    link(v, fade)

    # wave = sin(2pi * (time * speed + position offset)): each flame is a bit out of step with the next
    wp = node(unreal.MaterialExpressionWorldPosition, -1300, 550)
    spread = node(unreal.MaterialExpressionConstant3Vector, -1300, 700,
                  constant=unreal.LinearColor(0.012, 0.012, 0.0, 1.0))
    phase = node(unreal.MaterialExpressionDotProduct, -1100, 600)
    link(wp, phase, "A")
    link(spread, phase, "B")
    time = node(unreal.MaterialExpressionTime, -1300, 250)
    t = node(unreal.MaterialExpressionMultiply, -1100, 300)
    link(time, t, "A")
    link(speed, t, "B")
    arg = node(unreal.MaterialExpressionAdd, -900, 400)
    link(t, arg, "A")
    link(phase, arg, "B")
    wave = node(unreal.MaterialExpressionSine, -700, 400, period=1.0)
    link(arg, wave)

    # brightness: 0.75 to 1.0 with the wave
    wob = node(unreal.MaterialExpressionMultiply, -500, 300, const_b=0.125)
    flicker = node(unreal.MaterialExpressionAdd, -300, 300, const_b=0.875)
    link(wave, wob, "A")
    link(wob, flicker, "A")

    glow1 = node(unreal.MaterialExpressionMultiply, -600, -200)
    glow2 = node(unreal.MaterialExpressionMultiply, -400, -100)
    glow3 = node(unreal.MaterialExpressionMultiply, -200, 0)
    link(color, glow1, "A")
    link(bright, glow1, "B")
    link(glow1, glow2, "A")
    link(fade, glow2, "B")
    link(glow2, glow3, "A")
    link(flicker, glow3, "B")
    mel.connect_material_property(glow3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # movement: tips bob up and down by DanceHeight cm, the base stays put
    tip = node(unreal.MaterialExpressionMultiply, -500, 500)
    link(wave, tip, "A")
    link(v, tip, "B")
    amount = node(unreal.MaterialExpressionMultiply, -300, 550)
    link(tip, amount, "A")
    link(height, amount, "B")
    up = node(unreal.MaterialExpressionConstant3Vector, -300, 750, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    offset = node(unreal.MaterialExpressionMultiply, -100, 600)
    link(amount, offset, "A")
    link(up, offset, "B")
    mel.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


instances["Flame"] = flame_material()
COLORS_AND_FLAME = set(COLORS) | {"Flame"}


def slot_key(slot):
    if slot in COLORS_AND_FLAME:
        return slot
    hits = [k for k in COLORS_AND_FLAME if k.lower() in slot.lower()]
    return max(hits, key=len) if hits else None   # longest match, so "WoodDark" beats "Wood"


for name, mesh in meshes.items():
    slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
    for i, slot in enumerate(slots):
        key = slot_key(slot)
        if key is None:
            log(f"{name}: slot '{slot}' has no color, left as is")
            continue
        mesh.set_material(i, instances[key])
    assets.save_loaded_asset(mesh)

# drop materials the importer made on its own (nothing uses them now)
for path in assets.list_assets(PROPS_DIR, recursive=True, include_folder=False):
    short = path.split("/")[-1].split(".")[0]
    if short.startswith("MI_Prop_") or short in ("M_KitchenProp", "M_GasFlame") or short.startswith("SM_"):
        continue
    asset = assets.load_asset(path)
    if isinstance(asset, unreal.MaterialInterface) and not assets.find_package_referencers_for_asset(path, False):
        assets.delete_asset(path)
        log("removed unused " + short)

# ---- 4. which way is the front? the cereal box label side sticks out a bit past the back
box_bounds = meshes["CerealBox"].get_bounding_box()
label_at_plus_y = (box_bounds.max.y + box_bounds.min.y) > 0
front_fix = 180.0 if label_at_plus_y else 0.0   # the room is toward -Y (back wall is at +Y)
log(f"front check: label side at {'+Y' if label_at_plus_y else '-Y'}, turning props by {front_fix:.0f} deg")

# ---- 5. swap them into the level ----
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not world.get_path_name().startswith(LEVEL):
    levels.load_level(LEVEL)

by_label = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
swapped, deleted, steel = [], [], []
with unreal.ScopedEditorTransaction("Kitchen props"):
    for labels, mesh_name, new_label, extra_tags in SWAPS:
        actor = next((by_label[l] for l in labels if l in by_label), None)
        if actor is None:
            log(f"no actor named {labels[0]} in the level, skipped")
            continue
        comp = actor.get_component_by_class(unreal.StaticMeshComponent)
        comp.modify()
        actor.modify()
        loc = actor.get_actor_location()
        current = comp.get_editor_property("static_mesh")
        if current is not None and current.get_path_name().startswith("/Engine/BasicShapes"):
            bottom = loc.z - actor.get_actor_scale3d().z * 50.0   # basic shapes are 100 cm, centered
            yaw = actor.get_actor_rotation().yaw + front_fix
        else:
            bottom = loc.z                                        # already a prop: pivot is the bottom
            yaw = actor.get_actor_rotation().yaw
        comp.set_static_mesh(meshes[mesh_name])
        try:
            comp.set_editor_property("override_materials", [])  # let the mesh's own colors show
        except Exception:
            pass
        actor.set_actor_scale3d(unreal.Vector(1.0, 1.0, 1.0))
        actor.set_actor_location(unreal.Vector(loc.x, loc.y, bottom), False, False)
        actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), False)
        if new_label:
            actor.set_actor_label(new_label)
        if extra_tags:
            tags = list(actor.tags)
            for t in extra_tags:
                if unreal.Name(t) not in tags:
                    tags.append(unreal.Name(t))
            actor.set_editor_property("tags", tags)
        swapped.append(new_label or labels[0])

    for label in DELETE:
        if label in by_label:
            actors.destroy_actor(by_label[label])
            deleted.append(label)

    for label, actor in by_label.items():
        if label.startswith(SINK_PREFIX):
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            comp.modify()
            for i in range(comp.get_num_materials()):
                comp.set_material(i, instances["Steel"])
            steel.append(label)

levels.save_current_level()
log(f"sink parts made steel: {', '.join(steel) or 'none found'}")
log(f"deleted: {', '.join(deleted) or 'nothing (already gone)'}")
log(f"DONE: swapped {len(swapped)} of {len(SWAPS)}: {', '.join(swapped)}")
