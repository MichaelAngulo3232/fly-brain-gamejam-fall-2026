# kitchen_props.py: swaps the gray counter shapes in Lvl_Kitchen for the real props,
# plus the faucet and the gas stovetop, makes the sink steel, and swaps the white grapple balls
# for the real objects (same idea as grapple_handles.py did for the cabinets).
# Run it in Unreal's Cmd box (bottom of the Output Log), with Lvl_Kitchen open:
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/kitchen_props.py"
# Safe to run again: it re-imports the FBX files and refreshes meshes/materials, but anything already in the
# level stays exactly where you put it. only brand-new things get placed, and the baseboards refit the walls.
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
#   7. makes the room bigger: the front wall moves back ROOM_GROW cm, floor/ceiling/side walls stretch,
#      ceiling lights re-center. runs once (skips if the room is already bigger)
#   8. puts the fridge (KitchenFridge C++ class: grapple it and the door swings open) at the right end
#      of the counter and the trash can at the left end, on the floor against the back wall
#   9. dining set halfway between the counter and the front wall: table (top + 4 legs, so the banana
#      can run under it), 6 chairs (2 per side, 1 per end), a plate, napkin, fork and knife at each seat,
#      fruit bowl in the middle. 10x real size like the rest of the kitchen (table 200 x 100 cm, 75 cm tall).
#      the counter fruit bowl becomes a thawing chicken, with a sponge and rubber gloves by the sink
#  10. floor and wall materials switch to world-space tiling, so the tiles stay the same size on the
#      stretched floor and walls instead of getting smeared (same textures, same tile sizes as before)
#  11. wall art: fly brain poster + Brainana portrait + banana family portrait on the front wall,
#      "KNOW YOUR ENEMY" poster on the left wall, banana cross above the door. napkins get the
#      Brainana print. images live in SourceArt/Kitchen/Textures (drawn by tools/draw_kitchen_art.py)
#  12. baseboards along every wall (11 cm tall like a real one, same white as the door and window trim),
#      stopping at the cabinets and the door casing. the fridge and trash can sit just in front of them
#  13. ceiling lights: the 3 plain glowing discs become real schoolhouse fixtures (black stem, frosted
#      glass globe), and each point light moves into the middle of its globe so the light really comes
#      out of the fixture. same lights, same brightness and color, so the room keeps its look
#  14. layout: the entry door (and the banana cross above it) moves down the right wall to the dining end,
#      so you walk in onto the table instead of into the fridge/stove corner and the fridge door no longer
#      swings across the doorway. the fridge tucks up against the end of the counter (3 cm gap)
#  15. saves everything. Ctrl+Z undoes the level part.

import os

import unreal

PROPS_DIR = "/Game/FlyGame/Environment/Props"
LEVEL = "/Game/FlyGame/Maps/Lvl_Kitchen"
PROPS = ["CuttingBoard", "KnifeBlock", "Toaster", "CoffeeMug", "FruitBowl",
         "SaltShaker", "PaperTowels", "CerealBox", "Faucet", "Cooktop", "GasBurner",
         "FridgeBody", "FridgeDoor", "TrashCan", "TableTop", "TableLeg", "DiningChair", "PlaceSetting",
         "ThawingChicken", "Sponge", "RubberGloves", "PosterFrame", "PortraitFrame", "BananaCross", "Baseboard", "CeilingLight"]

# image file -> roughness (napkin is cloth, prints are paper, paintings are varnished)
PICTURES = {"T_BrainanaNapkin": 0.9, "T_PosterFlyBrain": 0.55, "T_PosterKnowYourEnemy": 0.55,
            "T_PortraitBrainana": 0.35, "T_PortraitBananaFamily": 0.45}

