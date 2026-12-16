"""Base station enclosure: box + lid around a WHOLE, uncut 3 x 7 cm perfboard (measured 70.1 x 30.2 mm,
23 x 10 holes) carrying the SDS-50J DIN socket, the H11L1 MIDI input and the ESP32-S3-Zero.
No screws, no feet: only the parts that were ordered.
  - the lid snaps on (a ridge on its lip clicks into a groove in the long walls)
  - four pegs under the lid press the board down onto four corner posts
  - a tab under the lid drops in behind the DIN flange, so a plug pushed in can't shove the
    socket into the box; pulling a cable out pulls the flange against the wall
  - the S3-Zero is turned 90 degrees so its USB-C comes out of a long wall (the uncut board
    puts its last hole column 6.8 mm from the short edge, too far for the plug to reach)

Run from the repo's top folder:  blender -b --factory-startup --python docs/build_base_box.py
Builds the `base_station` collection and exports base_box.stl / base_lid.stl. Opened with a .blend, it
rebuilds the collection there and saves the file.

Box coordinates (mm), before placement: inside floor at z = 0, inside walls at x 0..L, y 0..W.
DIN wall at x = 0 (short end), USB wall at y = W (long side).
Board coordinates (docs/draw_base_layout.py) map to box coordinates by + (BX, BY).
SDS-50J numbers are from Same Sky's SDS-J series datasheet (mechanical drawing SDS-50J).
Measured 2026-11-18: board 70.1 x 30.2, 23 columns, column 1 7.4 mm from the DIN-end edge (photo), rows assumed
centred (3.67 mm); DIN flange 21.28 tall x 20.0 wide; S3-Zero 23.75 x 17.94.
"""

import math
import os


import bpy
from mathutils import Matrix, Vector

exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "blender_helpers.py"), encoding="utf-8").read())   # boxr, cyl, boolean, check

ROOT = os.path.dirname(bpy.data.filepath) or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # the repo's top folder

# ---- Parameters -------------------------------------------------------------------
WALL, FLOOR, LID_T = 2.0, 2.0, 2.0
PB_L, PB_W = 70.1, 30.2                # the 3x7 perfboard, uncut (measured)
BX, BY = 3.23, 0.3                     # board corner in the box: DIN front plate (1.8) + 1.43 overhang; pins in columns 2/3
L, W = BX + PB_L + 0.9, BY + PB_W + 0.3    # inside length / width: 74.23 x 30.8 (+0.5 end clearance after the first test print was tight)
STANDOFF_H, PCB_T = 6.0, 1.6           # board underside height: was 4; +2 for untrimmed leads / solder blobs
H = 30.0                               # inside height (was 28; +2 to follow the board up)
BOARD_TOP = STANDOFF_H + PCB_T

# SDS-50J: socket centre 10.0 above the PCB, flange 20.0 wide x 21.1 tall x 1.8 thick against the wall
DIN_Y = BY + 16.37                     # socket centred on board row E
DIN_Z = BOARD_TOP + 11.0              # 2nd test print (12 above the board): opening sat ~1 mm low in the hole
DIN_HOLE_D = 17.5                      # 16 was snug, 17 fit; 17.5 leaves slack for hand-soldered sockets

# ESP32-S3-Zero on 2.54 mm headers in board columns 17 + 23, rows A..I, USB-C toward the y = W wall
ZERO_X = (BX + 46.69, BX + 64.63)      # 17.94 wide
ZERO_Y = (BY + 5.08, BY + 28.83)       # 23.75 long, USB-C end ~1.4 mm in from the board edge
USB_X = (ZERO_X[0] + ZERO_X[1]) / 2
ZERO_LIFT = 8.4                        # female header sockets (measured 8.4 tall) the S3-Zero plugs into
USB_Z = BOARD_TOP + ZERO_LIFT + 2.5 + 1.0 + 1.6    # + male header spacer 2.5, Zero PCB 1.0, USB-C centre 1.6 above it
USB_OPEN = (14.0, 8.5)                 # through-opening big enough for the plug's overmould to reach the socket
# Status LED window (2026-11-19): a music note in the lid, its head over the Zero's RGB LED. The LED
# position comes from a photo of the lit LED through the old 14 x 6 slot (it sat ~5 mm further from
# the USB wall and ~3 mm toward the DIN end than the slot's centre): +-2 mm, so the head is big.
LED_XY = (USB_X - 3.5, ZERO_Y[1] - 10.0)
NOTE_T = 0.8                           # the lid is this thin inside the note: paint the note-shaped pocket
                                       # (seen from inside the lid) in clear filament in Bambu Studio
