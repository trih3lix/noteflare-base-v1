"""Render the base-station box from both ends, lid lifted, with stand-in blocks for the parts
(DIN socket, uncut 3x7 perfboard, ESP32-S3-Zero turned so its USB-C exits the long side) to check the fit. Doesn't save the .blend.

    blender -b piano_sunglasses.blend --python docs/render_base_box.py
"""

import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(bpy.data.filepath) or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repo's top folder
scene = bpy.context.scene
box, lid = bpy.data.objects["base_box"], bpy.data.objects["base_lid"]
O = box.location.copy()                     # box-local origin in the scene


def block(name, x0, x1, y0, y1, z0, z1, rgba):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.active_object
    o.name = name
    o.scale = (x1 - x0, y1 - y0, z1 - z0)
    o.location = O + Vector(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    o.color = rgba
    return o


# Stand-ins, box-local mm (see docs/build_base_box.py for where these numbers come from)
parts = [
    block("perfboard", 3.23, 73.33, 0.30, 30.50, 6.00, 7.60, (0.2, 0.5, 0.25, 1)),
    block("din_flange", 0.00, 1.80, 6.67, 26.67, 7.60, 28.88, (0.05, 0.05, 0.05, 1)),
    block("din_body", 1.80, 16.53, 7.67, 25.67, 7.60, 25.45, (0.1, 0.1, 0.1, 1)),
    block("header_a", 50.00, 52.54, 5.80, 28.20, 7.60, 18.50, (0.1, 0.1, 0.1, 1)),   # female 8.4 + male spacer 2.5
    block("header_b", 65.24, 67.78, 5.80, 28.20, 7.60, 18.50, (0.1, 0.1, 0.1, 1)),
    block("s3zero", 49.92, 67.86, 5.38, 29.13, 18.50, 19.50, (0.15, 0.25, 0.6, 1)),
    block("usb_c", 54.44, 63.34, 21.80, 29.50, 19.50, 22.70, (0.75, 0.75, 0.78, 1)),
    block("h11l1", 19.39, 29.81, 12.43, 20.90, 7.60, 13.00, (0.1, 0.1, 0.1, 1)),
]
for o in scene.objects:
    if o.type == "MESH":
        o.hide_render = o not in parts and o not in (box, lid)
lid.location.z += 34                         # lift the lid so the inside shows

scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light, sh.color_type = "STUDIO", "OBJECT"
sh.show_cavity, sh.show_shadows = True, True
box.color = lid.color = (0.82, 0.82, 0.8, 1)
scene.render.resolution_x, scene.render.resolution_y = 1400, 1000

cam_data = bpy.data.cameras.new("boxcam")
cam_data.lens = 55
cam = bpy.data.objects.new("boxcam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
target = O + Vector((27, 16, 18))
for name, offset in (("din_end", Vector((-115, -95, 85))), ("usb_end", Vector((95, 150, 95)))):
    cam.location = target + offset
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = os.path.join(ROOT, f"base_box_render_{name}.png")
    bpy.ops.render.render(write_still=True)
print("rendered")
