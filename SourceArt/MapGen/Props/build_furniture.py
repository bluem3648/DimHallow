"""Furniture that item areas sit on, so loot never lies on the bare ground outside buildings.

    SM_Prop_Chair        wooden kitchen chair, seat top 46 cm (item surface)
    SM_Prop_Dresser      low chest of four drawers, top 84 cm (item surface), bottom drawer pulled out a little
    SM_Prop_Workbench    plank workbench with a low shelf, top 90 cm (item surface), vice and a tool rack
    SM_Prop_BarrelWood   coopered wooden barrel with a flat lid, top 86 cm (item surface)

Every item surface is one flat, flush face (no plank gaps) so the downward placement trace always finds it.
Pivot is the bottom centre, the front faces -Y. All sizes are UE cm.

Material slots (mapped in UE):
    M_Wood    MI_Lib_WoodDark (chair, dresser) / MI_Lib_Wood (workbench, barrel)
    M_Iron    MI_Lib_Iron      M_Rust MI_Lib_Rust      M_Brass MI_Prop_Brass

Headless:
    blender -b --python SourceArt/MapGen/Props/build_furniture.py
"""
import math
import os
import random

if "Builder" not in globals():
    import bpy
    _here = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
    exec(open(os.path.join(_here, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
NAMES = ["SM_Prop_Chair", "SM_Prop_Dresser", "SM_Prop_Workbench", "SM_Prop_BarrelWood"]
CHAIR_TOP, DRESSER_TOP, BENCH_TOP, BARREL_TOP = 46.0, 84.0, 90.0, 86.0


def build_chair(name="SM_Prop_Chair", seed=11):
    rnd = random.Random(seed)
    b = Builder(name, ["M_Wood"])
    W, D, S = 44.0, 42.0, CHAIR_TOP
    T = 3.0                                      # seat board thickness
    for sx in (-1, 1):                           # front legs, slightly splayed
        b.chamfer_box((sx * (W / 2 - 3), -(D / 2 - 3), (S - T) / 2), (3.6, 3.6, S - T), "M_Wood", bev=0.4,
                      rot=(rnd.uniform(-1.5, 1.5), sx * 2, 0))
    for sx in (-1, 1):                           # back legs run up into the back posts, raked back
        b.chamfer_box((sx * (W / 2 - 3), D / 2 - 3, (S - T) / 2), (3.6, 3.6, S - T), "M_Wood", bev=0.4)
        b.chamfer_box((sx * (W / 2 - 3), D / 2 - 1, S + 24), (3.4, 3.4, 50), "M_Wood", bev=0.4, rot=(-6, 0, 0))
    for y in (-(D / 2 - 3), D / 2 - 3):         # stretchers
        b.box((0, y, 14), (W - 8, 2, 2.4), "M_Wood")
    for sx in (-1, 1):
        b.box((sx * (W / 2 - 3), 0, 22), (2, D - 8, 2.4), "M_Wood")
    for sx in (-1, 1):                           # apron under the seat
        b.box((sx * (W / 2 - 3), 0, S - T - 3), (2, D - 6, 6), "M_Wood")
    b.box((0, -(D / 2 - 3), S - T - 3), (W - 6, 2, 6), "M_Wood")
    b.chamfer_box((0, 0, S - T / 2), (W, D, T), "M_Wood", bev=0.6)   # flat seat, the item surface
    for k, z in enumerate((S + 18, S + 34, S + 46)):                  # back rails
        b.chamfer_box((0, D / 2 + 0.5 + (z - S) * 0.1, z), (W - 4, 2.2, 6 if k < 2 else 8), "M_Wood", bev=0.5, rot=(-6, 0, 0))
    o = b.finish(smooth=30)
    ucx(name, 0, (0, 0, S / 2), (W, D, S))
    ucx(name, 1, (0, D / 2 + 2, S + 24), (W, 5, 50), rot=(-6, 0, 0))
    return o


def build_dresser(name="SM_Prop_Dresser", seed=12):
    rnd = random.Random(seed)
    b = Builder(name, ["M_Wood", "M_Brass"])
    W, D, H = 90.0, 45.0, DRESSER_TOP
    PL = 8.0                                     # plinth height
    b.box((0, 1, PL / 2), (W - 4, D - 4, PL), "M_Wood")                            # plinth, set back
    b.box((0, 0, (PL + H - 3) / 2), (W - 2, D - 2, H - 3 - PL), "M_Wood")          # carcass
    b.chamfer_box((0, -0.5, H - 1.5), (W + 2, D + 1.5, 3), "M_Wood", bev=0.6)       # top board, overhangs, item surface
    rows = 4
    z0, z1 = PL + 2, H - 5
    dh = (z1 - z0) / rows
    for i in range(rows):
        zc = z0 + dh * (i + 0.5)
        pull = 9.0 if i == 0 else rnd.uniform(0, 0.6)                              # bottom drawer pulled out
        b.chamfer_box((0, -(D / 2) - pull / 2 + 0.2, zc), (W - 8, 1.6 + pull, dh - 2.4), "M_Wood", bev=0.4)
        for sx in (-1, 1):
            b.box((sx * 22, -(D / 2) - pull - 1.6, zc), (9, 1.4, 1.8), "M_Brass")     # bar pulls
        b.box((0, -(D / 2) - pull - 0.8, zc + dh * 0.25), (2.4, 0.4, 3), "M_Brass")   # keyhole plate
    if True:                                      # the open drawer's sides show
        zc = z0 + dh * 0.5
        for sx in (-1, 1):
            b.box((sx * (W / 2 - 5.5), -(D / 2) - 4.5, zc - 1), (1.2, 9, dh - 6), "M_Wood")
    o = b.finish(smooth=30)
    ucx(name, 0, (0, 0, H / 2), (W + 2, D + 1, H))
    return o


def build_workbench(name="SM_Prop_Workbench", seed=13):
    rnd = random.Random(seed)
    b = Builder(name, ["M_Wood", "M_Iron", "M_Rust"])
    W, D, H = 160.0, 70.0, BENCH_TOP
    TT = 5.0                                     # top thickness
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.chamfer_box((sx * (W / 2 - 6), sy * (D / 2 - 6), (H - TT) / 2), (8, 8, H - TT), "M_Wood", bev=0.6)
    for sy in (-1, 1):                           # rails under the top and at shelf height
        b.box((0, sy * (D / 2 - 6), H - TT - 5), (W - 12, 4, 10), "M_Wood")
        b.box((0, sy * (D / 2 - 6), 22), (W - 12, 4, 8), "M_Wood")
    for sx in (-1, 1):
        b.box((sx * (W / 2 - 6), 0, 22), (4, D - 12, 8), "M_Wood")
    for k in range(5):                           # low shelf planks (gaps are fine here, no items go there)
        b.box(((k - 2) * 28, 0, 27), (25, D - 16, 2.5), "M_Wood", rot=(0, 0, rnd.uniform(-1, 1)))
    b.chamfer_box((0, 0, H - TT / 2), (W, D, TT), "M_Wood", bev=0.8)                # thick flat top, item surface
    for x in (-W / 2 + 20, W / 2 - 20):          # back board with a tool rack
        b.box((x, D / 2 - 2, H + 25), (4, 4, 50), "M_Wood")
    b.box((0, D / 2 - 2, H + 42), (W - 30, 2, 14), "M_Wood")
    for k in range(6):                           # hanging tools: flat bars and a saw blade
        x = -48 + k * 18
        b.box((x, D / 2 - 4, H + 30), (2 + rnd.uniform(0, 1.5), 0.8, 18 + rnd.uniform(0, 10)), "M_Rust",
              rot=(0, rnd.uniform(-6, 6), 0))
    b.box((52, D / 2 - 4, H + 28), (34, 0.4, 12), "M_Iron", rot=(0, 4, 0))
    # bench vice on the front left corner
    vx = -W / 2 + 22
    b.box((vx, -D / 2 - 4, H - 6), (16, 8, 12), "M_Iron")
    b.box((vx, -D / 2 - 10, H - 3), (16, 4, 8), "M_Iron")
    b.cyl((vx, -D / 2 - 20, H - 6), 1.0, 24, "Y", "M_Iron", seg=8, jitter=0)
    b.cyl((vx, -D / 2 - 30, H - 6), 0.8, 14, "X", "M_Iron", seg=8, jitter=0)
    o = b.finish(smooth=30)
    ucx(name, 0, (0, 0, H / 2), (W, D, H))
    ucx(name, 1, (0, D / 2 - 2, H + 25), (W - 30, 5, 50))
    return o


def build_barrel(name="SM_Prop_BarrelWood", seed=14):
    """Coopered barrel: staves cut one by one so the seams between them stay open, a head seated in the croze
    and four riveted iron hoops. The head's top face (86 cm) is one flush disc, because item areas sit on it."""
    rnd = random.Random(seed)
    b = Builder(name, ["M_Wood", "M_Iron"])
    H = BARREL_TOP
    R0, RM = 25.0, 29.0                          # radius at the ends, radius at the belly
    TH, N = 2.6, 18                              # stave thickness, number of staves

    def radius(z):
        t = (z - H / 2) / (H / 2)
        return R0 + (RM - R0) * (1 - t * t)

    # --- staves. Each is its own hull, so the seams catch the light instead of being a smooth turned surface
    gap = math.radians(0.6)
    zs = [0.0, H * 0.18, H * 0.38, H * 0.62, H * 0.82, H]
    for i in range(N):
        a0, a1 = 2 * math.pi * i / N + gap, 2 * math.pi * (i + 1) / N - gap
        out = rnd.uniform(-0.2, 0.35)            # a few staves stand a little proud of their neighbours
        pts = []
        for z in zs:
            r = radius(z) + out
            for a in (a0, a1):
                pts.append((r * math.cos(a), r * math.sin(a), z))
                pts.append(((r - TH) * math.cos(a), (r - TH) * math.sin(a), z))
        b.hull(pts, "M_Wood")

    # --- head and bottom, seated inside the staves. The head is one disc: no plank gaps for an item to fall into
    b.cyl((0, 0, 1.6), R0 - 0.8, 3.2, "Z", "M_Wood", seg=2 * N, jitter=0)
    b.cyl((0, 0, H - 1.6), R0 - 0.8, 3.2, "Z", "M_Wood", seg=2 * N, jitter=0)
    # a band of iron round the head, below the top face so the face stays flat
    b.lathe([(R0 - 1.4, H - 3.4), (R0 - 0.4, H - 3.4), (R0 - 0.4, H - 1.0), (R0 - 1.4, H - 1.0)], "M_Iron",
            seg=2 * N, closed=True)

    # --- four hoops, each closed with a riveted overlap plate
    for k, zf in enumerate((0.07, 0.3, 0.7, 0.93)):
        z = H * zf
        r = radius(z)
        hb = 2.9 if k in (0, 3) else 2.2        # the end hoops are the wide ones
        b.lathe([(r - 0.4, z - hb), (r + 0.9, z - hb), (r + 0.9, z + hb), (r - 0.4, z + hb)], "M_Iron",
                seg=2 * N, closed=True)
        a = math.radians(24 + 97 * k)           # the joints spiral round the barrel
        ca, sa, deg = math.cos(a), math.sin(a), math.degrees(a)
        b.chamfer_box(((r + 0.7) * ca, (r + 0.7) * sa, z), (2.2, 7.5, 2 * hb + 1.4), "M_Iron", bev=0.4,
                      rot=(0, deg, 0))
        for dz in (-hb * 0.55, hb * 0.55):
            b.cyl(((r + 2.0) * ca, (r + 2.0) * sa, z + dz), 0.55, 1.4, "X", "M_Iron", seg=6, jitter=0,
                  rot=(0, deg, 0))

    # --- bung on the belly, in the middle stave of one side
    ab = 2 * math.pi * 4.5 / N + math.radians(3.0)
    zb = H * 0.5
    rb = radius(zb)
    b.cyl((rb * math.cos(ab), rb * math.sin(ab), zb), 3.4, 3.0, "X", "M_Wood", seg=10, jitter=0,
          rot=(0, math.degrees(ab), 0), taper=0.8)
    b.lathe([(3.6, -0.6), (4.6, -0.6), (4.6, 0.6), (3.6, 0.6)], "M_Iron", seg=12, closed=True,
            c=((rb - 0.6) * math.cos(ab), (rb - 0.6) * math.sin(ab), zb), axis="X", rot=(0, math.degrees(ab), 0))

    o = b.finish(smooth=38)                      # the staves stay crisp, the hoops turn smoothly
    ucx(name, 0, (0, 0, H / 2), (2 * RM * 0.92, 2 * RM * 0.92, H))
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(tuple(NAMES)) or o.name.startswith(tuple("UCX_" + n for n in NAMES))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [build_chair(), build_dresser(), build_workbench(), build_barrel()]
    for i, o in enumerate(made):                 # line them up for the viewport
        o.location = (i * 2.2 - 3.3, 0, 0)
    return made


def preview_materials():
    ensure_material("M_Wood", (0.25, 0.17, 0.10), 0.8)
    ensure_material("M_Iron", (0.20, 0.20, 0.21), 0.5)
    ensure_material("M_Rust", (0.30, 0.15, 0.08), 0.8)
    ensure_material("M_Brass", (0.55, 0.40, 0.15), 0.4)


if __name__ == "__main__" and bpy.app.background:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    preview_materials()
    build_all()
    for n in NAMES:
        export_fbx(n, OUT)
        print("EXPORTED", n, len(bpy.data.objects[n].data.polygons))
    bpy.ops.wm.save_as_mainfile(filepath=OUT + r"\Props_Furniture.blend")
