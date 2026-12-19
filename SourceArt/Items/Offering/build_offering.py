"""Builds the offering of the ritual commission (2026-12-20):
    SM_Item_Offering  a young deer (no antlers) lying on its side with the front legs and the hind legs each bound
                      together with rope, one more rope cinched round the chest. About 105 cm long. Carried across
                      both arms like the battery and laid on the ritual altar.
    D:/Blender/blender.exe -b --python SourceArt/Items/Offering/build_offering.py
Writes the FBX next to this file. Origin at the middle of the body. Set OF_PREVIEW_DIR to also render review stills.
Material slots (UE):  M_Hide -> MI_Hunter_Hide   M_Dark -> MI_Hunter_Smoked (hooves, nose)
                      M_Belly -> MI_Ritual_Wax (pale belly and throat)   M_Rope -> MI_Lib_Rope
Axes (UE cm): spine along X, head at +X, back toward +Y, belly and legs toward -Y (mirrored at the end), lying on its left side (Z up).
"""
import math
import os
import random
import bmesh
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "..", "MapGen", "Tools", "mapgen_blender.py"), encoding="utf-8").read())

bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(11)
NAME = "SM_Item_Offering"
S = 0.85                 # whole carcass scale: a young deer, short enough to carry across the arms


def ell_pts(c, rx, ry, rz, n=8, m=5):
    """Points on an ellipsoid (for hull: head, hooves)"""
    pts = []
    for i in range(m + 1):
        e = -math.pi / 2 + math.pi * i / m
        for k in range(n):
            a = 2 * math.pi * k / n
            pts.append((c[0] + rx * math.cos(e) * math.cos(a), c[1] + ry * math.cos(e) * math.sin(a),
                        c[2] + rz * math.sin(e)))
    return pts


