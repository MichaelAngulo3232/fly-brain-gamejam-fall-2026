# living_room.py: builds the living room next to the kitchen in Lvl_Kitchen, and hooks up the door between them.
# Run it in Unreal's Cmd box (bottom of the Output Log), after building the C++ (it needs the new classes):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/living_room.py"
# Safe to run again: it removes everything it made last time (tag "LivingRoom") and builds it fresh.
#
# what it does:
#   1. imports SourceArt/LivingRoom/SM_*.fbx (made by tools/blender_living_props.py) and the painting
#      into Content/FlyGame/Environment/LivingRoom, with collision (simple boxes; walk-on shapes for the
#      couch and bookshelf; none for leaves, curtains and fan blades) and Nanite off
#   2. materials: a color instance per slot (same M_KitchenProp master as the kitchen), a glowing lamp shade,
#      the TV screen (M_TVScreen), the painting, a warm wall paint and a wood floor (same textures as the kitchen)
#   3. kitchen, only what the door needs: the right wall gets a doorway (split in 3 pieces around it),
#      the old door becomes a HouseDoor (opens after generation 1), the banana cross becomes a BananaCross
#      (knock it down: 20 flies). nothing else in the kitchen is touched
#   4. the living room: floor, ceiling, walls, a window with curtains, door casing, baseboards, the furniture,
#      the TV (FlyTV) and its remote (TVRemote), the bouncy couch cushions (HouseBouncePad), the ceiling fan
#      (HouseCeilingFan), lamps with their lights. small things are loose: knock them over and they fall
#   5. the pantry (the boss room) behind the living room: a door that opens after generation 2, shelves full of
#      food (the loose cans and jars fall), a swinging bare bulb (HouseHangingBulb). the middle of the floor is
#      left open: the boss comes out in the air there
#   6. rooms (HouseRoom) so flies find their way from room to room, and a spawn point per generation
#      (FlySpawnPoint): generation 1 by the kitchen window, 2 by the living room window, 3 and the boss in the pantry
#   7. saves. layout and colors are in tools/living_room_data.json

import json
import os

import unreal

LEVEL = "/Game/FlyGame/Maps/Lvl_Kitchen"
ENV = "/Game/FlyGame/Environment"
PROPS = ENV + "/Props"
LIVING = ENV + "/LivingRoom"
TEXTURES = LIVING + "/Textures"
TAG = unreal.Name("LivingRoom")
GRAPPLE = unreal.Name("Grapple")

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def log(msg):
    unreal.log_warning("LIVING ROOM: " + msg)


project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA = json.load(open(project + "tools/living_room_data.json"))
REPORT = json.load(open(project + "SourceArt/LivingRoom/living_props_report.json"))
ROOM = DATA["room"]

# ---- 0. checks ----
try:
    if levels.is_in_play_in_editor():
        raise RuntimeError("stop Play first, then run this again")
except AttributeError:
    pass
NEEDED = ["HouseDoor", "BananaCross", "FlyTV", "TVRemote", "HouseBouncePad", "HouseCeilingFan",
          "HouseRoom", "FlySpawnPoint", "HouseHangingBulb"]
missing = [n for n in NEEDED if getattr(unreal, n, None) is None]
if missing:
    raise RuntimeError(f"these C++ classes aren't built yet: {missing}. quit Unreal, build, open it, run this again")

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not world.get_path_name().startswith(LEVEL):
    levels.load_level(LEVEL)

# ---- 1. import the models and the painting ----
src = project + "SourceArt/LivingRoom/"
REMOVED = ["VinegarJar", "Puddle", "AppleCrate", "RotCrate"]   # taken out: not imported, deleted from Content (end of script)
MESHES = [f[3:-4] for f in sorted(os.listdir(src))
          if f.startswith("SM_") and f.endswith(".fbx") and f[3:-4] not in REMOVED]
tasks = []
for name in MESHES:
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src + "SM_" + name + ".fbx")
    task.set_editor_property("destination_path", LIVING)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tasks.append(task)
pic_task = unreal.AssetImportTask()
pic_task.set_editor_property("filename", src + "Textures/T_ArtBananaSunset.png")
pic_task.set_editor_property("destination_path", TEXTURES)
pic_task.set_editor_property("automated", True)
pic_task.set_editor_property("replace_existing", True)
pic_task.set_editor_property("save", True)
tasks.append(pic_task)
tools.import_asset_tasks(tasks)
log(f"imported {len(MESHES)} models and the painting")


def find_mesh(name, folder=LIVING):
    want = "SM_" + name
    found = []
    for path in assets.list_assets(folder, recursive=True, include_folder=False):
        short = path.split("/")[-1].split(".")[0]
        if short == want or short.startswith(want + "_"):
            asset = assets.load_asset(path)
            if isinstance(asset, unreal.StaticMesh):
                found.append(asset)
    found.sort(key=lambda m: (m.get_name() != want, m.get_name()))
    return found[0] if found else None


meshes = {name: find_mesh(name) for name in MESHES}
lost = [n for n, m in meshes.items() if m is None]
if lost:
    raise RuntimeError(f"couldn't find these models after importing: {lost}")