PEG_ROOT_R, PEG_ROOT_H = 3.5, 5.0      # cone where each peg meets the lid (they snapped at a 3 mm root)
LABEL_FONT = "C:/Windows/Fonts/ariblk.ttf"   # Arial Black: thick strokes for a 0.6 mm nozzle
LABEL_DEPTH = 1.0                      # deboss depth (was 0.6)
DIN_KEY = (2.4, 1.2)                   # key notch at 12 o'clock on the DIN hole (w, h): the MIDI plug's key goes up
VERSION = "1.0"                        # hardware version, debossed under the box and inside the lid
NAME_DEPTH = 0.8                       # "NoteFlare" under the box: 0.8 of the 2 mm floor

POSTS = [(BX + 16.0, BY + 3.1), (BX + PB_L - 2.8, BY + 3.1),         # DIN-end pair behind the socket body (measured 11-14 mm deep)
         (BX + 16.0, BY + PB_W - 3.1), (BX + PB_L - 2.8, BY + PB_W - 3.1)]
PEG_R = 2.0                            # lid pegs press the board on the posts (0.1 mm gap); was 1.5 and snapped
SNAP_X = [(12.0, 30.0), (42.0, 62.0)]  # ridge / groove spans on both long walls
LIP_DEPTH, SNAP_Z, SNAP_R = 3.0, H - 1.8, 0.6
PLACE = Vector((-L / 2, -140.0, 0.0))  # park it in front of the glasses in the scene
# -----------------------------------------------------------------------------------

coll = bpy.data.collections.get("base_station")
if coll:
    for o in list(coll.objects):
        bpy.data.objects.remove(o)
else:
    coll = bpy.data.collections.new("base_station")
    bpy.context.scene.collection.children.link(coll)


