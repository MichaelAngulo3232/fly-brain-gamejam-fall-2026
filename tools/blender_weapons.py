"""blender_weapons.py: builds the fly swatter and the salt gun, exports one FBX each.

Kitchen-DIY weapons a banana would make: a steel-rimmed swatter with spikes, twisted wire neck, taped grip and a
bottle-cap pommel; a salt blunderbuss with an upside-down salt shaker for ammo, a brass flared muzzle, a pump,
an ammo gauge you can see from behind, and a wooden spoon for a stock.

Units: 1 Blender m = 100 Unreal cm. The pivot is where the hand holds it (the grip). The weapon points along
Blender +X, which is Unreal +X (forward). Up is +Z. Blender -Y is Unreal +Y (the weapon's right side).
Run: blender -b -P tools/blender_weapons.py -- --out SourceArt/Weapons [--art SourceArt/Weapons/Textures]
  or: python3 -I tools/blender_weapons.py --out SourceArt/Weapons   (with the bpy module installed)
"""

import json
import math
import os
import sys

import bpy  # first: it puts bmesh and mathutils on the path
import bmesh
from mathutils import Matrix, Vector

OUT = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else "out"
ART = sys.argv[sys.argv.index("--art") + 1] if "--art" in sys.argv else None   # optional: show the decals in previews
os.makedirs(OUT, exist_ok=True)

# slot name: (linear rgb, roughness, metallic)
COLORS = {
    "Steel":       ((0.62, 0.63, 0.65), 0.28, 1.0),
    "Gunmetal":    ((0.10, 0.10, 0.11), 0.35, 1.0),
    "Brass":       ((0.95, 0.62, 0.22), 0.25, 1.0),
    "SwatterRed":  ((0.55, 0.045, 0.025), 0.35, 0.0),   # hard plastic
    "GunRed":      ((0.42, 0.035, 0.025), 0.28, 0.35),   # painted metal
    "GripTape":    ((0.018, 0.018, 0.02), 0.85, 0.0),
    "TapeYellow":  ((0.80, 0.58, 0.05), 0.45, 0.0),     # same yellow as the banana
    "DuctTape":    ((0.40, 0.41, 0.42), 0.55, 0.25),
    "Rubber":      ((0.025, 0.025, 0.027), 0.7, 0.0),
    "Wood":        ((0.32, 0.16, 0.06), 0.55, 0.0),
    "SaltGlass":   ((0.30, 0.42, 0.46), 0.06, 0.0),   # the empty part of the shaker, clear-ish glass
    "Salt":        ((0.92, 0.92, 0.90), 0.9, 0.0),
    "Cord":        ((0.45, 0.04, 0.03), 0.8, 0.0),
}
# slot name: image (hand-drawn by tools/draw_weapon_art.py). Unreal puts these on the decal faces
DECALS = {"Decal_SwatterBadge": "T_SwatterBadge", "Decal_SaltGunPlate": "T_SaltGunPlate",
          "Decal_SaltGauge": "T_SaltGauge"}

bpy.ops.wm.read_factory_settings(use_empty=True)
MATS = {}


def mat(name):
    if name not in MATS:
        m = bpy.data.materials.new(name)
        if m.node_tree is None:
            m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        if name in DECALS:
            bsdf.inputs["Roughness"].default_value = 0.5
            if ART:
                img = m.node_tree.nodes.new("ShaderNodeTexImage")
                img.image = bpy.data.images.load(os.path.join(ART, DECALS[name] + ".png"))
                m.node_tree.links.new(img.outputs["Color"], bsdf.inputs["Base Color"])
        else:
            rgb, rough, metal = COLORS[name]
            bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
            bsdf.inputs["Roughness"].default_value = rough
            bsdf.inputs["Metallic"].default_value = metal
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
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0))
    o = bpy.context.active_object
    o.scale = size
    apply_all(o)
    if bev > 0:
        bevel(o, bev, seg)
    o.rotation_euler = rot
    o.location = center
    apply_all(o)
    return paint(o, slot)


