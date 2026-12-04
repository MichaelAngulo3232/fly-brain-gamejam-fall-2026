"""blender_living_props.py: builds the living room furniture in Blender and exports one FBX each:
couch (+ its bouncy seat cushions), throw pillow, coffee table, coaster, TV remote, TV, media console, rug,
floor lamp, side table, table lamp, fiddle-leaf fig (pot + leaves), bookshelf, ceiling fan (body + blades),
pouf, magazine stack, book stack, curtain rod, curtain, canvas painting.

Run from the repo root (pick one):
    blender -b -P tools/blender_living_props.py -- --out SourceArt/LivingRoom
    python3 -I tools/blender_living_props.py --out SourceArt/LivingRoom      (with the bpy pip package)
Then run tools/living_room.py in Unreal to bring them in. Colors live in tools/living_room_data.json (both use it).

Same rules as the kitchen props: 10x real size, 1 Blender m = 100 Unreal cm, pivot at the bottom center,
the front of each prop faces Blender +Y (Unreal -Y). Every shape is modeled here by hand, no generated art.
"""

import json
import math
import os
import random
import sys

import bpy  # first: it puts bmesh and mathutils on the path
import bmesh
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else "out"
os.makedirs(OUT, exist_ok=True)
DATA = json.load(open(os.path.join(HERE, "living_room_data.json")))
COLORS = {k: v for k, v in DATA["colors"].items()}
random.seed(7)

bpy.ops.wm.read_factory_settings(use_empty=True)
MATS = {}


# ---------------- helpers (same as the kitchen's) ----------------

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
        if name in ("LampShade", "LampGlass"):
            bsdf.inputs["Emission Color"].default_value = (1.0, 0.82, 0.55, 1.0)
            bsdf.inputs["Emission Strength"].default_value = 3.0 if name == "LampShade" else 8.0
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
    loc = (x, y, z + h / 2) if rot == (0, 0, 0) else (x, y, z)
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=h, location=loc, rotation=rot)
    o = bpy.context.active_object
    apply_all(o)
    if bev > 0:
        bevel(o, bev, seg)
    return paint(o, slot)


def cone(slot, r_bottom, r_top, h, bottom_center, verts=24):
    x, y, z = bottom_center
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r_bottom, radius2=r_top, depth=h, location=(x, y, z + h / 2))
    o = bpy.context.active_object
    apply_all(o)
    return paint(o, slot)


def sphere(slot, r, center, scale=(1, 1, 1), segs=24, rings=14):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segs, ring_count=rings, radius=r, location=center)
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
    bmesh.ops.spin(bm, geom=vs + es, cent=(0, 0, 0), axis=(0, 0, 1), angle=2 * math.pi, steps=steps, use_duplicate=False)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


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


def round_corners(obj, radius, segments=6):
    """rounds the vertical edges of a box (like a table top seen from above)"""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    vertical = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 1e-3
                and abs(e.verts[0].co.x - e.verts[1].co.x) < 1e-4 and abs(e.verts[0].co.y - e.verts[1].co.y) < 1e-4]
    bmesh.ops.bevel(bm, geom=vertical, offset=radius, segments=segments, affect="EDGES", profile=0.5)
    bm.to_mesh(obj.data)
    bm.free()
    return obj


def rounded_slab(slot, w, d, h, r, center, edge_bev=0.0):
    o = box(slot, (w, d, h), center)
    round_corners(o, r)
    if edge_bev > 0:
        bevel(o, edge_bev, 2, angle=60)
    return paint(o, slot)


def finish(name, parts, anchor=None, smooth=35, post=None, keep_z=False):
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
    o.data.transform(Matrix.Translation((-cx, -cy, 0.0 if keep_z else -min(zs))))
    only(o)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth))
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    if post:
        post(o)
    return o