def prism(name, pts, z0, z1):
    """Polygon [(x, y), ...] extruded from z0 to z1."""
    import bmesh
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    a = [bm.verts.new((x, y, z0)) for x, y in pts]
    b = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(a[::-1])
    bm.faces.new(b)
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        bm.faces.new((a[i], a[j], b[j], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def note_shape(z0, z1):
    """An eighth note, head over the LED. Drawn as you look at the lid with the DIN end at the top and
    the USB wall on the right: u = toward the USB wall (+y), v = toward the DIN end (-x)."""
    lx, ly = LED_XY
    P = lambda u, v: (lx - v, ly + u)
    parts = []
    # head: tilted ellipse 9 x 6.8
    a, b, tilt = 4.5, 3.4, math.radians(25)
    head = [P(a * math.cos(t) * math.cos(tilt) - b * math.sin(t) * math.sin(tilt),
              a * math.cos(t) * math.sin(tilt) + b * math.sin(t) * math.cos(tilt))
            for t in [2 * math.pi * i / 48 for i in range(48)]]
    parts.append(prism("note_head", head, z0, z1))
    # stem up the right side of the head
    parts.append(prism("note_stem", [P(2.7, 1.0), P(4.4, 1.0), P(4.4, 17.0), P(2.7, 17.0)], z0, z1))
    # flag: a curved banner from the top of the stem, sweeping right and down
    outer = [(4.4, 17.0), (6.2, 15.6), (7.8, 13.6), (8.6, 11.3), (8.4, 9.0), (7.6, 7.2)]
    inner = [(7.0, 8.0), (7.0, 9.8), (6.5, 11.6), (5.4, 13.1), (4.4, 14.0)]
    parts.append(prism("note_flag", [P(u, v) for u, v in outer + inner], z0, z1))
    note = parts[0]
    for o in parts[1:]:
        boolean(note, o, op="UNION")
    return note


def text_mesh(s, size, depth, rot, at):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.size, cu.extrude = s, size, depth / 2
    if os.path.exists(LABEL_FONT):
        cu.font = bpy.data.fonts.load(LABEL_FONT, check_existing=True)
    print("font", cu.font.name)
    cu.align_x, cu.align_y = "CENTER", "CENTER"
    ob = bpy.data.objects.new("t", cu)
    bpy.context.scene.collection.objects.link(ob)
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(ob)
    bpy.data.curves.remove(cu)
    me.transform(Matrix.Translation(at) @ rot)
    mo = bpy.data.objects.new("label", me)
    bpy.context.scene.collection.objects.link(mo)
    return mo


# ---- Box ----
box = boxr("base_box", -WALL, L + WALL, -WALL, W + WALL, -FLOOR, H, coll)
boolean(box, boxr("cavity", 0, L, 0, W, 0, H + 1))
for x, y in POSTS:                                        # board posts
    boolean(box, cyl("post", 2.0, STANDOFF_H + 0.5, x, y, (STANDOFF_H - 0.5) / 2, "Z"), op="UNION")
for x0, x1 in SNAP_X:                                     # snap grooves in both long walls
    for y in (0.0, W):
        boolean(box, cyl("groove", SNAP_R + 0.1, x1 - x0 + 1.0, (x0 + x1) / 2, y, SNAP_Z, "X", seg=24))
# DIN wall: socket hole
boolean(box, cyl("din", DIN_HOLE_D / 2, WALL + 1, -WALL / 2, DIN_Y, DIN_Z, "X"))
# USB wall (long side): opening for the plug
ow, oh = USB_OPEN
boolean(box, boxr("usb", USB_X - ow / 2, USB_X + ow / 2, W - 0.5, W + WALL + 0.5, USB_Z - oh / 2, USB_Z + oh / 2))
# Debossed labels, LABEL_DEPTH deep, bold: "MIDI IN" under the DIN socket, "USB" just under the USB opening
rot_din = Matrix(((0, 0, -1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))   # text faces -x
rot_usb = Matrix(((-1, 0, 0, 0), (0, 0, 1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))    # text faces +y
lab_din = text_mesh("MIDI IN", 8.5, 2 * LABEL_DEPTH, rot_din, Vector((-WALL, DIN_Y, 4.0)))
lab_usb = text_mesh("USB", 9.0, 2 * LABEL_DEPTH, rot_usb, Vector((USB_X, W + WALL, USB_Z - USB_OPEN[1] / 2 - 4.5)))
# second line under "USB": what the port is for (power, and USB MIDI to a computer/DAW)
USB2_W = 34.0
lab_usb2 = text_mesh("POWER + MIDI", 4.6, 2 * LABEL_DEPTH, rot_usb, Vector((min(USB_X, L - USB2_W / 2 - 1.0), W + WALL, 2.6)))
for lab in (lab_din, lab_usb):
    d = lab.dimensions
    print("label", lab.name, "%.1f x %.1f x %.1f" % tuple(d))
boolean(box, lab_din)
boolean(box, lab_usb)
d = lab_usb2.dimensions
print("label usb2 %.1f x %.1f" % (d.x, d.z))
assert d.x <= USB2_W + 0.5, "POWER + MIDI label too wide"
boolean(box, lab_usb2)
# key notch at the top of the DIN hole, so the plug's key (its arrow / the bump on the shell) goes up.
# The SDS-50J's own key slot faces away from the board, i.e. up: check yours through the hole.
kw, kh = DIN_KEY
boolean(box, boxr("din_key", -WALL - 0.5, 0.5, DIN_Y - kw / 2, DIN_Y + kw / 2, DIN_Z, DIN_Z + DIN_HOLE_D / 2 + kh))

# Underneath: "NoteFlare" in big chunky letters + the version, debossed into the bottom face. Text reads
# correctly when you turn the box over (rotated 180 deg about y). Prints on the bed: the letters are
# open in the first layers and the layers above bridge them.
FLIP = Matrix.Rotation(math.pi, 4, "Y")


def fit(lab, max_w, max_h):
    """Scale a label (about its own centre) to fit max_w x max_h."""
    d = lab.dimensions
    k = min(max_w / d.x, max_h / d.y)
    c = sum((Vector(b) for b in lab.bound_box), Vector()) / 8
    lab.data.transform(Matrix.Translation(c) @ Matrix.Diagonal((k, k, 1, 1)) @ Matrix.Translation(-c))
    lab.data.update()
    return lab


name_lab = fit(text_mesh("NoteFlare", 12.0, 2 * NAME_DEPTH, FLIP, Vector((L / 2, W / 2 + 3.5, -FLOOR))), L - 10, 14)
ver_lab = fit(text_mesh("v" + VERSION, 5.0, 2 * NAME_DEPTH, FLIP, Vector((L / 2, W / 2 - 9.0, -FLOOR))), 30, 5)
print("bottom label %.1f x %.1f" % tuple(name_lab.dimensions)[:2])
boolean(box, name_lab)
boolean(box, ver_lab)

# ---- Lid: plate, snap lip, board pegs, DIN tab, thin LED window ----
lid = boxr("base_lid", -WALL, L + WALL, -WALL, W + WALL, H, H + LID_T, coll)
lip = boxr("lip", 0.2, L - 0.2, 0.2, W - 0.2, H - LIP_DEPTH, H + 0.01)
boolean(lip, boxr("lip_in", 1.4, L - 1.4, 1.4, W - 1.4, H - LIP_DEPTH - 1, H + 1))
for x0, x1 in SNAP_X:                                     # ridges on the lip's outside faces
    for y in (0.2, W - 0.2):
        boolean(lip, cyl("ridge", SNAP_R, x1 - x0, (x0 + x1) / 2, y, SNAP_Z, "X", seg=24), op="UNION")
# no lip along the DIN end where the socket's flange stands against the wall (it reaches ~22 above the board)
boolean(lip, boxr("lip_din_gap", -0.5, 1.6, DIN_Y - 10.6, DIN_Y + 10.6, H - LIP_DEPTH - 1, H + 0.5))
boolean(lid, lip, op="UNION")
for x, y in POSTS:                                        # pegs down to 0.1 above the board
    boolean(lid, cyl("peg", PEG_R, H - BOARD_TOP - 0.1 + 0.01, x, y, (H + BOARD_TOP + 0.1) / 2, "Z"), op="UNION")
    # root: a cone into the lid (the pegs snapped at their 3 mm root, the first layers of the print)
    import bmesh
    me = bpy.data.meshes.new("peg_root"); bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=48, radius1=PEG_R, radius2=PEG_ROOT_R, depth=PEG_ROOT_H)
    bmesh.ops.translate(bm, verts=bm.verts, vec=(x, y, H - PEG_ROOT_H / 2 + 0.01))
    bm.to_mesh(me); bm.free()
    root = bpy.data.objects.new("peg_root", me); bpy.context.scene.collection.objects.link(root)
    boolean(lid, root, op="UNION")
    # ribs tying the peg to the lip on the nearest long wall (and end wall, for the far pair): 1.6 thick, 8 deep
    yw = 0.2 if y < W / 2 else W - 0.2
    boolean(lid, boxr("rib", x - 0.8, x + 0.8, min(y, yw), max(y, yw), H - 8.0, H + 0.01), op="UNION")
    if x > L / 2:
        boolean(lid, boxr("rib", x, L - 0.2, y - 0.8, y + 0.8, H - 8.0, H + 0.01), op="UNION")
# tab behind the DIN flange's top edge (flange 1.8 thick from the wall; socket body top at 23.6)
boolean(lid, boxr("din_tab", 1.9, 3.4, DIN_Y - 9.5, DIN_Y + 9.5, BOARD_TOP + 18.4, H + 0.01), op="UNION")
# fingernail notch on the DIN end to pry the lid off
boolean(lid, boxr("notch", -WALL - 1, -WALL + 1.0, DIN_Y - 5, DIN_Y + 5, H - 0.5, H + 0.8))

# Music-note window: thinned from inside, flat on top. One object: paint the note-shaped pocket in clear.
boolean(lid, note_shape(H - 1.0, H + LID_T - NOTE_T))

# version mark on the lid's inside face (reads with the lid turned over), clear of pegs, ribs and the note
boolean(lid, fit(text_mesh("NoteFlare v" + VERSION, 4.0, 0.8, FLIP, Vector((22.0, W / 2, H))), 30, 4))

for o in (box, lid):
    o.location = PLACE
    o.hide_render = True          # keep the glasses renders clean
    r = check(o)
    print(r)
    if r["nonmanifold"]:
        import bmesh
        bm = bmesh.new(); bm.from_mesh(o.data)
        print("NM", [tuple(round(c, 2) for c in (e.verts[0].co + e.verts[1].co) / 2) for e in bm.edges if not e.is_manifold][:6])
    assert r["nonmanifold"] == 0, o.name

# ---- Export + save ----
for o, name in ((box, "base_box.stl"), (lid, "base_lid.stl")):
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.wm.stl_export(filepath=os.path.join(ROOT, name), export_selected_objects=True,
                          ascii_format=False, global_scale=1.0)
if bpy.data.filepath:
    bpy.ops.wm.save_mainfile()
print("outside %.1f x %.1f x %.1f mm; DIN centre y %.2f z %.1f; USB centre x %.2f z %.1f"
      % (L + 2 * WALL, W + 2 * WALL, FLOOR + H + LID_T, DIN_Y, DIN_Z, USB_X, USB_Z))