# level actor label(s) -> mesh, new label, extra tags
SWAPS = [
    (("CuttingBoard",), "CuttingBoard", None, []),
    (("KnifeBlock",), "KnifeBlock", None, ["Grapple"]),
    (("Toaster",), "Toaster", None, []),
    (("CoffeeMug",), "CoffeeMug", None, []),
    (("ThawingChicken", "FruitBowl"), "ThawingChicken", "ThawingChicken", []),   # fruit bowl moved to the table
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

ROOM_GROW = 2500.0   # cm the front wall moves back (room ends up about 6 x 5 m real)
STRETCH = ["Floor", "Ceiling", "RightWall", "LeftWall_Bottom", "LeftWall_Top", "LeftWall_Front"]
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
    "FridgeWhite":  ((0.82, 0.84, 0.86), 0.35, 0.0),
    "ShelfGlass":   ((0.50, 0.62, 0.66), 0.05, 0.0),
    "MilkBlue":     ((0.04, 0.18, 0.55), 0.4, 0.0),
    "Lemon":        ((0.85, 0.62, 0.02), 0.45, 0.0),
    "PickleGreen":  ((0.10, 0.26, 0.04), 0.08, 0.0),
    "Vinegar":      ((0.42, 0.16, 0.03), 0.08, 0.0),
    "BagBlack":     ((0.008, 0.008, 0.009), 0.3, 0.0),
    "PlateWhite":   ((0.86, 0.86, 0.84), 0.18, 0.0),
    "Napkin":       ((0.50, 0.07, 0.06), 0.9, 0.0),
    "ChickenSkin":  ((0.78, 0.55, 0.42), 0.4, 0.0),
    "Juice":        ((0.45, 0.14, 0.12), 0.04, 0.0),
    "SpongeYellow": ((0.85, 0.62, 0.05), 0.9, 0.0),
    "ScrubGreen":   ((0.04, 0.28, 0.06), 0.9, 0.0),
    "GloveYellow":  ((0.90, 0.68, 0.02), 0.3, 0.0),
    "Gold":         ((1.0, 0.70, 0.28), 0.28, 1.0),
    "DarkGold":     ((0.50, 0.33, 0.12), 0.45, 1.0),
    "BananaYellow": ((0.80, 0.58, 0.05), 0.42, 0.0),
    "BananaTip":    ((0.10, 0.06, 0.02), 0.6, 0.0),
    "BananaStem":   ((0.28, 0.30, 0.06), 0.6, 0.0),
    "BananaArm":    ((0.06, 0.045, 0.03), 0.5, 0.0),
    "Trim":         ((0.85, 0.85, 0.82), 0.35, 0.0),   # only used if the room's M_TrimWhite is missing
    "MatteBlack":   ((0.025, 0.025, 0.025), 0.5, 0.6),
    "LampGlass":    ((0.95, 0.93, 0.88), 0.3, 0.0),     # only used if the room's M_LampGlow is missing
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
    if name in ("Faucet", "DiningChair"):   # a box would fill the arch / the space under the seat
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
trim_path = "/Game/FlyGame/Environment/M_TrimWhite"
if assets.does_asset_exist(trim_path):
    instances["Trim"] = assets.load_asset(trim_path)          # baseboards match the door and window trim
glow_path = "/Game/FlyGame/Environment/M_LampGlow"
if assets.does_asset_exist(glow_path):
    instances["LampGlass"] = assets.load_asset(glow_path)     # same glow the old ceiling discs had

# ---- pictures: import the images, one material with a Picture slot, an instance per image ----
TEX_DIR = PROPS_DIR + "/Textures"
tex_tasks = []
for tex_name in PICTURES:
    png = src + "Textures/" + tex_name + ".png"
    if os.path.exists(png):
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", png)
        task.set_editor_property("destination_path", TEX_DIR)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        tex_tasks.append(task)
    else:
        log("missing " + png)
tools.import_asset_tasks(tex_tasks)
textures = {}
for tex_name in PICTURES:
    hits = [p for p in assets.list_assets(TEX_DIR, recursive=True, include_folder=False)
            if p.split("/")[-1].split(".")[0] == tex_name]
    asset = assets.load_asset(hits[0]) if hits else None
    if isinstance(asset, unreal.Texture2D):
        textures[tex_name] = asset
log(f"images: {len(textures)} of {len(PICTURES)}")

pic_path = PROPS_DIR + "/M_Picture"
if assets.does_asset_exist(pic_path):
    pic_master = assets.load_asset(pic_path)
    mel.delete_all_material_expressions(pic_master)
else:
    pic_master = tools.create_asset("M_Picture", PROPS_DIR, unreal.Material, unreal.MaterialFactoryNew())
pic = mel.create_material_expression(pic_master, unreal.MaterialExpressionTextureSampleParameter2D, -400, -100)
pic.set_editor_property("parameter_name", "Picture")
if textures:
    pic.set_editor_property("texture", list(textures.values())[0])
mel.connect_material_property(pic, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
pr = mel.create_material_expression(pic_master, unreal.MaterialExpressionScalarParameter, -400, 200)
pr.set_editor_property("parameter_name", "Roughness")
pr.set_editor_property("default_value", 0.5)
mel.connect_material_property(pr, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(pic_master)
assets.save_loaded_asset(pic_master)

pictures = {}
for tex_name, rough_value in PICTURES.items():
    if tex_name not in textures:
        continue
    name = "MI_Pic_" + tex_name[2:]
    path = PROPS_DIR + "/" + name
    mi = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, PROPS_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, pic_master)
    mel.set_material_instance_texture_parameter_value(mi, "Picture", textures[tex_name])
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough_value)
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    pictures[tex_name] = mi
if "T_BrainanaNapkin" in pictures:
    instances["NapkinPrint"] = pictures["T_BrainanaNapkin"]
if "T_PosterFlyBrain" in pictures:
    instances["Picture"] = pictures["T_PosterFlyBrain"]          # default; each frame gets its own below
COLORS_AND_FLAME = (set(COLORS) | {"Flame"} | ({"NapkinPrint"} if "NapkinPrint" in instances else set())
                    | ({"Picture"} if "Picture" in instances else set()))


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
    if short.startswith(("MI_Prop_", "MI_Pic_", "SM_")) or short in ("M_KitchenProp", "M_GasFlame", "M_Picture"):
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
        first_time = current is not None and current.get_path_name().startswith("/Engine/BasicShapes")
        comp.set_static_mesh(meshes[mesh_name])
        try:
            comp.set_editor_property("override_materials", [])  # let the mesh's own colors show
        except Exception:
            pass
        if first_time:                                            # gray shape -> prop: sit it on the counter once
            bottom = loc.z - actor.get_actor_scale3d().z * 50.0   # basic shapes are 100 cm, centered
            yaw = actor.get_actor_rotation().yaw + front_fix
            actor.set_actor_scale3d(unreal.Vector(1.0, 1.0, 1.0))
            actor.set_actor_location(unreal.Vector(loc.x, loc.y, bottom), False, False)
            actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), False)
        # already a prop: leave it where you put it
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