def cyl_x(slot, r, x0, x1, y=0.0, z=0.0, verts=24, bev=0.0, seg=2):
    """a cylinder lying along X, from x0 to x1"""
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=x1 - x0, location=(0, 0, 0))
    o = bpy.context.active_object
    if bev > 0:
        bevel(o, bev, seg)
    o.rotation_euler = (0, math.pi / 2, 0)
    o.location = ((x0 + x1) / 2, y, z)
    apply_all(o)
    return paint(o, slot)


def cyl_z(slot, r, z0, z1, x=0.0, y=0.0, verts=24, bev=0.0, seg=2):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=z1 - z0, location=(x, y, (z0 + z1) / 2))
    o = bpy.context.active_object
    apply_all(o)
    if bev > 0:
        bevel(o, bev, seg)
    return paint(o, slot)


def sphere(slot, r, center, scale=(1, 1, 1), segs=24, rings=14):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segs, ring_count=rings, radius=r, location=center)
    o = bpy.context.active_object
    o.scale = scale
    apply_all(o)
    return paint(o, slot)


def cone_out(slot, base, direction, length, r, verts=12):
    """a spike from base pointing along direction (in the XY plane)"""
    yaw = math.atan2(direction[1], direction[0])
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r, radius2=0.0, depth=length, location=(0, 0, length / 2))
    o = bpy.context.active_object
    apply_all(o)
    o.rotation_euler = (0, math.pi / 2, yaw)
    o.location = base
    apply_all(o)
    return paint(o, slot)


def mesh_from(name, verts, faces, slot):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


def lathe_x(slot, profile, steps=32, name="Lathe"):
    """profile: list of (radius, x) points; spun around the X axis (a closed outline if first == last)"""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    vs = [bm.verts.new((r, 0.0, x)) for r, x in profile]
    es = [bm.edges.new((vs[i], vs[i + 1])) for i in range(len(vs) - 1)]
    bmesh.ops.spin(bm, geom=vs + es, cent=(0, 0, 0), axis=(0, 0, 1), angle=2 * math.pi, steps=steps,
                   use_duplicate=False)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    o.rotation_euler = (0, math.pi / 2, 0)     # spin axis Z -> X
    apply_all(o)
    return paint(o, slot)


def tube(slot, points, radius, name="Tube", res=3, closed=False, smooth=False):
    """a pipe along a list of points"""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    sp = cu.splines.new("NURBS" if smooth else "POLY")
    sp.points.add(len(points) - 1)
    for p, co in zip(sp.points, points):
        p.co = (*co, 1.0)
    sp.use_cyclic_u = closed
    if smooth:
        sp.order_u = 3
        sp.use_endpoint_u = not closed
        sp.resolution_u = 6
    cu.bevel_depth = radius
    cu.bevel_resolution = res
    cu.use_fill_caps = not closed
    o = bpy.data.objects.new(name, cu)
    bpy.context.collection.objects.link(o)
    only(o)
    bpy.ops.object.convert(target="MESH")
    return paint(bpy.context.active_object, slot)


def rounded_rect(cx, hw, hh, r, per_corner=8):
    """points around a rounded rectangle centered at (cx, 0), half sizes hw (x) and hh (y)"""
    pts = []
    for qx, qy, a0 in [(1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)]:
        ccx, ccy = cx + qx * (hw - r), qy * (hh - r)
        for k in range(per_corner + 1):
            a = math.radians(a0 + 90 * k / per_corner)
            pts.append((ccx + r * math.cos(a), ccy + r * math.sin(a)))
    return pts


