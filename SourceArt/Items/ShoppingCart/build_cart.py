"""Builds the shopping cart mesh (SM_ShoppingCart), exports the FBX and saves ShoppingCart.blend next to this file.
    blender -b --python SourceArt/Items/ShoppingCart/build_cart.py
Set CART_PREVIEW_DIR to also render review stills (Workbench).
All sizes are UE cm. The basket nose faces +X, the handle is at -X. Origin is on the floor under the cart centre.
Material slots: Galv (wire and frame), Rubber (wheels), PaintRed (handle grip, bumper caps), Iron (caster forks).
"""
import math
import os
import random
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "..", "MapGen", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
random.seed(7)

NAME = "SM_ShoppingCart"
MATS = ["Galv", "Rubber", "PaintRed", "Iron"]
WIRE = 0.45        # basket wire radius
ROD = 1.1          # frame tube radius

# basket corners: bottom and top rectangles (x0, x1, half width, z). The top flares out like a real cart.
BOT = (-36.0, 38.0, 24.0, 46.0)
TOP = (-44.0, 50.0, 28.0, 96.0)
HANDLE_X, HANDLE_Z = -54.0, 101.0
BASE_Z = 15.0      # lower frame height
WHEEL_R = 6.0


def lerp(a, b, t):
    return a + (b - a) * t


def corner(t, sx, sy):
    """Point on the basket edge: t = 0 bottom, 1 top. sx/sy pick the corner (-1 back/right, +1 front/left)."""
    x = lerp(BOT[0] if sx < 0 else BOT[1], TOP[0] if sx < 0 else TOP[1], t)
    y = lerp(BOT[2], TOP[2], t) * sy
    return (x, y, lerp(BOT[3], TOP[3], t))


def wire(b, p0, p1, r=WIRE, mat="Galv", seg=5):
    b.tube([p0, p1], [r, r], mat, seg=seg, cap_start=True)


