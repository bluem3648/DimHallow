"""Builds the cave module meshes (M grade, 40 m slot), 2026-12-24. One rock body, three dressings:
    Lv_Cave_M01 natural cave with traces of people    Lv_Cave_M02 abandoned mine    Lv_Cave_M03 beast den

The landscape cannot be dug below 0, so the cave is a hill of rock standing on the ground with tunnels through it. The floor
climbs from the mouths to a saddle (about 1.4 m) and drops again into the hall, which reads as going down into the earth.

Module space: origin = slot centre on the ground, main mouth on +X, second mouth on -Y. Every mesh sits at (0, 0, 0), yaw 0.
    SM_Cave_Shell      the rock: outside, tunnels, floor. Cut out of a signed distance field with OpenVDB. Collision is the mesh
                       itself (CTF_UseComplexAsSimple), like the shelter mound
    SM_Cave_Core       boxes that fill the inside of the rock. Never drawn; keeps the navmesh (and anything that slips through
                       the shell) out of the hollow between the tunnel walls and the outside
    SM_Cave_Dripstone  stalactites, stalagmites, fallen rocks (M01; M02 leaves them out)
    SM_Cave_Camp       somebody's last camp: bedroll, pack, dead lantern, tins (M01)
    SM_Cave_Timber     mine sets and the portal frame (M02)
    SM_Cave_Rails      narrow gauge track from the main mouth into the hall (M02)
    SM_Cave_Cart       ore cart on the track (M02)
    SM_Cave_Lantern    lantern hung from two of the sets, lit by a dim point light in the level (M02)
    SM_Cave_Roots      roots through the roof and walls (M03)
    SM_Cave_Bones      bones and skulls (M03, a few in M01 through SM_Cave_BonesFew)
    SM_Cave_Nest       ring of branches and straw in the hall (M03)

    D:/Blender/blender.exe -b --python SourceArt/MapGen/Cave/run_cave.py
All sizes are UE cm (UE +Y).
"""
import json
import math
import os
import random
import numpy as np

# ---------------------------------------------------------------- layout
# polyline points: x, y, floor z, half width, height
MAIN = [(2050, 60, -14, 230, 375), (1650, 60, 6, 215, 375), (1250, 170, 55, 190, 365), (800, 60, 115, 190, 365),
        (420, -60, 140, 210, 375)]
TO_HALL = [(420, -60, 140, 210, 375), (100, 150, 100, 200, 375), (-250, 330, 40, 270, 400)]
LOOP = [(420, -60, 140, 210, 375), (380, -520, 110, 185, 355), (120, -880, 60, 190, 355), (-330, -900, 45, 200, 365),
        (-760, -560, 45, 190, 365), (-760, 0, 30, 235, 390)]
BACK = [(-330, -900, 45, 200, 365), (-560, -1280, 25, 180, 355), (-600, -1650, 4, 195, 365), (-600, -2050, -14, 215, 365)]
NOOK = [(-820, 640, 30, 170, 345), (-1130, 860, 55, 215, 345)]
PATHS = {"MAIN": MAIN, "TO_HALL": TO_HALL, "LOOP": LOOP, "BACK": BACK, "NOOK": NOOK}
HALL = (-560, 330, 22, 560, 470, 455)      # x, y, floor, half x, half y, height
HILL_C, HILL_R, HILL_H = (-60, -20), (1830.0, 1820.0), 790.0
UPRIGHT = 205.0         # height above the floor up to which the tunnel walls do not close in
VOX = 16.0
LO, HI = np.array([-1960.0, -1960.0, -72.0]), np.array([1960.0, 1960.0, 920.0])


def _hash(ix, iy, iz, seed):
    n = (ix * 73856093) ^ (iy * 19349663) ^ (iz * 83492791) ^ (seed * 2654435)
    n = (n ^ (n >> 13)) * 1274126177 & 0x7FFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF).astype(np.float32) / 32767.5 - 1.0


def vnoise(x, y, z, size, seed):
    """Smooth value noise, about -1..1, lattice of `size` cm"""
    x, y, z = np.broadcast_arrays(np.asarray(x, np.float64) / size, np.asarray(y, np.float64) / size, np.asarray(z, np.float64) / size)
    i, j, k = np.floor(x).astype(np.int64), np.floor(y).astype(np.int64), np.floor(z).astype(np.int64)
    fx, fy, fz = x - i, y - j, z - k
    fx, fy, fz = (f * f * (3 - 2 * f) for f in (fx, fy, fz))
    out = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                w = (fx if a else 1 - fx) * (fy if b else 1 - fy) * (fz if c else 1 - fz)
                out = out + w * _hash(i + a, j + b, k + c, seed)
    return out


def _segments():
    for pts in PATHS.values():
        for a, b in zip(pts, pts[1:]):
            yield a, b