def band(slot, outer, inner, z0, z1, name="Band"):
    """flat ring between two matching outlines (same point count), from z0 to z1"""
    n = len(outer)
    verts = ([(x, y, z1) for x, y in outer] + [(x, y, z1) for x, y in inner] +
             [(x, y, z0) for x, y in outer] + [(x, y, z0) for x, y in inner])
    to, ti, bo, bi = 0, n, 2 * n, 3 * n
    faces = []
    for i in range(n):
        j = (i + 1) % n
        faces += [(to + i, to + j, ti + j, ti + i), (bo + j, bo + i, bi + i, bi + j),
                  (to + j, to + i, bo + i, bo + j), (ti + i, ti + j, bi + j, bi + i)]
    return mesh_from(name, verts, faces, slot)


def decal_disc(slot, r, center, normal_rot=(0, 0, 0), flip=False, verts=48):
    """flat disc showing a square image (circle inscribed). image up = +X, image right = -Y before rotating,
    so it reads correctly when the disc faces the viewer. flip=True for the side facing down/away"""
    bpy.ops.mesh.primitive_circle_add(vertices=verts, radius=r, fill_type="NGON", location=(0, 0, 0))
    o = bpy.context.active_object
    uv = o.data.uv_layers[0].data if o.data.uv_layers else o.data.uv_layers.new(name="UVMap").data
    for poly in o.data.polygons:
        for li in poly.loop_indices:
            co = o.data.vertices[o.data.loops[li].vertex_index].co
            u = (-co.y / r + 1) / 2
            uv[li].uv = ((1 - u) if flip else u, (co.x / r + 1) / 2)
    if flip:
        o.data.flip_normals()
    o.rotation_euler = normal_rot
    o.location = center
    apply_all(o)
    return paint(o, slot)


def decal_side(slot, x0, x1, z0, z1, y, facing):
    """flat rectangle on a side (facing = -1 for the -Y side, +1 for +Y), image reads left to right from outside"""
    verts = [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)]
    face = (0, 1, 2, 3) if facing < 0 else (3, 2, 1, 0)
    me = bpy.data.meshes.new("Plate")
    me.from_pydata(verts, [], [face])
    me.update()
    uvl = me.uv_layers.new(name="UVMap")
    for li in me.polygons[0].loop_indices:
        x, _, z = verts[me.loops[li].vertex_index]
        u = (x - x0) / (x1 - x0)
        uvl.data[li].uv = (u if facing < 0 else 1 - u, (z - z0) / (z1 - z0))
    o = bpy.data.objects.new("Plate", me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


def finish(name, parts, smooth=32):
    """joins parts into SM_<name>. keeps the pivot where it is (the grip). auto UVs everywhere except the decals"""
    for p in parts:
        if not p.data.uv_layers:
            p.data.uv_layers.new(name="UVMap")
        elif p.data.uv_layers[0].name != "UVMap":
            p.data.uv_layers[0].name = "UVMap"
    only(parts[0])
    for p in parts:
        p.select_set(True)
    bpy.ops.object.join()
    o = bpy.context.active_object
    o.name = o.data.name = "SM_" + name
    only(o)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth))
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(o.data)
    decal_idx = {i for i, m in enumerate(o.data.materials) if m.name in DECALS}
    for f in bm.faces:
        f.select_set(f.material_index not in decal_idx)
    bmesh.update_edit_mesh(o.data)
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    return o


weapons = []
sockets = {}

# =============================== FLY SWATTER ===============================
# about 125 cm long in Unreal; head 52 x 44 cm (a scripted fly's body is about 40 cm across)
parts = []
HX0, HX1, HW = 0.50, 1.02, 0.22                      # head from x 0.50 to 1.02, 0.44 wide
HC = (HX0 + HX1) / 2
HHW = (HX1 - HX0) / 2

# bottle-cap pommel with crimped edge
bpy.ops.mesh.primitive_cylinder_add(vertices=42, radius=0.038, depth=0.032, location=(0, 0, 0))
cap = bpy.context.active_object
for v in cap.data.vertices:
    a = math.atan2(v.co.y, v.co.x)
    k = round(a / (2 * math.pi / 42))
    if k % 2:
        v.co.x *= 0.88
        v.co.y *= 0.88
