"""blender_kitchen_props.py: builds the kitchen props (counter stuff, faucet, stove, fridge, trash can,
dining set, sink stuff, picture frames, banana cross, baseboard, ceiling light) in Blender and exports one FBX each.

Run from the repo root (pick one):
    blender -b -P tools/blender_kitchen_props.py -- --out SourceArt/Kitchen
    python3 -I tools/blender_kitchen_props.py --out SourceArt/Kitchen      (with the bpy pip package)
Then run tools/kitchen_props.py in Unreal to bring them in. Colors live in both files; keep them in sync.
The images (napkin print, posters, portraits) are in SourceArt/Kitchen/Textures.


Sizes are the greybox sizes from build_kitchen.py (kitchen is 10x real size), in meters:
1 Blender m = 100 Unreal cm. Pivot is bottom center. The front of each prop faces
Blender +Y, which is Unreal -Y (into the room, away from the back wall).
"""

import json
import math
import os
import sys

import bpy  # first: it puts bmesh and mathutils on the path
import bmesh
from mathutils import Matrix, Vector

OUT = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else "out"
os.makedirs(OUT, exist_ok=True)

# slot name: (linear rgb, roughness, metallic)
COLORS = {
    "Wood":       ((0.32, 0.16, 0.06), 0.55, 0.0),
    "WoodDark":   ((0.13, 0.065, 0.025), 0.6, 0.0),
    "Steel":      ((0.62, 0.63, 0.65), 0.28, 1.0),
    "BlackPlastic": ((0.015, 0.015, 0.017), 0.45, 0.0),
    "MugRed":     ((0.50, 0.05, 0.04), 0.25, 0.0),
    "Coffee":     ((0.035, 0.015, 0.008), 0.08, 0.0),
    "BowlBlue":   ((0.06, 0.17, 0.42), 0.22, 0.0),
    "AppleRed":   ((0.30, 0.012, 0.015), 0.3, 0.0),
    "AppleGreen": ((0.30, 0.55, 0.05), 0.35, 0.0),
    "Orange":     ((0.80, 0.20, 0.01), 0.6, 0.0),
    "Stem":       ((0.10, 0.06, 0.02), 0.7, 0.0),
    "Leaf":       ((0.06, 0.25, 0.03), 0.5, 0.0),
    "Paper":      ((0.88, 0.88, 0.85), 0.85, 0.0),
    "Cardboard":  ((0.42, 0.27, 0.13), 0.85, 0.0),
    "SaltGlass":  ((0.80, 0.82, 0.85), 0.12, 0.0),
    "CerealRed":  ((0.62, 0.04, 0.03), 0.6, 0.0),
    "CerealWhite": ((0.90, 0.89, 0.85), 0.6, 0.0),
    "CerealYellow": ((0.95, 0.62, 0.03), 0.5, 0.0),
    "CerealBlue": ((0.05, 0.20, 0.60), 0.4, 0.0),
    "Enamel":     ((0.02, 0.02, 0.022), 0.22, 0.0),
    "CastIron":   ((0.03, 0.03, 0.03), 0.7, 0.0),
    "BurnerMetal": ((0.22, 0.22, 0.23), 0.5, 1.0),
    "Flame":      ((0.15, 0.45, 1.0), 1.0, 0.0),   # Unreal uses M_GasFlame for this slot
    "FridgeWhite": ((0.82, 0.84, 0.86), 0.35, 0.0),
    "ShelfGlass": ((0.50, 0.62, 0.66), 0.05, 0.0),
    "MilkBlue":   ((0.04, 0.18, 0.55), 0.4, 0.0),
    "Lemon":      ((0.85, 0.62, 0.02), 0.45, 0.0),
    "PickleGreen": ((0.10, 0.26, 0.04), 0.08, 0.0),
    "Vinegar":    ((0.42, 0.16, 0.03), 0.08, 0.0),
    "BagBlack":   ((0.008, 0.008, 0.009), 0.3, 0.0),
    "PlateWhite": ((0.86, 0.86, 0.84), 0.18, 0.0),
    "Napkin":     ((0.50, 0.07, 0.06), 0.9, 0.0),
    "ChickenSkin": ((0.78, 0.55, 0.42), 0.4, 0.0),
    "Juice":      ((0.45, 0.14, 0.12), 0.04, 0.0),
    "SpongeYellow": ((0.85, 0.62, 0.05), 0.9, 0.0),
    "ScrubGreen": ((0.04, 0.28, 0.06), 0.9, 0.0),
    "GloveYellow": ((0.90, 0.68, 0.02), 0.3, 0.0),
    "NapkinPrint": ((0.50, 0.07, 0.06), 0.9, 0.0),   # Unreal puts the Brainana print on this slot
    "Picture":    ((0.5, 0.5, 0.5), 0.5, 0.0),       # Unreal puts a poster/portrait image on this slot
    "Gold":       ((1.0, 0.70, 0.28), 0.28, 1.0),
    "DarkGold":   ((0.50, 0.33, 0.12), 0.45, 1.0),
    "BananaYellow": ((0.80, 0.58, 0.05), 0.42, 0.0),
    "BananaTip":  ((0.10, 0.06, 0.02), 0.6, 0.0),
    "BananaStem": ((0.28, 0.30, 0.06), 0.6, 0.0),
    "BananaArm":  ((0.06, 0.045, 0.03), 0.5, 0.0),
    "Trim":       ((0.85, 0.85, 0.82), 0.35, 0.0),     # Unreal uses the room's M_TrimWhite (same as door/window trim)
    "MatteBlack": ((0.025, 0.025, 0.025), 0.5, 0.6),
    "LampGlass":  ((0.95, 0.93, 0.88), 0.3, 0.0),     # Unreal uses the room's glowing M_LampGlow here
}
ART = sys.argv[sys.argv.index("--art") + 1] if "--art" in sys.argv else None   # optional: show images in previews

bpy.ops.wm.read_factory_settings(use_empty=True)
MATS = {}


def mat(name):
    if name not in MATS:
        rgb, rough, metal = COLORS[name]
        m = bpy.data.materials.new(name)
        if m.node_tree is None:
            m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal
        if ART and name in ("NapkinPrint",):
            img = m.node_tree.nodes.new("ShaderNodeTexImage")
            img.image = bpy.data.images.load(os.path.join(ART, "T_BrainanaNapkin.png"))
            m.node_tree.links.new(img.outputs["Color"], bsdf.inputs["Base Color"])
        if name == "LampGlass":
            bsdf.inputs["Emission Color"].default_value = (1.0, 0.92, 0.78, 1.0)
            bsdf.inputs["Emission Strength"].default_value = 6.0
        if name == "Flame":
            bsdf.inputs["Emission Color"].default_value = (*rgb, 1.0)
            bsdf.inputs["Emission Strength"].default_value = 12.0
        MATS[name] = m
    return MATS[name]


