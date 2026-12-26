"""Builds the phonograph of the sound seekers' nest (2026-12-25), a wind-up table machine with a brass horn:
    SM_Item_Phonograph         oak box, tone arm, horn. 35 x 33 cm, 48 cm tall. Origin at the middle of the underside
    SM_Item_Phonograph_Crank   crank on the +X side, origin on its axle, turns around X
    SM_Item_Phonograph_Record  record on the turntable, origin on the spindle, turns around Z
Front (the way the horn points) is -Y. The parts sit where PhonographItem.cpp puts them: crank (17.5, 2, 9), record (0, -1.5, 18.6).
    D:/Blender/blender.exe -b --python SourceArt/Items/Phonograph/build_phonograph.py
Set PH_PREVIEW_DIR to also render review stills.
"""
import math
import os
import random
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "..", "MapGen", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(4)
CRANK, RECORD = (17.5, 2.0, 9.0), (0.0, -1.5, 18.6)


def aim(d):
    """rot for a lathe whose Z should point along d"""
    d = Vector(d).normalized()
    return (-math.degrees(math.acos(d.z)), math.degrees(math.atan2(d.y, d.x)), 0)


def body():
    b = Builder("SM_Item_Phonograph", ["M_Wood", "M_Brass", "M_Iron", "M_Felt"])
    for x in (-14, 14):
        for y in (-13, 13):
            b.cyl((x, y, 0.8), 1.7, 1.6, "Z", "M_Iron", seg=12, jitter=0)
    # box: plinth, body, lid, each stepped in, with corner posts
    b.chamfer_box((0, 0, 2.9), (35, 33, 2.8), "M_Wood", bev=0.8)
    b.chamfer_box((0, 0, 9.0), (31.5, 29.5, 10), "M_Wood", bev=0.3)
    for x in (-1, 1):
        for y in (-1, 1):
            b.cyl((x * 15.4, y * 14.4, 9), 1.15, 9.8, "Z", "M_Wood", seg=12, jitter=0)
    b.chamfer_box((0, 0, 14.9), (34, 32, 1.8), "M_Wood", bev=0.7)
    b.chamfer_box((0, 0, 16.2), (31.5, 29.5, 1.2), "M_Wood", bev=0.5)
    # raised panel and maker's plate on the front, screws, winding escutcheon on the side
    b.chamfer_box((0, -14.95, 9), (22, 1.0, 6.4), "M_Wood", bev=0.45)
    b.chamfer_box((0, -15.6, 9), (8, 0.35, 2.6), "M_Brass", bev=0.15)
    for x in (-3.3, 3.3):
        b.cyl((x, -15.85, 9), 0.28, 0.2, "Y", "M_Iron", seg=8, jitter=0)
    b.lathe([(0, 0), (2.3, 0), (2.1, 0.5), (1.1, 0.8), (0, 0.8)], "M_Brass", c=(15.7, 2, 9), axis="X", seg=20)
    # platter under the record
    b.lathe([(0, 0), (12.6, 0), (12.8, 0.5), (12.4, 1.0), (0, 1.0)], "M_Felt", c=(0, -1.5, 17.0), seg=40)
    b.cyl((0, -1.5, 17.1), 2.4, 0.9, "Z", "M_Iron", seg=16, jitter=0)
    # brake lever and speed screw
    b.box((12.6, -12.2, 17.2), (4.5, 0.7, 0.5), "M_Brass", rot=(0, 35, 0))
    b.cyl((-13, -12, 17.3), 0.9, 1.2, "Z", "M_Brass", seg=12, jitter=0)
    # bracket behind, elbow, then the horn over the box towards the front left
    b.chamfer_box((0, 15.4, 13), (5.5, 1.8, 8), "M_Iron", bev=0.4)
    el = [(0, 16, 14), (0, 17.4, 18), (0, 17.8, 22), (-0.9, 16.5, 25.5), (-2.8, 13.9, 27.4)]
    b.tube(el, [1.5, 1.55, 1.7, 1.9, 2.1], "M_Brass", seg=16)
    for p, r in ((el[1], 2.1), (el[3], 2.5)):
        b.lathe([(0, -0.6), (r, -0.6), (r + .15, 0), (r, 0.6), (0, 0.6)], "M_Brass", c=p, seg=18, rot=aim((0, 0.1, 1) if p is el[1] else (-0.55, -0.75, 0.5)))
    # tone arm: from the elbow down to the sound box resting on the record
    b.tube([(0, 17, 20.5), (4.5, 13.5, 22.4), (7.0, 7.0, 22.6), (6.2, 1.6, 21.6)], [1.25, 1.1, 0.95, 0.8], "M_Brass", seg=12)
    b.cyl((6.0, 0.6, 21.2), 2.3, 1.3, "Y", "M_Brass", seg=22, jitter=0, rot=(0, 0, 18))
    b.tube([(6.0, 0.2, 19.6), (5.8, -0.3, 18.8)], [0.22, 0.1], "M_Iron", seg=6)
    # small and low, so it does not fill the view of whoever carries it
    # horn: flares like a trumpet, eight pressed petals growing towards the rim, one dent
    d = Vector((-0.60, -0.74, 0.29)).normalized()
    c = Vector(el[-1]) - d * 0.8
    L, n = 25.0, 22
    out = [(2.1 + 9.6 * (i / n) ** 2.5 + 1.6 * (i / n), L * i / n) for i in range(n + 1)]
    prof = out + [(out[-1][0] + 0.5, L + 0.25), (out[-1][0] + 0.1, L + 0.75)] + [(r - 0.45, z + 0.3) for r, z in reversed(out)]
    m = len(prof)

    def lobes(i, a):
        k = i if i <= n else (n if i <= n + 2 else m - 1 - i)
        t = max(0.0, k / n)
        s = 1 + 0.085 * t ** 2 * (abs(math.cos(4 * a)) - 0.5)
        dent = math.exp(-((a - 2.2) / 0.28) ** 2) * math.exp(-((t - 0.86) / 0.13) ** 2)
        return s * (1 - 0.11 * dent)
    b.lathe(prof, "M_Brass", c=tuple(c), seg=96, rot=aim(d), closed=True, ring_scale=lobes)
    ob = b.finish(smooth=35)
    # collision boxes are set by SourceArt/MapGen/Cave/ue_import_nest.py
    return ob