cap.rotation_euler = (0, math.pi / 2, 0)
cap.location = (-0.186, 0, 0)
apply_all(cap)
parts.append(paint(cap, "Brass"))
parts.append(cyl_x("Brass", 0.030, -0.204, -0.200, verts=32))           # flat top of the cap

# taped grip: core, a raised spiral wrap, yellow tape at both ends
parts.append(cyl_x("GripTape", 0.024, -0.172, 0.142, verts=24))
helix = []
for i in range(241):
    t = i / 240
    a = t * 2 * math.pi * 9
    helix.append((-0.165 + 0.30 * t, 0.0245 * math.cos(a), 0.0245 * math.sin(a)))
parts.append(tube("GripTape", helix, 0.0035, name="Wrap", res=2))
parts.append(cyl_x("TapeYellow", 0.0275, -0.172, -0.150, verts=24, bev=0.002))
parts.append(cyl_x("TapeYellow", 0.0275, 0.120, 0.142, verts=24, bev=0.002))

# steel ferrule where the wire neck goes in
parts.append(cyl_x("Steel", 0.030, 0.140, 0.185, verts=24, bev=0.004))
parts.append(lathe_x("Steel", [(0.030, 0.185), (0.020, 0.205), (0.0, 0.205)], steps=24))

# twisted wire neck: two steel rods twist together, then split into a V to the head
for side in (1, -1):
    pts = []
    for i in range(49):
        t = i / 48
        a = t * 2 * math.pi * 3 + (0 if side > 0 else math.pi)
        pts.append((0.19 + 0.16 * t, 0.0075 * math.cos(a), 0.0075 * math.sin(a)))
    split0 = Vector(pts[-1])
    for i in range(1, 13):
        t = i / 12
        pts.append(tuple(split0.lerp(Vector((HX0 + 0.03, side * 0.11, 0.0)), t)))
    parts.append(tube("Steel", pts, 0.0065, name="Wire", res=2))
parts.append(cyl_x("DuctTape", 0.019, 0.33, 0.37, verts=20, bev=0.003))   # tape where the wires split

# head: steel rim, solid red border, red plastic grid, steel badge in the middle, spikes around the edge
outer = rounded_rect(HC, HHW, HW, 0.085, per_corner=10)
inner = rounded_rect(HC, HHW - 0.03, HW - 0.03, 0.055, per_corner=10)
parts.append(tube("Steel", [(x, y, 0.0) for x, y in outer], 0.011, name="Rim", res=3, closed=True))
parts.append(band("SwatterRed", outer, inner, -0.008, 0.008, name="Border"))
gx0, gx1, gy = HX0 + 0.02, HX1 - 0.02, HW - 0.02


def clip_y(x):
    """how far the grid reaches in y at this x (stays inside the rounded corners)"""
    r = 0.055
    dx = max(0.0, abs(x - HC) - (HHW - 0.03 - r))
    return (HW - 0.03 - r) + math.sqrt(max(0.0, r * r - dx * dx)) + 0.004


def clip_x(y):
    r = 0.055
    dy = max(0.0, abs(y) - (HW - 0.03 - r))
    return (HHW - 0.03 - r) + math.sqrt(max(0.0, r * r - dy * dy)) + 0.004


step = 0.034
x = HC - step * 7
while x <= HC + step * 7 + 1e-6:                     # bars running along Y
    reach = clip_y(x)
    parts.append(box("SwatterRed", (0.0075, 2 * reach, 0.012), (x, 0, 0)))
    x += step
y = -step * 6
while y <= step * 6 + 1e-6:                          # bars running along X (a bit thinner, so no flicker)
    reach = clip_x(y)
    parts.append(box("SwatterRed", (2 * reach, 0.0075, 0.009), (HC, y, 0)))
    y += step
