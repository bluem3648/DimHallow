"""Builds the leafless Nordic conifer set for the MapGen forest.

Run inside Blender (after loading mapgen_blender.py):
    exec(open(r"<repo>/SourceArt/MapGen/Forest/build_trees.py", encoding="utf-8").read())
    build_all(1)          # original faceted set (SM_Forest_*)
    build_all(2)          # rounder set (SM_Forest_*_V2), smooth shading
    build_bark_v2()       # T_Forest_BarkV2_BC/N/R into Forest/Textures
    build_bark_v2("BarkV3", 0.50, (0.30, 0.28, 0.26))   # darker V3 bark (V3 meshes = V2 meshes in UE)
    export_all(2)         # FBX per tree into Forest/

All sizes are UE cm. Tweak TREES and re-run, then export with export_fbx().
"""
import math
import random


# Mesh resolution. V1 is the original faceted look; V2 is rounder (more ring segments, shorter
# trunk steps, smooth lean instead of per-step jitter, curved limbs, smooth shading).
V1 = dict(trunk_seg=22, step=50, limb_seg=(5, 3), limb_steps=(4, 2), smooth_lean=False)
V2 = dict(trunk_seg=40, step=25, limb_seg=(9, 4), limb_steps=(8, 3), smooth_lean=True)