def _near(x, y, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = np.clip(((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(x - a[0] - t * dx, y - a[1] - t * dy), [a[i] + t * (b[i] - a[i]) for i in (2, 3, 4)]


def floor_h(x, y):
    """Floor height, blended between the passages that are close by"""
    x, y = np.asarray(x, np.float64), np.asarray(y, np.float64)
    num = den = 0.0
    for a, b in _segments():
        d, (f, w, h) = _near(x, y, a, b)
        k = 1.0 / (np.maximum(d, 25.0) / w) ** 4
        num, den = num + k * f, den + k
    d = np.maximum(np.hypot((x - HALL[0]) / HALL[3], (y - HALL[1]) / HALL[4]), 0.12)
    k = 1.0 / d ** 4
    num, den = num + k * HALL[2], den + k
    bumps = 5.0 * vnoise(x, y, 0.0, 170, 3) + 2.0 * vnoise(x, y, 0.0, 60, 4)
    return num / den + bumps


def _smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def air(x, y, z, rough=True):
    """Signed distance (roughly) to the open space: negative in the tunnels"""
    F = floor_h(x, y)
    zz = np.maximum(z - F, 0.0)
    d = None
    for a, b in _segments():
        dist, (f, w, h) = _near(x, y, a, b)
        # walls stand upright above head height, then close into the roof
        q = np.sqrt((dist / w) ** 2.0 + (np.maximum(zz - UPRIGHT, 0) / (h - UPRIGHT)) ** 2.0)
        s = (q - 1) * np.minimum(w, h * 0.7)
        d = s if d is None else _smin(d, s, 60.0)
    q = np.sqrt(((x - HALL[0]) / HALL[3]) ** 2 + ((y - HALL[1]) / HALL[4]) ** 2 + (np.maximum(zz - UPRIGHT, 0) / (HALL[5] - UPRIGHT)) ** 2)
    d = _smin(d, (q - 1) * 400.0, 80.0)
    if rough:
        # No overhang up to head height: a character that climbs a slope with its shoulder under one gets stuck, because the
        # engine then slides it along the floor instead of the wall (UCharacterMovementComponent::SlideAlongSurface).
        # So the noise below that height is the one at that height, and the walls step back
        # upwards in worn beds
        d = d + rock_noise(x, y, np.maximum(z, F + UPRIGHT), 1.0) * np.clip((zz - UPRIGHT) / 100, 0.4, 1.0)
        s = np.clip((UPRIGHT + 20 - zz) / 72.0 + 0.45 * vnoise(x, y, 0.0, 190, 31), 0, 3)
        g = s - np.floor(s)
        d = d + 11.0 * (np.floor(s) + np.clip(g / 0.3, 0, 1)) - 14.0
        # upright ribs and clefts, the same at every height
        d = d + 13 * (1 - 2 * np.abs(vnoise(x, y, 0.0, 95, 32))) * np.clip((330 - zz) / 100, 0, 1)
    return np.maximum(d, F - z)


def rock_noise(x, y, z, amp):
    """Beds and broken ledges: value noise squashed in Z, plus creases"""
    n = 26 * vnoise(x, y, z * 1.6, 210, 11) + 17 * (1 - 2 * np.abs(vnoise(x, y, z * 2.2, 120, 12)))
    # beds: the rock breaks back in steps that dip gently across the hill
    bed = (z + 0.10 * x - 0.06 * y + 26 * vnoise(x, y, z, 260, 14)) / 74.0
    bed = bed - np.floor(bed)
    n = n + 15 * (np.minimum(bed / 0.8, (1 - bed) / 0.2) - 0.5)
    return amp * (n + 7 * vnoise(x, y, z * 1.4, 48, 13))


def hill_h(x, y):
    """Top of the rock"""
    u = (np.abs((x - HILL_C[0]) / HILL_R[0]) ** 3 + np.abs((y - HILL_C[1]) / HILL_R[1]) ** 3) ** (1 / 3)
    u = u * (1 + 0.05 * vnoise(x, y, 0.0, 700, 21)) + 0.035 * (1 - 2 * np.abs(vnoise(x, y, 0.0, 330, 24)))
    t = np.clip((1 - u) / 0.42, -0.4, 1)
    rise = np.where(t > 0, 1 - (1 - np.maximum(t, 0)) ** 2.2, t * 2.2)
    h = HILL_H * rise * (1 + 0.16 * vnoise(x, y, 0.0, 560, 22)) + 34 * vnoise(x, y, 0.0, 230, 23) * np.clip(t * 4, 0, 1)
    # crags: the slope climbs in ledges about 1.7 m high
    s = (h + 60 * vnoise(x, y, 0.0, 420, 25)) / 170.0
    f = s - np.floor(s)
    step = (np.floor(s) + np.clip((f - 0.18) / 0.55, 0, 1) ** 1.5) * 170.0 - 60 * vnoise(x, y, 0.0, 420, 25)
    return np.where(h > 40, h + 0.6 * (step - h) * np.clip((h - 40) / 120, 0, 1), h)


def rock(x, y, z):
    """Signed distance (roughly) of the finished rock: negative inside"""
    out = (z - hill_h(x, y)) * 0.62 + rock_noise(x, y, z, 1.25)
    return np.maximum(out, -air(x, y, z))


_grid = {}


def grid():
    """Samples the rock once"""
    if not _grid:
        n = np.round((HI - LO) / VOX).astype(int) + 1
        ax = [LO[i] + VOX * np.arange(n[i]) for i in range(3)]
        X, Y = np.meshgrid(ax[0], ax[1], indexing="ij")
        V = np.empty(tuple(n), np.float32)
        for k, z in enumerate(ax[2]):
            V[:, :, k] = rock(X, Y, np.full_like(X, z))
        V[:, :, 0] = np.maximum(V[:, :, 0], 4.0)      # closed underneath, below the ground
        for i in (0, -1):
            V[i, :, :] = np.maximum(V[i, :, :], 4.0)
            V[:, i, :] = np.maximum(V[:, i, :], 4.0)
        _grid.update(V=V, ax=ax)
    return _grid["V"], _grid["ax"]


def sample(p):
    V, _ = grid()
    q = (np.asarray(p) - LO) / VOX
    i = np.clip(np.floor(q).astype(int), 0, np.array(V.shape) - 2)
    f = q - i
    r = 0.0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                r += (f[0] if a else 1 - f[0]) * (f[1] if b else 1 - f[1]) * (f[2] if c else 1 - f[2]) * V[i[0] + a, i[1] + b, i[2] + c]
    return float(r)


def cast(p, d, far=900.0):
    """Marches from open air at p along d to the rock. None if nothing is hit"""
    p, d = np.array(p, float), np.array(d, float)
    d /= np.linalg.norm(d)
    s = 0.0
    while s < far:
        if sample(p + d * s) <= 0:
            return p + d * s
        s += 4.0
    return None


def ground(x, y):
    """Real floor height at a spot in the tunnels"""
    h = cast((x, y, float(floor_h(x, y)) + 120), (0, 0, -1))
    return float(h[2]) if h is not None else float(floor_h(x, y))


def is_open(x, y, r=0.0):
    f = float(floor_h(x, y))
    return all(sample((x + r * math.cos(a), y + r * math.sin(a), f + 90)) > 0 for a in np.linspace(0, 2 * math.pi, 9))


# ---------------------------------------------------------------- the rock
def build_shell(tris=60000):
    import bpy
    import openvdb as vdb
    V, _ = grid()
    g = vdb.FloatGrid(background=60.0)
    g.copyFromArray(np.clip(V, -60, 60))
    pts, _t, quads = g.convertToPolygons(isovalue=0.0, adaptivity=0.0)
    P = LO + pts.astype(np.float64) * VOX
    me = bpy.data.meshes.new("SM_Cave_Shell")
    me.from_pydata([(p[0] / 100, -p[1] / 100, p[2] / 100) for p in P], [], [tuple(int(i) for i in q) for q in quads])
    ob = bpy.data.objects.new("SM_Cave_Shell", me)
    bpy.context.scene.collection.objects.link(ob)
    bm = bmesh.new()
    bm.from_mesh(me)
    # loose crumbs (bits the noise cut free) go
    seen, keep = set(), []
    for v in bm.verts:
        if v in seen:
            continue
        st, isl = [v], []
        seen.add(v)
        while st:
            w = st.pop()
            isl.append(w)
            for e in w.link_edges:
                o = e.other_vert(w)
                if o not in seen:
                    seen.add(o)
                    st.append(o)
        keep.append(isl)
    keep.sort(key=len, reverse=True)
    for isl in keep[1:]:
        bmesh.ops.delete(bm, geom=isl, context="VERTS")
    print("CAVE islands removed", [len(i) for i in keep[1:]][:12])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    mod = ob.modifiers.new("Dec", "DECIMATE")
    mod.ratio = min(1.0, tris / (2.0 * len(quads)))
    bpy.ops.object.modifier_apply(modifier="Dec")
    for m in ("M_RockOut", "M_RockIn", "M_Floor"):
        me.materials.append(bpy.data.materials.get(m) or ensure_material(m))
    uv = me.uv_layers.new(name="UVMap")
    C = np.array([p.center for p in me.polygons]) * (100, -100, 100)
    N = np.array([p.normal for p in me.polygons]) * (1, -1, 1)
    inside = (air(C[:, 0], C[:, 1], C[:, 2], rough=False) < 75) & (hill_h(C[:, 0], C[:, 1]) - C[:, 2] > 60)
    fl = inside & (N[:, 2] > 0.72) & (C[:, 2] - floor_h(C[:, 0], C[:, 1]) < 30)
    # the dirt runs out of the mouths a little way
    apron = (air(C[:, 0], C[:, 1], C[:, 2], rough=False) < 40) & (N[:, 2] > 0.72) & (C[:, 2] < 60)
    mi = np.where(fl | apron, 2, np.where(inside, 1, 0))
    for p, m, n in zip(me.polygons, mi, N):
        p.material_index = int(m)
        p.use_smooth = True
        a = max(range(3), key=lambda i: abs(n[i]))
        for li in p.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co
            q = (c.x, -c.y, c.z)
            uv.data[li].uv = (q[0], q[1]) if a == 2 else ((q[1], q[2]) if a == 0 else (q[0], q[2]))
    print("CAVE shell tris", len(me.polygons), "faces out/in/floor", [(mi == i).sum() for i in range(3)])
    return ob


CORE = []


def build_core():
    """Boxes behind every surface: fine ones where the ground could carry a navmesh (the gap left along a wall must stay
    narrower than a walker, 70 cm), coarse ones above. Goes to cave_layout.json for the UE import"""
    CORE.clear()
    _fill(48.0, 0.0, 192.0, 64.0, -6.0)
    _fill(96.0, 192.0, 768.0, 96.0, -18.0)
    print("CAVE core boxes", len(CORE))
    b = Builder("SM_Cave_Core", ["M_RockIn"])
    b.box((-60, 1300, 100), (60, 60, 60), "M_RockIn")       # something to import, buried in the rock
    return b.finish()


def _fill(cell, base, top, dz, skin):
    V, ax = grid()
    nx, ny = int((HI[0] - LO[0]) / cell), int((HI[1] - LO[1]) / cell)
    nz = int((top - base) / dz)
    st = int(cell / VOX)
    solid = np.zeros((nx, ny, nz), bool)
    k0 = int(round((base - LO[2]) / VOX))
    dk = int(dz / VOX)
    for i in range(nx):
        for j in range(ny):
            for k in range(nz):
                s = V[i * st:(i + 1) * st + 1, j * st:(j + 1) * st + 1, k0 + k * dk:k0 + (k + 1) * dk + 1]
                solid[i, j, k] = s.size > 0 and s.max() < skin
    left = solid.copy()
    while left.any():
        i, j, k = np.argwhere(left)[0]
        a, b, c = i + 1, j + 1, k + 1
        # a box is hollow to the navmesh builder, so none may be tall enough to stand in (agent height 144)
        while c < nz and (c + 1 - k) * dz <= 130 and left[i, j, c]:
            c += 1
        while b < ny and left[i, b, k:c].all():
            b += 1
        while a < nx and left[a, j:b, k:c].all():
            a += 1
        left[i:a, j:b, k:c] = False
        lo = (LO[0] + i * cell, LO[1] + j * cell, base + k * dz)
        hi = (LO[0] + a * cell, LO[1] + b * cell, base + c * dz)
        CORE.append([[(lo[q] + hi[q]) / 2 for q in range(3)], [hi[q] - lo[q] for q in range(3)]])


# ---------------------------------------------------------------- dressing helpers
BOXES = {}      # simple collision per mesh: [[centre], [size], [pitch, yaw, roll]]


def _box(name, c, d, rot=(0, 0, 0)):
    BOXES.setdefault(name, []).append([list(map(float, c)), list(map(float, d)), list(map(float, rot))])


def path_pts(pts, step):
    """Even steps along a polyline smoothed at its corners: (x, y, yaw)"""
    P = np.array([p[:2] for p in pts], float)
    Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]])
    out = []
    for i in range(1, len(Q) - 2):
        for t in np.linspace(0, 1, 40, endpoint=False):
            a, b, c, d = Q[i - 1], Q[i], Q[i + 1], Q[i + 2]
            out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out.append(P[-1])
    out = np.array(out)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(out, axis=0), axis=1))])
    r = []
    for q in np.arange(0, s[-1], step):
        x, y = np.interp(q, s, out[:, 0]), np.interp(q, s, out[:, 1])
        x2, y2 = np.interp(min(q + 8, s[-1]), s, out[:, 0]), np.interp(min(q + 8, s[-1]), s, out[:, 1])
        x1, y1 = np.interp(max(q - 8, 0), s, out[:, 0]), np.interp(max(q - 8, 0), s, out[:, 1])
        r.append((float(x), float(y), math.degrees(math.atan2(y2 - y1, x2 - x1))))
    return r