def only(obj):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_all(obj):
    only(obj)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)


def paint(obj, slot):
    obj.data.materials.clear()
    obj.data.materials.append(mat(slot))
    return obj


def bevel(obj, width, segments=3, angle=40):
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    mod.angle_limit = math.radians(angle)
    only(obj)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj


def box(slot, size, center, bev=0.0, seg=3, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center, rotation=rot)
    o = bpy.context.active_object
    o.scale = size
    apply_all(o)
    if bev > 0:
        bevel(o, bev, seg)
    return paint(o, slot)


def cyl(slot, r, h, bottom_center, verts=32, rot=(0, 0, 0), bev=0.0, seg=2):
    x, y, z = bottom_center
    if rot == (0, 0, 0):
        loc = (x, y, z + h / 2)
    else:
        loc = (x, y, z)
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=h, location=loc, rotation=rot)
    o = bpy.context.active_object
    apply_all(o)
    if bev > 0:
        bevel(o, bev, seg)
    return paint(o, slot)


def sphere(slot, r, center, scale=(1, 1, 1), segs=24, rings=14, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segs, ring_count=rings, radius=r, location=center, rotation=rot)
    o = bpy.context.active_object
    o.scale = scale
    apply_all(o)
    return paint(o, slot)


def lathe(slot, profile, steps=40, name="Lathe"):
    """profile: list of (radius, z) going around the outline; spun around Z"""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    vs = [bm.verts.new((r, 0.0, z)) for r, z in profile]
    es = [bm.edges.new((vs[i], vs[i + 1])) for i in range(len(vs) - 1)]
    bmesh.ops.spin(bm, geom=vs + es, cent=(0, 0, 0), axis=(0, 0, 1),
                   angle=2 * math.pi, steps=steps, use_duplicate=False)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


def delete_verts(obj, test):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if test(v.co)], context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    return obj


def text(slot, body, size, center, extrude):
    bpy.ops.object.text_add(location=(0, 0, 0))
    o = bpy.context.active_object
    o.data.body = body
    o.data.size = size
    o.data.extrude = extrude
    o.data.align_x = "CENTER"
    o.data.align_y = "CENTER"
    bpy.ops.object.convert(target="MESH")
    o = bpy.context.active_object
    # lie it on the front: reads left to right when seen from +Y
    o.rotation_euler = (math.radians(90), 0, math.radians(180))
    o.location = center
    apply_all(o)
    return paint(o, slot)


def finish(name, parts, anchor=None, smooth=35, post=None):
    """joins parts into SM_<name>, pivot at bottom center (or anchor x,y), smooth, UVs"""
    only(parts[0])
    for p in parts:
        p.select_set(True)
    bpy.ops.object.join()
    o = bpy.context.active_object
    o.name = o.data.name = "SM_" + name
    xs = [v.co.x for v in o.data.vertices]
    ys = [v.co.y for v in o.data.vertices]
    zs = [v.co.z for v in o.data.vertices]
    cx, cy = anchor if anchor else ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2)
    o.data.transform(Matrix.Translation((-cx, -cy, -min(zs))))
    only(o)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth))
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    if post:
        post(o)
    return o


def tube(slot, points, radius, name="Tube", res=4):
    """a pipe along a list of points"""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    sp = cu.splines.new("POLY")
    sp.points.add(len(points) - 1)
    for p, co in zip(sp.points, points):
        p.co = (*co, 1.0)
    cu.bevel_depth = radius
    cu.bevel_resolution = res
    cu.use_fill_caps = True
    o = bpy.data.objects.new(name, cu)
    bpy.context.collection.objects.link(o)
    only(o)
    bpy.ops.object.convert(target="MESH")
    return paint(bpy.context.active_object, slot)


def flame_ring(slot, count, ring_r, z, length, rad, tilt_deg):
    """small flame tongues around a burner, pointing out and up. stores flame_t: 0 at base, 1 at tip"""
    me = bpy.data.meshes.new("Flames")
    bm = bmesh.new()
    tl = bm.verts.layers.float.new("flame_t")
    tilt = math.radians(tilt_deg)
    up = Vector((0, 0, 1))
    for i in range(count):
        a = 2 * math.pi * i / count
        radial = Vector((math.cos(a), math.sin(a), 0))
        d = (radial * math.cos(tilt) + up * math.sin(tilt)).normalized()
        u = radial.cross(up).normalized()
        w = d.cross(u).normalized()
        base = Vector((ring_r * math.cos(a), ring_r * math.sin(a), z))
        rings = []
        for t, r in [(0.0, rad), (0.4, rad * 1.2), (0.75, rad * 0.65)]:
            ring = []
            for k in range(6):
                b = 2 * math.pi * k / 6
                v = bm.verts.new(base + d * length * t + (u * math.cos(b) + w * math.sin(b)) * r)
                v[tl] = t
                ring.append(v)
            rings.append(ring)
        tip = bm.verts.new(base + d * length)
        tip[tl] = 1.0
        for r0, r1 in zip(rings, rings[1:]):
            for k in range(6):
                bm.faces.new((r0[k], r0[(k + 1) % 6], r1[(k + 1) % 6], r1[k]))
        for k in range(6):
            bm.faces.new((rings[-1][k], rings[-1][(k + 1) % 6], tip))
        bm.faces.new(list(reversed(rings[0])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("Flames", me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


def flame_uvs(o):
    """flame faces get U=0.5, V=0 at the base to 1 at the tip, so Unreal can fade the tips"""
    idx = [i for i, m in enumerate(o.data.materials) if m.name == "Flame"][0]
    att = o.data.attributes["flame_t"]
    uv = o.data.uv_layers.active.data
    for poly in o.data.polygons:
        if poly.material_index == idx:
            poly.use_smooth = True
            for li in poly.loop_indices:
                uv[li].uv = (0.5, att.data[o.data.loops[li].vertex_index].value)
    o.data.attributes.remove(att)


props = []

# ---------------- cutting board: 5.0 x 3.5 x 0.3, rounded corners, juice groove, handle hole
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0.15))
board = bpy.context.active_object
board.scale = (5.0, 3.5, 0.3)
apply_all(board)
bm = bmesh.new()
bm.from_mesh(board.data)
vertical = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 0.1]
bmesh.ops.bevel(bm, geom=vertical, offset=0.45, segments=8, affect="EDGES", profile=0.5)
bm.to_mesh(board.data)
bm.free()
hole = cyl("Wood", 0.15, 1.0, (2.2, 0, -0.3), verts=24)
mod = board.modifiers.new("Hole", "BOOLEAN")
mod.operation = "DIFFERENCE"
mod.object = hole
mod.solver = "EXACT"
only(board)
bpy.ops.object.modifier_apply(modifier=mod.name)
bpy.data.objects.remove(hole, do_unlink=True)
bevel(board, 0.05, 1, angle=60)   # one segment keeps the top flat-shaded
paint(board, "Wood")
props.append(finish("CuttingBoard", [board]))