def grow(name, seed, H, R0, top=None, br_from=300, br_to=None, lmax=380, whorl=(30, 45), per=(5, 7),
         pine=False, stub_from=150, stub_density=0.6, flare=0.45, tilt=2.0, twig=(4, 7), taper=0.9, rtop=0.12,
         q=V1, bark="M_Bark", wood="M_Wood"):
    """One tree. H: full height the taper is based on, top: cut height for broken trees,
    R0: trunk radius at the ground, br_from/br_to: height range of the branch whorls.
    q: mesh resolution (V1 or V2), bark/wood: material slot names."""
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, [bark, wood])
    Ht = top or H

    # trunk centreline with a gentle random lean
    pts, rad = [], []
    lx, ly = 0.0, 0.0
    dx, dy = rnd.uniform(-1, 1), rnd.uniform(-1, 1)
    step, z = q["step"], -30
    ph = [rnd.uniform(0, 6.28) for _ in range(4)] if q["smooth_lean"] else None  # V1 keeps its random sequence
    while z <= Ht:
        t = max(z, 0) / H
        if q["smooth_lean"]:
            # low-frequency sway instead of random kinks; zero at the ground so the base stays put
            zz = max(z, 0)
            w = min(zz / 400, 1)
            ox = w * (14 * math.sin(zz / 610 + ph[0]) + 6 * math.sin(zz / 230 + ph[1]))
            oy = w * (14 * math.sin(zz / 570 + ph[2]) + 6 * math.sin(zz / 250 + ph[3]))
            pts.append((lx + ox, ly + oy, z))
        else:
            pts.append((lx, ly, z))
        rad.append(R0 * rtop + (R0 - R0 * rtop) * (1 - t) ** taper)
        lx += dx * math.tan(math.radians(tilt)) * step * 0.5 + (0 if q["smooth_lean"] else rnd.uniform(-2, 2))
        ly += dy * math.tan(math.radians(tilt)) * step * 0.5 + (0 if q["smooth_lean"] else rnd.uniform(-2, 2))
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

    Q = q

    def ring(i, a):
        zz = pts[i][2]
        f = 1 + flare * math.exp(-max(zz, 0) / 80) * (0.35 + 0.65 * max(0, math.cos(lobes * a + phase)) ** 2)
        if Q["smooth_lean"]:
            # broad shallow ridges that wander slowly up the trunk (no ring-to-ring jitter)
            zz = max(zz, 0)
            return f * (1 + 0.025 * math.sin(7 * a + zz / 260 + phase) + 0.012 * math.sin(3 * a - zz / 410))
        return f * (1 + 0.035 * math.sin(7 * a + bump[i % 64] * 3) + 0.02 * bump[(i * 7) % 64])

    b.tube(pts, rad, bark, seg=Q["trunk_seg"], cap_mat=wood, ring_scale=ring)

    # splinters around a broken top
    if top:
        tz, tr = pts[-1], rad[-1]
        for k in range(7):
            a = k * 0.9 + rnd.uniform(-0.3, 0.3)
            sx, sy = tz[0] + math.cos(a) * tr * 0.7, tz[1] + math.sin(a) * tr * 0.7
            h = rnd.uniform(40, 180)
            b.tube([(sx, sy, tz[2] - 5), (sx + rnd.uniform(-8, 8), sy + rnd.uniform(-8, 8), tz[2] + h)],
                   [tr * 0.3, 1.0], bark, seg=4 if not Q["smooth_lean"] else 6, cap_mat=wood)

    def trunk_at(zq):
        i = min(range(len(pts)), key=lambda k: abs(pts[k][2] - zq))
        return pts[i], rad[i]

    def limb(p0, yaw, pitch0, droop, L, r0, depth):
        segs = Q["limb_steps"][min(depth, 1)]
        bp, rr = [p0], [r0]
        bend = rnd.uniform(-0.35, 0.35) if Q["smooth_lean"] else 0.0
        for s in range(1, segs + 1):
            u = s / segs
            pa = pitch0 - droop * u * u
            prev = bp[-1]
            dl = L / segs
            # V2: one smooth sideways curve per limb instead of a random kink at every joint
            yw = yaw + bend * u * u if Q["smooth_lean"] else yaw + rnd.uniform(-0.12, 0.12)
            bp.append((prev[0] + math.cos(yw) * math.cos(pa) * dl,
                       prev[1] + math.sin(yw) * math.cos(pa) * dl,
                       prev[2] + math.sin(pa) * dl))
            rr.append(max(0.5, r0 * (1 - u * 0.85)))
        b.tube(bp, rr, bark, seg=Q["limb_seg"][min(depth, 1)], cap_mat=wood if Q["smooth_lean"] else None)
        if depth < 1 and L > 60:
            for _ in range(rnd.randint(*twig)):
                s = rnd.randint(1, segs - 1)
                pq = bp[s]
                ty = yaw + rnd.choice([-1, 1]) * math.radians(rnd.uniform(30, 75))
                limb(pq, ty, math.radians(rnd.uniform(-30, 15)), math.radians(rnd.uniform(10, 40)),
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
                         p0[2] + math.sin(pa) * L)], [rnd.uniform(4, 8), 2.0], bark, seg=Q["limb_seg"][0], cap_mat=wood)
        z += rnd.uniform(25, 55)

    o = b.finish(recalc_normals=False)
    if Q["smooth_lean"]:
        # smooth shading, but keep the cut ends and broken tops crisp
        o.data.shade_smooth()
        o.data.set_sharp_from_angle(angle=math.radians(50))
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


def stump_v2(name, seed):
    """V2 stump (UE: SM_Forest_Stump_E_V3) is the detailed rotten broken stump from build_stumps.py (2026-11-12):
    jagged rim, hollow core, buttress roots, bark scar, shelf fungus. About the size of the old grow() stump."""
    if "make_stump" not in globals():
        exec(open(REPO + r"\SourceArt\MapGen\Forest\build_stumps.py", encoding="utf-8").read(), globals())
    return make_stump(name, seed, R=75, h=105, kind="rotten", bark="M_Bark_V2", wood="M_Wood", flare=0.55, fungus=2)


# V2: same trees (same seeds and sizes), rounder mesh and the realistic bark set below.
TREES_V2 = [(n + "_V2", s, dict(kw, q=V2, bark="M_Bark_V2", wood="M_Wood")) for n, s, kw in TREES]