def walk_dist(x, y):
    """Distance to the middle of the closest passage, to keep the way clear"""
    d = min(float(_near(x, y, a, b)[0]) for a, b in _segments())
    # the hall is walked all over except along its walls
    q = math.hypot((x - HALL[0]) / HALL[3], (y - HALL[1]) / HALL[4])
    return min(d, 100.0) if q < 0.84 else d


def build_dripstone(rnd):
    b = Builder("SM_Cave_Dripstone", ["M_Drip", "M_RockIn"])
    n = 0
    spots = []
    for _ in range(5000):
        if n >= 95:
            break
        hall = rnd.random() < 0.6
        if hall:
            a, r = rnd.uniform(0, 2 * math.pi), math.sqrt(rnd.random()) * 0.95
            x, y = HALL[0] + HALL[3] * r * math.cos(a), HALL[1] + HALL[4] * r * math.sin(a)
        else:
            p, q = rnd.choice(list(_segments()))
            t = rnd.random()
            x, y = (p[i] + t * (q[i] - p[i]) + rnd.uniform(-190, 190) for i in (0, 1))
        if not is_open(x, y) or abs(x) > 1450 or y < -1400 or any(math.hypot(x - u, y - v) < 26 for u, v in spots):
            continue
        g = ground(x, y)
        top = cast((x, y, g + 120), (0, 0, 1))
        if top is None:
            continue
        room = top[2] - g
        # hanging ones stay above everyone's head (3 m), standing ones off the walking line
        L = min(rnd.uniform(25, 150) * (1.2 if hall else 0.7), room - 300)
        if L > 14:
            r = L * rnd.uniform(0.10, 0.17) + 3
            k, ex, ey = 10, rnd.uniform(-4, 4), rnd.uniform(-4, 4)
            pts = [(x + ex * (i / k) ** 2, y + ey * (i / k) ** 2, top[2] + 14 - (L + 14) * i / k) for i in range(k + 1)]
            wob = [rnd.uniform(0.9, 1.12) for _i in range(k + 1)]
            b.tube(pts, [wob[i] * r * (1 - i / k) ** 1.1 + 0.8 for i in range(k + 1)], "M_Drip", seg=10, ring_scale=lambda i, a: 1 + 0.10 * math.sin(3 * a + 0.5 * i))
            spots.append((x, y))
            n += 1
        if walk_dist(x, y) > 150 and rnd.random() < 0.8 and (hall or walk_dist(x, y) > 165) :
            H = rnd.uniform(25, 120)
            r = H * rnd.uniform(0.14, 0.22) + 6
            k, ex, ey = 9, rnd.uniform(-5, 5), rnd.uniform(-5, 5)
            pts = [(x + ex * (i / k) ** 2, y + ey * (i / k) ** 2, g - 12 + (H + 12) * i / k) for i in range(k + 1)]
            wob = [rnd.uniform(0.9, 1.12) for _i in range(k + 1)]
            b.tube(pts, [wob[i] * r * (1 + 0.5 * max(0, 1 - i / 2)) * (1 - i / (k + 0.7)) ** 0.75 for i in range(k + 1)], "M_Drip", seg=11, ring_scale=lambda i, a: 1 + 0.09 * math.sin(4 * a + 0.6 * i))
            if H > 45:
                _box("SM_Cave_Dripstone", (x, y, g + H * 0.4), (r * 1.5, r * 1.5, H * 0.8))
            spots.append((x, y))
            n += 1
    # broken rock along the foot of the walls
    m = 0
    for _ in range(9000):
        if m >= 130:
            break
        p, q = rnd.choice(list(_segments()))
        t = rnd.random()
        x, y = (p[i] + t * (q[i] - p[i]) + rnd.uniform(-500, 500) for i in (0, 1))
        if not is_open(x, y) or is_open(x, y, 75) or walk_dist(x, y) < 130 or x > 1600 or y < -1600:
            continue
        s = rnd.uniform(8, 30)
        pts = [tuple(s * c * rnd.uniform(0.7, 1.1) for c in v) for v in
               [(1, 0, 0), (-1, 0.2, 0), (0, 1, 0.1), (0.1, -1, 0), (0.5, 0.5, 0.7), (-0.6, 0.4, 0.6), (0.3, -0.6, 0.65), (-0.4, -0.5, 0.5),
                (0.6, 0.6, -0.5), (-0.6, -0.6, -0.5)]]
        b.hull(pts, "M_RockIn", c=(x, y, ground(x, y) + s * 0.25), rot=(rnd.uniform(-20, 20), rnd.uniform(0, 360), 0))
        m += 1
    print("CAVE dripstone", n, "rocks", m)
    return b.finish(smooth=40)


