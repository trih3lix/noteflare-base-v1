"""Two printable soldering jigs for the base station board (whole 3 x 7 cm perfboard, measured 70.1 x 30.2, 23 x 10 holes).

  solder_jig_headers.stl  Holds the S3-Zero's two 9-pin headers upright, 15.24 mm apart, short
                          ends down. Drop the S3-Zero onto the long ends and solder it from the
                          top: the headers come out square and parallel.
  solder_jig_cradle.stl   Flip cradle. With every part pushed into the board, lay the cradle over
                          the parts, hold both and flip. The board's edges rest on a rim 22 mm up
                          (clear of the 21.1 mm DIN flange), pads stop just short of the DIN body,
                          the DIP socket, both resistors and the S3-Zero's pin tips, so nothing
                          drops out while you solder the underside. Upright D1 and C1 get clear
                          space: splay their legs a little underneath.

Run from the repo's top folder: blender -b --factory-startup --python docs/build_solder_jigs.py
Board coordinates are the ones in docs/draw_base_layout.py (x from the DIN end, y up from row J,
z up from the board's top/part side). Part heights are nominal; each pad stops PAD_GAP short,
so a part sits up to that much proud of the board at worst.
"""

import os

import bpy
from mathutils import Matrix, Vector

exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "blender_helpers.py"), encoding="utf-8").read())   # boxr, cyl, boolean, check

ROOT = os.path.dirname(bpy.data.filepath) or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repo's top folder
P = 2.54
PB_L, PB_W = 70.1, 30.2
RIM_Z = 22.0                 # board top sits this far above the cradle's base (DIN flange is 21.1)
BASE_T, WALL, CLR = 2.4, 2.0, 0.3
LIP = 1.0                    # walls rise this far past the board top so it can't slide
PAD_GAP = 0.3


def cx(k):
    return 7.4 + (k - 1) * P


def ry(j):
    return 3.67 + (j - 1) * P


coll = bpy.data.collections.get("solder_jigs")
if coll:
    for o in list(coll.objects):
        bpy.data.objects.remove(o)
else:
    coll = bpy.data.collections.new("solder_jigs")
    bpy.context.scene.collection.children.link(coll)


FONT = "C:/Windows/Fonts/ariblk.ttf"   # Arial Black: Blender's default font was too thin to read once printed


def text_mesh(s, size, depth, at, rot=None):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.size, cu.extrude = s, size, depth / 2
    if os.path.exists(FONT):
        cu.font = bpy.data.fonts.load(FONT, check_existing=True)
    cu.align_x, cu.align_y = "CENTER", "CENTER"
    ob = bpy.data.objects.new("t", cu)
    bpy.context.scene.collection.objects.link(ob)
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(ob)
    bpy.data.curves.remove(cu)
    me.transform(Matrix.Translation(at) @ (rot or Matrix.Identity(4)))
    mo = bpy.data.objects.new("label", me)
    bpy.context.scene.collection.objects.link(mo)
    return mo


def pad(x0, x1, y0, y1, part_h):
    """Column from just above a part's top (part_h + PAD_GAP) up into the base."""
    return boxr("pad", x0, x1, y0, y1, part_h + PAD_GAP, RIM_Z + 0.5)


# ---------------- Flip cradle (modelled in board coordinates, parts side = +z) ----------------
X0, X1 = -3.6 - WALL, PB_L + CLR + WALL          # DIN end leaves room for the front plate (hangs to -3.23)
Y0, Y1 = -CLR - WALL, PB_W + CLR + WALL
cr = boxr("solder_jig_cradle", X0, X1, Y0, Y1, -LIP, RIM_Z + BASE_T, coll)
boolean(cr, boxr("pocket", -3.6, PB_L + CLR, -CLR, PB_W + CLR, -LIP - 1, RIM_Z))
# rim the board's part side rests on: 2 mm strips inside the board edge, all round...
rim = [boxr("rim_s", 0.0, PB_L, 0.0, 2.0, 0.0, RIM_Z + 0.5),
       boxr("rim_n", 0.0, PB_L, PB_W - 2.0, PB_W, 0.0, RIM_Z + 0.5),
       boxr("rim_w", 0.0, 2.0, 0.0, PB_W, 0.0, RIM_Z + 0.5),
       boxr("rim_e", PB_L - 2.0, PB_L, 0.0, PB_W, 0.0, RIM_Z + 0.5)]