# ---------------- knife block: 1.5 x 2.3 wedge, back 2.6 tall, front 1.7, five handles
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0.5))
block = bpy.context.active_object
block.scale = (1.5, 2.3, 1.0)
apply_all(block)
for v in block.data.vertices:
    if v.co.z > 0.5:
        v.co.z = 2.6 if v.co.y < 0 else 1.7
    else:
        v.co.z = 0.0
bevel(block, 0.05, 2)
paint(block, "Wood")
parts = [block]
slope = (1.7 - 2.6) / 2.3                      # height change per meter toward the front (+Y)
n = Vector((0.0, -slope, 1.0)).normalized()     # top face normal, tilted toward the front
tilt = math.atan2(n.y, n.z)
for x, y in [(-0.42, -0.55), (0.0, -0.55), (0.42, -0.55), (-0.21, 0.25), (0.21, 0.25)]:
    z = 2.6 + (y + 1.15) * slope
    base = Vector((x, y, z))
    bolster = box("Steel", (0.15, 0.34, 0.08), base + n * 0.03, bev=0.02, seg=2, rot=(-tilt, 0, 0))
    handle = box("BlackPlastic", (0.13, 0.30, 0.85), base + n * (0.07 + 0.425), bev=0.05, seg=3, rot=(-tilt, 0, 0))
    parts += [bolster, handle]
props.append(finish("KnifeBlock", parts))

# ---------------- toaster: 3.0 x 2.0 x 2.2, two slots, lever and dial on the +X end
body = box("Steel", (3.0, 2.0, 2.0), (0, 0, 1.12), bev=0.32, seg=5)
plinth = box("BlackPlastic", (2.9, 1.9, 0.14), (0, 0, 0.07), bev=0.06, seg=2)
parts = [body, plinth]
for y in (-0.33, 0.33):
    parts.append(box("BlackPlastic", (2.2, 0.28, 0.6), (0, y, 2.12 - 0.3 + 0.004)))
parts.append(box("BlackPlastic", (0.04, 0.12, 1.0), (1.5, 0, 1.25)))                     # lever slit
parts.append(box("BlackPlastic", (0.28, 0.16, 0.16), (1.62, 0, 1.55), bev=0.04, seg=2))  # lever
parts.append(cyl("BlackPlastic", 0.13, 0.1, (1.52, 0, 0.6), verts=24, rot=(0, math.radians(90), 0), bev=0.02))
props.append(finish("Toaster", parts))

# ---------------- mug: 0.7 wide, 0.95 tall, handle on +X, coffee inside
cup = lathe("MugRed", [(0.0, 0.0), (0.31, 0.0), (0.35, 0.04), (0.35, 0.95), (0.31, 0.95),
                       (0.30, 0.90), (0.30, 0.10), (0.0, 0.10)], steps=40, name="Cup")
coffee = cyl("Coffee", 0.302, 0.02, (0, 0, 0.78), verts=40)
bpy.ops.mesh.primitive_torus_add(major_radius=0.19, minor_radius=0.05, major_segments=28, minor_segments=12,
                                 location=(0.48, 0, 0.5), rotation=(math.radians(90), 0, 0))
handle = bpy.context.active_object
apply_all(handle)
delete_verts(handle, lambda c: c.x < 0.305)
paint(handle, "MugRed")
props.append(finish("CoffeeMug", [cup, coffee, handle], anchor=(0.0, 0.0)))

# ---------------- fruit bowl: 2.5 wide blue bowl with apples and an orange
bowl = lathe("BowlBlue", [(0.0, 0.13), (0.55, 0.16), (0.88, 0.30), (1.10, 0.50), (1.21, 0.73),
                          (1.25, 0.76), (1.28, 0.73), (1.15, 0.46), (0.88, 0.22), (0.62, 0.08),
                          (0.58, 0.0), (0.46, 0.0), (0.44, 0.05), (0.0, 0.07)], steps=48, name="Bowl")
parts = [bowl]


def apple(slot, center, r=0.4):
    o = sphere(slot, r, center, scale=(1, 1, 0.9), segs=28, rings=16)
    cx, cy, cz = center
    for v in o.data.vertices:
        d2 = (v.co.x - cx) ** 2 + (v.co.y - cy) ** 2
        dz = v.co.z - cz
        if dz < 0:   # narrower toward the bottom, like an apple
            k = 1 - 0.16 * (-dz / (0.9 * r))
            v.co.x = cx + (v.co.x - cx) * k
            v.co.y = cy + (v.co.y - cy) * k
            v.co.z += 0.04 * math.exp(-d2 / 0.01)
        else:        # dimple on top where the stem goes
            v.co.z -= 0.09 * math.exp(-d2 / 0.02)
    top = cz + r * 0.9 - 0.09
    stem = cyl("Stem", 0.03, 0.24, (cx, cy, top + 0.09), verts=8, rot=(0.3, 0.15, 0))
    leaf = sphere("Leaf", 0.17, (cx + 0.15, cy - 0.02, top + 0.09), scale=(1.0, 0.38, 0.07), segs=12, rings=6,
                  rot=(0, -0.55, 0.5))
    return [o, stem, leaf]


parts += apple("AppleRed", (-0.42, -0.18, 0.52))
parts += apple("AppleGreen", (0.40, -0.22, 0.52))
parts.append(sphere("Orange", 0.38, (0.0, 0.45, 0.50), segs=28, rings=16))
parts += apple("AppleRed", (0.02, 0.05, 1.08))
props.append(finish("FruitBowl", parts, anchor=(0.0, 0.0)))

# ---------------- salt shaker: 0.37 wide, frosted body, steel cap with holes
glass = cyl("SaltGlass", 0.18, 0.66, (0, 0, 0), verts=32, bev=0.03)
cap = cyl("Steel", 0.185, 0.22, (0, 0, 0.64), verts=32)
dome = sphere("Steel", 0.185, (0, 0, 0.86), scale=(1, 1, 0.4), segs=32, rings=10)
delete_verts(dome, lambda c: c.z < 0.859)
parts = [glass, cap, dome]
for x, y in [(0, 0), (0.07, 0), (-0.07, 0), (0, 0.07), (0, -0.07)]:
    r = math.hypot(x, y)
    z = 0.86 + 0.074 * math.sqrt(max(0.0, 1 - (r / 0.185) ** 2))
    parts.append(cyl("BlackPlastic", 0.018, 0.02, (x, y, z - 0.012), verts=10))
