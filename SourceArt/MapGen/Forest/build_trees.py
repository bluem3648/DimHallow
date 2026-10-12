"""Builds the leafless Nordic conifer set for the MapGen forest.

Run inside Blender (after loading mapgen_blender.py):
    exec(open(r"<repo>/SourceArt/MapGen/Forest/build_trees.py", encoding="utf-8").read())

All sizes are UE cm. Tweak TREES and re-run, then export with export_fbx().
"""
import math
import random


def grow(name, seed, H, R0, top=None, br_from=300, br_to=None, lmax=380, whorl=(30, 45), per=(5, 7),
         pine=False, stub_from=150, stub_density=0.6, flare=0.45, tilt=2.0, twig=(4, 7), taper=0.9, rtop=0.12):
    """One tree. H: full height the taper is based on, top: cut height for broken trees,
    R0: trunk radius at the ground, br_from/br_to: height range of the branch whorls."""
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, ["M_Bark", "M_Wood"])
    Ht = top or H

    # trunk centreline with a gentle random lean
    pts, rad = [], []
    lx, ly = 0.0, 0.0
    dx, dy = rnd.uniform(-1, 1), rnd.uniform(-1, 1)
    step, z = 50, -30
    while z <= Ht:
        t = max(z, 0) / H
        pts.append((lx, ly, z))
        rad.append(R0 * rtop + (R0 - R0 * rtop) * (1 - t) ** taper)
        lx += dx * math.tan(math.radians(tilt)) * step * 0.5 + rnd.uniform(-2, 2)
        ly += dy * math.tan(math.radians(tilt)) * step * 0.5 + rnd.uniform(-2, 2)
        z += step
    if pts[-1][2] < Ht:
        pts.append((lx, ly, Ht))
        rad.append(rad[-1])
    if not top:
        rad[-1] = 1.0

    # root flare lobes and slight bark irregularity
    phase = rnd.uniform(0, 6.28)
    lobes = rnd.choice([4, 5, 6])
    bump = [rnd.uniform(-1, 1) for _ in range(64)]

    def ring(i, a):
        zz = pts[i][2]
        f = 1 + flare * math.exp(-max(zz, 0) / 80) * (0.35 + 0.65 * max(0, math.cos(lobes * a + phase)) ** 2)
        return f * (1 + 0.035 * math.sin(7 * a + bump[i % 64] * 3) + 0.02 * bump[(i * 7) % 64])

    b.tube(pts, rad, "M_Bark", seg=22, cap_mat="M_Wood", ring_scale=ring)

    # splinters around a broken top
    if top:
        tz, tr = pts[-1], rad[-1]
        for k in range(7):
            a = k * 0.9 + rnd.uniform(-0.3, 0.3)
            sx, sy = tz[0] + math.cos(a) * tr * 0.7, tz[1] + math.sin(a) * tr * 0.7
            h = rnd.uniform(40, 180)
            b.tube([(sx, sy, tz[2] - 5), (sx + rnd.uniform(-8, 8), sy + rnd.uniform(-8, 8), tz[2] + h)],
                   [tr * 0.3, 1.0], "M_Bark", seg=4, cap_mat="M_Wood")

    def trunk_at(zq):
        i = min(range(len(pts)), key=lambda k: abs(pts[k][2] - zq))
        return pts[i], rad[i]

    def limb(p0, yaw, pitch0, droop, L, r0, depth):
        segs = 4 if depth == 0 else 2
        bp, rr = [p0], [r0]
        for s in range(1, segs + 1):
            u = s / segs
            pa = pitch0 - droop * u * u
            prev = bp[-1]
            dl = L / segs
            yw = yaw + rnd.uniform(-0.12, 0.12)
            bp.append((prev[0] + math.cos(yw) * math.cos(pa) * dl,
                       prev[1] + math.sin(yw) * math.cos(pa) * dl,
                       prev[2] + math.sin(pa) * dl))
            rr.append(max(0.5, r0 * (1 - u * 0.85)))
        b.tube(bp, rr, "M_Bark", seg=5 if depth == 0 else 3)
        if depth < 1 and L > 60:
            for _ in range(rnd.randint(*twig)):
                s = rnd.randint(1, segs - 1)
                q = bp[s]
                ty = yaw + rnd.choice([-1, 1]) * math.radians(rnd.uniform(30, 75))
                limb(q, ty, math.radians(rnd.uniform(-30, 15)), math.radians(rnd.uniform(10, 40)),
                     rnd.uniform(25, L * 0.4), max(0.7, rr[s] * 0.45), depth + 1)

    # whorls of drooping dead branches
    z = br_from
    top_br = br_to or Ht - 60
    while z < top_br:
        (cx, cy, cz), r = trunk_at(z)
        n = rnd.randint(*per)
        base = rnd.uniform(0, 360)
        for k in range(n):
            yaw = math.radians(base + k * 360 / n + rnd.uniform(-20, 20))
            L = lmax * (((H - z) / max(H - br_from, 1)) ** 0.8) * rnd.uniform(0.6, 1.05)
            if rnd.random() < 0.25:
                L *= rnd.uniform(0.2, 0.5)  # snapped branch
            if L < 25:
                continue
            p0 = (cx + math.cos(yaw) * r * 0.8, cy + math.sin(yaw) * r * 0.8, cz)
            limb(p0, yaw,
                 math.radians(rnd.uniform(5, 25) if pine else rnd.uniform(-8, 12)),
                 math.radians(rnd.uniform(5, 20) if pine else rnd.uniform(30, 60)),
                 L, max(2.0, min(r * 0.2, 3.5 + L / 55)), 0)
        z += rnd.uniform(*whorl)

    # stubs of old branches on the bare lower trunk
    z = stub_from
    while z < min(br_from, Ht - 50):
        if rnd.random() < stub_density:
            (cx, cy, cz), r = trunk_at(z)
            yaw = rnd.uniform(0, 6.283)
            L = rnd.uniform(20, 80)
            p0 = (cx + math.cos(yaw) * r * 0.85, cy + math.sin(yaw) * r * 0.85, cz)
            pa = math.radians(rnd.uniform(-30, 5))
            b.tube([p0, (p0[0] + math.cos(yaw) * math.cos(pa) * L, p0[1] + math.sin(yaw) * math.cos(pa) * L,
                         p0[2] + math.sin(pa) * L)], [rnd.uniform(4, 8), 2.0], "M_Bark", seg=5, cap_mat="M_Wood")
        z += rnd.uniform(25, 55)

    o = b.finish(recalc_normals=False)
    # collision: trunk only
    ucx(name, 0, (pts[0][0], pts[0][1], 200), (R0 * 1.9, R0 * 1.9, 480))
    if Ht > 800:
        mid = pts[len(pts) // 4]
        ucx(name, 1, (mid[0], mid[1], 700), (R0 * 1.4, R0 * 1.4, 520))
    return o


# name, seed, settings. Branches start high so looking up through the filter the crowns vanish into the dark.
TREES = [
    ("SM_Forest_Spruce_A", 11, dict(H=4200, R0=85, br_from=900, lmax=520)),
    ("SM_Forest_Broken_B", 22, dict(H=3600, R0=78, top=2700, br_from=800, lmax=460, stub_density=0.8, per=(3, 6))),
    ("SM_Forest_Pine_C", 33, dict(H=4000, R0=92, br_from=2700, lmax=480, pine=True, whorl=(40, 70), per=(4, 6))),
    ("SM_Forest_Snag_D", 44, dict(H=2800, R0=110, top=2000, br_from=99999, flare=0.6, stub_density=0.9, rtop=0.3)),
    ("SM_Forest_Stump_E", 55, dict(H=500, R0=90, top=110, br_from=99999, flare=0.55, stub_density=0)),
]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Forest_", "UCX_SM_Forest_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [grow(n, s, **kw) for n, s, kw in TREES]
    x = 0.0
    for o in made:
        o.location = (x, 0, 0)
        x += max(o.dimensions.x, 2.5) + 3
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
