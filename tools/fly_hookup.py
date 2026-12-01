# fly_hookup.py: imports the clean fruit fly (SM_FruitFlyClean.fbx, made in Blender) and puts it on BP_ScriptedFly.
# runs from Terminal with Unreal closed (see the command that came with it), or in Unreal's Cmd box:
#   py "<project>/tools/fly_hookup.py"
#
# what it does:
#   0. imports <project>/SourceArt/Flies/SM_FruitFlyClean.fbx into Content/FlyGame/Flies
#   1. finds the imported mesh and turns Nanite off (Nanite would ignore our triangle budget)
#   2. makes the materials: body and eye colors are parameters, so each fly type can get
#      its own material instance (e.g. white-eyed sniffers) without new materials
#   3. assigns them to the mesh's four slots: Body, Bands, Eyes, Wings
#   4. sets the mesh on BP_ScriptedFly with no rotation, offset or scale: the file is already right

import unreal

FLIES_DIR = "/Game/FlyGame/Flies"
MESH_NAME = "SM_FruitFlyClean"
FLY_BP = "/Game/FlyGame/Flies/BP_ScriptedFly"

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("FLY HOOKUP: " + msg)


def find_mesh():
    found = []
    for path in assets.list_assets(FLIES_DIR, recursive=True, include_folder=False):
        if path.split("/")[-1].split(".")[0].startswith(MESH_NAME):
            asset = assets.load_asset(path)
            if isinstance(asset, unreal.StaticMesh):
                found.append(asset)
    found.sort(key=lambda m: m.get_name())
    exact = [m for m in found if m.get_name() == MESH_NAME]
    return (exact or found or [None])[0]


def fresh_material(name):
    """loads the material if it exists (and clears it), otherwise makes a new one"""
    path = f"{FLIES_DIR}/{name}"
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        mel.delete_all_material_expressions(mat)
        return mat
    return tools.create_asset(name, FLIES_DIR, unreal.Material, unreal.MaterialFactoryNew())


def node(mat, cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def solid_material(name, color_param, rgb, roughness):
    """opaque material whose color is a parameter, so instances can recolor it"""
    mat = fresh_material(name)
    color = node(mat, unreal.MaterialExpressionVectorParameter, -400, 0,
                 parameter_name=color_param, default_value=unreal.LinearColor(*rgb, 1.0))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = node(mat, unreal.MaterialExpressionConstant, -400, 200, r=roughness)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


def wing_material():
    """see-through, double-sided, flickers 20 times a second (reads as buzzing wings)"""
    mat = fresh_material("M_WingBlur")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    grey = node(mat, unreal.MaterialExpressionConstant3Vector, -600, 0,
                constant=unreal.LinearColor(0.45, 0.47, 0.50, 1.0))
    mel.connect_material_property(grey, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Time > Sine (period 0.05 s) > x 0.10 > + 0.18 > Opacity  (opacity 0.08 to 0.28)
    time = node(mat, unreal.MaterialExpressionTime, -900, 300)
    sine = node(mat, unreal.MaterialExpressionSine, -700, 300, period=0.05)
    amp = node(mat, unreal.MaterialExpressionMultiply, -500, 300, const_b=0.10)
    base = node(mat, unreal.MaterialExpressionAdd, -300, 300, const_b=0.18)
    mel.connect_material_expressions(time, "", sine, "")
    mel.connect_material_expressions(sine, "", amp, "A")
    mel.connect_material_expressions(amp, "", base, "A")
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


# ---- 0. import the FBX ----
project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
fbx = project + "SourceArt/Flies/SM_FruitFlyClean.fbx"
import os
if os.path.exists(fbx):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", FLIES_DIR)
    task.set_editor_property("automated", True)          # no dialogs
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])
    log(f"imported {fbx}: {list(task.get_editor_property('imported_object_paths'))}")
else:
    log(f"no FBX at {fbx}; using the mesh already in {FLIES_DIR}")

# ---- 1. the mesh ----
mesh = find_mesh()
if mesh is None:
    raise RuntimeError(f"no {MESH_NAME} under {FLIES_DIR}; import SM_FruitFlyClean.fbx there first")
log(f"mesh: {mesh.get_path_name()}")
try:
    nanite = mesh.get_editor_property("nanite_settings")
    if nanite.get_editor_property("enabled"):
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
        log("Nanite turned off")
except Exception as e:
    log(f"(couldn't check Nanite: {e})")

# ---- 2. materials ----
mats = {
    "Body": solid_material("M_FlyBody", "BodyColor", (0.40, 0.24, 0.08), 0.45),    # yellow-brown
    "Bands": solid_material("M_FlyBands", "BandColor", (0.03, 0.02, 0.01), 0.40),  # near black
    "Eyes": solid_material("M_FlyEyes", "EyeColor", (0.35, 0.02, 0.01), 0.25),     # brick red, glossy
    "Wings": wing_material(),
}

# ---- 3. slots ----
slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
log(f"slots in mesh: {slots}")
for i, slot in enumerate(slots):
    key = next((k for k in mats if k.lower() in slot.lower()), None)
    if key is None:
        log(f"  slot {i} '{slot}': no match, left as is")
        continue
    mesh.set_material(i, mats[key])
    log(f"  slot {i} '{slot}' -> {mats[key].get_name()}")
assets.save_loaded_asset(mesh)

# ---- 4. put it on the fly, no fix-ups needed ----
bp = assets.load_asset(FLY_BP)
cdo = unreal.get_default_object(bp.generated_class())
body = cdo.get_editor_property("body")
body.set_editor_property("static_mesh", mesh)
body.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, 0.0))
body.set_editor_property("relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
body.set_editor_property("relative_scale3d", unreal.Vector(1.0, 1.0, 1.0))
try:
    body.set_editor_property("override_materials", [])   # drop leftovers so the mesh's own materials show
except Exception:
    pass
try:
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
except Exception:
    pass
assets.save_asset(FLY_BP)

try:
    tris = mesh.get_num_triangles(0)
except Exception:
    tris = "?"
log(f"DONE: BP_ScriptedFly now uses {mesh.get_name()} ({tris} triangles), no rotation/offset/scale")