props.append(finish("SaltShaker", parts))

# ---------------- paper towels: 1.1 wide roll on a stand
stand = cyl("WoodDark", 0.55, 0.1, (0, 0, 0), verts=40, bev=0.03)
rod = cyl("Steel", 0.045, 2.85, (0, 0, 0.1), verts=16)
knob = sphere("Steel", 0.08, (0, 0, 2.97), segs=16, rings=8)
roll = cyl("Paper", 0.5, 2.5, (0, 0, 0.14), verts=48, bev=0.04, seg=3)
core = cyl("Cardboard", 0.17, 2.52, (0, 0, 0.13), verts=24)
props.append(finish("PaperTowels", [stand, rod, knob, roll, core]))

# ---------------- cereal box: 2.0 x 0.7 x 3.0, label on the front (+Y)
carton = box("CerealRed", (2.0, 0.7, 3.0), (0, 0, 1.5), bev=0.015, seg=1)
panel = box("CerealWhite", (1.6, 0.02, 1.45), (0, 0.352, 1.1), bev=0.008, seg=1)
bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=0.55, depth=0.02, location=(0, 0.365, 0.95),
                                    rotation=(math.radians(90), 0, 0), end_fill_type="TRIFAN")
bowl_art = bpy.context.active_object
apply_all(bowl_art)
delete_verts(bowl_art, lambda c: c.z > 0.951)
paint(bowl_art, "CerealBlue")
parts = [carton, panel, bowl_art]
for x, z in [(-0.32, 1.0), (-0.12, 1.05), (0.1, 1.02), (0.3, 0.99), (-0.2, 1.17), (0.02, 1.2), (0.2, 1.15)]:
    parts.append(sphere("CerealYellow", 0.1, (x, 0.37, z), scale=(1, 0.25, 0.7), segs=12, rings=6))
parts.append(text("CerealYellow", "CRUNCH", 0.36, (0, 0.36, 2.4), 0.012))
parts.append(text("CerealWhite", "flakes", 0.22, (0, 0.36, 2.02), 0.008))
props.append(finish("CerealBox", parts, anchor=(0.0, 0.0)))   # carton centered, so the label side sticks out on +Y (the import script checks this)

# ---------------- faucet: gooseneck, spout reaches 1.9 m toward the room (+Y), lever on +X
parts = [cyl("Steel", 0.32, 0.05, (0, 0, 0), verts=40, bev=0.015),
         cyl("Steel", 0.17, 0.5, (0, 0, 0.05), verts=32, bev=0.03)]
R = 0.95
path = [(0, 0, 0.5), (0, 0, 2.2), (0, 0, 3.0)]
for i in range(1, 29):
    th = math.pi - math.pi * i / 28
    path.append((0, R + R * math.cos(th), 3.0 + R * math.sin(th)))
path.append((0, 2 * R, 2.8))
parts.append(tube("Steel", path, 0.1, name="Neck"))
parts.append(cyl("Steel", 0.125, 0.14, (0, 2 * R, 2.68), verts=32, bev=0.02))          # spout tip
parts.append(cyl("BlackPlastic", 0.085, 0.01, (0, 2 * R, 2.675), verts=24))            # aerator
parts.append(cyl("Steel", 0.09, 0.14, (0.2, 0, 0.36), verts=24, rot=(0, math.radians(90), 0)))  # lever hub
parts.append(tube("Steel", [(0.25, 0, 0.36), (0.3, -0.06, 0.6), (0.32, -0.14, 0.85)], 0.035, name="Lever"))
props.append(finish("Faucet", parts, anchor=(0.0, 0.0)))

# ---------------- cooktop: 8.0 x 6.0 black plate, steel rim, 0.10 thick (burners sit on top)
plate = box("Enamel", (7.9, 5.9, 0.1), (0, 0, 0.05), bev=0.01, seg=1)
rim = [box("Steel", (8.0, 0.06, 0.105), (0, y, 0.0525)) for y in (-2.97, 2.97)]
rim += [box("Steel", (0.06, 6.0, 0.105), (x, 0, 0.0525)) for x in (-3.97, 3.97)]
props.append(finish("Cooktop", [plate] + rim, anchor=(0.0, 0.0)))

# ---------------- gas burner: burner head, blue flame ring, cast-iron grate 2.8 x 2.6
parts = [cyl("Steel", 0.62, 0.02, (0, 0, 0), verts=40),
         cyl("BurnerMetal", 0.46, 0.12, (0, 0, 0.02), verts=36, bev=0.015),
         cyl("Enamel", 0.38, 0.05, (0, 0, 0.14), verts=36, bev=0.02),
         flame_ring("Flame", 18, 0.47, 0.1, 0.24, 0.045, 38)]
GX, GY, GH, BAR = 1.4, 1.3, 0.46, 0.09
for y in (-GY + BAR / 2, GY - BAR / 2):                                     # frame
    parts.append(box("CastIron", (2 * GX, BAR, 0.1), (0, y, GH - 0.05), bev=0.015, seg=1))
for x in (-GX + BAR / 2, GX - BAR / 2):
    parts.append(box("CastIron", (BAR, 2 * GY, 0.1), (x, 0, GH - 0.05), bev=0.015, seg=1))
for x in (-GX + BAR / 2, GX - BAR / 2):                                     # legs
    for y in (-GY + BAR / 2, GY - BAR / 2):
        parts.append(box("CastIron", (BAR, BAR, GH - 0.1), (x, y, (GH - 0.1) / 2), bev=0.01, seg=1))
for ang in range(0, 360, 45):                                               # pan supports
    a = math.radians(ang)
    inner = 0.62
    outer = min(GX / max(abs(math.cos(a)), 1e-6), GY / max(abs(math.sin(a)), 1e-6)) - BAR / 2
    mid = (inner + outer) / 2
    parts.append(box("CastIron", (outer - inner, 0.07, 0.1), (math.cos(a) * mid, math.sin(a) * mid, GH - 0.05),
                     bev=0.012, seg=1, rot=(0, 0, a)))
props.append(finish("GasBurner", parts, anchor=(0.0, 0.0), post=flame_uvs))

