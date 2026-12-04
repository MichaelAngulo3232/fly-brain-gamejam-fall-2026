# render_icon_banana.py: the life icon for the HUD's banana bunch, rendered from Will's banana model
# (his FBX and its hand-painted texture), side view, transparent background. Run with Blender's Python (bpy):
#   python3 tools/render_icon_banana.py -- <banana.fbx> "<Cube Base Color.png>" <out.png>
# Will's files: Content/FlyGame/Banana/Skeleton/bananannaagainagainagainFINAL3.fbx and the texture
# "Content/FlyGame/Banana/New folder3/bananannanananananananananapart5.fbm/Cube Base Color.png".
# Then tools/make_banana_icon.py turns the render into SourceArt/UI/Textures/T_BananaLife.png.

import sys
import bpy
from mathutils import Vector

fbx, texture, out = sys.argv[-3], sys.argv[-2], sys.argv[-1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=fbx)
mesh = [o for o in bpy.context.scene.objects if o.type == 'MESH'][0]

# his texture on his material
material = mesh.material_slots[0].material
material.use_nodes = True
nodes = material.node_tree
shader = [n for n in nodes.nodes if n.type == 'BSDF_PRINCIPLED'][0]
image = nodes.nodes.new('ShaderNodeTexImage')
image.image = bpy.data.images.load(texture)
nodes.links.new(image.outputs['Color'], shader.inputs['Base Color'])

scene = bpy.context.scene
scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.light = 'STUDIO'
scene.display.shading.color_type = 'TEXTURE'
scene.view_settings.view_transform = 'Standard'   # the texture's own colors, not a filmic look
scene.view_settings.exposure = 0.7                  # the studio light alone leaves it dull, HUD-bright instead
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = 512

# side view: the banana's curve, stem at the top
points = [mesh.matrix_world @ Vector(c) for c in mesh.bound_box]
center = sum(points, Vector()) / 8
camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
scene.collection.objects.link(camera)
scene.camera = camera
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 3.3
look = Vector((1.0, 0.0, 0.0))
camera.location = center - look * 10
camera.rotation_euler = look.to_track_quat('-Z', 'Y').to_euler()
scene.render.filepath = out
bpy.ops.render.render(write_still=True)
