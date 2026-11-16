"""Detailed tree stumps, shared by the logging camp (SM_Log_Stump*) and the forest (SM_Forest_Stump_E_V2 -> UE _V3).

One custom mesh per stump (not Builder.tube) so the trunk, the bark lip and the cut face share vertices and the
cut can have any shape:
    trunk      buttress lobes that flare into the roots, deep bark furrows broken into plates, one bark scar where
               the wood shows (wood material) with a ragged edge narrowing to a torn point
    cut        flat   chainsaw felling cut: back cut a few cm above the notch side, torn hinge fibres on the step
               slant  cut at an angle
               snap   broken while falling: jagged face, tall splinters on one side, bark shards on the rim
               rotten old broken stump: jagged rim teeth, hollow rotten core going down into the trunk, splinters
    bark lip   bark stands a little proud of the wood with its own cross-section ring
    roots      surface roots out of the buttress lobes, hugging the ground, some forked, diving in
    fungus     shelf brackets on the shaded side (wood material)
Pivot is the ground centre (z = 0); the trunk starts 25 cm below the ground. Material slots: bark, wood (end grain).

Run after mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Forest/build_stumps.py", encoding="utf-8").read())
    make_stump("SM_Test", 1, R=70, h=60, kind="flat")
"""
import math
import random


def _angdiff(a, b):
    d = (a - b) % (2 * math.pi)
    return d - 2 * math.pi if d > math.pi else d


def _pnoise(rnd, n=4, fmax=7, zscale=60.0):
    """smooth noise around the trunk (periodic in angle), about -1..1"""
    terms = [(rnd.randint(1, fmax), rnd.uniform(-1, 1) / zscale, rnd.uniform(0, 6.28), rnd.uniform(0.4, 1.0)) for _ in range(n)]
    tot = sum(t[3] for t in terms)

    def f(a, z):
        return sum(w * math.sin(k * a + g * z + p) for k, g, p, w in terms) / tot
    return f


def _splinters(b, rnd, c, r, n, hmin, hmax, mat, side=None, spread=1.1):
    """thin tapering wood slivers standing up from a broken end, inside radius r of c"""
    for _ in range(n):
        a = side + rnd.uniform(-spread, spread) if side is not None else rnd.uniform(0, 2 * math.pi)
        d = r * math.sqrt(rnd.uniform(0.15, 1))
        x, y = c[0] + math.cos(a) * d, c[1] + math.sin(a) * d
        w, t, h = rnd.uniform(4, 12), rnd.uniform(1.5, 4.5), rnd.uniform(hmin, hmax)
        lean = (rnd.uniform(-0.12, 0.12) * h, rnd.uniform(-0.12, 0.12) * h)
        tx, ty = math.cos(a + math.pi / 2), math.sin(a + math.pi / 2)
        base = [(x + tx * w / 2 * s + math.cos(a) * t / 2 * q, y + ty * w / 2 * s + math.sin(a) * t / 2 * q, c[2] - 3)
                for s in (-1, 1) for q in (-1, 1)]
        mid = [(x + lean[0] * 0.5 + tx * w * 0.3 * s, y + lean[1] * 0.5 + ty * w * 0.3 * s, c[2] + h * 0.55) for s in (-1, 1)]
        tip = [(x + lean[0], y + lean[1], c[2] + h)]
        b.hull(base + mid + tip, mat)


def _bracket(b, rnd, mat, a, z, rs, size):
    """shelf fungus on the trunk surface at angle a, height z (trunk radius rs there)"""
    L, W, T = size * rnd.uniform(0.8, 1.1), size * rnd.uniform(1.2, 1.7), size * rnd.uniform(0.28, 0.4)
    ca, sa = math.cos(a), math.sin(a)
    pts = []
    for k in range(11):
        t = -math.pi / 2 + math.pi * k / 10
        u, v = math.cos(t) * L, math.sin(t) * W / 2            # u outwards from the trunk, v along the trunk surface
        for zz in (-T * 0.25, T * (0.35 + 0.65 * math.cos(t))):  # flat underside, domed top
            pts.append(((rs - 3 + u) * ca - v * sa, (rs - 3 + u) * sa + v * ca, z + zz - u * 0.12))
    b.hull(pts, mat)