def flat_picture(slot, w, h, y, z0):
    """a flat picture facing +Y. UVs: whole image, upright, not mirrored when seen from the front"""
    me = bpy.data.meshes.new(slot)
    bm = bmesh.new()
    corners = [(w / 2, z0), (-w / 2, z0), (-w / 2, z0 + h), (w / 2, z0 + h)]
    f = bm.faces.new([bm.verts.new((x, y, z)) for x, z in corners])
    f.normal_update()
    if f.normal.y < 0:
        f.normal_flip()
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(slot, me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


def full_image_uvs(slot):
    """finish() smart-projects everything; give the faces of this slot the whole image, seen from +Y"""
    def post(o):
        idx = [i for i, m in enumerate(o.data.materials) if m.name == slot][0]
        uv = o.data.uv_layers.active.data
        pts = [o.data.vertices[i].co for p in o.data.polygons if p.material_index == idx for i in p.vertices]
        x0, x1 = min(v.x for v in pts), max(v.x for v in pts)
        z0, z1 = min(v.z for v in pts), max(v.z for v in pts)
        for poly in o.data.polygons:
            if poly.material_index == idx:
                for li in poly.loop_indices:
                    co = o.data.vertices[o.data.loops[li].vertex_index].co
                    uv[li].uv = ((x1 - co.x) / (x1 - x0), (co.z - z0) / (z1 - z0))
    return post


def solidify(obj, thickness):
    mod = obj.modifiers.new("Solid", "SOLIDIFY")
    mod.thickness = thickness
    mod.offset = 0.0
    only(obj)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj


def mesh_from(name, verts, faces, slot):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    return paint(o, slot)


props = []
REPORT = {}

# ---------------- couch: 3-seater, real 220 x 95 x 85 cm, seat 45 cm high. teal velvet, walnut legs
# the seat cushions are their own mesh (SM_CouchSeat): the bounce pad squashes them
W, D = 21.6, 9.1
parts = []
for sx in (-1, 1):
    for sy in (-1, 1):
        parts.append(cone("Walnut", 0.17, 0.28, 1.4, (sx * 9.9, sy * 3.7, 0.0), verts=16))
parts.append(box("Velvet", (W, D, 1.6), (0, 0, 2.0), bev=0.25, seg=3))                       # base under the seat
for sx in (-1, 1):                                                                            # arms, rounded tops
    parts.append(box("Velvet", (1.6, D, 4.9), (sx * (W / 2 - 0.8), 0, 1.2 + 2.45), bev=0.55, seg=4))
parts.append(box("Velvet", (W, 1.8, 6.0), (0, -D / 2 + 0.9, 1.2 + 3.0), bev=0.5, seg=4))      # back frame
for x in (-6.1, 0.0, 6.1):                                                                    # back cushions, leaning back
    parts.append(box("VelvetDark", (6.0, 1.7, 3.7), (x, -2.0, 6.3), bev=0.55, seg=4, rot=(math.radians(-9), 0, 0)))
couch = finish("Couch", parts, anchor=(0.0, 0.0))
props.append(couch)

parts = [box("Velvet", (6.05, 6.4, 1.7), (x, 1.2, 2.8 + 0.85), bev=0.45, seg=4) for x in (-6.1, 0.0, 6.1)]
props.append(finish("CouchSeat", parts, anchor=(0.0, 0.0)))   # pivot = bottom of the cushions, 2.8 above the couch's
REPORT["CouchSeatHeight"] = 2.8

# ---------------- throw pillow: 45 x 45 x 14 cm, puffy with pinched corners (Unreal recolors the second one)
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 2.25))
pil = bpy.context.active_object
pil.scale = (4.5, 1.3, 4.5)
apply_all(pil)
sub = pil.modifiers.new("Sub", "SUBSURF")
sub.levels = 3
cast = pil.modifiers.new("Cast", "CAST")
cast.factor = 0.45
only(pil)
bpy.ops.object.modifier_apply(modifier=sub.name)
bpy.ops.object.modifier_apply(modifier=cast.name)
# the cast pulls it toward a ball: stretch it back out to 45 x 14 x 45 cm
xs = [v.co.x for v in pil.data.vertices]
ys = [v.co.y for v in pil.data.vertices]
zs = [v.co.z for v in pil.data.vertices]
cx, cy, cz = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2
for v in pil.data.vertices:
    v.co.x = (v.co.x - cx) * 4.5 / (max(xs) - min(xs))
    v.co.y = (v.co.y - cy) * 1.4 / (max(ys) - min(ys))
    v.co.z = (v.co.z - cz) * 4.5 / (max(zs) - min(zs))
    edge = max(abs(v.co.x), abs(v.co.z)) / 2.25                      # fat in the middle, thin at the seams
    v.co.y *= 0.45 + 0.55 * (1.0 - edge ** 3)
paint(pil, "PillowRust")
props.append(finish("ThrowPillow", [pil], smooth=80))

# ---------------- coffee table: real 120 x 65 x 45, walnut, rounded corners, lower shelf
parts = [rounded_slab("Walnut", 12.0, 6.5, 0.45, 0.9, (0, 0, 4.5 - 0.225), edge_bev=0.06),
         rounded_slab("WalnutDark", 10.6, 5.1, 0.3, 0.7, (0, 0, 1.45), edge_bev=0.04)]