CAMP = (-930, 560)


def build_camp(rnd):
    b = Builder("SM_Cave_Camp", ["M_Cloth", "M_Canvas", "M_Metal", "M_Rust", "M_Leather", "M_Glass"])
    cx, cy = CAMP
    # bedroll, half thrown open
    for i in range(9):
        x = cx - 90 + i * 21
        g = ground(x, cy)
        b.round_box((x, cy + 3 * math.sin(i), g + 5), (25, 68 - (8 if i > 6 else 0), 10 + rnd.uniform(-1, 2)), "M_Cloth", r=5, rot=(0, rnd.uniform(-3, 3), 0))
    b.round_box((cx + 40, cy + 26, ground(cx + 40, cy + 26) + 13), (95, 34, 9), "M_Cloth", r=4, rot=(4, 14, 8))
    b.round_box((cx - 104, cy, ground(cx - 104, cy) + 9), (26, 44, 15), "M_Canvas", r=7, rot=(0, 5, 0))
    # pack slumped over
    px, py = cx - 60, cy + 95
    g = ground(px, py)
    b.round_box((px, py, g + 18), (52, 36, 36), "M_Canvas", r=11, rot=(0, 30, 12))
    b.round_box((px + 18, py - 20, g + 13), (24, 18, 24), "M_Canvas", r=6, rot=(0, 30, 0))
    for s in (-9, 9):
        b.tube([(px + s, py - 22, g + 34), (px + s * 1.4, py - 34, g + 16), (px + s * 2, py - 46, g + 2)], [1.6] * 3, "M_Leather", seg=5)
    _box("SM_Cave_Camp", (px, py, g + 18), (50, 38, 36), (0, 30, 0))
    # storm lantern on its side, long dead
    lx, ly = cx + 70, cy - 62
    g = ground(lx, ly)
    b.cyl((lx, ly, g + 9), 8, 7, "X", "M_Rust", seg=14, rot=(0, 25, 0), jitter=0)
    b.cyl((lx + 13, ly + 6, g + 9), 6.0, 17, "X", "M_Glass", seg=14, rot=(0, 25, 0), jitter=0)
    b.cyl((lx + 24, ly + 11, g + 9), 7, 5, "X", "M_Rust", seg=14, rot=(0, 25, 0), jitter=0, taper=0.6)
    b.torus((lx + 14, ly + 6, g + 9), 15, 0.5, "M_Metal", seg=18, ring=5, rot=(0, 25, 80))
    for _ in range(9):
        x, y = cx + rnd.uniform(20, 170), cy - rnd.uniform(40, 150)
        b.cyl((x, y, ground(x, y) + 3.6), 3.7, 10, "X", rnd.choice(["M_Metal", "M_Rust"]), seg=12, rot=(0, rnd.uniform(0, 360), 0), jitter=0.02)
    # tally scratched at the wall is left for a decal; a tarp folded by the bed
    b.round_box((cx - 20, cy + 110, ground(cx - 20, cy + 110) + 5), (44, 34, 10), "M_Canvas", r=3, rot=(0, -12, 0))
    return b.finish(smooth=40)