parts.append(cyl_z("Steel", 0.088, -0.011, 0.011, x=HC, verts=48, bev=0.004))
parts.append(decal_disc("Decal_SwatterBadge", 0.074, (HC, 0, 0.0112)))
parts.append(decal_disc("Decal_SwatterBadge", 0.074, (HC, 0, -0.0112), flip=True))
for k in range(8):                                   # rivets around the badge, both faces
    a = 2 * math.pi * k / 8 + math.pi / 8
    for zs in (1, -1):
        parts.append(sphere("Steel", 0.0055, (HC + 0.081 * math.cos(a), 0.081 * math.sin(a), zs * 0.011),
                            scale=(1, 1, 0.55), segs=10, rings=6))
for k in range(12):                                  # rivets on the red border, both faces
    a = 2 * math.pi * k / 12
    px, py = HC + (HHW - 0.015) * math.cos(a) * 0.97, (HW - 0.015) * math.sin(a) * 0.97
    for zs in (1, -1):
        parts.append(sphere("Steel", 0.0055, (px, py, zs * 0.008), scale=(1, 1, 0.55), segs=10, rings=6))
spikes = [(HX1 + 0.006, y_, (1, 0)) for y_ in (-0.12, 0.0, 0.12)]
spikes += [(x_, s * (HW + 0.006), (0, s)) for x_ in (HC - 0.13, HC, HC + 0.13) for s in (1, -1)]
for sx, sy, d in spikes:
    parts.append(cyl_z("Gunmetal", 0.016, -0.009, 0.009, x=sx, y=sy, verts=16, bev=0.003))   # spike base
    parts.append(cone_out("Steel", (sx, sy, 0.0), d, 0.05, 0.013))

# wrist lanyard hanging off the pommel
loop = [(-0.205, 0, 0.0), (-0.235, 0, -0.025), (-0.26, 0.012, -0.075), (-0.25, 0.01, -0.12),
        (-0.215, -0.006, -0.13), (-0.205, -0.012, -0.085), (-0.21, -0.006, -0.03), (-0.205, 0, 0.0)]
parts.append(tube("Cord", loop, 0.0045, name="Lanyard", res=2, smooth=True))

weapons.append(finish("FlySwatter", parts))
sockets["SM_FlySwatter"] = {"Grip": (0, 0, 0), "SwatCenter": (HC, 0, 0), "Tip": (HX1 + 0.056, 0, 0)}

# =============================== SALT GUN ===============================
# about 115 cm long in Unreal, a sawed-off blunderbuss
parts = []
BZ = 0.155                                            # barrel height above the grip

# receiver, painted red, with a riveted name plate on each side
parts.append(box("GunRed", (0.36, 0.09, 0.12), (0.04, 0, 0.13), bev=0.016, seg=3))
for side in (-1, 1):
    parts.append(box("Steel", (0.205, 0.004, 0.075), (0.04, side * 0.0465, 0.13), bev=0.0015, seg=1))
    parts.append(decal_side("Decal_SaltGunPlate", -0.0605, 0.1405, 0.093, 0.1675, side * 0.0488, side))
parts.append(box("Gunmetal", (0.30, 0.03, 0.012), (0.05, 0, 0.192), bev=0.003, seg=1))      # top strip
for k in range(6):                                                                           # grooves on the strip
    parts.append(box("Steel", (0.006, 0.031, 0.004), (-0.07 + k * 0.045, 0, 0.198)))

# pistol grip, raked back, with finger bumps and a steel butt cap
parts.append(box("Rubber", (0.05, 0.042, 0.17), (-0.012, 0, -0.01), bev=0.013, seg=3, rot=(0, 0.28, 0)))
for k in range(3):
    zc = 0.035 - k * 0.04
    parts.append(sphere("Rubber", 0.012, (0.017 - (0.035 - zc) * 0.28, 0, zc), scale=(0.9, 1.6, 1.0), segs=14, rings=8))
parts.append(box("Gunmetal", (0.058, 0.046, 0.014), (-0.036, 0, -0.095), bev=0.004, seg=2, rot=(0, 0.28, 0)))

