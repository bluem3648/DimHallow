"""Builds the burnt-out campfire of the clearing modules (Lv_Clearing_S01/M01/L01).

    SM_Clearing_Firepit   ring of 11 big field stones (about 2.6 m across) around a pale ash bed, three thick logs
                          burnt through the middle with blocky charring, charcoal chunks and half-burnt sticks.
                          Unlit, like every other fire in the modules. Origin = centre on the ground.
                          Collision: one UCX box per stone (knee height, walkable over).

    D:/Blender/blender.exe -b --python SourceArt/MapGen/Clearing/run_clearing_fire.py
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Rock -> MI_Forest_Rock     M_Ash -> MI_Clearing_Ash (light grey, new)     M_Char -> MI_Hunter_Soot
    M_EndGrain -> MI_Forest_EndGrain
"""
import math
import os
import random
from mathutils import Vector

if "Builder" not in globals():
    import bpy
    _here = os.path.dirname(os.path.abspath(__file__))
    exec(open(os.path.join(_here, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())

NAME = "SM_Clearing_Firepit"
RING_R = 100            # stone centres
ASH_R = 82              # ash bed radius
COLORS = {"M_Rock": ((0.3, 0.3, 0.29), 0.9), "M_Ash": ((0.5, 0.49, 0.47), 1.0),
          "M_Char": ((0.05, 0.045, 0.04), 0.95), "M_EndGrain": ((0.42, 0.33, 0.22), 0.9)}


def stone_pts(rnd, c, rx, ry, rz, yaw):
    """Irregular field stone: noisy ellipsoid, flatter underneath, sunk into the ground."""
    pts = []
    n, m = 8, 4                      # coarse on purpose: hull facets read as split stone, not an egg
    ca, sa = math.cos(yaw), math.sin(yaw)
    top = rz * rnd.uniform(0.6, 0.8)  # flattish top face
    for i in range(m + 1):
        e = -math.pi / 2 + math.pi * i / m
        for k in range(n):
            a = 2 * math.pi * k / n + rnd.uniform(-0.25, 0.25)
            j = rnd.uniform(0.78, 1.12)
            x, y = rx * math.cos(e) * math.cos(a) * j, ry * math.cos(e) * math.sin(a) * j
            z = min(top, rz * math.sin(e) * (0.55 if e < 0 else 1.0) * rnd.uniform(0.85, 1.12))
            pts.append((c[0] + x * ca - y * sa, c[1] + x * sa + y * ca, max(-6.0, c[2] + z)))
    return pts


def charred_scale(seed):
    """Blocky alligator charring: rings bulge and pinch in a checker so the log reads as cracked char."""
    def f(i, a):
        return 1.0 + 0.11 * (1 if (i + int((a + seed) / (math.pi / 4))) % 2 else -1)
    return f


def build_firepit(rnd):
    b = Builder(NAME, ["M_Rock", "M_Ash", "M_Char", "M_EndGrain"])
    stones = []
    k_n = 11
    for k in range(k_n):
        a = 2 * math.pi * k / k_n + rnd.uniform(-0.1, 0.1)
        r = RING_R + rnd.uniform(-8, 8)
        rx, ry, rz = rnd.uniform(24, 40), rnd.uniform(19, 28), rnd.uniform(18, 30)
        c = (r * math.cos(a), r * math.sin(a), rz * 0.45)
        b.hull(stone_pts(rnd, c, rx, ry, rz, a + math.pi / 2 + rnd.uniform(-0.35, 0.35)), "M_Rock")
        stones.append((c, rx, ry, rz, a))

    ash = b.mound((0, 0, 0), ASH_R, ASH_R * 0.94, 11, "M_Ash", rnd, seg=36, rings=9, rough=0.18, edge=0.1)

    # three thick logs, outer end resting on a stone, burnt down where they meet in the ash
    tops = [c[2] + rz * 0.7 for c, rx, ry, rz, a in stones]
    logs = [(2.3, 12, 1.10), (0.95, 11, 0.95), (4.4, 10, 1.0)]     # (angle of the outer end, radius, length scale)
    for idx, (ang, rad, ls) in enumerate(logs):
        st = min(range(len(stones)), key=lambda i: abs(math.atan2(math.sin(stones[i][4] - ang), math.cos(stones[i][4] - ang))))
        o = Vector((math.cos(ang) * (RING_R - 5), math.sin(ang) * (RING_R - 5), min(tops[st], 26) + rad * 0.8))
        side = Vector((-math.sin(ang), math.cos(ang), 0)) * rnd.uniform(-18, 18)
        e = Vector((math.cos(ang) * -12, math.sin(ang) * -12, 0)) * ls + side
        e.z = ash(e.x, e.y) + rad * 0.2
        n = 14
        pts, radii = [], []
        for i in range(n):
            t = i / (n - 1)
            p = o.lerp(e, t)
            p.z += math.sin(math.pi * t) * 3
            pts.append(tuple(p))
            radii.append(rad * (1.0 if t < 0.55 else 1.0 - 0.6 * ((t - 0.55) / 0.45) ** 1.5))
        out = Vector((o.x - e.x, o.y - e.y, 0)).normalized()
        start_ext = o + out * 22 - Vector((0, 0, 7))                # unburnt stub just past the stone, dipping
        pts.insert(0, tuple(start_ext)); radii.insert(0, rad)
        b.tube(pts, radii, "M_Char", seg=12, cap_start=True, cap_mat="M_EndGrain", close_end=True,
               ring_scale=charred_scale(idx * 0.7))

    # half-burnt sticks poking in from the ring, a few lying outside
    for k in range(9):
        a = rnd.uniform(0, 2 * math.pi)
        r0 = rnd.uniform(10, 45)
        L = rnd.uniform(40, 85)
        p0 = Vector((r0 * math.cos(a), r0 * math.sin(a), 0))
        p1 = p0 + Vector((math.cos(a + rnd.uniform(-0.4, 0.4)), math.sin(a + rnd.uniform(-0.4, 0.4)), 0)) * L
        p0.z = ash(p0.x, p0.y) + 3
        p1.z = max(ash(p1.x, p1.y), 0) + (9 if RING_R - 30 < p1.length < RING_R + 30 else 3)
        rad = rnd.uniform(2.5, 4.2)
        b.tube([tuple(p0), tuple((p0 + p1) / 2 + Vector((0, 0, 1))), tuple(p1)], [rad * 0.6, rad, rad],
               "M_Char", seg=6, cap_start=True, cap_mat="M_EndGrain")
    for k in range(4):
        a = rnd.uniform(0, 2 * math.pi)
        r0 = rnd.uniform(RING_R + 40, RING_R + 75)
        p0 = Vector((r0 * math.cos(a), r0 * math.sin(a), 2.5))
        d = Vector((math.cos(a + 1.6), math.sin(a + 1.6), 0)) * rnd.uniform(30, 55)
        b.tube([tuple(p0), tuple(p0 + d)], [3.0, 2.4], "M_Char", seg=6, cap_start=True, cap_mat="M_EndGrain")

    # charcoal chunks on the ash and a few spilled over the stones
    for k in range(34):
        a = rnd.uniform(0, 2 * math.pi)
        r = ASH_R * math.sqrt(rnd.uniform(0, 1)) if k < 28 else rnd.uniform(RING_R + 30, RING_R + 60)
        x, y = r * math.cos(a), r * math.sin(a)
        s = rnd.uniform(5, 12) if k < 28 else rnd.uniform(3, 6)
        z = (ash(x, y) if k < 28 else 0) + s * 0.3
        yw = rnd.uniform(0, math.pi)
        pts = []
        for dx in (-1, 1):                 # blocky charcoal: a jittered box, cracked look comes from the hull
            for dy in (-1, 1):
                for dz in (-0.5, 0.6):
                    lx, ly = dx * s * rnd.uniform(0.6, 1.0), dy * s * rnd.uniform(0.4, 0.8)
                    pts.append((x + lx * math.cos(yw) - ly * math.sin(yw), y + lx * math.sin(yw) + ly * math.cos(yw),
                                z + dz * s * rnd.uniform(0.7, 1.1)))
        b.hull(pts, "M_Char")

    ob = b.finish(smooth=40)
    for i, (c, rx, ry, rz, a) in enumerate(stones):
        ucx(NAME, i, (c[0], c[1], c[2] + rz * 0.25), (2 * rx * 0.85, 2 * ry * 0.85, rz * 1.4),
            rot=(0, math.degrees(a + math.pi / 2), 0))
    return ob


def build_all():
    for n, (c, r) in COLORS.items():
        ensure_material(n, c, r).diffuse_color = (*c, 1)    # Workbench preview colour
    rnd = random.Random(31)
    return build_firepit(rnd)


def render_preview(path):
    scn = bpy.context.scene
    scn.render.engine = "BLENDER_WORKBENCH"
    scn.display.shading.light = "STUDIO"
    scn.display.shading.color_type = "MATERIAL"
    scn.render.resolution_x, scn.render.resolution_y = 1200, 900
    gm = bpy.data.meshes.new("PreviewGround")
    import bmesh as _bm
    bm = _bm.new()
    _bm.ops.create_grid(bm, x_segments=1, y_segments=1, size=3.5)
    bm.to_mesh(gm)
    g = bpy.data.objects.new("PreviewGround", gm)
    gmat = ensure_material("Preview_Ground", (0.07, 0.06, 0.045), 1.0)
    gmat.diffuse_color = (0.09, 0.075, 0.055, 1)
    g.data.materials.append(gmat)
    g.location.z = -0.005
    scn.collection.objects.link(g)
    cam = bpy.data.cameras.new("PrevCam")
    co = bpy.data.objects.new("PrevCam", cam)
    scn.collection.objects.link(co)
    scn.camera = co
    co.location = (2.6, -2.6, 2.1)
    co.rotation_euler = (math.radians(58), 0, math.radians(45))
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    scn.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(g)
    bpy.data.objects.remove(co)