# ---------------- fridge body: 7.5 wide, 7.0 deep, 18 tall. open fridge section 6.0 to 17.9, freezer drawer below
W, D, H, T = 7.5, 7.0, 18.0, 0.1
hx, hy = W / 2, D / 2
parts = [
    box("Steel", (T, D, H - 0.3), (-hx + T / 2, 0, 0.3 + (H - 0.3) / 2)),                 # left side
    box("Steel", (T, D, H - 0.3), (hx - T / 2, 0, 0.3 + (H - 0.3) / 2)),                  # right side
    box("Steel", (W, T, H - 0.3), (0, -hy + T / 2, 0.3 + (H - 0.3) / 2)),                 # back
    box("Steel", (W, D, T), (0, 0, H - T / 2), bev=0.04, seg=2),                           # top
    box("BlackPlastic", (W - 0.2, D - 0.5, 0.3), (0, -0.15, 0.15)),                        # toe kick
    box("Steel", (W - 2 * T, D - T, 5.7), (0, T / 2, 0.3 + 5.7 / 2)),                     # freezer block
    box("Steel", (W - 0.06, 0.8, 5.6), (0, hy + 0.4, 0.35 + 2.8), bev=0.06, seg=2),       # freezer drawer front
    box("FridgeWhite", (W - 2 * T, D - T, 0.2), (0, T / 2, 6.1)),                          # fridge floor
    box("FridgeWhite", (0.05, D - T, 11.7), (-hx + T + 0.025, T / 2, 6.2 + 5.85)),         # liners
    box("FridgeWhite", (0.05, D - T, 11.7), (hx - T - 0.025, T / 2, 6.2 + 5.85)),
    box("FridgeWhite", (W - 2 * T, 0.05, 11.7), (0, -hy + T + 0.025, 6.2 + 5.85)),
    box("FridgeWhite", (W - 2 * T, D - T, 0.05), (0, T / 2, H - T - 0.025)),
]
# drawer handle
parts.append(cyl("Steel", 0.08, 5.0, (0, hy + 0.95, 5.25), verts=16, rot=(0, math.radians(90), 0)))
for x in (-2.3, 2.3):
    parts.append(cyl("Steel", 0.06, 0.18, (x, hy + 0.86, 5.25), verts=12, rot=(math.radians(90), 0, 0)))
for z in (9.4, 12.7, 15.5):                                                                 # glass shelves
    parts.append(box("ShelfGlass", (W - 2 * T - 0.1, D - 1.1, 0.08), (0, -0.4, z)))
parts.append(box("FridgeWhite", (W - 0.6, D - 1.4, 1.3), (0, -0.5, 6.2 + 0.65), bev=0.05, seg=2))   # crisper
parts.append(box("ShelfGlass", (W - 0.6, 0.05, 1.1), (0, D / 2 - 0.92, 6.2 + 0.6)))
# a few things inside: milk, lemon, pickles, cider vinegar
parts.append(box("FridgeWhite", (1.0, 1.0, 2.0), (-2.2, -1.2, 12.74 + 1.0)))
parts.append(box("MilkBlue", (1.02, 1.02, 0.5), (-2.2, -1.2, 12.74 + 1.2)))
bpy.ops.mesh.primitive_cone_add(vertices=4, radius1=0.72, radius2=0.0, depth=0.6, location=(-2.2, -1.2, 12.74 + 2.3),
                                rotation=(0, 0, math.radians(45)))
gable = bpy.context.active_object
apply_all(gable)
parts.append(paint(gable, "FridgeWhite"))
parts.append(sphere("Lemon", 0.45, (1.6, 0.2, 9.44 + 0.33), scale=(1.0, 0.72, 0.72), segs=20, rings=12))
parts.append(sphere("Lemon", 0.45, (2.3, -0.6, 9.44 + 0.33), scale=(1.0, 0.72, 0.72), segs=20, rings=12))
parts.append(cyl("PickleGreen", 0.55, 1.3, (0.4, -1.0, 9.44), verts=24, bev=0.08))
parts.append(cyl("Steel", 0.57, 0.25, (0.4, -1.0, 9.44 + 1.3), verts=24, bev=0.03))
parts.append(cyl("Vinegar", 0.38, 1.6, (1.2, -1.5, 15.54), verts=20, bev=0.06))
parts.append(cyl("Vinegar", 0.14, 0.45, (1.2, -1.5, 15.54 + 1.6), verts=12))
parts.append(cyl("BlackPlastic", 0.16, 0.15, (1.2, -1.5, 15.54 + 2.02), verts=12))
props.append(finish("FridgeBody", parts, anchor=(0.0, 0.0)))

# ---------------- fridge door: pivot is the hinge. door runs along -X from it, 0.8 thick centered on y = 0,
# handle on the outside (+Y), bins on the inside (-Y). the fridge class puts the hinge at the front right corner
DW, DH, DT = 7.44, 11.8, 0.8
parts = [box("Steel", (DW, DT, DH), (-DW / 2 - 0.03, 0, 0.05 + DH / 2), bev=0.06, seg=2),
         box("FridgeWhite", (DW - 0.7, 0.06, DH - 0.7), (-DW / 2 - 0.03, -DT / 2 - 0.03, 0.05 + DH / 2)),
         box("BlackPlastic", (DW - 0.2, 0.04, DH - 0.2), (-DW / 2 - 0.03, -DT / 2 - 0.005, 0.05 + DH / 2))]
for z in (2.4, 6.6):
    parts.append(box("FridgeWhite", (DW - 1.2, 0.75, 0.9), (-DW / 2 - 0.03, -DT / 2 - 0.42, z), bev=0.04, seg=2))
    parts.append(box("ShelfGlass", (DW - 1.2, 0.05, 0.6), (-DW / 2 - 0.03, -DT / 2 - 0.8, z + 0.3)))
parts.append(cyl("Steel", 0.09, 5.6, (-DW + 0.55, DT / 2 + 0.55, 3.2), verts=16))         # handle bar
for z in (3.5, 8.5):
    parts.append(cyl("Steel", 0.06, 0.55, (-DW + 0.55, DT / 2 + 0.27, z), verts=12, rot=(math.radians(90), 0, 0)))
props.append(finish("FridgeDoor", parts, anchor=(0.0, 0.0)))

# ---------------- trash can: pedal bin 3.4 wide, 6.5 tall, black bag folded over the rim, pedal at the front (+Y)
can = lathe("Steel", [(0.0, 0.25), (1.58, 0.25), (1.62, 0.3), (1.7, 5.9), (1.66, 5.95), (0.0, 5.95)],
            steps=40, name="Can")
