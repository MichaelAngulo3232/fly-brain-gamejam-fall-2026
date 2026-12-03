# weapon_props.py: brings the fly swatter and salt gun meshes into Unreal, ready for BP_Swatter / BP_SaltGun.
# Run it in Unreal's Cmd box (bottom of the Output Log):
#   py "/Users/miclo/Desktop/Git Projects/fruit_fly_game/tools/weapon_props.py"
# Safe to run again. It does NOT touch any level: drag the meshes in yourself to look at them.
#
# what it does:
#   1. imports SourceArt/Weapons/SM_FlySwatter.fbx and SM_SaltGun.fbx into Content/FlyGame/Weapons/Art
#      (made in Blender by tools/blender_weapons.py: right size, pivot where the hand holds it, pointing forward +X)
#   2. imports the hand-drawn decals from SourceArt/Weapons/Textures (drawn by tools/draw_weapon_art.py)
#   3. makes M_WeaponPaint (Color, Roughness, Metallic) + one instance per color, and M_WeaponDecal + one
#      instance per decal, and puts them on the right parts of each mesh
#   4. adds sockets to attach things to:
#        SM_FlySwatter: Grip (hand), SwatCenter (middle of the head: sphere trace here), Tip
#        SM_SaltGun:    Grip (hand), Muzzle (salt comes out here), Hopper (top of the salt shaker)
#   5. simple box collision, Nanite off, saves everything

import os

import unreal

ART_DIR = "/Game/FlyGame/Weapons/Art"
MESHES = ["FlySwatter", "SaltGun"]

# slot name: (linear color, roughness, metallic). same values the Blender preview used
COLORS = {
    "Steel":      ((0.62, 0.63, 0.65), 0.28, 1.0),
    "Gunmetal":   ((0.10, 0.10, 0.11), 0.35, 1.0),
    "Brass":      ((0.95, 0.62, 0.22), 0.25, 1.0),
    "SwatterRed": ((0.55, 0.045, 0.025), 0.35, 0.0),
    "GunRed":     ((0.42, 0.035, 0.025), 0.28, 0.35),
    "GripTape":   ((0.018, 0.018, 0.02), 0.85, 0.0),
    "TapeYellow": ((0.80, 0.58, 0.05), 0.45, 0.0),
    "DuctTape":   ((0.40, 0.41, 0.42), 0.55, 0.25),
    "Rubber":     ((0.025, 0.025, 0.027), 0.7, 0.0),
    "Wood":       ((0.32, 0.16, 0.06), 0.55, 0.0),
    "SaltGlass":  ((0.30, 0.42, 0.46), 0.06, 0.0),
    "Salt":       ((0.92, 0.92, 0.90), 0.9, 0.0),
    "Cord":       ((0.45, 0.04, 0.03), 0.8, 0.0),
}
# decal slot: (image, roughness)
DECALS = {"Decal_SwatterBadge": ("T_SwatterBadge", 0.45), "Decal_SaltGunPlate": ("T_SaltGunPlate", 0.5),
          "Decal_SaltGauge": ("T_SaltGauge", 0.15)}
# Unreal cm, weapon pointing +X, +Y is its right side
SOCKETS = {
    "FlySwatter": {"Grip": (0.0, 0.0, 0.0), "SwatCenter": (76.0, 0.0, 0.0), "Tip": (107.6, 0.0, 0.0)},
    "SaltGun": {"Grip": (0.0, 0.0, 0.0), "Muzzle": (70.9, 0.0, 15.5), "Hopper": (7.5, 0.0, 40.0)},
}

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("WEAPON PROPS: " + msg)


def import_files(paths, dest):
    tasks = []
    for path in paths:
        if not os.path.exists(path):
            log("missing " + path)
            continue
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("automated", True)          # no dialogs
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    return len(tasks)


def find(name, cls):
    for path in assets.list_assets(ART_DIR, recursive=True, include_folder=False):
        short = path.split("/")[-1].split(".")[0]
        if short == name or short.startswith(name + "_"):
            asset = assets.load_asset(path)
            if isinstance(asset, cls):
                return asset
    return None


def master(name, build):
    path = ART_DIR + "/" + name
    if assets.does_asset_exist(path):
        m = assets.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, ART_DIR, unreal.Material, unreal.MaterialFactoryNew())
    build(m)
    mel.recompile_material(m)
    assets.save_loaded_asset(m)
    return m


def instance(name, parent):
    path = ART_DIR + "/" + name
    mi = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, ART_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    return mi


# ---- 1 + 2. import meshes and decals ----
project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
src = project + "SourceArt/Weapons/"
n_tex = import_files([src + "Textures/" + img + ".png" for img, _ in DECALS.values()], ART_DIR)
n_mesh = import_files([src + "SM_" + name + ".fbx" for name in MESHES], ART_DIR)
log(f"imported {n_mesh} meshes, {n_tex} decals")
meshes = {name: find("SM_" + name, unreal.StaticMesh) for name in MESHES}
missing = [n for n, m in meshes.items() if m is None]
if missing:
    raise RuntimeError(f"couldn't find these meshes in {ART_DIR}: {missing}")