# ---- 7. bigger room ----
def bounds(actor):
    origin, extent = actor.get_actor_bounds(False)
    return origin, extent


def is_cube(actor):
    comp = actor.get_component_by_class(unreal.StaticMeshComponent)
    mesh = comp.get_editor_property("static_mesh") if comp else None
    return mesh is not None and mesh.get_path_name().startswith("/Engine/BasicShapes/Cube")


by_label = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
grown = []
front = by_label.get("FrontWall")
with unreal.ScopedEditorTransaction("Bigger kitchen"):
    if front is None:
        log("no FrontWall in the level, room left as is")
    elif front.get_actor_location().y < -2500:
        log("room is already bigger, left as is")
    else:
        front.modify()
        loc = front.get_actor_location()
        front.set_actor_location(unreal.Vector(loc.x, loc.y - ROOM_GROW, loc.z), False, False)
        grown.append("FrontWall (moved)")
        for label in STRETCH:
            actor = by_label.get(label)
            if actor is None or not is_cube(actor):
                log(f"{label}: not found or not a plain cube, left as is")
                continue
            actor.modify()
            loc = actor.get_actor_location()
            scale = actor.get_actor_scale3d()
            actor.set_actor_scale3d(unreal.Vector(scale.x, scale.y + ROOM_GROW / 100.0, scale.z))
            actor.set_actor_location(unreal.Vector(loc.x, loc.y - ROOM_GROW / 2.0, loc.z), False, False)
            grown.append(label)
        for label, actor in by_label.items():
            if label.startswith("CeilingLight"):
                actor.modify()
                loc = actor.get_actor_location()
                actor.set_actor_location(unreal.Vector(loc.x, loc.y - ROOM_GROW / 2.0, loc.z), False, False)
                grown.append(label)