# trigger and guard
parts.append(tube("Steel", [(0.020, 0, 0.072), (0.024, 0, 0.030), (0.050, 0, 0.012), (0.092, 0, 0.016),
                            (0.110, 0, 0.040), (0.112, 0, 0.072)], 0.0055, name="Guard", res=2, smooth=True))
parts.append(tube("Gunmetal", [(0.064, 0, 0.072), (0.058, 0, 0.052), (0.062, 0, 0.034), (0.072, 0, 0.026)],
                  0.006, name="Trigger", res=2, smooth=True))

# barrel with a vented shroud, brass blunderbuss bell at the end, front sight
parts.append(cyl_x("Steel", 0.024, 0.20, 0.60, z=BZ, verts=28))
for k in range(8):
    a = 2 * math.pi * k / 8
    parts.append(box("Gunmetal", (0.27, 0.010, 0.006), (0.385, 0.035 * math.cos(a), BZ + 0.035 * math.sin(a)),
                     rot=(a + math.pi / 2, 0, 0)))
for xr in (0.25, 0.385, 0.52):
    parts.append(cyl_x("Gunmetal", 0.040, xr - 0.007, xr + 0.007, z=BZ, verts=28, bev=0.002))
parts.append(cyl_x("Brass", 0.029, 0.575, 0.60, z=BZ, verts=28, bev=0.003))
bell = lathe_x("Brass", [(0.026, 0.595), (0.030, 0.62), (0.037, 0.65), (0.048, 0.68), (0.064, 0.70),
                         (0.067, 0.707), (0.057, 0.709), (0.044, 0.69), (0.030, 0.66), (0.019, 0.63),
                         (0.017, 0.595), (0.026, 0.595)], steps=36, name="Bell")
bell.location = (0, 0, BZ)
apply_all(bell)
parts.append(bell)
parts.append(box("Gunmetal", (0.022, 0.005, 0.022), (0.56, 0, BZ + 0.03), bev=0.002, seg=1))

# pump: tube magazine under the barrel, ribbed rubber forend, clamp at the front
MZ = 0.098
parts.append(cyl_x("Steel", 0.017, 0.20, 0.545, z=MZ, verts=20))
parts.append(cyl_x("Rubber", 0.027, 0.30, 0.46, z=MZ, verts=24, bev=0.006))
for k in range(7):
    xr = 0.315 + k * 0.022
    parts.append(cyl_x("Rubber", 0.0295, xr - 0.004, xr + 0.004, z=MZ, verts=24, bev=0.0015))
parts.append(box("Gunmetal", (0.03, 0.05, 0.09), (0.545, 0, (BZ + MZ) / 2), bev=0.006, seg=2))

# ammo: an upside-down salt shaker (like the one on the counter) screwed into the top, full of salt
HXP = 0.075
parts.append(cyl_z("Gunmetal", 0.034, 0.192, 0.212, x=HXP, verts=32, bev=0.003))           # feed collar
parts.append(cyl_z("Steel", 0.044, 0.210, 0.250, x=HXP, verts=32, bev=0.004))              # shaker cap
for k in range(24):
    a = 2 * math.pi * k / 24
    parts.append(box("Steel", (0.004, 0.004, 0.034), (HXP + 0.0445 * math.cos(a), 0.0445 * math.sin(a), 0.230),
                     rot=(0, 0, a)))                                                          # grip ridges
parts.append(cyl_z("Salt", 0.042, 0.248, 0.345, x=HXP, verts=32))                        # glass full of salt
parts.append(cyl_z("SaltGlass", 0.042, 0.343, 0.40, x=HXP, verts=32, bev=0.008))          # empty glass on top
for zz in (0.285, 0.325):                                                                     # little glass ridges
    parts.append(cyl_z("SaltGlass", 0.0435, zz, zz + 0.005, x=HXP, verts=32, bev=0.0018))