for sx in (-1, 1):
    for sy in (-1, 1):
        parts.append(cone("Walnut", 0.2, 0.3, 4.05, (sx * 5.0, sy * 2.4, 0.0), verts=16))
props.append(finish("CoffeeTable", parts))

# ---------------- coaster: 10 cm cork disc
props.append(finish("Coaster", [cyl("Cork", 0.5, 0.06, (0, 0, 0), verts=32, bev=0.015)]))

# ---------------- TV remote: 18 x 5 x 2.2 cm, lying along X, buttons on top
parts = [box("BlackPlastic", (1.8, 0.5, 0.2), (0, 0, 0.1), bev=0.07, seg=3)]
parts.append(cyl("ButtonRed", 0.055, 0.04, (0.72, 0.12, 0.19), verts=16))                     # power
parts.append(cyl("ButtonGray", 0.12, 0.03, (0.35, 0.0, 0.19), verts=20))                      # d-pad
parts.append(cyl("ButtonYellow", 0.075, 0.045, (0.08, 0.0, 0.19), verts=16))                  # the big banana button
for i in range(4):
    for j in range(3):
        parts.append(box("ButtonGray", (0.08, 0.08, 0.04), (-0.18 - i * 0.14, -0.13 + j * 0.13, 0.21)))
props.append(finish("Remote", parts))

# ---------------- TV: 55 inch, 123 x 71 cm screen, thin black bezel, pedestal stand. screen faces +Y
parts = [box("MatteBlack", (3.2, 2.0, 0.08), (0, -0.1, 0.04), bev=0.03, seg=2),               # foot
         box("MatteBlack", (0.6, 0.3, 1.4), (0, -0.2, 0.08 + 0.7)),                            # neck, into the back
         box("BlackPlastic", (12.45, 0.5, 7.25), (0, 0, 0.6 + 3.625), bev=0.05, seg=2),       # panel
         box("MatteBlack", (8.0, 0.35, 4.0), (0, -0.4, 0.6 + 3.6), bev=0.12, seg=2)]           # electronics bulge on the back
parts.append(flat_picture("Screen", 12.25, 7.05, 0.256, 0.7))
props.append(finish("TV", parts, anchor=(0.0, 0.0), post=full_image_uvs("Screen")))
REPORT["TVScreenCenter"] = 0.7 + 7.05 / 2
REPORT["TVScreenSize"] = [12.25, 7.05]

# ---------------- media console: real 180 x 45 x 50, walnut, two doors and an open middle, brass pulls
parts = [box("Walnut", (18.0, 4.5, 3.4), (0, 0, 1.6 + 1.7), bev=0.08, seg=2)]
for sx in (-1, 1):
    parts.append(box("WalnutDark", (5.6, 0.06, 2.9), (sx * 5.95, 2.25 + 0.03, 3.3), bev=0.02, seg=1))      # doors
    parts.append(box("Brass", (0.08, 0.1, 1.2), (sx * 3.6, 2.25 + 0.1, 3.3)))                              # pulls
    for sy in (-1, 1):
        parts.append(cone("Walnut", 0.13, 0.22, 1.6, (sx * 8.3, sy * 1.7, 0.0), verts=12))
parts.append(box("WalnutDark", (5.9, 0.05, 2.9), (0, 2.25 - 1.3, 3.3)))                                    # the open middle's back
parts.append(box("Walnut", (5.9, 2.6, 0.12), (0, 2.25 - 1.3, 3.3)))                                         # its shelf
parts.append(box("BlackPlastic", (3.2, 1.6, 0.55), (0, 1.4, 1.95 + 0.275), bev=0.04, seg=2))               # a game console
parts.append(box("ButtonRed", (0.12, 0.02, 0.06), (1.2, 2.21, 2.25)))
props.append(finish("MediaConsole", parts))

# ---------------- rug: real 280 x 320, 1.5 cm thick. oatmeal field, terracotta border, teal diamonds
RW, RD = 28.0, 32.0
parts = [box("RugField", (RW - 2.0, RD - 2.0, 0.15), (0, 0, 0.075))]
for sx in (-1, 1):                                                          # border, 2 mm proud so it never flickers
    parts.append(box("RugBorder", (1.0, RD, 0.152), (sx * (RW / 2 - 0.5), 0, 0.076)))
for sy in (-1, 1):
    parts.append(box("RugBorder", (RW - 2.0, 1.0, 0.152), (0, sy * (RD / 2 - 0.5), 0.076)))
