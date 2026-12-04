"""Renders the real fruit fly model (Drosophila melanogaster, the Sketchfab .glb credited in CREDITS.md) from above,
for the kill counter icon. The model is a white-eyed mutant; its eyes are tinted wild-type red, the color people know.
Needs Blender's Python module (pip install bpy). Then tools/make_kill_icon.py turns the render into T_FlyKill.png.
Run: python3 tools/render_icon_fly.py path/to/white_eyed_male_drosophila_melanogaster.glb fly_top.png"""
import bpy, mathutils, sys
MODEL = sys.argv[1]
OUT = sys.argv[2] if len(sys.argv) > 2 else "fly_top.png"
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=MODEL)
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
# the eyes: pale, colorless vertices at the front of the head (not the wings, which are the grey Object_8..13)
WINGS = {"Object_8", "Object_9", "Object_10", "Object_11", "Object_12", "Object_13"}
all_y = [ (o.matrix_world @ mathutils.Vector(c)).y for o in meshes for c in o.bound_box ]
head_end = min(all_y) + 0.16 * (max(all_y) - min(all_y))      # the head is the front ~16% of the body
tinted = 0
for o in meshes:
    if o.name in WINGS:
        continue
    ca = o.data.color_attributes.active_color
    if not ca or ca.domain != 'CORNER':
        continue
    verts = o.data.vertices
    mw = o.matrix_world
    for loop in o.data.loops:
        if (mw @ verts[loop.vertex_index].co).y > head_end:
            continue
        c = ca.data[loop.index].color
        hi, lo = max(c[0], c[1], c[2]), min(c[0], c[1], c[2])
        if hi > 0.30 and (hi - lo) < 0.18 * hi + 0.05:          # pale and grey-ish = eye
            shade = 0.6 + 0.4 * hi
            ca.data[loop.index].color = (0.80 * shade, 0.06 * shade, 0.04 * shade, 1.0)
            tinted += 1
print("EYE CORNERS TINTED", tinted)
mins = mathutils.Vector((1e9,) * 3); maxs = mathutils.Vector((-1e9,) * 3)
for o in meshes:
    for c in o.bound_box:
        w = o.matrix_world @ mathutils.Vector(c)
        mins = mathutils.Vector(map(min, mins, w)); maxs = mathutils.Vector(map(max, maxs, w))
center = (mins + maxs) / 2; size = max(maxs - mins)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.light = 'STUDIO'
scene.display.shading.color_type = 'VERTEX'
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = 1024
cam_data = bpy.data.cameras.new("cam"); cam_data.type = 'ORTHO'; cam_data.ortho_scale = size * 1.02
cam = bpy.data.objects.new("cam", cam_data); scene.collection.objects.link(cam); scene.camera = cam
cam.location = center + mathutils.Vector((0, 0, 1)) * size * 3
cam.rotation_euler = mathutils.Vector((0, 0, -1)).to_track_quat('-Z', 'Y').to_euler()
scene.render.filepath = bpy.path.abspath("//") + OUT if OUT.startswith("//") else OUT
bpy.ops.render.render(write_still=True)
print("DONE")
