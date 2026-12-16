"""Renders of the base station lid (docs/base_lid_*.png): from above in X-ray (the music-note window
over the S3-Zero's status LED) and from below (note pocket, pegs with root cones and ribs).
Does not save the .blend.

    blender -b piano_sunglasses.blend --python docs/render_base_lid.py
"""

import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(bpy.data.filepath) or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repo's top folder
scene = bpy.context.scene
lid = bpy.data.objects["base_lid"]
for o in scene.objects:
    if o.type == "MESH":
        o.hide_render = o is not lid
lid.hide_render = False
lid.color = (0.2, 0.75, 0.75, 1)

scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light = "STUDIO"
scene.display.shading.color_type = "OBJECT"
scene.display.shading.show_cavity = True
scene.world.color = (0.1, 0.1, 0.12)
scene.view_settings.view_transform = "Standard"
scene.render.resolution_x, scene.render.resolution_y = 1000, 1100
scene.render.resolution_percentage = 100

cam_data = bpy.data.cameras.new("lidcam")
cam = bpy.data.objects.new("lidcam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
c = lid.matrix_world @ (sum((Vector(b) for b in lid.bound_box), Vector()) / 8)


def shot(name, direction, up, xray):
    scene.display.shading.show_xray = xray
    scene.display.shading.xray_alpha = 0.35
    d = Vector(direction).normalized()
    cam.location = c + d * 160
    cam.rotation_euler = (-d).to_track_quat("-Z", up).to_euler()
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = 92
    scene.render.filepath = os.path.join(ROOT, "docs", f"base_lid_{name}.png")
    bpy.ops.render.render(write_still=True)
    print("rendered", name)


# from above, DIN end at the top of the picture and the USB wall on the right (as in the photos)
shot("top", (0, 0, 1), "Y", True)
shot("under", (0.25, -0.35, -1), "Y", False)
