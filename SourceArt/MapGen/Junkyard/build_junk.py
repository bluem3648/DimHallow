"""Junkyard scrap piles (SM_Junk_ScrapPile_A/B), medium detail.

The other junkyard meshes (car, container, barrel, ...) were modelled earlier in Junkyard_M01.blend without a
script; this file only rebuilds the scrap piles.

A pile is a low heap of rusty fines (Builder.mound) with recognisable junk tumbled over it: oil drums, tyres,
wheel rims, corrugated sheets, bent pipes, I-beam offcuts, car doors and bonnets, a washing machine shell,
rebar, broken pallet boards. Everything sits on the heap surface (height function from mound) and is tipped
by a random amount.

Material slots (UE instances):
    M_Rust    heap and bare steel       -> MI_Lib_Rust
    M_Paint   red painted panels/drums  -> MI_Lib_PaintRed
    M_PaintB  blue painted              -> MI_Lib_PaintBlue
    M_PaintW  white goods               -> MI_Lib_PaintWhite
    M_Rubber  tyres                     -> MI_Lib_Rubber
    M_Wood    pallet boards             -> MI_Lib_Wood
    M_Galv    corrugated sheets         -> MI_Lib_Galv

Run headless:
    blender -b --python mapgen_blender.py --python build_junk.py
All sizes are UE cm. Pivot is the bottom centre of the heap.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Junkyard"
MATS = ["M_Rust", "M_Paint", "M_PaintB", "M_PaintW", "M_Rubber", "M_Wood", "M_Galv"]


def _drum(b, c, rot, rnd, mat):
    """55-gallon drum: two rolling hoops, rims, dented"""
    dent = [rnd.uniform(0, 2 * math.pi) for _ in range(2)]
    prof = [(0, 0), (28, 0), (29, 1.5), (29, 2.5), (28.5, 3), (28.5, 27), (29.6, 28.5), (28.5, 30), (28.5, 58), (29.6, 59.5),
            (28.5, 61), (28.5, 85), (29, 85.5), (29, 87), (28, 88), (0, 88)]
    def rs(i, a):
        k = 1.0
        for d in dent:
            k -= 0.08 * max(0, math.cos(a - d)) ** 6 * math.sin(math.pi * prof[i][1] / 88)
        return k
    b.lathe(prof, mat, c=c, axis="Z", seg=14, rot=rot, ring_scale=rs)


def _tyre(b, c, rot, rnd, R=34, W=20):
    hw = W / 2
    prof = [(R * 0.62, -hw * 0.8), (R * 0.8, -hw * 1.02), (R * 0.97, -hw * 0.9), (R, -hw * 0.5), (R, hw * 0.5),
            (R * 0.97, hw * 0.9), (R * 0.8, hw * 1.02), (R * 0.62, hw * 0.8), (R * 0.6, 0)]
    b.lathe(prof, "M_Rubber", c=c, axis="Z", seg=16, rot=rot, closed=True,
            ring_scale=lambda i, a: 1 + (0.025 * (math.sin(a * 40) > 0) if i in (3, 4) else 0))


def _rim(b, c, rot):
    prof = [(0, -3), (14, -3), (16, -6), (18, -6), (19, -8), (21, -8), (21, 8), (19, 8), (18, 6), (16, 6), (14, 0), (0, 0)]
    b.lathe(prof, "M_Rust", c=c, axis="Z", seg=18, rot=rot)


def _ibeam(b, c, rot, L, rnd):
    b.group(c, rot, [((0, 0, 0), (L, 1.2, 18), "M_Rust", 0.2), ((0, 0, 9), (L, 10, 1.4), "M_Rust", 0.2),
                     ((0, 0, -9), (L, 10, 1.4), "M_Rust", 0.2)])


def _door(b, c, rot, mat, rnd):
    """Car door: panel with the window frame open above"""
    b.group(c, rot, [((0, 0, 0), (105, 6, 62), mat, 2.5), ((0, -1, 46), (100, 3, 4), mat, 0.8), ((-48, -1, 62), (4, 3, 36), mat, 0.8),
                     ((20, -1, 76), (64, 3, 4), mat, 0.8), ((0, -4, 18), (14, 2, 3), "M_Rust", 0.4)])


def _bonnet(b, c, rot, mat):
    """Car bonnet: a wide shallow dome"""
    pts = []
    for x in (-60, 60):
        for y in (-70, -50, 0, 50, 70):
            z = 6 * (1 - (y / 70) ** 2) * (0.7 if x > 0 else 1.0)
            pts += [(x, y, z), (x, y, z - 2.0)]
    b.hull(pts, mat, c=c, rot=rot)


def _washer(b, c, rot, rnd):
    b.group(c, rot, [((0, 0, 0), (60, 60, 85), "M_PaintW", 2), ((0, 0, 43), (62, 62, 2), "M_PaintW", 0.6),
                     ((30.5, 0, 18), (1.5, 50, 10), "M_Rust", 0.4)])
    from_ = _rot(rot) @ Vector((31, 0, 5))
    b.cyl((c[0] + from_.x, c[1] + from_.y, c[2] + from_.z), 17, 2.5, "X", "M_Rust", seg=16, jitter=0, rot=rot)


def _sheet(b, c, rot, rnd):
    """Corrugated sheet, bent or flat"""
    w, h = rnd.uniform(70, 110), rnd.uniform(150, 240)
    b.corrugated(c, w, h, "M_Galv" if rnd.random() < 0.6 else "M_Rust", amp=1.8, pitch=7.6, rot=rot, thick=0.4)


def _pipe(b, c, rot, rnd):
    L = rnd.uniform(150, 320)
    r = rnd.uniform(2.5, 8)
    bend = rnd.uniform(-0.25, 0.25)
    R = _rot(rot)
    pts = []
    for k in range(6):
        t = k / 5 - 0.5
        p = R @ Vector((t * L, 0, bend * L * (0.25 - t * t)))
        pts.append((c[0] + p.x, c[1] + p.y, c[2] + p.z))
    b.tube(pts, [r] * 6, "M_Rust", seg=8)


def _boards(b, c, rot, rnd):
    parts = []
    for k in range(rnd.randint(2, 4)):
        parts.append(((0, -40 + k * 27, 0), (rnd.uniform(70, 120), 12, 2.2), "M_Wood", 0.4))
    parts += [((-45, 0, -4), (10, 100, 7), "M_Wood", 0.8), ((45, 0, -4), (10, 100, 7), "M_Wood", 0.8)]
    b.group(c, rot, parts)


def _rebar(b, c, rot, rnd):
    R = _rot(rot)
    for k in range(rnd.randint(4, 7)):
        L = rnd.uniform(120, 260)
        o = Vector((0, rnd.uniform(-6, 6), rnd.uniform(-4, 4)))
        bend = rnd.uniform(-0.3, 0.3)
        pts = []
        for i in range(4):
            t = i / 3 - 0.5
            p = R @ (o + Vector((t * L, bend * L * (0.25 - t * t), 0)))
            pts.append((c[0] + p.x, c[1] + p.y, c[2] + p.z))
        b.tube(pts, [0.8] * 4, "M_Rust", seg=4)


ITEMS = [(_drum, 6), (_tyre, 7), (_rim, 3), (_sheet, 6), (_pipe, 6), (_ibeam, 3), (_door, 3), (_bonnet, 2), (_washer, 1),
         (_boards, 3), (_rebar, 2)]


def build_pile(name, seed, rx, ry, H, count):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, MATS)
    hgt = b.mound((0, 0, 0), rx, ry, H, "M_Rust", rnd, seg=28, rings=7, rough=0.18, power=0.9)
    bag = [f for f, n in ITEMS for _ in range(n)]
    rnd.shuffle(bag)
    bag = (bag * 3)[:count]
    for f in bag:
        r, a = rnd.random() ** 0.8, rnd.uniform(0, 2 * math.pi)
        x, y = rx * 0.95 * r * math.cos(a), ry * 0.95 * r * math.sin(a)
        z = hgt(x, y)
        # tip items roughly with the slope of the heap, plus a random tumble
        dz = (hgt(x + 20, y) - hgt(x - 20, y)) / 40
        dzy = (hgt(x, y + 20) - hgt(x, y - 20)) / 40
        yaw = rnd.uniform(0, 360)
        tumble = (rnd.uniform(-25, 25) + math.degrees(math.atan(dz)) * 0.8, yaw, rnd.uniform(-25, 25) - math.degrees(math.atan(dzy)) * 0.8)
        if f is _drum:
            if rnd.random() < 0.6:   # lying on its side
                _drum(b, (x, y, z - 6), (90 + rnd.uniform(-15, 15), yaw, rnd.uniform(-10, 10)), rnd, rnd.choice(["M_Paint", "M_PaintB", "M_Rust"]))
            else:
                _drum(b, (x, y, z - 15), (rnd.uniform(-12, 12), yaw, rnd.uniform(-12, 12)), rnd, rnd.choice(["M_Paint", "M_PaintB", "M_Rust"]))
        elif f is _tyre:
            _tyre(b, (x, y, z + 2), tumble, rnd, R=rnd.uniform(30, 40), W=rnd.uniform(16, 24))
        elif f is _rim:
            _rim(b, (x, y, z + 1), tumble)
        elif f is _sheet:
            _sheet(b, (x, y, z + 3), (90 + math.degrees(math.atan(dz)) + rnd.uniform(-20, 20), yaw, rnd.uniform(-15, 15)), rnd)   # thin axis up: lying on the heap
        elif f is _pipe:
            _pipe(b, (x, y, z + 3), tumble, rnd)
        elif f is _ibeam:
            _ibeam(b, (x, y, z + 5), tumble, rnd.uniform(140, 260), rnd)
        elif f is _door:
            _door(b, (x, y, z + 10), (rnd.uniform(-20, 20), yaw, 70 + rnd.uniform(-20, 20)), rnd.choice(["M_Paint", "M_PaintB", "M_PaintW"]), rnd)
        elif f is _bonnet:
            _bonnet(b, (x, y, z + 3), tumble, rnd.choice(["M_Paint", "M_PaintB"]))
        elif f is _washer:
            _washer(b, (x, y, z + 30), (rnd.uniform(-30, 30), yaw, rnd.uniform(-30, 30)), rnd)
        elif f is _boards:
            _boards(b, (x, y, z + 4), tumble, rnd)
        else:
            _rebar(b, (x, y, z + 2), tumble, rnd)
    # small crushed bits all over the heap so it does not read as a smooth dome
    for _ in range(count * 2):
        r, a = rnd.random() ** 0.6, rnd.uniform(0, 2 * math.pi)
        x, y = rx * r * math.cos(a), ry * r * math.sin(a)
        s = rnd.uniform(8, 26)
        pts = [(rnd.uniform(0.5, 1) * s * ix, rnd.uniform(0.4, 1) * s * iy * 0.7, rnd.uniform(0.1, 0.4) * s * iz)
               for ix in (-1, 1) for iy in (-1, 1) for iz in (-1, 1)]
        b.hull(pts, rnd.choice(["M_Rust", "M_Rust", "M_Rust", "M_Paint", "M_PaintB", "M_Galv", "M_Wood"]), c=(x, y, hgt(x, y) + 1),
               rot=(rnd.uniform(-30, 30), rnd.uniform(0, 360), rnd.uniform(-30, 30)))
    o = b.finish(smooth=40)
    ucx(name, 0, (0, 0, H * 0.3), (rx * 1.5, ry * 1.5, H * 0.6))
    ucx(name, 1, (0, 0, H * 0.75), (rx * 0.8, ry * 0.8, H * 0.5))
    return o


def build_all():
    return [build_pile("SM_Junk_ScrapPile_A", 41, 360, 270, 170, 54), build_pile("SM_Junk_ScrapPile_B", 42, 300, 230, 120, 40)]


if __name__ == "__main__" and bpy.app.background:
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob)
    for o in build_all():
        export_fbx(o.name, OUT)
    print("scrap piles exported")
