"""Builds the landfill module meshes (M grade, 40 m slot), 2026-12-19, for the waste commission.

The landscape cannot be dug below 0, so the "hole" is made of earth banks: a 2.6 m bank of dirt rings a hollow whose floor
is a layer of compacted rubbish. A long ramp climbs the bank from the path side (+X) to a concrete tipping deck with a wheel
stop on the crest; from there waste is thrown or rolled down into the hollow. The inner slopes are walkable (about 34 deg),
so anyone who slips in can climb out again.

Module space: origin = slot centre on the ground, the path comes in from +X. Every mesh is placed at (0, 0, 0), yaw 0.
    SM_Landfill_Berm    open shell of the banks, the ramp and the rubbish floor (one surface, no underside). Collision is the
                        mesh itself (CTF_UseComplexAsSimple in UE), like the shelter mound
    SM_Landfill_Deck    tipping deck on the crest: concrete pad, painted wheel stop, two hazard posts. UCX boxes
    SM_Landfill_Debris  loose rubbish on the floor and the lower slopes: sacks, flattened boxes, planks, crushed tins.
                        No collision, so thrown waste never snags on it
    SM_Landfill_Sign    warning board on two posts at the foot of the ramp. UCX boxes

The hollow the game buries waste in (ALandfillPitActor, DumpZone) covers PIT_C +- PIT_HALF out to the lower slopes.

    blender -b --python SourceArt/MapGen/Landfill/run_landfill.py
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Dirt -> MI_Shelter_Mound      M_Rubbish -> MI_Landfill_Rubbish (new, from MI_Lib_Stone)
    M_Bag -> MI_Landfill_Bag (new, from MI_Lib_Rubber)    M_Card -> MI_Lib_Canvas    M_Wood -> MI_Lib_WoodDark
    M_Concrete -> MI_Exit_Concrete  M_Paint -> MI_Exit_PaintYellow  M_Galv -> MI_Lib_Galv   M_Rust -> MI_Lib_Rust
    M_White -> MI_Lib_PaintWhite    M_Red -> MI_Lib_PaintRed
"""
import math
import os
import random