def make_stump(name, seed, R, h, kind="flat", bark="M_Bark", wood="M_EndGrain", flare=0.5, na=64,
               roots=(5, 7), scar=False, fungus=0, ucx_box=True):
    """R: trunk radius at the cut, h: cut height (the top of the rim for snap/rotten)."""
    rnd = random.Random(seed)
    saved = random.getstate()          # Builder UV offsets use the global generator; leave it as the caller had it
    random.seed(seed)
    b = Builder(name, [bark, wood])
    lobes = rnd.choice([4, 5, 5, 6])
    lob = [(2 * math.pi * k / lobes + rnd.uniform(-0.35, 0.35), rnd.uniform(0.6, 1.0), rnd.uniform(0.28, 0.45)) for k in range(lobes)]
    wander = _pnoise(rnd, 3, 4, 50)
    plates = rnd.randint(13, 18)
    blocky = _pnoise(rnd, 3, 9, 14)
    oval = _pnoise(rnd, 2, 2, 400)
    furrow_d = 0.11

    # where the top ends on the outside, per angle
    if kind == "slant":
        tilt = math.tan(math.radians(rnd.uniform(22, 30)))
        sdir = rnd.uniform(0, 2 * math.pi)
    if kind in ("snap", "rotten"):
        teeth = [(rnd.uniform(0, 2 * math.pi), rnd.uniform(8, 60 if kind == "rotten" else 40), rnd.uniform(0.15, 0.4))
                 for _ in range(rnd.randint(4, 7))]
        jag = _pnoise(rnd, 5, 23, 999)

    def rim_z(a):
        if kind == "slant":
            return h + R * tilt * (math.cos(a - sdir) - 0.2)
        if kind in ("snap", "rotten"):
            t = sum(hh * math.exp(-(_angdiff(a, ta) / w) ** 2) for ta, hh, w in teeth)
            return h + t + 4 * jag(a, 0)
        return h

    def lobe(a):
        return sum(s * math.exp(-(_angdiff(a, la) / w) ** 2) for la, s, w in lob)

    def radius(a, z):
        zz = max(z, 0)
        r = R * (1.0 - 0.05 * min(zz, h) / max(h, 1)) * (1 + 0.04 * oval(a, z))
        r *= 1 + flare * math.exp(-zz / (0.35 * R)) * (0.25 + 0.75 * lobe(a)) + 0.06 * math.exp(-zz / (0.12 * R))
        # bark furrows: narrow V grooves between wide plates, wandering up the trunk, broken into blocks
        ph = plates * (a + 0.18 * wander(a, z)) / 2
        g = abs(math.sin(ph))
        depth = furrow_d * (0.65 + 0.35 * blocky(a, z))
        return r * (1 - depth * (1 - g ** 0.25))

    # bark scar: bark gone, wood shows, edge sits back by the bark thickness.
    # Off by default since 2026-11-16: the wood slot is end grain, so the scar printed growth rings down the
    # side of the trunk. The random draws stay whatever `scar` is, so the rest of the stump does not move.
    tb = max(1.5, R * 0.035)
    sc_a, sc_w = rnd.uniform(0, 2 * math.pi), rnd.uniform(0.25, 0.45)
    sc_z0, sc_z1 = rnd.uniform(5, 15), min(h * rnd.uniform(0.55, 0.85), h - 8)
    sc_rag = _pnoise(rnd, 3, 11, 12)

    def in_scar(a, z):
        if not scar or not (sc_z0 <= z <= sc_z1):
            return False
        # straight sides with a ragged edge, narrowing to a torn point at the top
        u = (z - sc_z0) / (sc_z1 - sc_z0 + 1e-3)
        m = sc_w * (1.0 if u < 0.7 else 1 - (u - 0.7) / 0.3 * 0.8) * (1 + 0.15 * sc_rag(a, z))
        return abs(_angdiff(a, sc_a)) < m

    # ---- trunk grid
    nz = 12
    ts = [(k / nz) ** 1.35 for k in range(nz + 1)]     # denser near the ground where the flare bends
    angs = [2 * math.pi * k / na for k in range(na)]
    circ = 2 * math.pi * R / 100
    verts, faces, uvs, mats = [], [], [], []
    rows = []
    zb = -25.0
    for i, t in enumerate(ts):
        row = []
        for a in angs:
            zt = rim_z(a)
            z = zb + (zt - zb) * t
            r = radius(a, z)
            if in_scar(a, z):
                r -= tb
            row.append(len(verts))
            verts.append((r * math.cos(a), r * math.sin(a), z))
        rows.append(row)
    for i in range(nz):
        for k in range(na):
            k2 = (k + 1) % na
            f = (rows[i][k], rows[i][k2], rows[i + 1][k2], rows[i + 1][k])
            faces.append(f)
            u0, u1 = k / na * circ, (k + 1) / na * circ
            uvs.append([(u0, verts[f[0]][2] / 100), (u1, verts[f[1]][2] / 100), (u1, verts[f[2]][2] / 100), (u0, verts[f[3]][2] / 100)])
            am = angs[k] + math.pi / na
            zm = (verts[f[0]][2] + verts[f[3]][2]) / 2
            mats.append(wood if in_scar(am, zm) else bark)

    # ---- top: bark lip, bark cross-section, then the wood face as concentric rings down to the centre
    hinge_x = R * rnd.uniform(-0.15, 0.2)
    step = rnd.uniform(3, 6)
    saw = _pnoise(rnd, 3, 5, 999)
    core_r = R * rnd.uniform(0.38, 0.5)
    core_d = rnd.uniform(35, 60)

    def face_z(a, rr):
        """height of the wood face at polar (a, rr); rr in 0..1 of the inner radius"""
        x = rr * R * math.cos(a)
        if kind == "flat":
            z = h + (step if x < hinge_x else 0) + 0.6 * saw(a, rr * 40)
            return z - 1.0 * (1 - rr)                      # a slight dip where the wood dried and shrank
        if kind == "slant":
            return h + R * tilt * (rr * math.cos(a - sdir) - 0.2) + 0.5 * saw(a, rr * 40)
        # snap / rotten: broken face that falls towards the middle, rough
        # the rim teeth fade out towards the middle, so the face does not fold into radial ridges
        return h + (rim_z(a) - h) * rr ** 3 - (1 - rr) * (10 if kind == "snap" else 6) + 4 * jag(a, rr * 30) * rr

    top_rows = []
    rout = [math.hypot(verts[i][0], verts[i][1]) for i in rows[-1]]
    lip = []                                               # rounded bark edge
    for k, a in enumerate(angs):
        zt = verts[rows[-1][k]][2]
        lip.append(len(verts))
        verts.append(((rout[k] - 0.8) * math.cos(a), (rout[k] - 0.8) * math.sin(a), zt + 0.7))
    top_rows.append((rows[-1], bark))
    top_rows.append((lip, bark))
    cam = []                                               # inner edge of the bark ring
    for k, a in enumerate(angs):
        rr = rout[k] - tb
        z = face_z(a, rr / R) - 0.4
        cam.append(len(verts))
        verts.append((rr * math.cos(a), rr * math.sin(a), z))
    top_rows.append((cam, bark))
    rings = [0.93, 0.8, 0.66, 0.52, 0.4, 0.28, 0.16, 0.07] if kind != "rotten" else [0.9, 0.78, 0.66, 0.56]
    for q in rings:
        ring = []
        for k, a in enumerate(angs):
            rr = q * (rout[k] - tb)
            z = face_z(a, rr / R)
            ring.append(len(verts))
            verts.append((rr * math.cos(a), rr * math.sin(a), z))
        top_rows.append((ring, wood))
    if kind == "rotten":
        # rotten core: the wood face drops into a ragged hollow
        cav = _pnoise(rnd, 4, 7, 30)
        for j, (q, dz) in enumerate(((0.5, 6), (0.46, 0.35), (0.42, 0.7), (0.36, 0.95), (0.22, 1.0), (0.08, 1.02))):
            ring = []
            for k, a in enumerate(angs):
                rr = (q + 0.04 * cav(a, j * 10)) * (rout[k] - tb)
                zf = face_z(a, 0.55)
                z = zf - (dz if j == 0 else dz * core_d) + 3 * cav(a, 50 + j)
                ring.append(len(verts))
                verts.append((rr * math.cos(a), rr * math.sin(a), z))
            top_rows.append((ring, wood))
    centre = len(verts)
    cz = verts[top_rows[-1][0][0]][2]
    verts.append((0.0, 0.0, cz - (0.5 if kind != "rotten" else 3)))

    def disc_uv(i):
        x, y = verts[i][0], verts[i][1]
        return (0.5 + 0.5 * x / (R * 1.05), 0.5 + 0.5 * y / (R * 1.05))

    for j in range(len(top_rows) - 1):
        ra, _ = top_rows[j]
        rb, mb = top_rows[j + 1]
        for k in range(na):
            k2 = (k + 1) % na
            f = (ra[k], ra[k2], rb[k2], rb[k])
            faces.append(f)
            if mb == bark:     # bark lip and cross-section: keep the bark mapping running round
                u0, u1 = k / na * circ, (k + 1) / na * circ
                uvs.append([(u0, verts[f[0]][2] / 100), (u1, verts[f[1]][2] / 100), (u1, verts[f[2]][2] / 100 + 0.03), (u0, verts[f[3]][2] / 100 + 0.03)])
            else:
                uvs.append([disc_uv(i) for i in f])
            mats.append(mb)
    last = top_rows[-1][0]
    for k in range(na):
        k2 = (k + 1) % na
        f = (last[k], last[k2], centre)
        faces.append(f)
        uvs.append([disc_uv(i) for i in f])
        mats.append(wood)
    b._add(verts, faces, uvs, mats, Matrix.Identity(4))

    # ---- cut details
    if kind == "flat":
        # torn hinge fibres along the step between the notch and the back cut
        n = int(R / 5)
        for k in range(n):
            y = -R * 0.8 + R * 1.6 * (k + rnd.uniform(0.2, 0.8)) / n
            if abs(y) > math.sqrt(max(R * R * 0.85 - hinge_x * hinge_x, 1)):
                continue
            b.hull([(hinge_x + dx, y + dy, h - 0.5) for dx in (-2.5, 2.5) for dy in (-2.5, 2.5)]
                   + [(hinge_x + rnd.uniform(-2, 1), y + rnd.uniform(-1.5, 1.5), h + step + rnd.uniform(2, 11))], wood)
    elif kind == "snap":
        side = rnd.uniform(0, 2 * math.pi)
        _splinters(b, rnd, (0, 0, h + 4), R * 0.9, int(R / 5), 15, 75, wood, side=side)
        _splinters(b, rnd, (0, 0, h), R * 0.9, int(R / 8), 4, 18, wood)
    elif kind == "rotten":
        for ta, hh, w in teeth:
            if hh > 25:
                rr = radius(ta, h) - tb * 1.5
                _splinters(b, rnd, (math.cos(ta) * rr * 0.9, math.sin(ta) * rr * 0.9, rim_z(ta) - 6), R * 0.12, 3, hh * 0.3, hh * 0.8, wood,
                           side=ta, spread=0.3)
    if kind in ("snap", "rotten"):
        for k in range(rnd.randint(4, 6)):   # bark-covered shards standing on the rim
            a = rnd.uniform(0, 2 * math.pi)
            rr = radius(a, h)
            x, y = math.cos(a) * rr, math.sin(a) * rr
            hh = rnd.uniform(12, 40)
            z0 = rim_z(a) - 5
            b.hull([(x + math.sin(a) * s * 8 - math.cos(a) * q * tb * 1.5, y - math.cos(a) * s * 8 - math.sin(a) * q * tb * 1.5, z0)
                    for s in (-1, 1) for q in (0, 1)] + [(x * 0.98, y * 0.98, z0 + hh)], bark)

    # ---- surface roots out of the lobes
    nroots = rnd.randint(*roots)
    for k in range(nroots):
        la, s, w = lob[k % lobes]
        a = la + (rnd.uniform(-0.25, 0.25) if k < lobes else rnd.uniform(-0.9, 0.9))
        big = s if k < lobes else s * 0.55
        L = R * rnd.uniform(0.9, 1.7) * (0.6 + 0.4 * big)
        rr0 = R * (0.3 + 0.15 * big)
        ca, sa = math.cos(a), math.sin(a)
        tx, ty = -sa, ca
        bend = rnd.uniform(-0.25, 0.25) * L
        r_base = radius(a, 10) * 0.6                       # starts inside the buttress so the two merge
        pts, rad = [], []
        for j, (u, z, rf) in enumerate(((0.0, 24, 1.0), (0.2, 12, 0.88), (0.42, 4, 0.7), (0.66, 0, 0.5), (0.86, -5, 0.32), (1.0, -24, 0.15))):
            d = r_base + u * L
            off = bend * u * u
            pts.append((ca * d + tx * off, sa * d + ty * off, z * (0.6 + 0.4 * big) + rnd.uniform(-1.5, 1.5)))
            rad.append(rr0 * rf)
        oblate = rnd.uniform(0.5, 0.7)                     # roots are flatter than they are wide

        def rs(i, ang, o=oblate):
            return (1 + 0.07 * math.sin(5 * ang + i)) * (o + (1 - o) * abs(math.cos(ang)))
        b.tube(pts, rad, bark, seg=10, close_end=False, ring_scale=rs)
        if big > 0.7 and rnd.random() < 0.7:               # a fork off the middle of a big root
            p1 = pts[2]
            fa = a + rnd.choice((-1, 1)) * rnd.uniform(0.5, 0.9)
            fl = L * rnd.uniform(0.35, 0.55)
            q = [p1, (p1[0] + math.cos(fa) * fl * 0.5, p1[1] + math.sin(fa) * fl * 0.5, p1[2] - 3),
                 (p1[0] + math.cos(fa) * fl, p1[1] + math.sin(fa) * fl, -20)]
            b.tube(q, [rad[2] * 0.6, rad[2] * 0.4, rad[2] * 0.15], bark, seg=8, close_end=False, ring_scale=rs)

    # ---- shelf fungus on the trunk
    for k in range(fungus):
        a = rnd.uniform(0, 2 * math.pi)
        if scar and abs(_angdiff(a, sc_a)) < sc_w + 0.2:
            a += math.pi
        z = rnd.uniform(15, max(20, h * 0.7))
        n = rnd.randint(1, 3)
        for j in range(n):                                  # small clusters stacked up the trunk
            aj = a + rnd.uniform(-0.12, 0.12)
            zj = z + j * rnd.uniform(6, 10)
            _bracket(b, rnd, wood, aj, zj, radius(aj, zj), rnd.uniform(6, 12) * (1 - 0.25 * j))

    o = b.finish(recalc_normals=False, smooth=45)
    if ucx_box:
        ucx(name, 0, (0, 0, h / 2), (R * 1.9, R * 1.9, h))
    random.setstate(saved)
    return o