for sx in (-1, 1):                                                          # thin teal line inside the border
    parts.append(box("RugAccent", (0.18, RD - 3.2, 0.153), (sx * (RW / 2 - 1.6), 0, 0.0765)))
for sy in (-1, 1):
    parts.append(box("RugAccent", (RW - 3.2, 0.18, 0.153), (0, sy * (RD / 2 - 1.6), 0.0765)))
step = 3.6
for i in range(-3, 4):
    for j in range(-3, 4):
        x, y = i * step, j * step * 1.1
        if abs(x) < RW / 2 - 3.0 and abs(y) < RD / 2 - 3.0:
            big = (i + j) % 2 == 0
            s = 1.5 if big else 0.7
            parts.append(box("RugAccent" if big else "RugBorder", (s, s, 0.153), (x, y, 0.0765), rot=(0, 0, math.radians(45))))
for sy in (-1, 1):                                                          # fringe on the short ends
    for k in range(40):
        x = -RW / 2 + 0.5 + k * (RW - 1.0) / 39
        parts.append(box("RugField", (0.08, 0.6, 0.04), (x, sy * (RD / 2 + 0.3), 0.02)))
props.append(finish("Rug", parts, smooth=20))

# ---------------- floor lamp: tripod of walnut legs, brass stem, linen drum shade, 155 cm tall
apex = (0.0, 0.0, 11.0)
parts = []
for k in range(3):
    a = math.radians(90 + k * 120)
    parts.append(tube("Walnut", [(2.1 * math.cos(a), 2.1 * math.sin(a), 0.0), apex], 0.11, res=3))
parts.append(cyl("Brass", 0.07, 2.2, (0, 0, 10.8), verts=12))
parts.append(sphere("LampGlass", 0.35, (0, 0, 13.2), segs=16, rings=10))
shade = lathe("LampShade", [(2.2, 12.2), (2.2, 15.2), (2.14, 15.2), (2.14, 12.2)], steps=48, name="Shade")
parts.append(shade)
parts.append(lathe("Brass", [(2.23, 15.15), (2.23, 15.22), (2.12, 15.22), (2.12, 15.15)], steps=48, name="RimTop"))
parts.append(lathe("Brass", [(2.23, 12.17), (2.23, 12.24), (2.12, 12.24), (2.12, 12.17)], steps=48, name="RimBottom"))
for k in range(3):                                                          # spider arms holding the shade
    a = math.radians(k * 120)
    parts.append(tube("Brass", [(0, 0, 13.0), (2.12 * math.cos(a), 2.12 * math.sin(a), 15.1)], 0.03, res=2))
props.append(finish("FloorLamp", parts, anchor=(0.0, 0.0)))
REPORT["FloorLampBulb"] = 13.2

# ---------------- side table: round walnut tray table, 50 cm across, 55 cm tall, brass ring on the column
parts = [lathe("Walnut", [(0.0, 5.2), (2.5, 5.2), (2.5, 5.5), (2.38, 5.5), (2.38, 5.32), (0.0, 5.32)], steps=48, name="Top"),
         cyl("Walnut", 0.35, 4.8, (0, 0, 0.4), verts=24),
         lathe("Walnut", [(0.0, 0.0), (1.6, 0.0), (1.6, 0.25), (1.2, 0.4), (0.0, 0.4)], steps=48, name="Base"),
         cyl("Brass", 0.4, 0.2, (0, 0, 2.6), verts=24)]
props.append(finish("SideTable", parts, anchor=(0.0, 0.0)))

# ---------------- table lamp: terracotta ceramic gourd, brass neck, linen shade, 45 cm tall
parts = [lathe("Ceramic", [(0.0, 0.0), (0.55, 0.0), (0.75, 0.5), (0.78, 1.0), (0.6, 1.6), (0.32, 2.1), (0.25, 2.4), (0.0, 2.4)],
               steps=40, name="Base"),
         cyl("Brass", 0.07, 0.6, (0, 0, 2.35), verts=12),
         sphere("LampGlass", 0.25, (0, 0, 3.3), segs=12, rings=8),
         lathe("LampShade", [(1.5, 2.7), (1.1, 4.5), (1.05, 4.5), (1.45, 2.7)], steps=48, name="Shade")]
props.append(finish("TableLamp", parts, anchor=(0.0, 0.0)))
REPORT["TableLampBulb"] = 3.3