for r in rim:
    boolean(cr, r, op="UNION")
# ...minus the DIN end strip where the flange + body sit, S3-Zero USB-C end
boolean(cr, boxr("din_flange", -3.7, 2.1, 5.7, 27.0, -0.1, RIM_Z - 0.2))
boolean(cr, boxr("zero_end", 46.0, 65.3, 27.0, PB_W + 0.1, -0.1, 10.5))
# pads
boolean(cr, pad(0.5, 10.0, 9.4, 23.4, 17.85), op="UNION")                    # DIN body top (18 above board)
boolean(cr, pad(16.5, 26.1, 12.5, 20.0, 3.0), op="UNION")                   # DIP socket (Mill-Max 110 series, ~3 mm)
for xk in (4, 10):                                                          # R1, R2 lying flat, 2.3 mm bodies
    boolean(cr, pad(cx(xk) - 0.9, cx(xk) + 0.9, ry(5) - 2.4, ry(5) + 2.4, 2.0), op="UNION")
boolean(cr, pad(47.1, 64.2, 5.5, 27.3, 8.5), op="UNION")                    # S3-Zero header tips, 8.5 above board
# finger notches in the long walls to lift the board out
for ya, yb in ((Y0 - 1, -CLR + 0.1), (PB_W + CLR - 0.1, Y1 + 1)):
    boolean(cr, boxr("notch", 28.0, 42.0, ya, yb, -LIP - 1, 6.0))
boolean(cr, text_mesh("BASE JIG v1.0", 5.0, 1.4, Vector(((X0 + X1) / 2, (Y0 + Y1) / 2, RIM_Z + BASE_T))))
# print orientation: base down. Rotate 180 deg about x, rest on z = 0.
cr.data.transform(Matrix.Rotation(3.14159265, 4, "X"))
cr.data.transform(Matrix.Translation((0, 0, RIM_Z + BASE_T)))

# ---------------- Header jig ----------------
HX = (cx(17), cx(23))                                    # 15.24 mm apart, as on the board
J0, J1 = -6.0, HX[1] - HX[0] + 6.0
hj = boxr("solder_jig_headers", J0, J1, -4.5, 8 * P + 4.5, 0.0, 6.0, coll)
for k in range(9):
    for x in (0.0, HX[1] - HX[0]):
        boolean(hj, cyl("pinhole", 0.65, 8.0, x, k * P, 3.0, "Z", seg=12))
boolean(hj, boxr("slot", 3.0, HX[1] - HX[0] - 3.0, -4.6, 8 * P + 4.6, 4.0, 6.1))  # relief between the rows
# label on the outer long side, big and bold (it was hard to read down in the slot): reads from -x
SIDE = Matrix(((0, 0, -1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
boolean(hj, text_mesh("ZERO v1.0", 4.0, 1.4, Vector((J0, 4 * P, 3.0)), SIDE))

for o, dx in ((cr, -200.0), (hj, -120.0)):
    o.location = Vector((dx, -220.0, 0.0))
    o.hide_render = True
    r = check(o)
    print(r)
    if r["nonmanifold"]:
        import bmesh; bm = bmesh.new(); bm.from_mesh(o.data)
        print("NM", [tuple(round(c, 2) for c in (e.verts[0].co + e.verts[1].co) / 2) for e in bm.edges if not e.is_manifold][:5])
    assert r["nonmanifold"] == 0, o.name

for o, name in ((cr, "solder_jig_cradle.stl"), (hj, "solder_jig_headers.stl")):
    loc = o.location.copy()
    o.location = (0, 0, 0)
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.wm.stl_export(filepath=os.path.join(ROOT, name), export_selected_objects=True,
                          ascii_format=False, global_scale=1.0)
    o.location = loc
if bpy.data.filepath:
    bpy.ops.wm.save_mainfile()
print("done")