def frames():
    """Where the mine sets stand: x, y, yaw, half width, height above the floor"""
    out = []
    for pts, step, skip in ((MAIN, 290, 1), (TO_HALL[:-1], 260, 1), (LOOP[:-1], 330, 1), (BACK[1:], 320, 0)):
        for i, (x, y, yaw) in enumerate(path_pts(pts, step)):
            if i < skip or math.hypot((x - HALL[0]) / HALL[3], (y - HALL[1]) / HALL[4]) < 1.0:
                continue
            if abs(x) > 1640 or y < -1640 or math.hypot(x - 420, y + 60) < 260 or math.hypot(x + 330, y + 900) < 210:
                continue
            if any(math.hypot(x - o[0], y - o[1]) < 190 for o in out):
                continue
            out.append((x, y, yaw))
    return out


def build_timber(rnd):
    name = "SM_Cave_Timber"
    b = Builder(name, ["M_Timber", "M_Plank", "M_Iron"])
    n = 0
    for x, y, yaw in frames():
        a = math.radians(yaw + 90)
        ux, uy = math.cos(a), math.sin(a)
        g0 = ground(x, y)
        side = []
        for s in (-1, 1):
            h = cast((x, y, g0 + 60), (s * ux, s * uy, 0), 420)
            side.append(min(220.0, (math.hypot(h[0] - x, h[1] - y) if h is not None else 220.0) - 4))
        if min(side) < 125:
            continue
        up = [cast((x + s * ux * w * 0.8, y + s * uy * w * 0.8, g0 + 60), (0, 0, 1)) for s, w in ((-1, side[0]), (1, side[1]), (0, 0))]
        H = min([(u[2] - g0) for u in up if u is not None] + [340]) - 6
        H = max(292.0, min(H, 325.0))          # the cap may bite into the rock, never hang below 2.7 m (the biggest monster is 2.55 m)
        lean = rnd.uniform(-2.5, 2.5)
        tops = []
        for s, w in ((-1, side[0]), (1, side[1])):
            fx, fy = x + s * ux * w, y + s * uy * w
            tx, ty = x + s * ux * (w - 14) + rnd.uniform(-4, 4), y + s * uy * (w - 14) + rnd.uniform(-4, 4)
            g = min(ground(fx - s * ux * 12, fy - s * uy * 12), g0 + 40)
            r = rnd.uniform(9.5, 12)
            b.tube([(fx, fy, g - 12), ((fx + tx) / 2 + rnd.uniform(-2, 2), (fy + ty) / 2, (g + g0 + H) / 2), (tx, ty, g0 + H - 22)], [r * 1.08, r, r * 0.95],
                   "M_Timber", seg=10, cap_start=True)
            _box(name, ((fx + tx) / 2, (fy + ty) / 2, g0 + H / 2 - 10), (24, 24, H), (0, yaw, 0))
            tops.append((tx, ty))
        w = side[0] + side[1]
        ext = 16
        p0 = (x - ux * (side[0] + ext), y - uy * (side[0] + ext), g0 + H - 10 + lean)
        p1 = (x + ux * (side[1] + ext), y + uy * (side[1] + ext), g0 + H - 10 - lean)
        m = tuple((p0[i] + p1[i]) / 2 - (4 if i == 2 else 0) for i in range(3))
        b.tube([p0, m, p1], [12.5, 12, 12.5], "M_Timber", seg=10, cap_start=True)
        _box(name, (m[0], m[1], m[2] + 3), (24, w + 2 * ext, 24), (0, yaw, 0))
        # lagging boards over the cap
        for k in range(rnd.randint(2, 4)):
            t = rnd.uniform(-0.8, 0.8)
            c = (x + ux * t * w / 2, y + uy * t * w / 2, g0 + H + 6)
            b.box(c, (rnd.uniform(120, 190), 17, 3.2), "M_Plank", rot=(rnd.uniform(-2, 2), yaw + rnd.uniform(-4, 4), 0))
        for tx, ty in tops:
            b.box((tx, ty, g0 + H - 24), (30, 5, 5), "M_Iron", rot=(0, yaw, 0))
        if n in (2, 6):
            LAMPS.append([x, y, g0 + H - 24, yaw])
        n += 1
    # a set that has given way: post on the floor against the wall by the back way out
    x, y = -690, -390
    g = ground(x, y)
    b.tube([(x - 120, y - 60, g + 8), (x + 20, y - 120, g + 10)], [10, 10], "M_Timber", seg=10, cap_start=True)
    print("CAVE timber sets", n, "of", len(frames()))
    return b.finish(smooth=40)


LAMPS = []