# ---------------- fiddle-leaf fig: terracotta pot (collision), trunk and big violin-shaped leaves (no collision)
pot = [lathe("Terracotta", [(0.0, 0.0), (1.55, 0.0), (1.95, 3.3), (2.1, 3.35), (2.1, 3.65), (1.9, 3.65), (1.75, 3.35), (0.0, 3.35)],
             steps=40, name="Pot"),
       cyl("Soil", 1.78, 0.05, (0, 0, 3.25), verts=40)]
props.append(finish("PlantPot", pot, anchor=(0.0, 0.0)))

leaf_parts = [tube("Bark", [(0, 0, 3.2), (0.15, 0.1, 7.0), (-0.1, 0.2, 10.5), (0.1, 0.0, 14.0)], 0.13, res=3)]
leaf_parts.append(tube("Bark", [(0.0, 0.15, 9.0), (1.6, 0.8, 11.5)], 0.08, res=2))
leaf_parts.append(tube("Bark", [(-0.05, 0.2, 10.8), (-1.5, -0.6, 13.0)], 0.07, res=2))


def fig_leaf(base, direction, size, droop):
    """a fiddle (violin) shaped leaf: wide tip, pinched waist, folded a little along its vein"""
    outline = [(0.0, 0.0), (0.22, 0.15), (0.34, 0.42), (0.3, 0.58), (0.4, 0.78), (0.32, 0.96), (0.0, 1.0)]
    d = Vector(direction).normalized()
    side = d.cross(Vector((0, 0, 1)))
    if side.length < 1e-3:
        side = Vector((1, 0, 0))
    side.normalize()
    up = side.cross(d).normalized()
    verts, faces = [], []
    left = [(x, t) for x, t in outline]
    right = [(-x, t) for x, t in outline]
    ring = left + list(reversed(right[1:-1]))
    for x, t in ring:
        fold = -abs(x) * 0.25                                 # the halves tip up from the vein
        sag = -droop * t * t
        p = Vector(base) + d * (t * size) + side * (x * size) + up * ((fold + sag) * size)
        verts.append(tuple(p))
    n = len(ring)
    faces.append(list(range(n)))
    o = mesh_from("Leaf", verts, faces, "FigLeaf")
    return solidify(o, 0.04)


branches = [((0.1, 0.0, 14.0), 1.0), ((1.6, 0.8, 11.5), 0.8), ((-1.5, -0.6, 13.0), 0.8), ((0.0, 0.15, 9.5), 0.6)]
for (bx, by, bz), weight in branches:
    count = int(9 * weight) + 3
    for k in range(count):
        a = random.uniform(0, 2 * math.pi)
        rise = random.uniform(-0.1, 0.9)
        base = (bx + random.uniform(-0.3, 0.3), by + random.uniform(-0.3, 0.3), bz - random.uniform(0.0, 2.4) * weight)
        leaf_parts.append(fig_leaf(base, (math.cos(a), math.sin(a), rise), random.uniform(2.1, 2.9), random.uniform(0.1, 0.35)))
props.append(finish("PlantLeaves", leaf_parts, anchor=(0.0, 0.0), smooth=50, keep_z=True))

# ---------------- bookshelf: real 80 x 30 x 180, walnut, 5 open shelves the banana can stand on, books
BW, BD, BH = 8.0, 3.0, 18.0
parts = [box("Walnut", (0.3, BD, BH), (-BW / 2 + 0.15, 0, BH / 2)),
         box("Walnut", (0.3, BD, BH), (BW / 2 - 0.15, 0, BH / 2)),
         box("Walnut", (BW, BD, 0.3), (0, 0, BH - 0.15)),
         box("Walnut", (BW - 0.6, BD - 0.1, 0.6), (0, 0.05, 0.3)),
         box("WalnutDark", (BW - 0.6, 0.1, BH - 0.3), (0, -BD / 2 + 0.05, BH / 2))]
SHELVES = [0.6, 4.0, 7.5, 11.0, 14.5]
for z in SHELVES[1:]:
    parts.append(box("Walnut", (BW - 0.6, BD - 0.1, 0.25), (0, 0.05, z - 0.125)))