def build_all(version=1):
    """version 1: original set, 2: smooth set with _V2 names. Removes only the set being rebuilt."""
    trees = TREES if version == 1 else TREES_V2
    names = {n for n, _, _ in trees}
    for o in [o for o in bpy.data.objects if o.name in names or o.name[4:-3] in names]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [stump_v2(n, s) if version == 2 and n.startswith("SM_Forest_Stump") else grow(n, s, **kw) for n, s, kw in trees]
    x = 0.0
    for o in made:
        o.location = (x, 0 if version == 1 else -15, 0)  # V2 row behind V1
        x += max(o.dimensions.x, 2.5) + 3
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made


REPO = r"D:\Unreal_Project\project-temp"
OUT_FBX = REPO + r"\SourceArt\MapGen\Forest"
OUT_TEX = OUT_FBX + r"\Textures"


def export_all(version=2):
    for n, _, _ in (TREES if version == 1 else TREES_V2):
        export_fbx(n, OUT_FBX)


def _voronoi(n_px, cols, rows, seed, jitter=0.85, aspect=1.0, warp=None):
    """Tileable Voronoi on a torus. Cells on a cols x rows jittered grid; aspect > 1 stretches cells
    along image Y (up the trunk). Returns F1, F2 (in cell-width units) and the F1 cell id."""
    rng = np.random.default_rng(seed)
    ys, xs = np.mgrid[0:n_px, 0:n_px].astype(np.float32) / n_px
    if warp is not None:
        xs = (xs + warp[0]) % 1.0
        ys = (ys + warp[1]) % 1.0
    f1 = np.full((n_px, n_px), 9.0, np.float32)
    f2 = np.full((n_px, n_px), 9.0, np.float32)
    idx = np.zeros((n_px, n_px), np.int32)
    k = 0
    for j in range(rows):
        for i in range(cols):
            px = (i + 0.5 + rng.uniform(-0.5, 0.5) * jitter) / cols
            py = (j + 0.5 + rng.uniform(-0.5, 0.5) * jitter) / rows
            dx = np.abs(xs - px)
            dx = np.minimum(dx, 1 - dx) * cols
            dy = np.abs(ys - py)
            dy = np.minimum(dy, 1 - dy) * cols / aspect
            d = np.sqrt(dx * dx + dy * dy)
            closer = d < f1
            f2 = np.where(closer, f1, np.minimum(f2, d))
            idx = np.where(closer, k, idx)
            f1 = np.where(closer, d, f1)
            k += 1
    return f1, f2, idx