def build_basket(b):
    # vertical wires on the long sides and the back, slanted wires on the flared nose
    rings = [0.0, 0.25, 0.5, 0.75, 1.0]
    for sy in (-1, 1):
        n = 15
        for i in range(n + 1):
            u = i / n
            p0 = (lerp(BOT[0], BOT[1], u), BOT[2] * sy, BOT[3])
            p1 = (lerp(TOP[0], TOP[1], u), TOP[2] * sy, TOP[3])
            wire(b, p0, p1)
    for sx in (-1, 1):
        n = 9
        for i in range(1, n):
            u = i / n
            x0 = BOT[0] if sx < 0 else BOT[1]
            x1 = TOP[0] if sx < 0 else TOP[1]
            p0 = (x0, lerp(-BOT[2], BOT[2], u), BOT[3])
            p1 = (x1, lerp(-TOP[2], TOP[2], u), TOP[3])
            wire(b, p0, p1)
    # horizontal rings; the top one is the thick rim
    for t in rings:
        r = ROD if t in (0.0, 1.0) else WIRE * 1.2
        c = [corner(t, sx, sy) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for i in range(4):
            wire(b, c[i], c[(i + 1) % 4], r=r, seg=6 if r > 1 else 5)
    # floor grid
    for i in range(1, 12):
        x = lerp(BOT[0], BOT[1], i / 12)
        wire(b, (x, -BOT[2], BOT[3]), (x, BOT[2], BOT[3]))
    for j in range(1, 6):
        y = lerp(-BOT[2], BOT[2], j / 6)
        wire(b, (BOT[0], y, BOT[3] - 0.6), (BOT[1], y, BOT[3] - 0.6))
    # flip-up child seat bars on the back wall, folded flat
    for dz in (-10.0, -20.0):
        z = TOP[3] + dz
        t = (z - BOT[3]) / (TOP[3] - BOT[3])
        x = lerp(BOT[0], TOP[0], t) + 1.2
        wire(b, (x, -TOP[2] * 0.8, z), (x, TOP[2] * 0.8, z), r=WIRE * 1.3)


def build_frame(b):
    # handle arms from the back rim corners out to the push bar
    for sy in (-1, 1):
        rim = corner(1.0, -1, sy)
        b.tube([rim, (HANDLE_X + 3, sy * 27.0, HANDLE_Z - 2), (HANDLE_X, sy * 27.0, HANDLE_Z)], [ROD, ROD, ROD], "Galv", seg=8, cap_start=True)
        # back legs: from under the rim down past the basket to the rear casters
        top = (TOP[0] + 2, sy * 25.0, TOP[3] - 4)
        knee = (BOT[0] - 3, sy * 23.0, BOT[3] - 2)
        foot = (-40.0, sy * 22.0, BASE_Z)
        b.tube([top, knee, foot], [ROD * 1.2] * 3, "Galv", seg=8, cap_start=True)
        # front struts holding the basket nose to the base
        b.tube([(BOT[1] - 2, sy * 23.0, BOT[3] - 1), (40.0, sy * 18.0, BASE_Z)], [ROD, ROD], "Galv", seg=8, cap_start=True)
    # push bar with a red plastic grip
    wire(b, (HANDLE_X, -29.0, HANDLE_Z), (HANDLE_X, 29.0, HANDLE_Z), r=ROD, seg=8)
    b.tube([(HANDLE_X, -22.0, HANDLE_Z), (HANDLE_X, 22.0, HANDLE_Z)], [2.0, 2.0], "PaintRed", seg=10, cap_start=True)
    # base frame: a U of tube that splays out at the back, so carts can nest
    base = [(42.0, -16.0, BASE_Z), (42.0, 16.0, BASE_Z), (-40.0, 22.0, BASE_Z), (-40.0, -22.0, BASE_Z)]
    for i in range(4):
        b.tube([base[i], base[(i + 1) % 4]], [ROD * 1.3] * 2, "Galv", seg=8, cap_start=True)
    # lower tray wires for big things
    for i in range(1, 9):
        x = lerp(-38.0, 40.0, i / 9)
        w = lerp(21.5, 16.0, i / 9)
        wire(b, (x, -w, BASE_Z + 1.5), (x, w, BASE_Z + 1.5))
    # red bumper caps on the front corners
    for sy in (-1, 1):
        b.round_box((43.0, sy * 16.0, BASE_Z), (5.0, 5.0, 5.0), "PaintRed", r=1.5, steps=2)


def build_caster(b, x, y, swivel):
    """Caster: a plate under the frame, a fork and a rubber wheel. Rear casters are fixed (no swivel offset)."""
    yaw = 0.0
    off = -3.0 if swivel else 0.0
    b.box((x, y, BASE_Z - 2.0), (7.0, 6.0, 1.0), "Iron")
    for sy in (-1, 1):
        b.box((x + off * 0.5, y + sy * 2.4, WHEEL_R + 2.5), (6.0, 0.7, 9.0), "Iron")
    b.cyl((x + off, y, WHEEL_R), WHEEL_R, 3.2, "Y", "Rubber", seg=16, jitter=0.0, endmat="Iron")
    b.cyl((x + off, y, WHEEL_R), 1.0, 5.6, "Y", "Iron", seg=8, jitter=0.0)


def build_all():
    for m, col, rough in (("Galv", (0.55, 0.56, 0.55), 0.45), ("Rubber", (0.04, 0.04, 0.04), 0.9),
                          ("PaintRed", (0.55, 0.06, 0.05), 0.6), ("Iron", (0.12, 0.12, 0.13), 0.7), ("UCX", (1, 0, 1), 1)):
        ensure_material(m, col, rough)
    b = Builder(NAME, MATS)
    build_basket(b)
    build_frame(b)
    for x, y, swivel in ((42.0, -16.0, True), (42.0, 16.0, True), (-40.0, -22.0, False), (-40.0, 22.0, False)):
        build_caster(b, x, y, swivel)
    b.finish(smooth=40)
    build_collision()


def ucx_hull(idx, pts):
    bb = Builder("UCX_%s_%02d" % (NAME, idx), ["UCX"])
    bb.hull(pts, "UCX")
    o = bb.finish()
    o.display_type = "WIRE"


def build_collision():
    """Hollow basket: floor, two sides, back and the sloped nose as thin slabs, so items can sit inside.
    The base is a low slab with bevelled ends that rides on the wheels, and the push bar has its own box."""
    T = 1.5
    # floor
    ucx(NAME, 0, ((BOT[0] + BOT[1]) / 2, 0, BOT[3] - 1.0), (BOT[1] - BOT[0], BOT[2] * 2, 2.5))
    # sides: slabs between the bottom and top edges, leaning out with the flare
    i = 1
    for sy in (-1, 1):
        pts = []
        for x, yy, z in (corner(0, -1, sy), corner(0, 1, sy), corner(1, -1, sy), corner(1, 1, sy)):
            pts += [(x, yy, z), (x, yy + sy * T, z)]
        ucx_hull(i, pts)
        i += 1
    for sx in (-1, 1):
        pts = []
        for x, yy, z in (corner(0, sx, -1), corner(0, sx, 1), corner(1, sx, -1), corner(1, sx, 1)):
            pts += [(x, yy, z), (x + sx * T, yy, z)]
        ucx_hull(i, pts)
        i += 1
    # base on the wheels: bevelled at both ends so it rides over small steps
    ucx_hull(i, [(-44.0, -24.0, 4.0), (-44.0, 24.0, 4.0), (46.0, -20.0, 4.0), (46.0, 20.0, 4.0),
                 (-38.0, -24.0, 0.0), (-38.0, 24.0, 0.0), (40.0, -20.0, 0.0), (40.0, 20.0, 0.0),
                 (-44.0, -24.0, BASE_Z + 3.0), (-44.0, 24.0, BASE_Z + 3.0), (46.0, -20.0, BASE_Z + 3.0), (46.0, 20.0, BASE_Z + 3.0)])
    i += 1
    # push bar (aim target for grabbing the handle)
    ucx(NAME, i, (HANDLE_X + 2.0, 0, HANDLE_Z), (8.0, 60.0, 6.0))


def render_previews(out_dir):
    sc = bpy.context.scene
    for eng in ("BLENDER_WORKBENCH", "WORKBENCH"):
        try:
            sc.render.engine = eng
            break
        except TypeError:
            pass
    sh = sc.display.shading
    sh.light = "STUDIO"
    sh.color_type = "MATERIAL"
    sh.show_shadows = True
    sh.show_cavity = True
    sc.render.resolution_x, sc.render.resolution_y = 900, 700
    for m in bpy.data.materials:
        if m.use_nodes:
            bs = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
            if bs:
                m.diffuse_color = (*bs.inputs["Base Color"].default_value[:3], 1)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    cam_data = bpy.data.cameras.new("PreviewCam")
    cam = bpy.data.objects.new("PreviewCam", cam_data)
    bpy.context.scene.collection.objects.link(cam)
    sc.camera = cam
    from mathutils import Vector
    target = Vector((0.0, 0.0, 0.55))
    out = []
    for k, (d) in enumerate(((1.6, -1.4, 1.1), (-1.8, -1.0, 1.3), (0.2, -2.2, 0.5), (0.01, 0.0, 2.6))):
        cam.location = target + Vector(d)
        cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
        p = os.path.join(out_dir, "cart_preview_%d.png" % k)
        sc.render.filepath = p
        bpy.ops.render.render(write_still=True)
        out.append(p)
    return out


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build_all()
    export_fbx(NAME, HERE)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "ShoppingCart.blend"))
    ob = bpy.data.objects[NAME]
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    print("EXPORTED %s tris=%d ucx=%d dims=%s" % (NAME, tris, len([o for o in bpy.data.objects if o.name.startswith("UCX_")]), tuple(round(v * 100, 1) for v in ob.dimensions)))
    if os.environ.get("CART_PREVIEW_DIR"):
        for p in render_previews(os.environ["CART_PREVIEW_DIR"]):
            print("RENDERED", p)