if "Builder" not in globals():
    import bpy
    _here = os.path.dirname(os.path.abspath(__file__))
    exec(open(os.path.join(_here, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())

NAMES = ["SM_Landfill_Berm", "SM_Landfill_Deck", "SM_Landfill_Debris", "SM_Landfill_Sign"]

# ---------------------------------------------------------------- layout (module cm)
PIT_C = (-350.0, 0.0)          # middle of the rubbish floor
PIT_HALF = (550.0, 700.0)      # floor half size
INNER, CREST, OUTER = 380.0, 170.0, 520.0   # slope runs and crest width
BANK_H = 260.0                 # crest height
FLOOR_H = 30.0                 # rubbish floor height
RAMP_HALF = 260.0              # half width of the ramp top
RAMP_TOP_X = PIT_C[0] + PIT_HALF[0] + INNER + CREST   # where the ramp starts to fall (outer edge of the crest)
RAMP_END_X = 1900.0            # foot of the ramp
RAMP_SIDE = 400.0              # run of the ramp's side banks
EDGE_X = PIT_C[0] + PIT_HALF[0] + INNER  # inner edge of the crest = tipping edge
STEP = 50.0
SIGN_POS = (1820.0, 420.0)


def _wob(x, y):
    a = math.atan2(y - PIT_C[1], x - PIT_C[0])
    return 45.0 * math.sin(3 * a + 0.7) + 25.0 * math.sin(5 * a + 2.1) + 12.0 * math.sin(9 * a + 0.3)


def pit_q(x, y):
    """Distance outside the floor rectangle (0 inside), wobbled so the bank does not look ruled"""
    dx = max(abs(x - PIT_C[0]) - PIT_HALF[0], 0.0)
    dy = max(abs(y - PIT_C[1]) - PIT_HALF[1], 0.0)
    q = math.hypot(dx, dy)
    return q + (_wob(x, y) * min(q / 200.0, 1.0) if q > 0 else 0.0)


def _ss(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def bank_h(x, y):
    q = pit_q(x, y)
    n = 6.0 * math.sin(x * 0.013 + y * 0.007) + 4.0 * math.sin(x * 0.031 - y * 0.023)
    if q <= 0.0:
        return FLOOR_H + 0.6 * n
    if q < INNER:
        t = q / INNER
        return FLOOR_H + (BANK_H - FLOOR_H) * (0.15 * t + 0.85 * _ss(t)) + n * 0.8
    if q < INNER + CREST:
        return BANK_H + n
    t = (q - INNER - CREST) / OUTER
    if t < 1.0:
        return BANK_H * (1 - _ss(t)) + n * (1 - t)
    return -4.0


def ramp_h(x, y):
    """Ramp from the crest down to the path, with side banks falling to the ground"""
    if x < EDGE_X - 20:
        return -1e9
    top = BANK_H if x <= RAMP_TOP_X else BANK_H * (1 - (x - RAMP_TOP_X) / (RAMP_END_X - RAMP_TOP_X))
    if top <= 0:
        return -4.0
    ay = abs(y)
    if ay <= RAMP_HALF:
        return top
    return top - (ay - RAMP_HALF) * BANK_H / RAMP_SIDE


def ground_h(x, y):
    # under the tipping deck the crest is levelled just below the pad, so the bumps do not poke through the concrete
    if EDGE_X - 40 <= x <= RAMP_TOP_X + 40 and abs(y) <= RAMP_HALF:
        return BANK_H - 8.0
    return max(bank_h(x, y), ramp_h(x, y))


def build_berm():
    b = Builder("SM_Landfill_Berm", ["M_Dirt", "M_Rubbish"])
    xs = [-2000.0 + STEP * i for i in range(int(3950 / STEP) + 1)]
    ys = [-1800.0 + STEP * j for j in range(int(3600 / STEP) + 1)]
    H = [[ground_h(x, y) for y in ys] for x in xs]
    verts, faces, uvs, mats = [], [], [], []
    idx = {}
    def vid(i, j):
        k = (i, j)
        if k not in idx:
            idx[k] = len(verts)
            verts.append((xs[i], ys[j], H[i][j]))
        return idx[k]
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            hs = (H[i][j], H[i + 1][j], H[i + 1][j + 1], H[i][j + 1])
            if max(hs) <= 0.0:
                continue   # flat ground outside: the landscape shows there
            f = (vid(i, j), vid(i + 1, j), vid(i + 1, j + 1), vid(i, j + 1))
            faces.append(f)
            uvs.append([(verts[k][0] / 100, verts[k][1] / 100) for k in f])
            cx, cy = (xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2
            mats.append("M_Rubbish" if pit_q(cx, cy) < INNER * 0.4 else "M_Dirt")
    # Builder._add wants local faces: one call with every vertex
    b._add(verts, faces, uvs, mats, b._M((0, 0, 0), None))
    return b.finish(recalc_normals=False, smooth=60)


def build_deck():
    b = Builder("SM_Landfill_Deck", ["M_Concrete", "M_Paint", "M_Galv", "M_Wood"])
    x0, x1 = EDGE_X - 25, RAMP_TOP_X + 20
    z = BANK_H
    b.chamfer_box(((x0 + x1) / 2, 0, z - 12), (x1 - x0, 2 * RAMP_HALF - 20, 22), "M_Concrete", bev=2.0)
    # wheel stop: painted timber on the pit side
    b.chamfer_box((x0 + 25, 0, z + 12), (24, 2 * RAMP_HALF - 80, 18), "M_Paint", bev=2.0)
    for s in (-1, 1):
        b.cyl((x0 + 25, s * (RAMP_HALF - 25), z + 60), 5.0, 120, "Z", "M_Galv", seg=10, jitter=0.0)
        for k in range(3):
            b.cyl((x0 + 25, s * (RAMP_HALF - 25), z + 30 + 30 * k), 5.4, 12, "Z", "M_Paint", seg=10, jitter=0.0)
    ob = b.finish(smooth=40)
    ucx("SM_Landfill_Deck", 0, ((x0 + x1) / 2, 0, z - 12), (x1 - x0, 2 * RAMP_HALF - 20, 22))
    ucx("SM_Landfill_Deck", 1, (x0 + 25, 0, z + 12), (24, 2 * RAMP_HALF - 80, 18))
    for i, s in enumerate((-1, 1)):
        ucx("SM_Landfill_Deck", 2 + i, (x0 + 25, s * (RAMP_HALF - 25), z + 60), (11, 11, 120))
    return ob


def build_debris(rnd):
    b = Builder("SM_Landfill_Debris", ["M_Bag", "M_Card", "M_Wood", "M_Rust", "M_White"])
    placed = 0
    tries = 0
    while placed < 150 and tries < 4000:
        tries += 1
        x = PIT_C[0] + rnd.uniform(-PIT_HALF[0] - INNER * 0.5, PIT_HALF[0] + INNER * 0.5)
        y = PIT_C[1] + rnd.uniform(-PIT_HALF[1] - INNER * 0.5, PIT_HALF[1] + INNER * 0.5)
        q = pit_q(x, y)
        if q > INNER * 0.55:
            continue
        z = ground_h(x, y)
        kind = rnd.random()
        yaw = rnd.uniform(0, 360)
        if kind < 0.5:
            s = rnd.uniform(0.8, 1.3)
            b.round_box((x, y, z + 12 * s), (50 * s, 40 * s, 30 * s), "M_Bag", r=12 * s, steps=2,
                        rot=(rnd.uniform(-15, 15), yaw, rnd.uniform(-15, 15)))
        elif kind < 0.7:
            b.box((x, y, z + 2), (rnd.uniform(40, 80), rnd.uniform(30, 60), 3), "M_Card",
                  rot=(rnd.uniform(-8, 8), yaw, rnd.uniform(-8, 8)))
        elif kind < 0.85:
            b.box((x, y, z + 4), (rnd.uniform(90, 160), 12, 3), "M_Wood", rot=(rnd.uniform(-10, 10), yaw, 0))
        elif kind < 0.95:
            b.cyl((x, y, z + 5), 6.0, rnd.uniform(8, 14), "X", "M_Rust", seg=8, rot=(0, yaw, rnd.uniform(0, 30)), taper=0.7)
        else:
            b.box((x, y, z + 10), (40, 35, 20), "M_White", rot=(rnd.uniform(-20, 20), yaw, rnd.uniform(-20, 20)))
        placed += 1
    return b.finish(smooth=45)


def build_sign():
    b = Builder("SM_Landfill_Sign", ["M_Wood", "M_White", "M_Red", "M_Paint"])
    x, y = SIGN_POS
    for s in (-1, 1):
        b.box((x, y + s * 55, 95), (10, 10, 190), "M_Wood")
    b.box((x + 6, y, 150), (3, 140, 80), "M_White")
    b.box((x + 8, y, 182), (1.0, 136, 10), "M_Red")
    b.box((x + 8, y, 118), (1.0, 136, 10), "M_Red")
    # hazard triangle in the middle
    for k in range(3):
        b.box((x + 8, y, 150), (1.0, 44 - 12 * k, 6), "M_Paint" if k % 2 == 0 else "M_Red", rot=(0, 0, 0))
    ob = b.finish()
    for i, s in enumerate((-1, 1)):
        ucx("SM_Landfill_Sign", i, (x, y + s * 55, 95), (10, 10, 190))
    ucx("SM_Landfill_Sign", 2, (x + 6, y, 150), (3, 140, 80))
    return ob


def build_all():
    rnd = random.Random(19)
    random.seed(19)
    build_berm()
    build_deck()
    build_debris(rnd)
    build_sign()


def export_all(out_dir):
    for n in NAMES:
        export_fbx(n, out_dir)


def render_previews(out_dir):
    import bpy
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    cols = {"M_Dirt": (0.35, 0.27, 0.18), "M_Rubbish": (0.25, 0.25, 0.22), "M_Bag": (0.03, 0.04, 0.03),
            "M_Card": (0.6, 0.5, 0.35), "M_Wood": (0.3, 0.2, 0.12), "M_Concrete": (0.55, 0.55, 0.52),
            "M_Paint": (0.85, 0.65, 0.05), "M_Galv": (0.6, 0.6, 0.62), "M_Rust": (0.4, 0.2, 0.1),
            "M_White": (0.9, 0.9, 0.88), "M_Red": (0.7, 0.08, 0.05)}
    for m in bpy.data.materials:
        if m.name in cols:
            m.diffuse_color = (*cols[m.name], 1)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    shots = [("overview", (32, 26, 22), (-3, 0, 0)), ("deck", (22, 0, 6), (-4, 0, 0.5)),
             ("pit", (2.5, -1.5, 4.5), (-6, 3, 0)), ("ramp", (26, -12, 3), (8, 0, 1.5))]
    out = []
    for name, loc, look in shots:
        cam.location = loc
        d = Vector(look) - Vector(loc)
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        cam_data.lens = 24
        p = os.path.join(out_dir, "landfill_%s.png" % name)
        scene.render.filepath = p
        bpy.ops.render.render(write_still=True)
        out.append(p)
    return out