def build_bark_v2(name="BarkV2", bright=0.72, weathered=(0.40, 0.38, 0.35)):
    """Realistic conifer bark. The tube UVs are in metres; MI_Forest_BarkV2 uses Tiling 0.55, so one tile
    covers about 1.8 m and a plate is ~13 cm wide and ~60 cm tall.
    Irregular scaly plates, taller than wide, split by deep reddish-brown fissures; thin flaky
    layers on the plates; weathered grey tops; a few crusty lichen patches.
    name: texture set T_Forest_<name>_*. bright/weathered: overall brightness and the colour of the
    weathered plate tops (BarkV3 is the darker variant: bright=0.50, weathered=(0.30, 0.28, 0.26))."""
    global TEX_N, _fx, _fy
    TEX_N = 2048
    _fy = np.fft.fftfreq(TEX_N)[:, None]
    _fx = np.fft.fftfreq(TEX_N)[None, :]
    N = TEX_N
    rng = np.random.default_rng(7)

    # low-frequency warp only: plate edges meander but stay clean (no speckled fuzz)
    wx = 0.012 * noise(2.8, sy=3.0, seed=1)
    wy = 0.020 * noise(2.8, seed=3)
    # long plates: ~7 cm wide, ~30 cm tall
    f1, f2, cid = _voronoi(N, 14, 3, seed=11, aspect=4.5, warp=(wx, wy))
    edge = f2 - f1                                             # 0 on a fissure
    # long furrows running up the trunk that meander and merge (ridged noise stretched along Y)
    fn = noise(2.3, sy=6.0, seed=13)
    furrow = 1 - sstep(0.0, 0.10, np.abs(fn) / (3 * fn.std()))
    furrow *= sstep(-0.3, 0.5, noise(2.6, sy=3.0, seed=14))    # furrows come and go
    width = 0.08 + 0.08 * norm01(noise(2.6, sy=3.0, seed=5))   # fissures open and close
    fissure = np.maximum(1 - sstep(0.0, width, edge), furrow)  # 1 inside a fissure
    deep = np.maximum(1 - sstep(0.0, width * 0.4, edge), furrow * sstep(0.5, 1.0, furrow))

    # flaky scales: thin horizontal layers that peel at their lower edge
    g1, g2, sid = _voronoi(N, 20, 9, seed=12, aspect=2.2, warp=(wx * 1.3, wy * 1.3))
    scale_edge = 1 - sstep(0.0, 0.06, g2 - g1)

    cell_rand = rng.uniform(0, 1, 256).astype(np.float32)
    plate_lvl = cell_rand[cid % 256]                           # plates sit at different heights
    scale_lvl = cell_rand[(sid * 7 + 3) % 256]
    fibres = noise(1.4, sy=10.0, seed=6)                       # fine vertical fibres
    layers = noise(2.0, sx=6.0, seed=15)                       # horizontal flaking steps
    grain = noise(1.2, seed=8)
    blot = noise(2.8, seed=9)

    dome = 1 - np.clip(f1 / 0.8, 0, 1) ** 2
    h = (0.55 + 0.16 * plate_lvl + 0.16 * dome + 0.06 * scale_lvl
         - 0.08 * scale_edge + 0.03 * layers + 0.02 * fibres + 0.01 * grain)
    h = h * (1 - fissure) + (0.05 + 0.15 * (1 - deep)) * fissure
    h = norm01(h)

    plate = np.array([0.30, 0.25, 0.20])
    weathered = np.array(weathered)
    inner = np.array([0.30, 0.15, 0.09])                        # fresh reddish inner bark in the fissures
    dark = np.array([0.06, 0.045, 0.035])
    lichen_c = np.array([0.46, 0.49, 0.41])
    t_top = sstep(0.55, 0.9, h)[..., None]
    var = (0.85 + 0.3 * plate_lvl + 0.06 * grain)[..., None]
    col = (plate * (1 - t_top) + weathered * t_top) * var
    col *= (1 - 0.25 * scale_edge)[..., None]
    col *= (0.92 + 0.08 * norm01(layers))[..., None]
    col *= (0.94 + 0.06 * norm01(fibres))[..., None]
    fis = fissure[..., None]
    col = col * (1 - fis) + (inner * (1 - deep[..., None]) + dark * deep[..., None]) * fis
    lich = (sstep(1.5, 2.0, blot + 0.4 * noise(1.3, seed=10)) * (1 - fissure) * sstep(0.4, 0.7, h))[..., None]
    col = col * (1 - lich * 0.8) + lichen_c * lich * 0.8
    col *= (0.55 + 0.45 * sstep(0.0, 0.5, h))[..., None]       # cavity darkening
    col *= bright                                              # 0.72 matches the dark V1 bark / forest floor

    rough = np.clip(0.80 + 0.06 * plate_lvl + 0.10 * fissure + 0.05 * lich[..., 0] - 0.04 * t_top[..., 0], 0, 1)
    save_png("T_Forest_%s_BC" % name, col, OUT_TEX)
    save_png("T_Forest_%s_N" % name, normal_from_height(h, 16.0), OUT_TEX, False)
    save_png("T_Forest_%s_R" % name, rough, OUT_TEX, False)
    if name == "BarkV2":
        if bpy.data.materials.get("M_Bark_V2") is None:
            ensure_material("M_Bark_V2", (0.3, 0.25, 0.2), 0.85)
        preview_texture("M_Bark_V2", OUT_TEX + r"\T_Forest_BarkV2_BC.png")