# ---- floor and walls: tile by world position so stretching doesn't smear them ----
ENV = "/Game/FlyGame/Environment"


def world_tiled(name, tex_name, tile_cm, tint=None, flat=False):
    """rebuilds ENV/name: texture repeats every tile_cm in the world, whatever the size of the piece.
    flat = floor (uses x, y). otherwise walls: x, z on walls facing Y, and y, z on walls facing X"""
    mpath, tpath = ENV + "/" + name, ENV + "/" + tex_name
    if not (assets.does_asset_exist(mpath) and assets.does_asset_exist(tpath)):
        log(f"{name}: material or texture missing, left as is")
        return
    mat = assets.load_asset(mpath)
    mel.delete_all_material_expressions(mat)

    def node(cls, x, y, **props):
        n = mel.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    wp = node(unreal.MaterialExpressionWorldPosition, -1400, 0)
    if flat:
        uv_cm = node(unreal.MaterialExpressionComponentMask, -1200, 0, r=True, g=True, b=False, a=False)
        mel.connect_material_expressions(wp, "", uv_cm, "")
    else:
        xz = node(unreal.MaterialExpressionComponentMask, -1200, -100, r=True, g=False, b=True, a=False)
        yz = node(unreal.MaterialExpressionComponentMask, -1200, 100, r=False, g=True, b=True, a=False)
        nrm = node(unreal.MaterialExpressionVertexNormalWS, -1400, 300)
        nx = node(unreal.MaterialExpressionComponentMask, -1200, 300, r=True, g=False, b=False, a=False)
        absx = node(unreal.MaterialExpressionAbs, -1050, 300)
        side = node(unreal.MaterialExpressionRound, -900, 300)                 # 1 on walls facing X
        uv_cm = node(unreal.MaterialExpressionLinearInterpolate, -800, 0)
        mel.connect_material_expressions(wp, "", xz, "")
        mel.connect_material_expressions(wp, "", yz, "")
        mel.connect_material_expressions(nrm, "", nx, "")
        mel.connect_material_expressions(nx, "", absx, "")
        mel.connect_material_expressions(absx, "", side, "")
        mel.connect_material_expressions(xz, "", uv_cm, "A")
        mel.connect_material_expressions(yz, "", uv_cm, "B")
        mel.connect_material_expressions(side, "", uv_cm, "Alpha")
    uv = node(unreal.MaterialExpressionDivide, -600, 0, const_b=tile_cm)
    mel.connect_material_expressions(uv_cm, "", uv, "A")
    pic = node(unreal.MaterialExpressionTextureSample, -400, 0, texture=assets.load_asset(tpath))
    mel.connect_material_expressions(uv, "", pic, "UVs")
    if tint is None:
        mel.connect_material_property(pic, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        color = node(unreal.MaterialExpressionConstant3Vector, -400, 300,
                     constant=unreal.LinearColor(tint[0], tint[1], tint[2], 1.0))
        mul = node(unreal.MaterialExpressionMultiply, -150, 100)
        mel.connect_material_expressions(pic, "RGB", mul, "A")
        mel.connect_material_expressions(color, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    log(f"{name}: tiles every {tile_cm:.0f} cm in the world now")


# same tile sizes the room had before: floor 8 repeats over 62 m, walls 3 repeats over 62 m
world_tiled("M_Floor", "Tiles052_1K-JPG_Color", 775.0, flat=True)
world_tiled("M_Wall", "beige_wall_001_diff_1k", 2000.0, tint=(0.65, 0.9, 0.7))

# ---- 8. fridge and trash can ----
floor = by_label.get("Floor")
back = by_label.get("BackWall")
floor_top = -900.0
back_face = 500.0
if floor is not None:
    o, e = bounds(floor)
    floor_top = o.z + e.z
if back is not None:
    o, e = bounds(back)
    back_face = o.y - e.y
tops = [bounds(a) for l, a in by_label.items() if l.startswith("CounterTop")]
counter_left = min((o.x - e.x for o, e in tops), default=-1800.0)
counter_right = max((o.x + e.x for o, e in tops), default=1800.0)

placed = []
with unreal.ScopedEditorTransaction("Fridge and trash can"):
    fridge_cls = getattr(unreal, "KitchenFridge", None)
    if fridge_cls is None:
        log("KitchenFridge class not found: build the C++ first (Terminal step), then run this again")
    else:
        if front_fix != 0.0:
            log("heads up: the props needed turning, so the fridge door may face the wall. tell Claude")
        where = unreal.Vector(counter_right + 30.0 + 375.0, back_face - 385.0, floor_top)    # snug to the counter, clear of the baseboard
        fridge = by_label.get("Fridge")
        if fridge is None:                                        # only placed the first time
            fridge = actors.spawn_actor_from_class(fridge_cls, where, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
            fridge.set_actor_label("Fridge")
            fridge.set_folder_path("Kitchen")
        fridge.modify()
        for prop, mesh_name in (("body", "FridgeBody"), ("door", "FridgeDoor")):
            comp = fridge.get_editor_property(prop)
            comp.modify()
            comp.set_static_mesh(meshes[mesh_name])
        placed.append("Fridge")

    where = unreal.Vector(counter_left - 150.0 - 180.0, back_face - 240.0, floor_top)
    can = by_label.get("TrashCan")
    if can is None:                                               # only placed the first time
        can = actors.spawn_actor_from_object(meshes["TrashCan"], where, unreal.Rotator(roll=0.0, pitch=0.0, yaw=front_fix))
        can.set_actor_label("TrashCan")
        can.set_folder_path("Kitchen")
    can.modify()
    can.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(meshes["TrashCan"])
    placed.append("TrashCan")

# ---- 9. dining set ----
fw = by_label.get("FrontWall")
front_inner = (bounds(fw)[0].y + bounds(fw)[1].y) if fw is not None else -4500.0
fronts = [bounds(a) for l, a in by_label.items() if l.startswith(("CounterTop", "Cabinets", "BaseDoor"))]
counter_front = min((o.y - e.y for o, e in fronts), default=-450.0)
cx, cy = 0.0, (counter_front + front_inner) / 2.0          # centered between counter and front wall
table_z = floor_top + 750.0                                  # 75 cm table


def place(label, mesh_name, x, y, z, yaw, folder="Kitchen/Dining", refit=False):
    """new actor: put it at x, y, z. existing actor: keep your position (refit=True moves it anyway)"""
    actor = by_label.get(label)
    where = unreal.Vector(x, y, z)
    rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw + front_fix)
    if actor is None:
        actor = actors.spawn_actor_from_object(meshes[mesh_name], where, rot)
        actor.set_actor_label(label)
        actor.set_folder_path(folder)
        by_label[label] = actor
    actor.modify()
    if refit:
        actor.set_actor_location(where, False, False)
        actor.set_actor_rotation(rot, False)
    actor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(meshes[mesh_name])
    placed.append(label)
    return actor


counter_top = max((o.z + e.z for o, e in tops), default=0.0)

with unreal.ScopedEditorTransaction("Dining set"):
    place("DiningTable", "TableTop", cx, cy, table_z - 140.0, 0.0)          # top mesh pivot is under the apron
    for i, (dx, dy) in enumerate([(-920, -420), (920, -420), (-920, 420), (920, 420)], start=1):
        place(f"DiningTable_Leg{i}", "TableLeg", cx + dx, cy + dy, floor_top, 0.0)
    # chair spot, plate spot, yaw. a chair at yaw 0 seats someone facing -Y (back rest toward +Y)
    seats = [((-450, 625), (-450, 300), 0.0), ((450, 625), (450, 300), 0.0),          # counter side
             ((-450, -625), (-450, -300), 180.0), ((450, -625), (450, -300), 180.0),  # far side
             ((1125, 0), (800, 0), -90.0), ((-1125, 0), (-800, 0), 90.0)]            # ends
    for i, ((chx, chy), (px, py), yaw) in enumerate(seats, start=1):
        place(f"Chair{i}", "DiningChair", cx + chx, cy + chy, floor_top, yaw)
        place(f"PlaceSetting{i}", "PlaceSetting", cx + px, cy + py, table_z, yaw)
    place("DiningFruitBowl", "FruitBowl", cx, cy, table_z, 0.0)

    # by the sink, next to the thawing chicken (where the fruit bowl was)
    place("Sponge", "Sponge", -620.0, 60.0, counter_top, 0.0, folder="Kitchen")
    place("RubberGloves", "RubberGloves", -578.0, 320.0, counter_top, 0.0, folder="Kitchen")

# ---- 14. move the entry door to the dining end of the right wall (before the cross and baseboards use it) ----
DOOR_CENTER_Y = -3400.0                     # cm. old spot was about -1000, next to the fridge
door_parts = [a for l, a in by_label.items() if l == "Door" or l.startswith("Door_")]
if door_parts:
    ys = [bounds(a) for a in door_parts]
    now_center = (min(o.y - e.y for o, e in ys) + max(o.y + e.y for o, e in ys)) / 2.0
    shift = DOOR_CENTER_Y - now_center
    if now_center > -2000.0:                # still at the old spot by the fridge: move it once
        with unreal.ScopedEditorTransaction("Move door"):
            for a in door_parts:
                a.modify()
                l_ = a.get_actor_location()
                a.set_actor_location(unreal.Vector(l_.x, l_.y + shift, l_.z), False, False)
        log(f"door moved {shift:+.0f} cm along the right wall")
    else:
        log("door left where it is")

# ---- 11. wall art ----
def edge(label, side, default):
    """one face of an actor's bounds: side is e.g. 'max_x' or 'min_y' or 'center_y'"""
    a = by_label.get(label)
    if a is None:
        return default
    o, e = bounds(a)
    which, axis = side.split("_")
    c, h = getattr(o, axis), getattr(e, axis)
    return c + h if which == "max" else (c - h if which == "min" else c)


left_inner = edge("LeftWall_Front", "max_x", -3000.0)
right_inner = edge("RightWall", "min_x", 3000.0)
door_y = edge("Door", "center_y", -1000.0)
door_top = edge("Door_FrameTop", "max_z", floor_top + 2000.0)
windows = [bounds(a) for l, a in by_label.items() if l.startswith("Window")]
window_front = min((o.y - e.y for o, e in windows), default=-1270.0)
eye = floor_top + 1550.0                           # picture centers at 155 cm, like a gallery

hangs = [  # label, mesh, x, y, bottom z, yaw (0 faces -Y), image
    ("Poster_FlyBrain", "PosterFrame", 0.0, front_inner, eye - 500.0, 180.0, "T_PosterFlyBrain"),
    ("Portrait_Brainana", "PortraitFrame", -1500.0, front_inner, eye - 340.0, 180.0, "T_PortraitBrainana"),
    ("Portrait_BananaFamily", "PortraitFrame", 1500.0, front_inner, eye - 340.0, 180.0, "T_PortraitBananaFamily"),
    ("Poster_KnowYourEnemy", "PosterFrame", left_inner, (front_inner + window_front) / 2.0, eye - 500.0, 90.0,
     "T_PosterKnowYourEnemy"),
    ("BananaCross", "BananaCross", right_inner, door_y, door_top + 60.0, -90.0, None),
]
with unreal.ScopedEditorTransaction("Wall art"):
    for label, mesh_name, x, y, z, yaw, image in hangs:
        actor = place(label, mesh_name, x, y, z, yaw, folder="Kitchen/Art")
        if image and image in pictures:
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            comp.set_material(comp.get_material_index("Picture"), pictures[image])

# ---- 12. baseboards ----
def span(prefixes, axis):
    """lowest and highest edge along an axis over every actor whose label starts with one of prefixes"""
    bs = [bounds(a) for l, a in by_label.items() if l.startswith(prefixes)]
    if not bs:
        return None
    return (min(getattr(o, axis) - getattr(e, axis) for o, e in bs),
            max(getattr(o, axis) + getattr(e, axis) for o, e in bs))


cab = span(("Cabinets", "BaseDoor"), "x") or (-1800.0, 1800.0)
door = span(("Door",), "y") or (-1480.0, -520.0)
runs = [  # label, x, y, yaw (0 faces -Y), length in cm
    ("Baseboard_BackLeft", (left_inner + cab[0]) / 2, back_face, 0.0, cab[0] - left_inner),
    ("Baseboard_BackRight", (cab[1] + right_inner) / 2, back_face, 0.0, right_inner - cab[1]),
    ("Baseboard_Front", (left_inner + right_inner) / 2, front_inner, 180.0, right_inner - left_inner),
    ("Baseboard_Left", left_inner, (front_inner + back_face) / 2, 90.0, back_face - front_inner),
    ("Baseboard_RightFront", right_inner, (front_inner + door[0]) / 2, -90.0, door[0] - front_inner),
    ("Baseboard_RightBack", right_inner, (door[1] + back_face) / 2, -90.0, back_face - door[1]),
]
with unreal.ScopedEditorTransaction("Baseboards"):
    for label, x, y, yaw, length in runs:
        if length < 5.0:
            continue
        actor = place(label, "Baseboard", x, y, floor_top, yaw, folder="Kitchen/Trim", refit=True)
        actor.set_actor_scale3d(unreal.Vector(length / 100.0, 0.7, 0.8))   # 1 m piece; 0.7 = 30% thinner, 0.8 = 20% shorter (about 9 cm)

# ---- 13. ceiling lights ----
GLOBE_CENTER = 130.0                       # cm from the bottom of the fixture to the middle of the glass globe
ceil = by_label.get("Ceiling")
ceiling_z = (bounds(ceil)[0].z - bounds(ceil)[1].z) if ceil is not None else 2100.0
box_ = meshes["CeilingLight"].get_bounding_box()
fixture_h = box_.max.z - box_.min.z
lights_done = []
with unreal.ScopedEditorTransaction("Ceiling lights"):
    for side in ("Left", "Middle", "Right"):
        light = by_label.get(f"CeilingLight_{side}")
        disc = by_label.get(f"CeilingLight_{side}_Fixture")
        ref = light or disc
        if ref is None:
            log(f"no CeilingLight_{side}, skipped")
            continue
        if disc is not None:
            cur = disc.get_component_by_class(unreal.StaticMeshComponent).get_editor_property("static_mesh")
            if cur is not None and cur.get_name().startswith("SM_CeilingLight"):
                lights_done.append(side + " (kept)")
                continue                                   # already a real fixture: leave it be
        loc = ref.get_actor_location()
        bottom = ceiling_z - fixture_h                     # canopy flush with the ceiling
        fixture = place(f"CeilingLight_{side}_Fixture", "CeilingLight", loc.x, loc.y, bottom, 0.0, folder="RoomExtras",
                        refit=True)
        fixture.set_actor_scale3d(unreal.Vector(1.0, 1.0, 1.0))
        comp = fixture.get_component_by_class(unreal.StaticMeshComponent)
        try:
            comp.set_editor_property("override_materials", [])
        except Exception:
            pass
        comp.set_cast_shadow(False)                       # the glass mustn't block its own bulb
        if light is not None:
            light.modify()
            light.set_actor_location(unreal.Vector(loc.x, loc.y, bottom + GLOBE_CENTER), False, False)
            pl = light.get_component_by_class(unreal.PointLightComponent)
            if pl is not None:
                pl.modify()
                pl.set_editor_property("source_radius", 90.0)   # light spreads from the whole globe
        lights_done.append(side)
log(f"ceiling lights: {', '.join(lights_done) or 'none found'}")

levels.save_current_level()
log(f"sink parts made steel: {', '.join(steel) or 'none found'}")
log(f"deleted: {', '.join(deleted) or 'nothing (already gone)'}")
log(f"room: {', '.join(grown) or 'unchanged'}")
log(f"placed: {', '.join(placed) or 'nothing'}")
log(f"DONE: swapped {len(swapped)} of {len(SWAPS)}: {', '.join(swapped)}")