def build():
    b = Builder(NAME, ["M_Hide", "M_Dark", "M_Belly", "M_Rope"])
    # body: a barrel along X. Lying on its side the deep chest runs along Y (back -Y, belly +Y) and the flank is
    # flattened by its own weight, so it is lower (Z) than it is deep.
    prof = [(0, -44), (8, -43), (14, -38), (17, -30), (17.5, -18), (17, -4), (18, 8), (17, 20), (13, 30), (7, 35), (0, 36)]
    b.lathe(prof, "M_Hide", c=(0, 0, 0), axis="X", seg=18,
            ring_scale=lambda i, a: 1 / math.sqrt(math.cos(a) ** 2 + (math.sin(a) / 0.72) ** 2))
    # pale belly strip along the +Y side
    b.hull(ell_pts((-2, 13, 0), 26, 5, 8, 10, 4), "M_Belly")
    # tail
    b.hull(ell_pts((-45, -4, 1), 5, 3, 2.5, 6, 3), "M_Hide")
    b.hull(ell_pts((-48, -4, 1), 3, 2.5, 2, 6, 3), "M_Belly")
    # neck reaching forward and slightly down, head resting on its cheek
    # the dead neck bends back toward the belly, so the head lies beside the front legs instead of far out in front
    neck = [(30, -2, 2), (38, 2, 1), (44, 8, -1), (47, 14, -3)]
    b.tube(neck, [11.5, 10, 8.5, 7.5], "M_Hide", seg=10)
    b.hull(ell_pts((40, 9, -1), 6, 3, 5, 8, 3), "M_Belly")                                    # throat
    hc = Vector((49, 20, -4))
    snout = Vector((0.55, 0.8, -0.1)).normalized()
    head = ell_pts(tuple(hc), 9, 8.5, 7.5, 8, 4) + ell_pts(tuple(hc + snout * 12), 4.2, 4.2, 3.8, 6, 3)
    b.hull(head, "M_Hide")
    b.hull(ell_pts(tuple(hc + snout * 15.5), 2.6, 2.6, 2.4, 6, 3), "M_Dark")                  # nose
    for s in (-1, 1):                                                                          # ears laid back
        e0 = hc + Vector((-3, -5, s * 5))
        b.hull([tuple(e0), tuple(e0 + Vector((1, -1, s * 3))), tuple(e0 + Vector((-6, -14, s * 9))),
                tuple(e0 + Vector((-9, -15, s * 6))), tuple(e0 + Vector((-4, -4, s * 1)))], "M_Hide")
        b.hull(ell_pts(tuple(hc + snout * 5 + Vector((0, -2, s * 6.5))), 1.4, 1.4, 0.7, 5, 2), "M_Dark")  # eyes
    # legs: each pair comes out of the belly side and is drawn together at the cannons, tied, hooves past the knot
    knots = []
    for x0, front in ((24, True), (-28, False)):
        tip = Vector((x0 + (10 if front else -6), 44, 0))
        knot = Vector((x0 + (6 if front else -3), 31, 0))
        knots.append(knot)
        for s in (-1, 1):
            root = Vector((x0, 10, s * 7))
            if front:
                mid = Vector((x0 + 4, 22, s * 6))
            else:   # thick ham, the hock bends the leg back
                b.hull(ell_pts((x0 - 4, 6, s * 6), 14, 10, 6, 8, 4), "M_Hide")
                mid = Vector((x0 - 8, 20, s * 5))
            k = knot + Vector((0, 0, s * 2.6))
            t = tip + Vector((0, 0, s * 3.2))
            b.tube([tuple(root), tuple(mid), tuple(k), tuple(t)], [6.5 if front else 7.5, 4.2, 2.8, 2.5], "M_Hide", seg=8)
            b.hull(ell_pts(tuple(t + Vector((1.5, 3, 0))), 2.2, 3.8, 2.0, 6, 3), "M_Dark")   # hoof
        # rope: three turns round both legs and a short loose end
        for k in range(3):
            b.torus(tuple(knot + Vector((0, (k - 1) * 2.2, 0))), 6.4, 0.75, "M_Rope", seg=12, ring=5, rot=(0, 0, 90))
        b.tube([tuple(knot + Vector((2, 2, 6))), tuple(knot + Vector((6, 6, 8))), tuple(knot + Vector((12, 5, 5)))],
               [0.8, 0.8, 0.6], "M_Rope", seg=5)
    # a rope between the two knots, sagging along the belly, and one cinched round the chest
    a, c = knots
    sag = (a + c) / 2 + Vector((0, 4, 0))
    b.tube([tuple(a), tuple(sag), tuple(c)], [0.8, 0.8, 0.8], "M_Rope", seg=5)
    b.torus((10, 0, 0), 17.2, 0.9, "M_Rope", seg=18, ring=5, rot=(90, 0, 0))
    # 다리를 -Y로 뒤집습니다: 들 때 yaw 90이면 -Y가 몸 바깥(앞)이 되어, 묶은 다리가 가슴을 파고들지 않습니다(2026-12-20)
    bmesh.ops.scale(b.bm, vec=(S, -S, S), verts=b.bm.verts)
    o = b.finish(smooth=40)
    # squash the hull pieces a touch at random so the coat is not perfectly smooth
    for v in o.data.vertices:
        v.co.z += 0.004 * math.sin(v.co.x * 60) * math.sin(v.co.y * 40)
    # collision: chest-and-head box and legs box
    ucx(NAME, 0, (0, -2 * S, 0), (100 * S, 40 * S, 30 * S))
    ucx(NAME, 1, (6 * S, -32 * S, 0), (80 * S, 26 * S, 16 * S))
    return o


def render_previews(out_dir):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.render.resolution_x, scene.render.resolution_y = 1000, 700
    cols = {"M_Hide": (0.42, 0.28, 0.17), "M_Dark": (0.06, 0.05, 0.04), "M_Belly": (0.75, 0.68, 0.55),
            "M_Rope": (0.6, 0.5, 0.32)}
    for m in bpy.data.materials:
        if m.name in cols:
            m.diffuse_color = (*cols[m.name], 1)
    for ob in bpy.data.objects:
        if ob.name.startswith("UCX_"):
            ob.hide_render = True
    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    out = []
    # Blender metres, Y flipped: UE +Y (legs) is Blender -Y
    for name, loc in (("top", (0.3, -0.4, 1.9)), ("legs", (0.6, -1.5, 0.5)), ("back", (-0.6, 1.5, 0.6)), ("head", (1.6, -0.3, 0.4))):
        cam.location = loc
        d = Vector((0.05, -0.1, 0)) - Vector(loc)
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        cam_data.lens = 35
        p = os.path.join(out_dir, "offering_%s.png" % name)
        scene.render.filepath = p
        bpy.ops.render.render(write_still=True)
        out.append(p)
    return out


ob = build()
export_fbx(NAME, HERE)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Offering.blend"))
tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
print("EXPORTED", NAME, "tris", tris, "size_cm", [round(d * 100, 1) for d in ob.dimensions])
if os.environ.get("OF_PREVIEW_DIR"):
    for p in render_previews(os.environ["OF_PREVIEW_DIR"]):
        print("RENDERED", p)