# ammo gauge on the back of the receiver, tipped toward whoever is behind the gun
TILT = -0.85                                           # radians around Y: tips the face back and up
GC = Vector((-0.095, 0.0, 0.205))
nrm = Vector((math.sin(TILT), 0, math.cos(TILT)))
parts.append(box("Gunmetal", (0.04, 0.03, 0.03), (-0.095, 0, 0.19), bev=0.004, seg=2))
bpy.ops.mesh.primitive_cylinder_add(vertices=36, radius=0.040, depth=0.028, location=(0, 0, 0.002))
housing = bpy.context.active_object
circle = lambda r: [(r * math.cos(2 * math.pi * k / 36), r * math.sin(2 * math.pi * k / 36)) for k in range(36)]
bezel = band("Brass", circle(0.044), circle(0.034), 0.010, 0.021, name="Bezel")
for o in (housing, bezel):
    o.rotation_euler = (0, TILT, 0)
    o.location = GC
    apply_all(o)
parts += [paint(housing, "Gunmetal"), bezel]
parts.append(decal_disc("Decal_SaltGauge", 0.036, tuple(GC + nrm * 0.0162), normal_rot=(0, TILT, 0)))

# stock: a wooden spoon, duct-taped to the back of the receiver
spoon = tube("Wood", [(-0.10, 0, 0.15), (-0.20, 0, 0.135), (-0.30, 0, 0.115), (-0.38, 0, 0.098)], 0.019,
             name="Spoon", res=3)
spoon.scale = (1, 0.55, 1)
apply_all(spoon)
parts.append(spoon)
parts.append(sphere("Wood", 0.05, (-0.435, 0, 0.092), scale=(1.45, 0.34, 0.95), segs=28, rings=14))   # spoon bowl = butt of the stock
for xb in (-0.118, -0.148):                                                                  # two tape wraps
    parts.append(box("DuctTape", (0.018, 0.096, 0.126), (xb, 0, 0.13), bev=0.01, seg=2))
parts.append(box("GunRed", (0.04, 0.086, 0.116), (-0.142, 0, 0.13), bev=0.014, seg=2))       # receiver back end
parts.append(box("DuctTape", (0.04, 0.03, 0.034), (-0.18, 0, 0.143), bev=0.008, seg=2, rot=(0, 0.18, 0)))

weapons.append(finish("SaltGun", parts))
sockets["SM_SaltGun"] = {"Grip": (0, 0, 0), "Muzzle": (0.709, 0, BZ), "Hopper": (HXP, 0, 0.40)}

# ---------------- export
report = {}
for o in weapons:
    only(o)
    path = os.path.join(OUT, o.name + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Z", axis_up="Y",
        mesh_smooth_type="FACE", use_mesh_modifiers=True,
        add_leaf_bones=False, bake_anim=False, path_mode="AUTO")
    xs = [v.co.x for v in o.data.vertices]
    ys = [v.co.y for v in o.data.vertices]
    zs = [v.co.z for v in o.data.vertices]
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    report[o.name] = {"min_cm": [round(min(a) * 100, 1) for a in (xs, ys, zs)],
                      "max_cm": [round(max(a) * 100, 1) for a in (xs, ys, zs)], "tris": tris,
                      "slots": [m.name for m in o.data.materials],
                      # Unreal cm: x forward, y right (Blender -Y), z up
                      "sockets_ue_cm": {k: [round(v[0] * 100, 2), round(-v[1] * 100, 2), round(v[2] * 100, 2)]
                                        for k, v in sockets[o.name].items()}}
    print(o.name, json.dumps(report[o.name]))

with open(os.path.join(OUT, "weapons.json"), "w") as f:
    json.dump({"colors": {k: {"rgb": v[0], "roughness": v[1], "metallic": v[2]} for k, v in COLORS.items()},
               "decals": DECALS, "meshes": report}, f, indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "weapons.blend"))
print("DONE")