parts = [can,
         cyl("BlackPlastic", 1.66, 0.25, (0, 0, 0), verts=40, bev=0.04),
         lathe("BagBlack", [(1.64, 5.55), (1.76, 5.6), (1.8, 5.85), (1.75, 6.0), (1.6, 6.02)], steps=40, name="Bag"),
         lathe("Steel", [(0.0, 6.5), (0.9, 6.47), (1.45, 6.32), (1.74, 6.12), (1.78, 6.02), (0.0, 6.02)],
               steps=40, name="Lid"),
         box("BlackPlastic", (0.6, 0.3, 0.25), (0, -1.78, 6.1)),                                # lid hinge
         box("BlackPlastic", (1.1, 0.8, 0.18), (0, 1.95, 0.12), bev=0.05, seg=2)]               # pedal
props.append(finish("TrashCan", parts, anchor=(0.0, 0.0)))

# ---------------- dining table, 10x a real 200 x 100 cm, 75 cm tall table (6 seats: 2 per side, 1 per end).
# top + apron is one mesh, each leg is another, so the banana can run under the table
TW, TD, TH, TT = 20.0, 10.0, 7.5, 0.4
top = box("Wood", (TW, TD, TT), (0, 0, -TT / 2), bev=0.08, seg=3)                         # pivot: center of the top surface
apron = [box("Wood", (TW - 1.6, 0.25, 1.0), (0, y, -TT - 0.5)) for y in (-(TD / 2 - 0.8), TD / 2 - 0.8)]
apron += [box("Wood", (0.25, TD - 1.6, 1.0), (x, 0, -TT - 0.5)) for x in (-(TW / 2 - 0.8), TW / 2 - 0.8)]
props.append(finish("TableTop", [top] + apron, anchor=(0.0, 0.0)))
leg = box("Wood", (0.7, 0.7, TH - TT), (0, 0, (TH - TT) / 2), bev=0.05, seg=2)
props.append(finish("TableLeg", [leg], anchor=(0.0, 0.0)))

# ---------------- dining chair: 45 x 45 cm seat, 45 cm high, back 95 cm. person faces +Y, back rest on -Y
parts = [box("WoodDark", (4.5, 4.5, 0.4), (0, 0, 4.3), bev=0.08, seg=3)]
for x in (-1.9, 1.9):
    for y in (-1.9, 1.9):
        parts.append(box("WoodDark", (0.4, 0.4, 4.1), (x, y, 2.05), bev=0.04, seg=2))
    parts.append(box("WoodDark", (0.4, 0.4, 5.0), (x, -1.9, 4.5 + 2.5), bev=0.04, seg=2))     # back posts
for z in (6.4, 7.6, 8.8):
    parts.append(box("WoodDark", (3.4, 0.25, 0.6), (0, -1.9, z), bev=0.04, seg=2))            # back slats
parts.append(box("Napkin", (3.8, 3.8, 0.25), (0, 0.1, 4.62), bev=0.1, seg=3))                 # cushion
props.append(finish("DiningChair", parts, anchor=(0.0, 0.0)))

# ---------------- place setting: 27 cm plate, napkin with fork on the left, knife on the right.
# the person sits on -Y looking toward +Y. pivot = plate center on the table surface
plate = lathe("PlateWhite", [(0.0, 0.03), (0.95, 0.03), (1.05, 0.06), (1.3, 0.2), (1.35, 0.22), (1.38, 0.2),
                             (1.25, 0.1), (1.0, 0.03), (0.85, 0.0), (0.0, 0.0)], steps=48, name="Plate")
parts = [plate, box("NapkinPrint", (1.2, 2.2, 0.08), (-2.15, -0.1, 0.04), bev=0.02, seg=1)]


def fork(cx, cy, z):
    p = [box("Steel", (0.13, 1.1, 0.03), (cx, cy - 0.55, z + 0.015), bev=0.01, seg=1),        # handle
         box("Steel", (0.09, 0.35, 0.03), (cx, cy + 0.15, z + 0.015)),                        # neck
         box("Steel", (0.27, 0.12, 0.03), (cx, cy + 0.38, z + 0.015), bev=0.01, seg=1)]       # head
    for i in range(4):
        p.append(box("Steel", (0.04, 0.42, 0.025), (cx - 0.105 + i * 0.07, cy + 0.65, z + 0.013)))
    return p


def knife(cx, cy, z):
    return [box("BlackPlastic", (0.14, 1.0, 0.06), (cx, cy - 0.6, z + 0.03), bev=0.02, seg=2),  # handle
            box("Steel", (0.12, 0.12, 0.05), (cx, cy - 0.04, z + 0.025)),                      # bolster
            box("Steel", (0.18, 1.15, 0.015), (cx - 0.02, cy + 0.6, z + 0.008), bev=0.006, seg=1)]  # blade


parts += fork(-2.15, -0.1, 0.08)       # left of the plate, on the napkin
parts += knife(1.75, -0.1, 0.0)        # right of the plate
def napkin_uvs(o):
    """flat top-down UVs on the napkin so the Brainana print tiles evenly, running corner to corner (45 deg)"""
    idx = [i for i, m in enumerate(o.data.materials) if m.name == "NapkinPrint"][0]
    uv = o.data.uv_layers.active.data
    for poly in o.data.polygons:
        if poly.material_index == idx:
            for li in poly.loop_indices:
                co = o.data.vertices[o.data.loops[li].vertex_index].co
                a, b = co.y / 1.4, -co.x / 1.4
                uv[li].uv = ((a - b) * 0.7071, (a + b) * 0.7071)


props.append(finish("PlaceSetting", parts, anchor=(0.0, 0.0), post=napkin_uvs))

# ---------------- thawing chicken: whole raw chicken (26 cm) on a plate, a little puddle under it
parts = [lathe("PlateWhite", [(0.0, 0.03), (0.95, 0.03), (1.05, 0.06), (1.3, 0.2), (1.35, 0.22), (1.38, 0.2),
                              (1.25, 0.1), (1.0, 0.03), (0.85, 0.0), (0.0, 0.0)], steps=48, name="Plate"),
         cyl("Juice", 0.85, 0.012, (0.05, 0.05, 0.03), verts=32)]
parts.append(sphere("ChickenSkin", 0.62, (0, 0, 0.6), scale=(1.45, 1.1, 0.85), segs=28, rings=16))      # body
for side in (-1, 1):
    parts.append(sphere("ChickenSkin", 0.33, (0.45, side * 0.55, 0.42), scale=(1.4, 0.9, 0.85), segs=18, rings=10))  # thigh
    parts.append(cyl("ChickenSkin", 0.11, 0.55, (0.98, side * 0.42, 0.62), verts=12,
                     rot=(side * math.radians(20), math.radians(65), 0)))                               # drumstick
    parts.append(sphere("ChickenSkin", 0.12, (1.2, side * 0.36, 0.74), segs=12, rings=8))                # knuckle
    parts.append(sphere("ChickenSkin", 0.24, (-0.45, side * 0.72, 0.52), scale=(1.5, 0.5, 0.7), segs=16, rings=8))  # wing