def build_lantern(rnd):
    """Miner's lantern on a hook. Origin at the hook; the flame is 34 cm below. Hangs from two of the mine sets"""
    b = Builder("SM_Cave_Lantern", ["M_Rust", "M_Iron", "M_Bulb"])
    b.tube([(0, 0, 0), (2.5, 0, -4), (0, 0, -9)], [0.5] * 3, "M_Iron", seg=6)
    b.torus((0, 0, -14), 5, 0.35, "M_Iron", seg=16, ring=5, rot=(0, 0, 90))
    b.lathe([(0, -17), (3, -18), (4, -21), (7.5, -25), (7.5, -26.5), (0, -26.5)], "M_Rust", seg=18)
    b.lathe([(0, -44), (8.5, -44), (8.5, -51), (7.5, -52), (0, -52)], "M_Rust", seg=18)
    b.lathe([(0, -30), (1.6, -33), (2.0, -37), (1.2, -41), (0, -43)], "M_Bulb", seg=10)
    for i in range(6):
        a = math.pi * i / 3
        b.cyl((6.6 * math.cos(a), 6.6 * math.sin(a), -35.5), 0.35, 19, "Z", "M_Iron", seg=5, jitter=0)
    return b.finish(smooth=40)


GAUGE = 62.0


def rail_path():
    return path_pts([MAIN[1], MAIN[2], MAIN[3], MAIN[4], TO_HALL[1], (-230, 300, 0, 0, 0), (-560, 250, 0, 0, 0)], 25)


def build_rails(rnd):
    b = Builder("SM_Cave_Rails", ["M_Plank", "M_Rail"])
    P = rail_path()
    zs = np.array([ground(x, y) for x, y, _ in P])
    for _ in range(4):
        zs[1:-1] = (zs[:-2] + 2 * zs[1:-1] + zs[2:]) / 4
    for i, ((x, y, yaw), z) in enumerate(zip(P, zs)):
        if i % 3 == 0 and rnd.random() > 0.06:
            b.box((x, y, z + 1.5), (15, GAUGE + rnd.uniform(34, 48), 8), "M_Plank", rot=(0, yaw + rnd.uniform(-4, 4), rnd.uniform(-1.5, 1.5)))
    for s in (-1, 1):
        for i in range(len(P) - 1):
            (x0, y0, a0), (x1, y1, a1) = P[i], P[i + 1]
            q = []
            for x, y, a, z in ((x0, y0, a0, zs[i]), (x1, y1, a1, zs[i + 1])):
                r = math.radians(a + 90)
                q.append((x + s * GAUGE / 2 * math.cos(r), y + s * GAUGE / 2 * math.sin(r), z))
            d = math.dist(q[0], q[1])
            yaw = math.degrees(math.atan2(q[1][1] - q[0][1], q[1][0] - q[0][0]))
            pit = math.degrees(math.asin((q[1][2] - q[0][2]) / d))
            c = [(q[0][k] + q[1][k]) / 2 for k in range(3)]
            b.box((c[0], c[1], c[2] + 9), (d + 0.6, 2.4, 7), "M_Rail", rot=(pit, yaw, 0))
            b.box((c[0], c[1], c[2] + 13), (d + 0.6, 4.6, 2), "M_Rail", rot=(pit, yaw, 0))
    # buffer at the end of the track
    x, y, yaw = P[-1]
    b.box((x, y, zs[-1] + 20), (18, 120, 18), "M_Plank", rot=(0, yaw, 0))
    _box("SM_Cave_Rails", (x, y, zs[-1] + 18), (18, 120, 24), (0, yaw, 0))
    return b.finish()


CART = None


def build_cart(rnd):
    """Ore tub, wheels on the rails. Built round its own origin; cave_layout.json says where it stands"""
    global CART
    name = "SM_Cave_Cart"
    b = Builder(name, ["M_Rust", "M_Iron", "M_Ore"])
    L, W, z0, z1 = 118.0, 74.0, 34.0, 96.0
    t = 2.0
    b.chamfer_box((0, 0, z0), (L * 0.8, W * 0.8, 6), "M_Iron", bev=1)
    for s in (-1, 1):
        b.box((0, s * (W / 2 - 3), (z0 + z1) / 2), (L, t, z1 - z0 + 3), "M_Rust", rot=(0, 0, -s * 7))
        b.box((s * (L / 2 - 3), 0, (z0 + z1) / 2), (t, W, z1 - z0 + 3), "M_Rust", rot=(-s * 7 if s < 0 else -7, 0, 0))
        b.box((0, s * (W / 2 + 1), z1), (L + 10, 5, 5), "M_Iron")
        b.box((s * (L / 2 + 2), 0, z1), (5, W + 6, 5), "M_Iron")
        for x in (-30, 30):
            b.box((x, s * (W / 2 - 1), 66), (5, 4, 60), "M_Iron", rot=(0, 0, -s * 7))
            b.cyl((x, s * GAUGE / 2, 28), 14, 5, "Y", "M_Iron", seg=18, jitter=0)
            b.cyl((x, s * (GAUGE / 2 - 4), 28), 17, 2, "Y", "M_Iron", seg=18, jitter=0)
    for x in (-30, 30):
        b.cyl((x, 0, 28), 3, GAUGE + 14, "Y", "M_Iron", seg=8, jitter=0)
    b.mound((0, 0, 70), 52, 31, 24, "M_Ore", rnd, seg=18, rings=5, rough=0.2)
    for _ in range(26):
        s = rnd.uniform(4, 9)
        b.hull([(s, 0, 0), (-s, 0, 0.2 * s), (0, s, 0), (0, -s, 0), (0.4 * s, 0.3 * s, 0.8 * s), (-0.4 * s, -0.2 * s, -0.7 * s)], "M_Ore",
               c=(rnd.uniform(-44, 44), rnd.uniform(-24, 24), rnd.uniform(86, 93)), rot=(rnd.uniform(-40, 40), rnd.uniform(0, 360), 0))
    _box(name, (0, 0, 57), (L + 6, W + 6, 84))
    P = rail_path()
    x, y, yaw = P[-10]
    CART = [x, y, ground(x, y) + 0.0, yaw]
    return b.finish(smooth=35)