# collision: boxes for most; the shape itself where the banana walks on/into it; nothing on leaves, curtains, blades
COMPLEX = {p["mesh"] for p in DATA["props"] if p.get("collision") == "complex"} | {"PantryShelfSide", "PantryShelfBack"}
NONE = {p["mesh"] for p in DATA["props"] if p.get("collision") == "none"} | {"FanBlades", "BulbCord"}
PAINT = DATA["paint"]
shapes = getattr(unreal, "ScriptCollisionShapeType", None) or getattr(unreal, "ScriptingCollisionShapeType")
for name, mesh in meshes.items():
    sme.remove_collisions(mesh)
    try:
        body = mesh.get_editor_property("body_setup")
    except Exception:
        body = None
    if name in COMPLEX and body is None:
        sme.add_simple_collisions(mesh, shapes.BOX)
    elif name in COMPLEX:
        try:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        except Exception as e:
            log(f"(walk-on collision failed on {name}, it gets a box: {e})")
            sme.add_simple_collisions(mesh, shapes.BOX)
    else:
        if body is not None:
            try:
                body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
            except Exception:
                pass
        if name not in NONE:
            sme.add_simple_collisions(mesh, shapes.BOX)
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        if nanite.get_editor_property("enabled"):
            nanite.set_editor_property("enabled", False)
            mesh.set_editor_property("nanite_settings", nanite)
    except Exception as e:
        log(f"(couldn't check Nanite on {name}: {e})")

# ---- 2. materials ----


def fresh_material(path):
    if assets.does_asset_exist(path):
        m = assets.load_asset(path)
        mel.delete_all_material_expressions(m)
        return m
    folder, name = path.rsplit("/", 1)
    return tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def node(m, cls, x, y, **props):
    n = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


master = assets.load_asset(PROPS + "/M_KitchenProp")
if master is None:
    raise RuntimeError("M_KitchenProp is missing (it comes with the kitchen props)")
instances = {}
for slot, (rgb, rough, metal) in DATA["colors"].items():
    path = LIVING + "/MI_Living_" + slot
    mi = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        "MI_Living_" + slot, LIVING, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    instances[slot] = mi

# the painting
painting = None
for path in assets.list_assets(TEXTURES, recursive=True, include_folder=False):
    a = assets.load_asset(path)
    if isinstance(a, unreal.Texture2D) and a.get_name() == "T_ArtBananaSunset":
        painting = a
pic_master = assets.load_asset(PROPS + "/M_Picture")
if painting and pic_master:
    path = LIVING + "/MI_Pic_ArtBananaSunset"
    mi = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        "MI_Pic_ArtBananaSunset", LIVING, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, pic_master)
    mel.set_material_instance_texture_parameter_value(mi, "Picture", painting)
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", 0.75)
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    instances["Picture"] = mi
else:
    log("painting or M_Picture missing: the canvas stays plain")

