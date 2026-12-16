
import bpy, bmesh, math
from mathutils import Vector, Matrix
P = 1000.0/144.0
W = 15*P
def _link(o, coll=None):
    (coll or bpy.context.scene.collection).objects.link(o)
    return o
def boxr(name, x0,x1,y0,y1,z0,z1, coll=None):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x = x0 if v.co.x<0 else x1
        v.co.y = y0 if v.co.y<0 else y1
        v.co.z = z0 if v.co.z<0 else z1
    bm.to_mesh(me); bm.free()
    return _link(bpy.data.objects.new(name, me), coll)
def cyl(name, r, h, cx,cy,cz, axis='Z', seg=64, coll=None):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r, radius2=r, depth=h)
    if axis=='X': bmesh.ops.rotate(bm, verts=bm.verts, cent=(0,0,0), matrix=Matrix.Rotation(math.pi/2,3,'Y'))
    if axis=='Y': bmesh.ops.rotate(bm, verts=bm.verts, cent=(0,0,0), matrix=Matrix.Rotation(math.pi/2,3,'X'))
    bmesh.ops.translate(bm, verts=bm.verts, vec=(cx,cy,cz))
    bm.to_mesh(me); bm.free()
    return _link(bpy.data.objects.new(name, me), coll)
def bake(obj):
    dg = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev)
    old = obj.data
    obj.modifiers.clear()
    obj.data = me
    if old.users == 0: bpy.data.meshes.remove(old)
def boolean(target, operand, op='DIFFERENCE', delete=True):
    m = target.modifiers.new('B', 'BOOLEAN')
    m.solver = 'EXACT'; m.operation = op
    if isinstance(operand, bpy.types.Collection):
        m.operand_type = 'COLLECTION'; m.collection = operand
    else:
        m.object = operand
    if isinstance(operand, bpy.types.Collection):
        for o in operand.objects: o.hide_viewport = False
    bake(target)
    if delete:
        if isinstance(operand, bpy.types.Collection):
            for o in list(operand.objects):
                me=o.data; bpy.data.objects.remove(o); 
                if me.users==0: bpy.data.meshes.remove(me)
            bpy.data.collections.remove(operand)
        else:
            me=operand.data; bpy.data.objects.remove(operand)
            if me.users==0: bpy.data.meshes.remove(me)
def newcoll(name):
    c = bpy.data.collections.new(name)
    return c   # not linked to scene -> invisible, fine for operands
def check(obj):
    bm = bmesh.new(); bm.from_mesh(obj.data)
    nm = sum(1 for e in bm.edges if not e.is_manifold)
    bm.verts.ensure_lookup_table()
    xs=[v.co.x for v in bm.verts]; ys=[v.co.y for v in bm.verts]; zs=[v.co.z for v in bm.verts]
    vol = bm.calc_volume(signed=True)
    shells = None
    r = dict(name=obj.name, nonmanifold=nm, verts=len(bm.verts), faces=len(bm.faces),
             x=[round(min(xs),3),round(max(xs),3)], y=[round(min(ys),3),round(max(ys),3)], z=[round(min(zs),3),round(max(zs),3)],
             dims=[round(max(xs)-min(xs),3),round(max(ys)-min(ys),3),round(max(zs)-min(zs),3)], volume=round(vol,1))
    bm.free(); return r