props.append(finish("ThawingChicken", parts, anchor=(0.0, 0.0)))

# ---------------- sponge: 11 x 7 cm, yellow with a green scrubber on top
props.append(finish("Sponge", [box("SpongeYellow", (1.1, 0.7, 0.26), (0, 0, 0.13), bev=0.05, seg=2),
                               box("ScrubGreen", (1.1, 0.7, 0.09), (0, 0, 0.3), bev=0.02, seg=1)], anchor=(0.0, 0.0)))


# ---------------- yellow rubber gloves: a pair lying flat, about 30 cm long
def glove(x, y, turn, hand):
    bits = [box("GloveYellow", (1.0, 1.0, 0.2), (0, 0, 0.1), bev=0.09, seg=3),                      # palm
            box("GloveYellow", (1.15, 1.25, 0.14), (0, -1.1, 0.07), bev=0.06, seg=2)]                # cuff
    for fx, length in ((-0.36, 0.6), (-0.12, 0.72), (0.12, 0.68), (0.36, 0.52)):
        bits.append(cyl("GloveYellow", 0.1, length, (fx, 0.48 + length / 2, 0.1), verts=12,
                        rot=(math.radians(90), 0, 0)))
        bits.append(sphere("GloveYellow", 0.1, (fx, 0.48 + length, 0.1), segs=12, rings=6))
    bits.append(cyl("GloveYellow", 0.11, 0.55, (hand * 0.62, 0.15, 0.1), verts=12,
                    rot=(math.radians(90), 0, hand * math.radians(-40))))                              # thumb
    for b in bits:
        b.scale = (1, 1, 0.7)
    only(bits[0])
    for b in bits:
        b.select_set(True)
    bpy.ops.object.join()
    g = bpy.context.active_object
    g.rotation_euler = (0, 0, math.radians(turn))
    g.location = (x, y, 0)
    return g


props.append(finish("RubberGloves", [glove(-0.62, 0.0, 8, 1), glove(0.62, 0.15, -12, -1)], anchor=(0.0, 0.0)))

# ---------------- wall art. pivot = bottom center of the back (the side against the wall), front faces +Y


def picture_plane(w, h, y, z0):
    """a flat picture facing +Y. UVs: whole image, upright, not mirrored when seen from the front"""
    me = bpy.data.meshes.new("Picture")
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    corners = [(w / 2, z0, 0.0, 0.0), (-w / 2, z0, 1.0, 0.0), (-w / 2, z0 + h, 1.0, 1.0), (w / 2, z0 + h, 0.0, 1.0)]
    vs = [bm.verts.new((x, y, z)) for x, z, _, _ in corners]
    f = bm.faces.new(vs)
    f.normal_update()
    if f.normal.y < 0:
        f.normal_flip()
    for loop in f.loops:
        x, z = loop.vert.co.x, loop.vert.co.z
        loop[uvl].uv = (0.5 - x / w, (z - z0) / h)      # seen from +Y, image left is +X
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("Picture", me)
    bpy.context.collection.objects.link(o)
    return paint(o, "Picture")


def keep_uvs_for_picture(o):
    """finish() smart-projects everything; put the picture UVs back to the full image"""
    idx = [i for i, m in enumerate(o.data.materials) if m.name == "Picture"][0]
    uv = o.data.uv_layers.active.data
    xs = [v.co.x for p in o.data.polygons if p.material_index == idx for v in [o.data.vertices[i] for i in p.vertices]]
    zs = [v.co.z for p in o.data.polygons if p.material_index == idx for v in [o.data.vertices[i] for i in p.vertices]]
    x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
    for poly in o.data.polygons:
        if poly.material_index == idx:
            for li in poly.loop_indices:
                co = o.data.vertices[o.data.loops[li].vertex_index].co
                uv[li].uv = ((x1 - co.x) / (x1 - x0), (co.z - z0) / (z1 - z0))


def frame(slot, outer_w, outer_h, bar, depth, inner_slot=None, lip=0.0, bev=0.02):
    hw, hh = outer_w / 2, outer_h / 2
    parts = [box(slot, (outer_w, depth, bar), (0, depth / 2, bar / 2), bev=bev, seg=3),
             box(slot, (outer_w, depth, bar), (0, depth / 2, outer_h - bar / 2), bev=bev, seg=3),
             box(slot, (bar, depth, outer_h - 2 * bar), (-hw + bar / 2, depth / 2, hh), bev=bev, seg=3),
             box(slot, (bar, depth, outer_h - 2 * bar), (hw - bar / 2, depth / 2, hh), bev=bev, seg=3)]
    if inner_slot:
        iw, ih = outer_w - 2 * bar, outer_h - 2 * bar
        parts += [box(inner_slot, (iw, depth * 0.6, lip), (0, depth * 0.3, bar + lip / 2)),
                  box(inner_slot, (iw, depth * 0.6, lip), (0, depth * 0.3, outer_h - bar - lip / 2)),
                  box(inner_slot, (lip, depth * 0.6, ih - 2 * lip), (-iw / 2 + lip / 2, depth * 0.3, hh)),
                  box(inner_slot, (lip, depth * 0.6, ih - 2 * lip), (iw / 2 - lip / 2, depth * 0.3, hh))]
    return parts


# poster: 70 x 100 cm, thin black frame, image 66.5 x 95
parts = frame("BlackPlastic", 7.15, 10.0, 0.25, 0.12)
parts.append(box("BlackPlastic", (7.0, 0.02, 9.8), (0, 0.01, 5.0)))                       # backing
parts.append(picture_plane(6.65, 9.5, 0.05, 0.25))
props.append(finish("PosterFrame", parts, anchor=(0.0, 0.0), post=keep_uvs_for_picture))

# portrait: 56 x 68 cm gold frame, image 44 x 56
parts = frame("Gold", 5.6, 6.8, 0.6, 0.32, inner_slot="DarkGold", lip=0.12, bev=0.08)
parts.append(box("DarkGold", (5.4, 0.02, 6.6), (0, 0.01, 3.4)))
parts.append(picture_plane(4.4, 5.6, 0.12, 0.6))
props.append(finish("PortraitFrame", parts, anchor=(0.0, 0.0), post=keep_uvs_for_picture))