BOOKS = ["BookRed", "BookGreen", "BookNavy", "BookOchre", "BookCream", "BookTeal"]
for si, z in enumerate(SHELVES):
    top = (SHELVES[si + 1] - 0.25) if si + 1 < len(SHELVES) else BH - 0.3
    x = -BW / 2 + 0.35
    # each shelf: books along one side, the other side left open (room for the banana to stand)
    run = random.uniform(3.2, 4.4)
    left_side = si % 2 == 0
    start = -BW / 2 + 0.35 if left_side else BW / 2 - 0.35 - run
    x = start
    while x < start + run:
        w = random.uniform(0.22, 0.42)
        h = min(random.uniform(2.0, 2.9), top - z - 0.2)
        dd = random.uniform(2.0, 2.3)
        parts.append(box(random.choice(BOOKS), (w, dd, h), (x + w / 2, 0.15, z + h / 2), bev=0.02, seg=1))
        x += w + 0.01
    if si in (1, 3):                                                    # a short stack lying flat on the open side
        sx = BW / 2 - 1.6 if left_side else -BW / 2 + 1.6
        y0 = z
        for k in range(3):
            th = random.uniform(0.22, 0.32)
            parts.append(box(random.choice(BOOKS), (2.1 - k * 0.15, 1.6 - k * 0.1, th), (sx, 0.2, y0 + th / 2),
                             bev=0.02, seg=1, rot=(0, 0, math.radians(random.uniform(-8, 8)))))
            y0 += th
    if si == 2:                                                         # a brass ball bookend
        parts.append(sphere("Brass", 0.35, (start + run + 0.4 if left_side else start - 0.4, 0.3, z + 0.35), segs=16, rings=10))
props.append(finish("Bookshelf", parts, smooth=20))
REPORT["BookshelfShelves"] = SHELVES

# ---------------- ceiling fan body: canopy, downrod, motor, switch cup, frosted light bowl. pivot = bottom of the bowl
parts = [lathe("LampGlass", [(0.0, 0.0), (0.45, 0.06), (0.75, 0.25), (0.85, 0.5), (0.0, 0.5)], steps=40, name="Bowl"),
         lathe("MatteBlack", [(0.0, 0.48), (0.9, 0.48), (0.9, 0.58), (0.6, 0.8), (0.0, 0.8)], steps=40, name="Cup"),
         lathe("MatteBlack", [(0.0, 0.8), (1.05, 0.85), (1.15, 1.25), (1.05, 1.65), (0.0, 1.7)], steps=40, name="Motor"),
         lathe("Brass", [(1.13, 1.2), (1.18, 1.2), (1.18, 1.32), (1.13, 1.32)], steps=40, name="Band"),
         cyl("MatteBlack", 0.1, 2.65, (0, 0, 1.68), verts=12),
         lathe("MatteBlack", [(0.0, 4.3), (0.35, 4.3), (0.8, 4.6), (0.8, 4.65), (0.0, 4.65)], steps=40, name="Canopy")]
fan_body = finish("FanBody", parts, anchor=(0.0, 0.0), smooth=50)
props.append(fan_body)
REPORT["FanBodyHeight"] = 4.65
REPORT["FanLightHeight"] = 0.3

# ---------------- fan blades: 5 walnut blades, 132 cm across, pitched 12 degrees, black irons. pivot = motor axis, blade plane
parts = []
for k in range(5):
    a = math.radians(k * 72)
    blade = box("Walnut", (5.6, 1.45, 0.07), (4.1, 0, 0), bev=0.02, seg=1, rot=(math.radians(12), 0, 0))
    round_corners(blade, 0.6, 4)
    blade.data.transform(Matrix.Rotation(a, 4, "Z"))
    paint(blade, "Walnut")
    parts.append(blade)
    iron = box("MatteBlack", (1.6, 0.35, 0.08), (1.75, 0, 0.06))
    iron.data.transform(Matrix.Rotation(a, 4, "Z"))
    parts.append(iron)
props.append(finish("FanBlades", parts, anchor=(0.0, 0.0), smooth=30, keep_z=True))
REPORT["FanBladesHeight"] = 1.25     # blade plane above the body's pivot

# ---------------- pouf: round knitted pouf, 52 cm across, 30 cm tall, mustard, chunky knit ridges
rings, segs = 14, 64
verts, faces = [], []
for i in range(rings + 1):
    t = i / rings
    z = 3.0 * t
    bulge = math.sin(math.pi * t) ** 0.35
    r = 0.3 + 2.3 * bulge
    for k in range(segs):
        a = 2 * math.pi * k / segs
        rr = r * (1.0 + 0.03 * math.sin(16 * a) * bulge)
        verts.append((rr * math.cos(a), rr * math.sin(a), z))
for i in range(rings):
    for k in range(segs):
        a0, a1 = i * segs + k, i * segs + (k + 1) % segs
        faces.append([a0, a1, a1 + segs, a0 + segs])