def build_roots(rnd):
    b = Builder("SM_Cave_Roots", ["M_Root"])
    n = 0
    for _ in range(3000):
        if n >= 85:
            break
        if rnd.random() < 0.4:
            a, r = rnd.uniform(0, 2 * math.pi), math.sqrt(rnd.random()) * 0.95
            x, y = HALL[0] + HALL[3] * r * math.cos(a), HALL[1] + HALL[4] * r * math.sin(a)
        else:
            p, q = rnd.choice(list(_segments()))
            t = rnd.random()
            x, y = (p[i] + t * (q[i] - p[i]) + rnd.uniform(-200, 200) for i in (0, 1))
        if not is_open(x, y) or abs(x) > 1650 or y < -1650:
            continue
        g = ground(x, y)
        top = cast((x, y, g + 120), (0, 0, 1))
        if top is None:
            continue
        # over the way they stop above head height, along the walls they reach down
        low = 235 if walk_dist(x, y) < 130 else 30
        L = min(rnd.uniform(60, 260), top[2] - g - low)
        if L < 25:
            continue
        for _k in range(rnd.randint(1, 4)):
            px, py, pz = x + rnd.uniform(-18, 18), y + rnd.uniform(-18, 18), top[2] + 16
            pts, dx, dy = [(px, py, pz)], rnd.uniform(-9, 9), rnd.uniform(-9, 9)
            m = 7
            for i in range(m):
                dx, dy = dx * 0.6 + rnd.uniform(-9, 9), dy * 0.6 + rnd.uniform(-9, 9)
                px, py, pz = px + dx, py + dy, pz - (L + 16) / m
                pts.append((px, py, pz))
            r = rnd.uniform(1.2, 4.5)
            b.tube(pts, [r * (1 - i / m) + 0.35 for i in range(m + 1)], "M_Root", seg=6)
        n += 1
    # thick ones crawling down the walls
    for _ in range(26):
        p, q = rnd.choice(list(_segments())[1:-1])
        t = rnd.random()
        x, y = p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])
        a = rnd.uniform(0, 2 * math.pi)
        g = ground(x, y)
        pts = []
        da = 0.0
        for i in range(18):
            da = da * 0.7 + rnd.uniform(-0.022, 0.022)
            a += da
            h = cast((x, y, g + 8 + 15 * i), (math.cos(a), math.sin(a), 0), 330)
            if h is not None:
                pts.append(tuple(h))
        if len(pts) > 9:
            r = rnd.uniform(5, 10)
            b.tube(pts[::-1], [r * (1 - 0.7 * i / len(pts)) for i in range(len(pts))], "M_Root", seg=7)
    print("CAVE roots", n)
    return b.finish(smooth=50)


def _bone(b, x, y, z, yaw, L, r, pitch=0):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    dz = math.sin(math.radians(pitch)) * L / 2
    p = [(x + c * L * t, y + s * L * t, z + 2 * dz * t + 0.04 * L * (0.25 - t * t)) for t in (-0.5, -0.4, -0.2, 0.2, 0.4, 0.5)]
    b.tube(p, [r * 1.5, r * 1.6, r * 0.9, r * 0.85, r * 1.6, r * 1.5], "M_Bone", seg=8, cap_start=True)


def _skull(b, x, y, z, yaw, s=1.0, antler=False):
    """Deer skull lying on its jaw"""
    R = lambda u, v, w: (x + s * (u * math.cos(yaw) - v * math.sin(yaw)), y + s * (u * math.sin(yaw) + v * math.cos(yaw)), z + s * w)
    b.tube([R(-12, 0, 10), R(-7, 0, 11), R(0, 0, 10.5), R(9, 0, 8), R(18, 0, 6), R(25, 0, 5)], [s * r for r in (3.5, 6.5, 6.8, 4.6, 3.4, 2.2)], "M_Bone", seg=12, cap_start=True)
    for v in (-1, 1):
        b.tube([R(1, v * 5.0, 11.5), R(1.5, v * 7.4, 11.5)], [s * 2.6, s * 2.2], "M_Dark", seg=9)
        b.tube([R(-8, v * 5, 3), R(4, v * 4, 2), R(17, v * 1.6, 2)], [s * 1.6, s * 1.4, s * 0.9], "M_Bone", seg=6, cap_start=True)
        if antler:
            b.tube([R(-7, v * 4, 15), R(-14, v * 14, 30), R(-10, v * 24, 48), R(2, v * 27, 62)], [s * r for r in (2, 1.7, 1.3, 0.5)], "M_Bone", seg=7)
            b.tube([R(-14, v * 14, 30), R(0, v * 16, 38), R(8, v * 17, 46)], [s * 1.3, s * 0.9, s * 0.4], "M_Bone", seg=6)
            b.tube([R(-10, v * 24, 48), R(-20, v * 29, 60)], [s * 1.1, s * 0.4], "M_Bone", seg=6)


def _ribs(b, x, y, z, yaw, s, rnd):
    c, d = math.cos(yaw), math.sin(yaw)
    n = 9
    sp = [(x + c * s * 9 * (i - n / 2), y + d * s * 9 * (i - n / 2), z + s * (30 + 5 * math.sin(i / n * 3))) for i in range(-3, n + 5)]
    b.tube(sp, [s * (2.6 + 0.5 * (i % 2)) for i in range(len(sp))], "M_Bone", seg=8, cap_start=True)
    for i in range(n):
        px, py, pz = sp[i + 3]
        for v in (-1, 1):
            if rnd.random() < 0.16:
                continue
            w = s * (22 - abs(i - n / 2) * 1.6)
            pts = [(px - d * v * w * math.sin(t), py + c * v * w * math.sin(t), pz - (pz - z - 1) * (1 - math.cos(t)) / 2 * (1 if rnd.random() > 0.1 else 0.7))
                   for t in np.linspace(0.05, 2.7, 7)]
            b.tube(pts, [s * 1.3, s * 1.3, s * 1.2, s * 1.1, s * 1.0, s * 0.8, s * 0.5], "M_Bone", seg=6)


def _bones(name, rnd, spots, loose, ribs, skulls):
    b = Builder(name, ["M_Bone", "M_Dark"])
    for (x, y), k in ribs:
        _ribs(b, x, y, ground(x, y) - 2, rnd.uniform(0, 6.28), k, rnd)
    for (x, y, yaw), k, ant in skulls:
        _skull(b, x, y, ground(x, y) - 1, math.radians(yaw), k, ant)
    n = 0
    for _ in range(3000):
        if n >= loose:
            break
        (cx, cy), rad = rnd.choice(spots)
        a, r = rnd.uniform(0, 6.28), rad * math.sqrt(rnd.random())
        x, y = cx + r * math.cos(a), cy + r * math.sin(a)
        if not is_open(x, y, 20):
            continue
        k = rnd.random()
        L, r = (rnd.uniform(26, 42), rnd.uniform(1.5, 2.4)) if k < 0.5 else (rnd.uniform(8, 20), rnd.uniform(0.8, 1.4))
        _bone(b, x, y, ground(x, y) + r * 1.1, rnd.uniform(0, 360), L, r, rnd.uniform(-4, 4))
        n += 1
    return b.finish(smooth=50)