# ---- 3. materials ----
def build_paint(m):
    c = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -400, -100)
    c.set_editor_property("parameter_name", "Color")
    c.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -400, 100)
    r.set_editor_property("parameter_name", "Roughness")
    r.set_editor_property("default_value", 0.5)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mt = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -400, 250)
    mt.set_editor_property("parameter_name", "Metallic")
    mt.set_editor_property("default_value", 0.0)
    mel.connect_material_property(mt, "", unreal.MaterialProperty.MP_METALLIC)


textures = {img: find(img, unreal.Texture2D) for img, _ in DECALS.values()}


def build_decal(m):
    t = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -400, -100)
    t.set_editor_property("parameter_name", "Decal")
    first = next((tx for tx in textures.values() if tx), None)
    if first:
        t.set_editor_property("texture", first)
    mel.connect_material_property(t, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -400, 200)
    r.set_editor_property("parameter_name", "Roughness")
    r.set_editor_property("default_value", 0.5)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)


paint = master("M_WeaponPaint", build_paint)
decal = master("M_WeaponDecal", build_decal)
instances = {}
for slot, (rgb, r, mt) in COLORS.items():
    mi = instance("MI_Weapon_" + slot, paint)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", r)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", mt)
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    instances[slot] = mi
for slot, (img, r) in DECALS.items():
    if textures.get(img) is None:
        log(f"missing decal image {img}, {slot} keeps a plain color")
        continue
    mi = instance("MI_Weapon_" + slot.replace("Decal_", "Decal"), decal)
    mel.set_material_instance_texture_parameter_value(mi, "Decal", textures[img])
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", r)
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    instances[slot] = mi


def slot_key(slot):
    if slot in instances:
        return slot
    hits = [k for k in instances if k.lower() in slot.lower()]
    return max(hits, key=len) if hits else None     # longest match, so "SaltGlass" beats "Salt"


sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
shapes = getattr(unreal, "ScriptCollisionShapeType", None) or getattr(unreal, "ScriptingCollisionShapeType")
for name, mesh in meshes.items():
    slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
    for i, slot in enumerate(slots):
        key = slot_key(slot)
        if key is None:
            log(f"{name}: slot '{slot}' has no color, left as is")
            continue
        mesh.set_material(i, instances[key])

    # ---- 5. collision and Nanite ----
    sme.remove_collisions(mesh)
    sme.add_simple_collisions(mesh, shapes.BOX)
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        if nanite.get_editor_property("enabled"):
            nanite.set_editor_property("enabled", False)
            mesh.set_editor_property("nanite_settings", nanite)
    except Exception as e:
        log(f"(couldn't check Nanite on {name}: {e})")

    # ---- 4. sockets. if the import turned the mesh around, the sockets turn with it ----
    box = mesh.get_bounding_box()
    sign = 1.0 if box.max.x >= -box.min.x else -1.0
    if sign < 0:
        log(f"{name} came in pointing -X: sockets follow it. rotate it 180 when you attach it")
    for sock_name, (x, y, z) in SOCKETS[name].items():
        old = mesh.find_socket(sock_name)
        if old:
            mesh.remove_socket(old)
        sock = unreal.new_object(unreal.StaticMeshSocket, outer=mesh)
        sock.set_editor_property("socket_name", sock_name)
        sock.set_editor_property("relative_location", unreal.Vector(sign * x, sign * y, z))
        try:
            mesh.add_socket(sock)
        except AttributeError:                       # older python API: set the list directly
            mesh.set_editor_property("sockets", [s for s in mesh.get_editor_property("sockets")
                                                 if str(s.get_editor_property("socket_name")) != sock_name] + [sock])
    assets.save_loaded_asset(mesh)
    size = box.max - box.min
    log(f"SM_{name}: {size.x:.0f} x {size.y:.0f} x {size.z:.0f} cm, sockets {list(SOCKETS[name])}")

# drop materials the importer made on its own (nothing uses them now)
for path in assets.list_assets(ART_DIR, recursive=True, include_folder=False):
    short = path.split("/")[-1].split(".")[0]
    if short.startswith(("MI_Weapon_", "SM_", "T_")) or short in ("M_WeaponPaint", "M_WeaponDecal"):
        continue
    asset = assets.load_asset(path)
    if isinstance(asset, unreal.MaterialInterface) and not assets.find_package_referencers_for_asset(path, False):
        assets.delete_asset(path)
        log("removed unused " + short)

log("done. meshes are in Content/FlyGame/Weapons/Art")