# ---------------- banana on a cross, for above the door (about 38 cm tall)
def banana_mesh(slot_body, length, rad, bend_deg):
    """curved banana along X (tip at -X, stem at +X), 5 ridges, brown tip, green stem"""
    me = bpy.data.meshes.new("Banana")
    bm = bmesh.new()
    bend = math.radians(bend_deg)
    R = length / bend
    N, K = 32, 10
    rings = []
    for i in range(N):
        t = i / (N - 1)
        a = (t - 0.5) * bend
        c = Vector((R * math.sin(a), 0, R * (1 - math.cos(a))))
        nrm = Vector((-math.sin(a), 0, math.cos(a)))
        side = Vector((0, 1, 0))
        r = 0.05 if t > 0.9 else max(0.025, rad * math.sin(math.pi * min(t / 0.9, 1.0)) ** 0.55)
        rings.append((t, [bm.verts.new(c + (nrm * math.cos(2 * math.pi * k / K) + side * math.sin(2 * math.pi * k / K))
                                        * r * (1.0 if k % 2 == 0 else 0.9)) for k in range(K)]))
    for (ta, ra), (tb, rb) in zip(rings, rings[1:]):
        for k in range(K):
            f = bm.faces.new((ra[k], ra[(k + 1) % K], rb[(k + 1) % K], rb[k]))
            tm = (ta + tb) / 2
            f.material_index = 1 if tm < 0.05 else (2 if tm > 0.9 else 0)
    bm.faces.new(list(reversed(rings[0][1]))).material_index = 1
    bm.faces.new(rings[-1][1]).material_index = 2
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("Banana", me)
    bpy.context.collection.objects.link(o)
    for n in (slot_body, "BananaTip", "BananaStem"):
        o.data.materials.append(mat(n))
    return o


parts = [box("WoodDark", (0.34, 0.22, 3.8), (0, 0.11, 1.9), bev=0.03, seg=2),            # upright
         box("WoodDark", (2.4, 0.26, 0.34), (0, 0.13, 2.75), bev=0.03, seg=2)]            # crossbar (a bit proud of the upright)
ban = banana_mesh("BananaYellow", 2.3, 0.2, 30)
ban.rotation_euler = (0, math.radians(-90), 0)        # stand it up along the cross, stem at the top
ban.location = (0.0, 0.42, 1.6)
bpy.context.view_layer.update()
parts.append(ban)
# little banana arms coming out of the banana's sides, stretched along the crossbar like a crucifix
ws = [ban.matrix_world @ v.co for v in ban.data.vertices]
SH = 2.2                                                  # shoulder height, upper part of the banana
ring = [w for w in ws if abs(w.z - SH) < 0.08]
mid_x = sum(w.x for w in ring) / len(ring)
half = (max(w.x for w in ring) - min(w.x for w in ring)) / 2
for side in (-1, 1):
    start = (mid_x + side * half * 0.4, 0.42, SH)            # starts inside the banana, so it's attached
    elbow = (mid_x + side * (half + 0.35), 0.40, SH + 0.24)
    hand = (side * 0.98, 0.36, 2.72)                           # resting on the front of the crossbar
    parts.append(tube("BananaYellow", [start, elbow, hand], 0.065, name="Arm", res=3))
    parts.append(sphere("BananaYellow", 0.1, hand, scale=(1.0, 0.75, 1.0)))
    parts.append(sphere("BananaYellow", 0.12, (mid_x + side * half * 0.75, 0.42, SH), scale=(1.0, 0.9, 0.9)))   # shoulder blend
props.append(finish("BananaCross", parts, anchor=(0.0, 0.0)))

# ---------------- baseboard: 1 m piece (Unreal stretches it along its length), 11 cm tall like a real one.
# back against the wall at y = 0, profile faces +Y: flat board, rounded cap on top, quarter-round shoe at the floor
prof = [(0.0, 0.0), (0.26, 0.0)]
for k in range(1, 7):                                              # shoe: quarter circle, radius 0.12
    a_ = math.radians(90 * k / 6)
    prof.append((0.14 + 0.12 * math.cos(a_), 0.12 * math.sin(a_)))
prof += [(0.14, 0.92), (0.16, 0.95), (0.185, 0.985)]
for k in range(1, 7):                                              # rounded cap
    a_ = math.radians(90 * k / 6)
    prof.append((0.07 + 0.115 * math.cos(a_), 0.985 + 0.115 * math.sin(a_)))
prof += [(0.0, 1.1)]
me = bpy.data.meshes.new("Baseboard")
bm = bmesh.new()
L = [bm.verts.new((-0.5, y, z)) for y, z in prof]
R = [bm.verts.new((0.5, y, z)) for y, z in prof]
n_ = len(prof)
for i in range(n_):
    j = (i + 1) % n_
    bm.faces.new((L[i], L[j], R[j], R[i]))
bm.faces.new(L[::-1])
bm.faces.new(R)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
bm.to_mesh(me)
bm.free()
bb = bpy.data.objects.new("Baseboard", me)
bpy.context.collection.objects.link(bb)
paint(bb, "Trim")
props.append(finish("Baseboard", [bb], anchor=(0.0, 0.0), smooth=40))

# ---------------- ceiling light: schoolhouse-style semi-flush fixture, about 43 cm tall and 25 cm wide (10x).
# frosted glass globe on a black fitter, short stem, ceiling canopy. pivot = bottom of the globe;
# the globe's center (where the light goes) is GLOBE_CENTER above the pivot
GLOBE_CENTER = 1.3
gp = [(0.0, 0.0)]
for k in range(1, 25):                       # smooth globe: round bottom, widest at GLOBE_CENTER, neck at the top
    th = math.pi * k / 24
    r = 1.25 * math.sin(th)
    z = 1.3 - 1.3 * math.cos(th)
    if z > 2.3:
        r = max(r, 0.58)
    gp.append((r, min(z, 2.6)))
gp += [(0.58, 2.6), (0.0, 2.6)]
globe = lathe("LampGlass", gp, steps=48, name="Globe")
parts = [globe,
         cyl("MatteBlack", 0.62, 0.28, (0, 0, 2.55), verts=40, bev=0.03),          # fitter holding the glass
         cyl("MatteBlack", 0.07, 1.25, (0, 0, 2.83), verts=16),                     # stem
         cyl("MatteBlack", 0.66, 0.16, (0, 0, 4.08), verts=40, bev=0.04)]          # canopy on the ceiling
props.append(finish("CeilingLight", parts, anchor=(0.0, 0.0), smooth=60))

# ---------------- export
report = {}
for o in props:
    only(o)
    path = os.path.join(OUT, o.name + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Z", axis_up="Y",
        mesh_smooth_type="FACE", use_mesh_modifiers=True,
        add_leaf_bones=False, bake_anim=False, path_mode="AUTO")
    dims = [round(d, 3) for d in o.dimensions]
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    report[o.name] = {"size_m": dims, "tris": tris, "slots": [m.name for m in o.data.materials]}
    print(f"{o.name:16s} size {dims}  tris {tris:5d}  slots {report[o.name]['slots']}")

print("DONE")