# the TV screen: shows a texture (the TV puts its live picture in "Screen"), glowing
tv_mat = fresh_material(LIVING + "/M_TVScreen")
black = node(tv_mat, unreal.MaterialExpressionConstant3Vector, -500, -200, constant=unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
mel.connect_material_property(black, "", unreal.MaterialProperty.MP_BASE_COLOR)
screen = node(tv_mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0, parameter_name="Screen")
if painting:
    screen.set_editor_property("texture", painting)
bright = node(tv_mat, unreal.MaterialExpressionScalarParameter, -700, 250, parameter_name="Brightness", default_value=1.4)
glow = node(tv_mat, unreal.MaterialExpressionMultiply, -350, 50)
mel.connect_material_expressions(screen, "RGB", glow, "A")
mel.connect_material_expressions(bright, "", glow, "B")
mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
gloss = node(tv_mat, unreal.MaterialExpressionConstant, -350, 250, r=0.15)
mel.connect_material_property(gloss, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(tv_mat)
assets.save_loaded_asset(tv_mat)
instances["Screen"] = tv_mat

# lamp shades: linen that glows warm from the bulb inside
shade_mat = fresh_material(LIVING + "/M_LampShade")
lr = DATA["colors"]["LampShade"][0]
linen = node(shade_mat, unreal.MaterialExpressionConstant3Vector, -500, -100, constant=unreal.LinearColor(lr[0], lr[1], lr[2], 1.0))
mel.connect_material_property(linen, "", unreal.MaterialProperty.MP_BASE_COLOR)
sg = PAINT["lamp_shade_glow"]
warm = node(shade_mat, unreal.MaterialExpressionConstant3Vector, -500, 150, constant=unreal.LinearColor(sg[0], sg[1], sg[2], 1.0))
mel.connect_material_property(warm, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
shade_mat.set_editor_property("two_sided", True)
mel.recompile_material(shade_mat)
assets.save_loaded_asset(shade_mat)
instances["LampShade"] = shade_mat

lamp_glow = assets.load_asset(ENV + "/M_LampGlow")
if lamp_glow:
    instances["LampGlass"] = lamp_glow


def world_tiled(name, tex_name, tile_cm, tint=None, flat=False):
    """same as the kitchen's floor and walls: the texture repeats every tile_cm in the world"""
    tex = assets.load_asset(ENV + "/" + tex_name)
    if tex is None:
        log(f"{tex_name} missing: {name} is a plain color")
        return None
    m = fresh_material(LIVING + "/" + name)
    wp = node(m, unreal.MaterialExpressionWorldPosition, -1400, 0)
    if flat:
        uv_cm = node(m, unreal.MaterialExpressionComponentMask, -1200, 0, r=True, g=True, b=False, a=False)
        mel.connect_material_expressions(wp, "", uv_cm, "")
    else:
        xz = node(m, unreal.MaterialExpressionComponentMask, -1200, -100, r=True, g=False, b=True, a=False)
        yz = node(m, unreal.MaterialExpressionComponentMask, -1200, 100, r=False, g=True, b=True, a=False)
        nrm = node(m, unreal.MaterialExpressionVertexNormalWS, -1400, 300)
        nx = node(m, unreal.MaterialExpressionComponentMask, -1200, 300, r=True, g=False, b=False, a=False)
        absx = node(m, unreal.MaterialExpressionAbs, -1050, 300)
        side = node(m, unreal.MaterialExpressionRound, -900, 300)
        uv_cm = node(m, unreal.MaterialExpressionLinearInterpolate, -800, 0)
        mel.connect_material_expressions(wp, "", xz, "")
        mel.connect_material_expressions(wp, "", yz, "")
        mel.connect_material_expressions(nrm, "", nx, "")
        mel.connect_material_expressions(nx, "", absx, "")
        mel.connect_material_expressions(absx, "", side, "")
        mel.connect_material_expressions(xz, "", uv_cm, "A")
        mel.connect_material_expressions(yz, "", uv_cm, "B")
        mel.connect_material_expressions(side, "", uv_cm, "Alpha")
    uv = node(m, unreal.MaterialExpressionDivide, -600, 0, const_b=tile_cm)
    mel.connect_material_expressions(uv_cm, "", uv, "A")
    pic = node(m, unreal.MaterialExpressionTextureSample, -400, 0, texture=tex)
    mel.connect_material_expressions(uv, "", pic, "UVs")
    if tint is None:
        mel.connect_material_property(pic, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        color = node(m, unreal.MaterialExpressionConstant3Vector, -400, 300, constant=unreal.LinearColor(tint[0], tint[1], tint[2], 1.0))
        mul = node(m, unreal.MaterialExpressionMultiply, -150, 100)
        mel.connect_material_expressions(pic, "RGB", mul, "A")
        mel.connect_material_expressions(color, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = node(m, unreal.MaterialExpressionConstant, -150, 300, r=0.5 if flat else 0.85)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    assets.save_loaded_asset(m)
    return m


M_WALL_LIVING = world_tiled("M_WallLiving", "beige_wall_001_diff_1k", 2000.0, tint=PAINT["living_wall"])
M_FLOOR_WOOD = world_tiled("M_FloorWood", "Wood051_1K-JPG_Color", 700.0, tint=PAINT["living_floor"], flat=True)
M_WALL_PANTRY = world_tiled("M_WallPantry", "beige_wall_001_diff_1k", 2000.0, tint=PAINT["pantry_wall"])
M_TRIM = assets.load_asset(ENV + "/M_TrimWhite")
M_GLASS = assets.load_asset(ENV + "/M_Glass")
M_WALL_KITCHEN = assets.load_asset(ENV + "/M_Wall")
M_DARK_METAL = assets.load_asset(ENV + "/M_DarkMetal")
M_WALL_LIVING = M_WALL_LIVING or M_WALL_KITCHEN
M_FLOOR_WOOD = M_FLOOR_WOOD or assets.load_asset(ENV + "/M_Wood")
M_WALL_PANTRY = M_WALL_PANTRY or M_WALL_LIVING
M_FLOOR_TILES = assets.load_asset(ENV + "/M_Floor") or M_FLOOR_WOOD

# every slot on the new models gets its material
for name, mesh in meshes.items():
    slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
    for i, slot in enumerate(slots):
        key = slot if slot in instances else next((k for k in sorted(instances, key=len, reverse=True) if k.lower() in slot.lower()), None)
        if key is None:
            log(f"{name}: slot '{slot}' has no color, left as is")
            continue
        mesh.set_material(i, instances[key])
    assets.save_loaded_asset(mesh)

# drop materials the importer made on its own (nothing uses them now)
for path in assets.list_assets(LIVING, recursive=True, include_folder=False):
    short = path.split("/")[-1].split(".")[0]
    if short.startswith(("MI_Living_", "MI_Pic_", "SM_", "M_TVScreen", "M_LampShade", "M_WallLiving", "M_FloorWood",
                         "M_WallPantry", "T_")):
        continue
    a = assets.load_asset(path)
    if isinstance(a, unreal.MaterialInterface) and not assets.find_package_referencers_for_asset(path, False):
        assets.delete_asset(path)

# ---- 3. clear what this script made last time ----
removed = 0
for a in actors.get_all_level_actors():
    if TAG in a.tags:
        actors.destroy_actor(a)
        removed += 1
if removed:
    log(f"removed {removed} things from the last run")
by_label = {a.get_actor_label(): a for a in actors.get_all_level_actors()}


def tag_and_file(actor, name, folder, extra_tags=()):
    actor.set_actor_label(name)
    actor.set_folder_path(folder)
    actor.set_editor_property("tags", [TAG] + [unreal.Name(t) for t in extra_tags])
    return actor


CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")


def cube(name, x0, x1, y0, y1, z0, z1, mat, folder="LivingRoom/Room", shadow=True):
    """a box from (x0, y0, z0) to (x1, y1, z1), in cm"""
    a = actors.spawn_actor_from_object(CUBE, unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    a.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0))
    c = a.get_component_by_class(unreal.StaticMeshComponent)
    if mat is not None:
        c.set_material(0, mat)
    c.set_cast_shadow(shadow)
    return tag_and_file(a, name, folder)


def part(actor, prop, cls=unreal.StaticMeshComponent):
    """a component of one of the new C++ actors"""
    try:
        c = actor.get_editor_property(prop)
        if c is not None:
            return c
    except Exception:
        pass
    want = prop.replace("_", "").lower()
    for c in actor.get_components_by_class(cls):
        if c.get_name().lower() == want:
            return c
    raise RuntimeError(f"{actor.get_actor_label()} has no {prop}")


def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def make_loose(c, mass):
    """a thing the banana can knock over: it falls, rolls and settles"""
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_collision_profile_name("PhysicsActor")
    c.set_simulate_physics(True)
    c.set_mass_override_in_kg(unreal.Name(""), float(mass), True)
    c.set_linear_damping(0.4)
    c.set_angular_damping(0.8)
    try:
        c.set_use_ccd(True)                     # small and quick: don't let it fall through a shelf
    except Exception:
        pass


W, E, S, N = ROOM["west"], ROOM["east"], ROOM["south"], ROOM["north"]
FLOOR, CEIL, WALL = ROOM["floor"], ROOM["ceiling"], ROOM["wall"]
DY0, DY1 = ROOM["door_y"]
DTOP = ROOM["door_top"]
CAS, CAS_D = ROOM["casing"], ROOM["casing_depth"]
SKIN = ROOM["skin"]

with unreal.ScopedEditorTransaction("Living room"):
    # ---- 3. kitchen: a doorway in the right wall, the door, the banana cross ----
    old_wall = by_label.get("RightWall")
    if old_wall is not None:
        c = old_wall.get_component_by_class(unreal.StaticMeshComponent)
        if c and c.get_material(0):
            M_WALL_KITCHEN = c.get_material(0)
        actors.destroy_actor(old_wall)
        log("the kitchen's right wall now has a doorway (split in 3 pieces around it)")
    wx0, wx1 = W - WALL, W
    cube("RightWall_Front", wx0, wx1, S - WALL, DY0, FLOOR, CEIL, M_WALL_KITCHEN, "Kitchen")
    cube("RightWall_Back", wx0, wx1, DY1, N + WALL, FLOOR, CEIL, M_WALL_KITCHEN, "Kitchen")
    cube("RightWall_Top", wx0, wx1, DY0, DY1, DTOP, CEIL, M_WALL_KITCHEN, "Kitchen")

    slab_mat, handle_mat = M_TRIM, M_DARK_METAL
    for label in ("Door", "Door_Handle"):
        old = by_label.get(label)
        if old is not None and not isinstance(old, unreal.HouseDoor):
            c = old.get_component_by_class(unreal.StaticMeshComponent)
            if c and c.get_material(0):
                if label == "Door":
                    slab_mat = c.get_material(0)
                else:
                    handle_mat = c.get_material(0)
            actors.destroy_actor(old)
    hx, hy, hz = DATA["door"]["hinge"]
    door = actors.spawn_actor_from_class(unreal.HouseDoor, unreal.Vector(hx, hy, hz), rot(DATA["door"]["yaw"]))
    tag_and_file(door, "LivingRoomDoor", "Kitchen/Door")
    door.set_editor_property("back_room", unreal.Name("Kitchen"))
    door.set_editor_property("front_room", unreal.Name("LivingRoom"))
    door.set_editor_property("room_label", "THE LIVING ROOM")
    door.set_editor_property("generations_to_unlock", 1)
    part(door, "slab").set_material(0, slab_mat)
    part(door, "handle_kitchen").set_material(0, handle_mat)
    part(door, "handle_living").set_material(0, handle_mat)

    cross_mesh = assets.load_asset(PROPS + "/SM_BananaCross")
    old_cross = by_label.get("BananaCross")
    if old_cross is not None and not isinstance(old_cross, unreal.BananaCross):
        where, facing = old_cross.get_actor_location(), old_cross.get_actor_rotation()
        actors.destroy_actor(old_cross)
    else:
        px, py, pz = DATA["cross"]["pivot"]
        where, facing = unreal.Vector(px, py, pz), rot(DATA["cross"]["yaw"])
    cross = actors.spawn_actor_from_class(unreal.BananaCross, where, facing)
    tag_and_file(cross, "BananaCross", "Kitchen/Art")
    if cross_mesh:
        part(cross, "cross").set_static_mesh(cross_mesh)
    for prop, bp in (("sniffer_class", "BP_SnifferFly"), ("dodger_class", "BP_DodgerFly")):
        cls = unreal.load_class(None, f"/Game/FlyGame/Flies/{bp}.{bp}_C")
        if cls:
            cross.set_editor_property(prop, cls)
        else:
            log(f"{bp} not found: the cross uses whichever fly it can find")

    # ---- 4. the room ----
    F = "LivingRoom/Room"
    cube("Living_Floor", W, E + WALL, S - WALL, N + WALL, FLOOR - 100, FLOOR, M_FLOOR_WOOD, F)
    kitchen_ceiling = by_label.get("Ceiling")
    ceil_mat = None
    if kitchen_ceiling is not None:
        c = kitchen_ceiling.get_component_by_class(unreal.StaticMeshComponent)
        ceil_mat = c.get_material(0) if c else None
    cube("Living_Ceiling", W, E + WALL, S - WALL, N + WALL, CEIL, CEIL + 100, ceil_mat, F)
    cube("Living_EastWall", E, E + WALL, S - WALL, N + WALL, FLOOR, CEIL, M_WALL_LIVING, F)
    PAN = DATA["pantry"]
    PX0, PX1 = PAN["door_x"]
    cube("Living_NorthWall_West", W, PX0, N, N + WALL, FLOOR, CEIL, M_WALL_LIVING, F)
    cube("Living_NorthWall_East", PX1, E, N, N + WALL, FLOOR, CEIL, M_WALL_LIVING, F)
    cube("Living_NorthWall_Top", PX0, PX1, N, N + WALL, DTOP, CEIL, M_WALL_LIVING, F)
    cube("Living_PantryCasing_West", PX0 - CAS, PX0, N - CAS_D, N, FLOOR, DTOP + CAS, M_TRIM, F)
    cube("Living_PantryCasing_East", PX1, PX1 + CAS, N - CAS_D, N, FLOOR, DTOP + CAS, M_TRIM, F)
    cube("Living_PantryCasing_Top", PX0 - CAS, PX1 + CAS, N - CAS_D, N, DTOP, DTOP + CAS, M_TRIM, F)
    # south wall, around the window
    X0, X1 = ROOM["window_x"]
    Z0, Z1 = ROOM["window_z"]
    cube("Living_SouthWall_Bottom", W, E, S - WALL, S, FLOOR, Z0, M_WALL_LIVING, F)
    cube("Living_SouthWall_Top", W, E, S - WALL, S, Z1, CEIL, M_WALL_LIVING, F)
    cube("Living_SouthWall_Left", W, X0, S - WALL, S, Z0, Z1, M_WALL_LIVING, F)
    cube("Living_SouthWall_Right", X1, E, S - WALL, S, Z0, Z1, M_WALL_LIVING, F)
    # the kitchen wall's living room side: its own paint, a thin skin with the same doorway
    cube("Living_WestSkin_Front", W, W + SKIN, S, DY0, FLOOR, CEIL, M_WALL_LIVING, F)
    cube("Living_WestSkin_Back", W, W + SKIN, DY1, N, FLOOR, CEIL, M_WALL_LIVING, F)
    cube("Living_WestSkin_Top", W, W + SKIN, DY0, DY1, DTOP, CEIL, M_WALL_LIVING, F)
    # door casing on the living room side (like the kitchen's door frame)
    cx0, cx1 = W + SKIN, W + SKIN + CAS_D
    cube("Living_Casing_Front", cx0, cx1, DY0 - CAS, DY0, FLOOR, DTOP + CAS, M_TRIM, F)
    cube("Living_Casing_Back", cx0, cx1, DY1, DY1 + CAS, FLOOR, DTOP + CAS, M_TRIM, F)
    cube("Living_Casing_Top", cx0, cx1, DY0 - CAS, DY1 + CAS, DTOP, DTOP + CAS, M_TRIM, F)
    # the window: sill, head, sides, cross bars, glass (the kitchen window's style)
    WF = "LivingRoom/Window"
    mid_x, mid_z = (X0 + X1) / 2.0, (Z0 + Z1) / 2.0
    cube("Living_Window_Sill", X0 - 30, X1 + 30, S - WALL + 10, S + 120, Z0, Z0 + 60, M_TRIM, WF)
    cube("Living_Window_Head", X0, X1, S - WALL, S + 20, Z1 - 60, Z1, M_TRIM, WF)
    cube("Living_Window_SideLeft", X0, X0 + 60, S - WALL, S + 20, Z0, Z1, M_TRIM, WF)
    cube("Living_Window_SideRight", X1 - 60, X1, S - WALL, S + 20, Z0, Z1, M_TRIM, WF)
    cube("Living_Window_BarUp", mid_x - 20, mid_x + 20, S - 80, S - 20, Z0, Z1, M_TRIM, WF)
    cube("Living_Window_BarAcross", X0, X1, S - 80, S - 20, mid_z - 20, mid_z + 20, M_TRIM, WF)
    cube("Living_Window_Glass", X0, X1, S - 52, S - 48, Z0, Z1, M_GLASS, WF, shadow=False)

    # baseboards (the kitchen's): back against the wall, profile into the room
    base_mesh = assets.load_asset(PROPS + "/SM_Baseboard")
    if base_mesh:
        def baseboard(name, x, y, yaw, length):
            a = actors.spawn_actor_from_object(base_mesh, unreal.Vector(x, y, FLOOR), rot(yaw))
            a.set_actor_scale3d(unreal.Vector(length / 100.0, 0.7, 0.8))
            tag_and_file(a, name, "LivingRoom/Trim")
        baseboard("Living_Baseboard_South", (W + SKIN + E) / 2, S, 180.0, E - W - SKIN)
        west_end = PX0 - CAS
        east_start = PX1 + CAS
        baseboard("Living_Baseboard_NorthWest", (W + SKIN + west_end) / 2, N, 0.0, west_end - W - SKIN)
        baseboard("Living_Baseboard_NorthEast", (east_start + E) / 2, N, 0.0, E - east_start)
        baseboard("Living_Baseboard_East", E, (S + N) / 2, -90.0, N - S)
        front_end = DY0 - CAS
        back_start = DY1 + CAS
        baseboard("Living_Baseboard_WestFront", W + SKIN, (S + front_end) / 2, 90.0, front_end - S)
        baseboard("Living_Baseboard_WestBack", W + SKIN, (back_start + N) / 2, 90.0, N - back_start)

    # ---- the furniture ----
    placed = []
    by_name = {}
    for p in DATA["props"]:
        mesh = assets.load_asset(p["mesh"]) if p["mesh"].startswith("/Game") else meshes.get(p["mesh"])
        if mesh is None:
            log(f"{p['name']}: no model {p['mesh']}, skipped")
            continue
        x, y, z = p["at"]
        a = actors.spawn_actor_from_object(mesh, unreal.Vector(x, y, z), rot(p.get("yaw", 0.0)))
        s = p.get("scale", 1.0)
        a.set_actor_scale3d(unreal.Vector(s, s, s))
        tag_and_file(a, p["name"], "LivingRoom/Furniture", ["Grapple"] if p.get("grapple") else [])
        c = a.get_component_by_class(unreal.StaticMeshComponent)
        if p.get("collision") == "none":
            c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        if p.get("physics"):
            make_loose(c, p["physics"])
        by_name[p["name"]] = a
        placed.append(p["name"])
    for p in DATA["props"]:
        if p.get("attach_to") in by_name and p["name"] in by_name:
            by_name[p["name"]].attach_to_actor(by_name[p["attach_to"]], unreal.Name(""), unreal.AttachmentRule.KEEP_WORLD,
                                               unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)

    # throw pillows: loose, the banana can knock them around
    for pl in DATA["pillows"]:
        x, y, z = pl["at"]
        pitch, yaw, roll = pl["rot"]
        a = actors.spawn_actor_from_object(meshes["ThrowPillow"], unreal.Vector(x, y, z), rot(yaw, pitch, roll))
        tag_and_file(a, pl["name"], "LivingRoom/Furniture")
        c = a.get_component_by_class(unreal.StaticMeshComponent)
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_material(0, instances[pl["color"]])
        c.set_collision_profile_name("PhysicsActor")
        c.set_simulate_physics(True)
        c.set_mass_override_in_kg(unreal.Name(""), 4.0, True)
        c.set_linear_damping(0.6)
        c.set_angular_damping(1.5)
        placed.append(pl["name"])

    # the bouncy couch cushions
    seat = DATA["couch_seat"]
    pad = actors.spawn_actor_from_class(unreal.HouseBouncePad, unreal.Vector(*seat["at"]), rot(seat["yaw"]))
    tag_and_file(pad, "CouchCushions", "LivingRoom/Furniture")
    part(pad, "cushion").set_static_mesh(meshes["CouchSeat"])

    # the TV and its remote
    tvd = DATA["tv"]
    tv = actors.spawn_actor_from_class(unreal.FlyTV, unreal.Vector(*tvd["at"]), rot(tvd["yaw"]))
    tag_and_file(tv, "TV", "LivingRoom/Furniture")
    part(tv, "body").set_static_mesh(meshes["TV"])
    tv.set_editor_property("screen_height", REPORT["TVScreenCenter"] * 100.0)
    tv.set_editor_property("screen_size", unreal.Vector2D(REPORT["TVScreenSize"][0] * 100.0, REPORT["TVScreenSize"][1] * 100.0))
    rd = DATA["remote"]
    remote = actors.spawn_actor_from_class(unreal.TVRemote, unreal.Vector(*rd["at"]), rot(rd["yaw"]))
    tag_and_file(remote, "TVRemote", "LivingRoom/Furniture")
    part(remote, "buttons").set_static_mesh(meshes["Remote"])
    remote.set_editor_property("tv", tv)
    make_loose(part(remote, "buttons"), DATA["remote_physics"])

    # the ceiling fan, hanging from the ceiling
    fx, fy, fz = DATA["fan"]["at"]
    fan = actors.spawn_actor_from_class(unreal.HouseCeilingFan, unreal.Vector(fx, fy, fz - REPORT["FanBodyHeight"] * 100.0), rot())
    tag_and_file(fan, "CeilingFan", "LivingRoom/Lights")
    part(fan, "body").set_static_mesh(meshes["FanBody"])
    blades = part(fan, "blades")
    blades.set_static_mesh(meshes["FanBlades"])
    blades.set_relative_location(unreal.Vector(0.0, 0.0, REPORT["FanBladesHeight"] * 100.0), False, False)
    fan_light = part(fan, "light", unreal.PointLightComponent)
    fan_light.set_relative_location(unreal.Vector(0.0, 0.0, REPORT["FanLightHeight"] * 100.0), False, False)
    fan_light.set_intensity(float(DATA["fan_light"]["candelas"]))
    fan_light.set_editor_property("temperature", float(DATA["fan_light"]["kelvin"]))
    part(fan, "body").set_cast_shadow(False)   # its light sits right under the motor: its shadow blacked out the ceiling

    # lamp lights (no shadows: cheap; they're inside lamp shades anyway)
    for L in DATA["lights"]:
        light = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*L["at"]))
        lc = light.get_component_by_class(unreal.PointLightComponent)
        lc.set_mobility(unreal.ComponentMobility.MOVABLE)
        lc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        lc.set_intensity(float(L["candelas"]))
        lc.set_attenuation_radius(float(L["radius"]))
        lc.set_editor_property("source_radius", float(L["source"]))
        lc.set_editor_property("use_temperature", True)
        lc.set_editor_property("temperature", float(L["kelvin"]))
        lc.set_cast_shadows(bool(L["shadows"]))
        tag_and_file(light, L["name"], "LivingRoom/Lights")
        lamp = next((by_name[p["name"]] for p in DATA["props"] if p.get("light") == L["name"] and p["name"] in by_name), None)
        if lamp is not None:
            light.attach_to_actor(lamp, unreal.Name(""), unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD,
                                  unreal.AttachmentRule.KEEP_WORLD, False)   # the light goes where the lamp falls

    # ---- 5. the pantry ----
    PR = PAN["room"]
    PW, PE, PS, PN = PR["west"], PR["east"], PR["south"], PR["north"]
    PF = "Pantry/Room"
    cube("Pantry_Floor", PW - WALL, PE + WALL, PS, PN + WALL, FLOOR - 100, FLOOR, M_FLOOR_TILES, PF)
    cube("Pantry_Ceiling", PW - WALL, PE + WALL, PS, PN + WALL, CEIL, CEIL + 100, ceil_mat, PF)
    # the side walls start where the living room's north wall ends (y = PS), not at its face: two faces in the
    # same spot flicker (that was the stripe on the living room wall)
    cube("Pantry_WestWall", PW - WALL, PW, PS, PN + WALL, FLOOR, CEIL, M_WALL_PANTRY, PF)
    cube("Pantry_EastWall", PE, PE + WALL, PS, PN + WALL, FLOOR, CEIL, M_WALL_PANTRY, PF)
    cube("Pantry_NorthWall", PW, PE, PN, PN + WALL, FLOOR, CEIL, M_WALL_PANTRY, PF)
    # the living room wall's pantry side: pantry paint, with the doorway
    cube("Pantry_SouthSkin_West", PW, PX0, PS, PS + SKIN, FLOOR, CEIL, M_WALL_PANTRY, PF)
    cube("Pantry_SouthSkin_East", PX1, PE, PS, PS + SKIN, FLOOR, CEIL, M_WALL_PANTRY, PF)
    cube("Pantry_SouthSkin_Top", PX0, PX1, PS, PS + SKIN, DTOP, CEIL, M_WALL_PANTRY, PF)
    cube("Pantry_Casing_West", PX0 - CAS, PX0, PS + SKIN, PS + SKIN + CAS_D, FLOOR, DTOP + CAS, M_TRIM, PF)
    cube("Pantry_Casing_East", PX1, PX1 + CAS, PS + SKIN, PS + SKIN + CAS_D, FLOOR, DTOP + CAS, M_TRIM, PF)
    cube("Pantry_Casing_Top", PX0 - CAS, PX1 + CAS, PS + SKIN, PS + SKIN + CAS_D, DTOP, DTOP + CAS, M_TRIM, PF)

    # its door: opens into the pantry once generation 2 is dead
    pd = PAN["door"]
    pantry_door = actors.spawn_actor_from_class(unreal.HouseDoor, unreal.Vector(*pd["hinge"]), rot(pd["yaw"]))
    tag_and_file(pantry_door, "PantryDoor", "Pantry/Door")
    part(pantry_door, "slab").set_material(0, slab_mat)
    part(pantry_door, "handle_kitchen").set_material(0, handle_mat)
    part(pantry_door, "handle_living").set_material(0, handle_mat)
    pantry_door.set_editor_property("back_room", unreal.Name("LivingRoom"))
    pantry_door.set_editor_property("front_room", unreal.Name("Pantry"))
    pantry_door.set_editor_property("room_label", pd["label"])
    pantry_door.set_editor_property("generations_to_unlock", int(pd["generations"]))

    # shelves full of food: walk on them, grapple them
    for sh in PAN["shelves"]:
        a = actors.spawn_actor_from_object(meshes[sh["mesh"]], unreal.Vector(*sh["at"]), rot(sh["yaw"]))
        tag_and_file(a, sh["name"], "Pantry/Shelves", ["Grapple"])

    # loose cans, jars, bags and boxes on the shelf fronts: they fall
    for it in PAN["loose"]:
        mesh = assets.load_asset(it["mesh"]) if it["mesh"].startswith("/Game") else meshes.get(it["mesh"])
        if mesh is None:
            log(f"{it['name']}: no model {it['mesh']}, skipped")
            continue
        a = actors.spawn_actor_from_object(mesh, unreal.Vector(*it["at"]), rot(it.get("yaw", 0.0)))
        tag_and_file(a, it["name"], "Pantry/Loose")
        c = a.get_component_by_class(unreal.StaticMeshComponent)
        if it.get("label") in instances:
            c.set_material(1, instances[it["label"]])   # the can's label color
        make_loose(c, it["mass"])

    # the bare bulb on its cord (the pantry's light), and a faint fill so the corners aren't pitch black
    bd = PAN["bulb"]
    bulb = actors.spawn_actor_from_class(unreal.HouseHangingBulb, unreal.Vector(*bd["at"]), rot())
    bulb.set_editor_property("cord_length", float(bd["cord"]))
    bulb.set_editor_property("light_drop", REPORT["BulbLightDrop"] * 100.0)
    tag_and_file(bulb, "PantryBulb", "Pantry/Lights")
    part(bulb, "cord").set_static_mesh(meshes["BulbCord"])
    part(bulb, "bulb").set_static_mesh(meshes["Bulb"])
    part(bulb, "cord").set_relative_scale3d(unreal.Vector(1.0, 1.0, bd["cord"] / 100.0))
    part(bulb, "bulb").set_relative_location(unreal.Vector(0.0, 0.0, -bd["cord"]), False, False)
    part(bulb, "light", unreal.PointLightComponent).set_relative_location(
        unreal.Vector(0.0, 0.0, -bd["cord"] - REPORT["BulbLightDrop"] * 100.0), False, False)
    fl = PAN["light_fill"]
    fill = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*fl["at"]))
    fc = fill.get_component_by_class(unreal.PointLightComponent)
    fc.set_mobility(unreal.ComponentMobility.MOVABLE)
    fc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    fc.set_intensity(float(fl["candelas"]))
    fc.set_attenuation_radius(float(fl["radius"]))
    fc.set_editor_property("use_temperature", True)
    fc.set_editor_property("temperature", float(fl["kelvin"]))
    fc.set_cast_shadows(False)
    tag_and_file(fill, fl["name"], "Pantry/Lights")

    # ---- 6. rooms (so flies find their way) and where each generation comes from ----
    for rm in DATA["rooms"]:
        lo, hi = rm["min"], rm["max"]
        center = unreal.Vector((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2)
        room = actors.spawn_actor_from_class(unreal.HouseRoom, center, rot())
        tag_and_file(room, "Room_" + rm["name"], "Gameplay/Rooms")
        room.set_editor_property("room_name", unreal.Name(rm["name"]))
        part(room, "bounds", unreal.BoxComponent).set_box_extent(
            unreal.Vector((hi[0] - lo[0]) / 2, (hi[1] - lo[1]) / 2, (hi[2] - lo[2]) / 2), False)
    doors = {"LivingRoomDoor": door, "PantryDoor": pantry_door}
    for sp in DATA["spawn_points"]:
        point = actors.spawn_actor_from_class(unreal.FlySpawnPoint, unreal.Vector(*sp["at"]), rot())
        tag_and_file(point, sp["name"], "Gameplay/FlySpawns")
        point.set_editor_property("generation", int(sp["generation"]))
        point.set_editor_property("radius", float(sp["radius"]))
        if sp.get("door") in doors:
            point.set_editor_property("room_door", doors[sp["door"]])
        if "boss_height" in sp:
            point.set_editor_property("boss_height", float(sp["boss_height"]))

levels.save_current_level()
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)

# the props that were taken out (vinegar jar, puddle, apple crate, rotting-fruit crate): delete their old models
for name in REMOVED:
    for path in assets.list_assets(LIVING, recursive=True, include_folder=False):
        short = path.split("/")[-1].split(".")[0]
        if short == "SM_" + name or short.startswith("SM_" + name + "_"):
            try:
                if assets.delete_asset(path):
                    log(f"deleted the old {short}")
            except Exception as e:
                log(f"(couldn't delete {short}, it's unused, delete it by hand: {e})")
# and the colors only they used
for color in ["AppleYellow", "Stem", "CrateWood", "RotBanana", "RotSpot", "AppleRipe", "Bruise", "MelonRind", "Mold"]:
    old_color = LIVING + "/MI_Living_" + color
    if assets.does_asset_exist(old_color):
        try:
            if assets.delete_asset(old_color):
                log(f"deleted the old MI_Living_{color}")
        except Exception as e:
            log(f"(couldn't delete MI_Living_{color}, it's unused, delete it by hand: {e})")
log(f"DONE: living room ({len(placed)} pieces of furniture), pantry, both doors, the banana cross, rooms and fly spawn points")
log("hit Play: kill generation 1, grapple the living room door; kill generation 2, grapple the pantry door")