verts.append((0, 0, 0.0))
verts.append((0, 0, 3.0))
nb, nt = len(verts) - 2, len(verts) - 1
for k in range(segs):
    faces.append([nb, (k + 1) % segs, k])
    faces.append([nt, rings * segs + k, rings * segs + (k + 1) % segs])
pouf = mesh_from("Pouf", verts, faces, "Knit")
props.append(finish("Pouf", [pouf], smooth=60))

# ---------------- magazine stack: 5 magazines, 30 x 22 cm, 15 cm tall stack (a step up onto the pouf)
parts = []
z = 0.0
for k, slot in enumerate(["MagRed", "MagCream", "MagBlue", "MagYellow", "MagCream"]):
    th = 0.3
    parts.append(box(slot, (3.0, 2.2, th), (random.uniform(-0.12, 0.12), random.uniform(-0.1, 0.1), z + th / 2),
                     bev=0.02, seg=1, rot=(0, 0, math.radians(random.uniform(-7, 7)))))
    z += th
props.append(finish("MagazineStack", parts, smooth=20))

# ---------------- book stack: 3 hardcovers with page edges
parts = []
z = 0.0
for k, (w, d, th, slot) in enumerate([(2.6, 1.9, 0.4, "BookNavy"), (2.4, 1.75, 0.35, "BookRed"), (2.2, 1.6, 0.3, "BookOchre")]):
    rot = (0, 0, math.radians(random.uniform(-10, 10)))
    parts.append(box(slot, (w, d, th), (0, 0, z + th / 2), bev=0.02, seg=1, rot=rot))
    parts.append(box("Paper", (w - 0.12, d + 0.02, th - 0.08), (0.08, 0, z + th / 2), rot=rot))
    z += th
props.append(finish("BookStack", parts, smooth=20))

# ---------------- curtain rod: 300 cm, black, ball ends, two wall brackets (back against the wall at y = 0)
parts = [cyl("MatteBlack", 0.12, 30.0, (0, 1.6, 0.25), verts=16, rot=(0, math.radians(90), 0))]
for sx in (-1, 1):
    parts.append(sphere("MatteBlack", 0.28, (sx * 15.1, 1.6, 0.25), segs=16, rings=10))
    parts.append(box("MatteBlack", (0.25, 1.6, 0.25), (sx * 13.5, 0.8, 0.25)))
    parts.append(box("MatteBlack", (0.6, 0.08, 0.6), (sx * 13.5, 0.04, 0.25)))
props.append(finish("CurtainRod", parts, anchor=(0.0, 0.0)))
REPORT["CurtainRodOut"] = 1.6

# ---------------- curtain: one linen panel, 60 cm wide gathered, from the rod (1750) to just above the floor
CH = 26.3
cols, rows = 48, 16
verts, faces = [], []
for i in range(rows + 1):
    z = CH * i / rows
    for k in range(cols + 1):
        x = -3.0 + 6.0 * k / cols
        depth = 0.42 * math.sin(x * 2 * math.pi / 1.1) * (0.75 + 0.25 * (i / rows))   # folds, tighter at the top
        verts.append((x, 1.6 + depth, z))
for i in range(rows):
    for k in range(cols):
        a = i * (cols + 1) + k
        faces.append([a, a + 1, a + cols + 2, a + cols + 1])
cur = mesh_from("Curtain", verts, faces, "Linen")
solidify(cur, 0.04)
props.append(finish("Curtain", [cur], anchor=(0.0, 0.0), smooth=70))

# ---------------- canvas painting: gallery-wrapped, 140 x 90 x 4 cm. pivot = bottom center of the back
parts = [box("CanvasEdge", (14.0, 0.4, 9.0), (0, 0.2, 4.5)),
         flat_picture("Picture", 14.0, 9.0, 0.402, 0.0)]
props.append(finish("Canvas", parts, anchor=(0.0, 0.0), post=full_image_uvs("Picture")))


# ======================= the pantry (the boss room) =======================

# ---------------- pantry shelving: wooden uprights and 6 boards (tops at 30, 70, 110, 150, 190, 230 cm real).
# stocked along the back half of each board, the front half left clear (loose items, and room for the banana to stand)
SHELF_TOPS = [3.0, 7.0, 11.0, 15.0, 19.0, 23.0]
FOOD = ["CanRed", "CanGreen", "CanBlue"]


def can_parts(x, y, z, label, r=0.4, h=1.2):
    return [cyl("CanMetal", r, h, (x, y, z), verts=16),
            cyl(label, r + 0.01, h * 0.62, (x, y, z + h * 0.19), verts=16)]