NEST = (-640, 400)


def build_bones(rnd):
    return _bones("SM_Cave_Bones", rnd, [((NEST[0], NEST[1]), 340), ((-1120, 850), 170), ((-300, -880), 150), ((620, 0), 170)], 130,
                  [((-330, 560), 1.25), ((-1090, 830), 1.0), ((-250, -960), 0.9)],
                  [((-430, 170, 40), 1.1, True), ((-1040, 960, 200), 1.0, True), ((-900, 180, 130), 0.9, False), ((590, 100, 20), 1.0, False)])


def build_bones_few(rnd):
    return _bones("SM_Cave_BonesFew", rnd, [((-300, 620), 120), ((-180, -930), 110)], 16, [((-300, 620), 0.95)], [((-210, 600, 60), 0.95, False)])


def build_nest(rnd):
    b = Builder("SM_Cave_Nest", ["M_Root", "M_Straw", "M_Fur"])
    cx, cy = NEST
    for i in range(330):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.gauss(150, 20)
        x, y = cx + r * math.cos(a), cy + r * math.sin(a)
        h = 38 * math.exp(-((r - 150) / 32) ** 2)
        z = ground(x, y) + rnd.uniform(0, h + 3)
        yaw = a + math.pi / 2 + rnd.gauss(0, 0.45)
        L, d = rnd.uniform(60, 150), rnd.uniform(-9, 9)
        c, s = math.cos(yaw), math.sin(yaw)
        p = [(x + c * L * t + rnd.uniform(-4, 4), y + s * L * t + rnd.uniform(-4, 4), z + d * t) for t in (-0.5, -0.15, 0.2, 0.5)]
        rr = rnd.uniform(1, 3.4)
        b.tube(p, [rr, rr, rr * 0.8, rr * 0.4], "M_Root", seg=5, cap_start=True)
    b.mound((cx, cy, ground(cx, cy) - 3), 135, 130, 13, "M_Straw", rnd, seg=26, rings=6, rough=0.3)
    for i in range(420):
        a, r = rnd.uniform(0, 6.28), 135 * math.sqrt(rnd.random())
        x, y, yaw = cx + r * math.cos(a), cy + r * math.sin(a), rnd.uniform(0, 360)
        b.box((x, y, ground(x, y) + 8 * (1 - (r / 150) ** 2) + rnd.uniform(1, 5)), (rnd.uniform(18, 45), 1.0, 0.5), "M_Straw", rot=(rnd.uniform(-12, 12), yaw, 0))
    for i in range(14):
        a, r = rnd.uniform(0, 6.28), 100 * math.sqrt(rnd.random())
        x, y = cx + r * math.cos(a), cy + r * math.sin(a)
        b.round_box((x, y, ground(x, y) + 11), (rnd.uniform(16, 36), rnd.uniform(12, 22), 5), "M_Fur", r=2.4, rot=(rnd.uniform(-9, 9), rnd.uniform(0, 360), 0))
    return b.finish(smooth=45)


NAMES = ["SM_Cave_Shell", "SM_Cave_Core", "SM_Cave_Dripstone", "SM_Cave_Camp", "SM_Cave_Timber", "SM_Cave_Rails", "SM_Cave_Cart", "SM_Cave_Lantern",
         "SM_Cave_Roots", "SM_Cave_Bones", "SM_Cave_BonesFew", "SM_Cave_Nest"]


def check_ways():
    """Walks every passage with the widest monster (radius 60, 279 tall) and reports pinches and the steepest step"""
    ok = True
    for k, pts in list(PATHS.items()) + [("HALL", [HALL[:3], HALL[:3]])]:
        P = [p for p in path_pts(pts, 40) if p[0] < 1600 and p[1] > -1600] if k != "HALL" else [(HALL[0], HALL[1], 0)]
        g = [ground(x, y) for x, y, _ in P ]
        room, wide = 1e9, 1e9
        for (x, y, yaw), z in zip(P, g):
            t = cast((x, y, z + 100), (0, 0, 1))
            if t is not None:
                room = min(room, t[2] - z)
            for s in (-1, 1):
                for h in (60, 160):
                    q = math.radians(yaw + 90)
                    c = cast((x, y, z + h), (s * math.cos(q), s * math.sin(q), 0))
                    if c is not None:
                        wide = min(wide, math.hypot(c[0] - x, c[1] - y))
        slope = max([abs(math.degrees(math.atan2(b - a, 40))) for a, b in zip(g, g[1:])] or [0])
        print("CAVE way %-8s lowest roof %.0f  nearest wall %.0f  steepest %.0f deg  floor %.0f..%.0f" % (k, room, wide, slope, min(g), max(g)))
        ok &= room > 300 and wide > 100 and slope < 35
    print("CAVE ways", "OK" if ok else "BLOCKED")


# spots for the level script: every one is snapped to the real floor
SPOTS = {"CRATE_HALL": (-980, 330), "CRATE_NOOK_A": (-1190, 760), "CRATE_NOOK_B": (-1230, 900), "BARREL_LOOP": (-420, -1030), "CRATE_JCT": (560, -230),
         "BARREL_HALL": (-380, 690), "CAMP": CAMP, "NEST": NEST}


def build_all():
    build_shell()
    build_core()
    for i, f in enumerate((build_dripstone, build_camp, build_timber, build_rails, build_cart, build_lantern, build_roots, build_bones, build_bones_few, build_nest)):
        random.seed(100 + i)
        f(random.Random(40 + i))
    check_ways()


def export_all(out_dir):
    for n in NAMES:
        export_fbx(n, out_dir)
    spots = {k: [x, y, ground(x, y), is_open(x, y, 35)] for k, (x, y) in SPOTS.items()}
    lamps = []
    for x, y, yaw in frames():
        t = cast((x, y, ground(x, y) + 120), (0, 0, 1))
        lamps.append([x, y, ground(x, y), yaw, float(t[2]) if t is not None else 0])
    json.dump({"core": CORE, "boxes": BOXES, "cart": CART, "lamps": LAMPS, "spots": spots, "frames": lamps}, open(os.path.join(out_dir, "cave_layout.json"), "w"), indent=1)
    print("CAVE spots", spots)