def crank():
    b = Builder("SM_Item_Phonograph_Crank", ["M_Iron", "M_Wood"])
    b.tube([(-2, 0, 0), (3.0, 0, 0), (4.0, 0, -0.8), (4.4, 0, -3), (5.0, 0, -8.2), (6.0, 0, -9.4), (7.2, 0, -9.6)], [0.62, 0.62, 0.62, 0.55, 0.55, 0.55, 0.5], "M_Iron", seg=10, cap_start=True)
    b.lathe([(0, 0), (0.9, 0), (1.35, 1.2), (1.45, 3), (1.1, 5.2), (0.7, 5.8), (0, 5.9)], "M_Wood", c=(6.8, 0, -9.6), axis="X", seg=16)
    return b.finish(smooth=40)


def record():
    b = Builder("SM_Item_Phonograph_Record", ["M_Black", "M_Label", "M_Brass"])
    groove = [(4.4 + 7.6 * i / 38, 0.16 + 0.05 * (i % 2)) for i in range(39)]
    b.lathe([(0, -0.12), (12.3, -0.12), (12.5, 0.02), (12.3, 0.2)] + groove[::-1] + [(4.3, 0.14), (0, 0.14)], "M_Black", seg=64)
    b.lathe([(0, 0.1), (4.0, 0.1), (4.0, 0.22), (0, 0.22)], "M_Label", seg=36)
    b.box((1.9, 0, 0.23), (2.6, 0.7, 0.05), "M_Black")           # print on the label: shows that it turns
    b.box((-1.7, 0.9, 0.23), (2.0, 0.35, 0.05), "M_Black", rot=(0, 20, 0))
    b.lathe([(0, 0), (0.35, 0), (0.35, 1.0), (0.2, 1.35), (0, 1.4)], "M_Brass", seg=12)
    return b.finish(smooth=30)


OBS = [body(), crank(), record()]
for o in OBS:
    export_fbx(o.name, HERE)
    vs = [v.co for v in o.data.vertices]
    print("PHONO", o.name, "tris", sum(len(p.vertices) - 2 for p in o.data.polygons), [round(min(v[i] for v in vs) * 100, 1) for i in range(3)], [round(max(v[i] for v in vs) * 100, 1) for i in range(3)])

OUT = os.environ.get("PH_PREVIEW_DIR")
if OUT:
    OBS[1].location = (CRANK[0] / 100, -CRANK[1] / 100, CRANK[2] / 100)
    OBS[2].location = (RECORD[0] / 100, -RECORD[1] / 100, RECORD[2] / 100)
    SC = bpy.context.scene
    for e in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT", "CYCLES"):
        try:
            SC.render.engine = e
            break
        except TypeError:
            pass
    SC.render.resolution_x, SC.render.resolution_y = 900, 900
    for m, (col, metal, ro) in {"M_Wood": ((.16, .07, .03), 0, .45), "M_Brass": ((.55, .36, .13), 1, .35), "M_Iron": ((.12, .11, .1), 1, .5), "M_Felt": ((.05, .09, .05), 0, .95),
                                "M_Black": ((.01, .01, .01), 0, .3), "M_Label": ((.35, .04, .03), 0, .7)}.items():
        s = next(n for n in bpy.data.materials[m].node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        s.inputs["Base Color"].default_value, s.inputs["Metallic"].default_value, s.inputs["Roughness"].default_value = (*col, 1), metal, ro
    w = bpy.data.worlds.new("W")
    SC.world = w
    w.use_nodes = True
    next(n for n in w.node_tree.nodes if n.type == "BACKGROUND").inputs[0].default_value = (.12, .12, .14, 1)
    for loc, en in (((1.2, 1.6, 1.6), 40), ((-1.5, 0.6, 0.8), 14)):
        l = bpy.data.lights.new("L", "AREA")
        l.energy, l.size = en, 0.6
        o = bpy.data.objects.new("L", l)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, .25)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        SC.collection.objects.link(o)
    cam = bpy.data.objects.new("C", bpy.data.cameras.new("C"))
    SC.collection.objects.link(cam)
    SC.camera = cam
    # front three-quarter, back, and as the holder sees it (from +Y above)
    for n, eye in (("front", (.55, .85, .6)), ("back", (.8, -.75, .55)), ("holder", (0, -.52, .5))):
        cam.location = eye
        cam.rotation_euler = (Vector((0, 0, .24 if n != "holder" else .4)) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
        cam.data.angle = math.radians(40 if n != "holder" else 90)
        SC.render.filepath = os.path.join(OUT, "phono_%s.png" % n)
        bpy.ops.render.render(write_still=True)