def jar_parts(x, y, z, r=0.5, h=1.4, fill="Jam"):
    return [cyl("JarGlass", r, h, (x, y, z), verts=16),
            cyl(fill, r * 0.9, h * 0.75, (x, y, z + 0.05), verts=16),
            cyl("Brass", r * 0.95, 0.18, (x, y, z + h), verts=16)]


def shelf_unit(name, length, depth=4.0, seed=0):
    rnd = random.Random(seed)
    parts = []
    posts = 4 if length > 20 else 3
    for i in range(posts):
        x = -length / 2 + 0.2 + i * (length - 0.4) / (posts - 1)
        for y in (-depth / 2 + 0.2, depth / 2 - 0.2):
            parts.append(box("PantryWood", (0.4, 0.4, SHELF_TOPS[-1] + 0.4), (x, y, (SHELF_TOPS[-1] + 0.4) / 2)))
    for z in SHELF_TOPS:
        parts.append(box("PantryWood", (length, depth, 0.3), (0, 0, z - 0.15), bev=0.03, seg=1))
    for si, z in enumerate(SHELF_TOPS[:-1]):                 # the top board stays bare (the banana can perch there)
        x = -length / 2 + 0.7
        while x < length / 2 - 0.9:
            kind = rnd.random()
            if kind < 0.18:                                    # a gap: room to stand
                x += rnd.uniform(1.5, 2.6)
                continue
            y = rnd.uniform(-depth / 2 + 0.6, -0.5)
            if kind < 0.62:                                    # cans, sometimes stacked two high
                parts += can_parts(x, y, z, rnd.choice(FOOD))
                if rnd.random() < 0.3:
                    parts += can_parts(x, y, z + 1.2, rnd.choice(FOOD))
                x += 0.9
            elif kind < 0.82:                                  # jars
                parts += jar_parts(x, y, z, fill=rnd.choice(["Jam", "Vinegar", "MelonFlesh"]))
                x += 1.1
            else:                                              # a box
                w = rnd.uniform(1.4, 2.0)
                parts.append(box(rnd.choice(["BoxOrange", "BoxBlue"]),
                                 (w, 0.8, rnd.uniform(2.2, 3.1)), (x + w / 2, y - 0.3, z + 1.3), bev=0.02, seg=1))
                x += w + 0.2
    return finish(name, parts, smooth=25)


props.append(shelf_unit("PantryShelfSide", 26.0, seed=3))
props.append(shelf_unit("PantryShelfBack", 13.0, seed=5))
REPORT["PantryShelfTops"] = SHELF_TOPS

# ---------------- loose pantry things (the banana knocks them off the shelves)
props.append(finish("Can", can_parts(0, 0, 0, "CanRed")))                  # Unreal recolors the label per can
props.append(finish("Jar", jar_parts(0, 0, 0)))
sack = box("Paper", (2.4, 1.4, 3.2), (0, 0, 1.6), bev=0.35, seg=4)
for v in sack.data.vertices:                                                # a soft sack: wider low, pinched at the fold
    v.co.x *= 1.0 + 0.08 * (1.0 - v.co.z / 3.2)
    v.co.y *= 1.0 + 0.12 * (1.0 - v.co.z / 3.2)
props.append(finish("FlourBag", [sack, box("FlourPrint", (2.46, 1.46, 0.6), (0, 0, 1.4))], smooth=50))

# ---------------- the bare bulb on a cord. cord: 1 m, hanging down from its pivot. bulb: pivot at the top of its socket
props.append(finish("BulbCord", [cyl("MatteBlack", 0.04, 1.0, (0, 0, -1.0), verts=8)], anchor=(0.0, 0.0), keep_z=True))
parts = [cyl("Brass", 0.18, 0.45, (0, 0, -0.45), verts=16),
         lathe("LampGlass", [(0.0, -0.45), (0.14, -0.5), (0.2, -0.62), (0.36, -0.85), (0.38, -1.0), (0.3, -1.15), (0.0, -1.2)],
               steps=24, name="Glass")]
props.append(finish("Bulb", parts, anchor=(0.0, 0.0), smooth=60, keep_z=True))
REPORT["BulbLightDrop"] = 0.85

# ---------------- export
report = dict(REPORT)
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
    print(f"{o.name:18s} size {dims}  tris {tris:5d}  slots {report[o.name]['slots']}")

json.dump(report, open(os.path.join(OUT, "living_props_report.json"), "w"), indent=1)
if "--blend" in sys.argv:
    bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index("--blend") + 1])
print("DONE")
