"""SM_Shelter_ReviveTerminal: the crew call terminal that stands next to the shelter's start lift.

Old telecom pedestal in green paint: plinth with a hazard band, post with a speaker grille, a head whose front panel
leans back 20 degrees (amber display, big red mushroom button in a yellow collar, brass coin slot), a handset hanging on
the +Y side with a coiled cord, a caged red beacon on top and a conduit running down the back into the floor.
Origin on the floor at the middle of the plinth, front +X. About 60 x 70 cm, 180 cm tall.
Load mapgen_blender.py first; run_revive_terminal.py does both and exports the FBX.
"""
import math

NAME = "SM_Shelter_ReviveTerminal"
MATS = ["M_Paint", "M_Steel", "M_Black", "M_Hazard", "M_Red", "M_Brass", "M_Screen", "M_Beacon"]
TILT = 20.0                         # front panel leans back this much
PANEL_C = (25.0, 0.0, 132.0)        # middle of the panel's face


def panel_point(u, v, out=0.0):
    """Point on the tilted front panel: u along +Y, v up the panel, out along its normal."""
    t = math.radians(TILT)
    n = (math.cos(t), 0.0, math.sin(t))
    up = (-math.sin(t), 0.0, math.cos(t))
    x, y, z = PANEL_C
    return (x + up[0] * v + n[0] * out, y + u, z + up[2] * v + n[2] * out)


def build_all():
    b = Builder(NAME, MATS)
    # plinth with a striped band round its top edge
    b.chamfer_box((0, 0, 6), (58, 68, 12), "M_Steel", bev=1.5)
    for i in range(12):
        mat = "M_Hazard" if i % 2 == 0 else "M_Black"
        y = -31.0 + i * (62.0 / 11.0)
        b.box((29.4, y, 9), (1.2, 62.0 / 11.0, 5), mat)
        b.box((-29.4, y, 9), (1.2, 62.0 / 11.0, 5), mat)
    # post
    b.chamfer_box((-2, 0, 60), (36, 50, 98), "M_Paint", bev=2.5)
    # speaker grille on the front of the post, and a blank stencil plate over it
    b.chamfer_box((16.6, 0, 86), (1.5, 30, 22), "M_Steel", bev=0.4)
    for k in range(6):
        b.box((17.6, 0, 77.5 + k * 3.4), (1.0, 26, 1.4), "M_Black")
    b.chamfer_box((16.4, 0, 52), (1.2, 32, 12), "M_Black", bev=0.3)
    # head: a deeper box with the panel leaning back on its front
    b.chamfer_box((2, 0, 132), (42, 60, 52), "M_Paint", bev=3.0)
    b.chamfer_box(PANEL_C, (6, 56, 50), "M_Paint", bev=1.5, rot=(TILT, 0, 0))
    b.chamfer_box(panel_point(0, 0, 3.2), (1.0, 50, 44), "M_Steel", bev=0.3, rot=(TILT, 0, 0))
    # amber display in a black bezel
    b.chamfer_box(panel_point(0, 13, 4.0), (1.4, 36, 12), "M_Black", bev=0.4, rot=(TILT, 0, 0))
    b.box(panel_point(0, 13, 4.9), (0.6, 31, 8), "M_Screen", rot=(TILT, 0, 0))
    # red mushroom button in a yellow collar
    b.cyl(panel_point(-11, -6, 4.6), 10.5, 2.0, "X", "M_Hazard", seg=24, rot=(TILT, 0, 0))
    b.cyl(panel_point(-11, -6, 6.8), 5.0, 3.0, "X", "M_Steel", seg=16, rot=(TILT, 0, 0))
    b.lathe([(0, 0), (8.0, 0), (8.4, 1.6), (7.6, 3.6), (5.0, 5.0), (0, 5.4)], "M_Red",
            c=panel_point(-11, -6, 8.0), seg=24, rot=(TILT - 90, 0, 0))
    # brass coin slot plate with a black slot and a small return cup under it
    b.chamfer_box(panel_point(14, -5, 4.2), (1.2, 12, 17), "M_Brass", bev=0.4, rot=(TILT, 0, 0))
    b.box(panel_point(14, -2, 4.9), (0.8, 2.2, 7), "M_Black", rot=(TILT, 0, 0))
    b.chamfer_box(panel_point(14, -12, 5.2), (3.0, 8, 3.5), "M_Brass", bev=0.5, rot=(TILT, 0, 0))
    # bolts at the panel corners
    for u in (-24, 24):
        for v in (-19, 19):
            b.cyl(panel_point(u, v, 4.0), 1.2, 1.2, "X", "M_Steel", seg=8, rot=(TILT, 0, 0))
    # handset hanging on the +Y side: cradle hooks, the handset, and a coiled cord into the post
    b.chamfer_box((6, 32, 134), (16, 4, 34), "M_Steel", bev=0.8)
    for z in (148.0, 120.0):
        b.chamfer_box((6, 36, z), (8, 6, 3), "M_Steel", bev=0.6)
    b.cyl((6, 38.5, 134), 2.6, 24, "Z", "M_Black", seg=12)
    b.chamfer_box((6, 37.5, 149), (9, 8, 6), "M_Black", bev=1.5)
    b.chamfer_box((6, 37.5, 119), (9, 8, 6), "M_Black", bev=1.5)
    coil = []
    for i in range(61):
        t = i / 60.0
        a = t * 14 * math.pi
        coil.append((6 + math.cos(a) * 2.2, 39 + math.sin(a) * 2.2 - t * 13, 115 - t * 30))
    b.tube(coil, [0.7] * len(coil), "M_Black", seg=6)
    # caged red beacon on the roof
    b.cyl((0, 0, 160), 10, 4, "Z", "M_Steel", seg=18)
    b.lathe([(0, 0), (8.0, 0), (8.0, 7), (6.5, 12), (3.5, 15), (0, 16)], "M_Beacon", c=(0, 0, 162), seg=18)
    b.torus((0, 0, 171), 9.6, 0.6, "M_Steel", seg=18, ring=6)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        b.cyl((math.cos(a) * 9.6, math.sin(a) * 9.6, 170), 0.6, 16, "Z", "M_Steel", seg=6)
    b.lathe([(0, 0), (2.5, 0), (2.5, 1.0), (0, 1.0)], "M_Steel", c=(0, 0, 178), seg=10)
    # conduit from the back of the head down into the floor
    b.tube([(-23, -14, 140), (-29, -14, 136), (-29, -14, 20), (-29, -14, 0)], [2.8] * 4, "M_Steel", seg=10)
    b.cyl((-29, -14, 2), 4.5, 4, "Z", "M_Steel", seg=12)
    o = b.finish(smooth=35)
    ucx(NAME, 0, (0, 0, 6), (58, 68, 12))
    ucx(NAME, 1, (-2, 0, 60), (36, 50, 98))
    ucx(NAME, 2, (6, 0, 132), (50, 64, 54))
    return o


def render_preview(path):
    scn = bpy.context.scene
    scn.render.engine = "BLENDER_WORKBENCH"
    scn.display.shading.light = "STUDIO"
    scn.display.shading.color_type = "MATERIAL"
    scn.render.resolution_x, scn.render.resolution_y = 900, 1100
    colors = {"M_Paint": (0.18, 0.26, 0.16), "M_Steel": (0.35, 0.35, 0.36), "M_Black": (0.03, 0.03, 0.03),
              "M_Hazard": (0.85, 0.65, 0.05), "M_Red": (0.75, 0.04, 0.03), "M_Brass": (0.6, 0.45, 0.15),
              "M_Screen": (1.0, 0.55, 0.1), "M_Beacon": (0.9, 0.08, 0.05)}
    for name, c in colors.items():
        m = bpy.data.materials.get(name)
        if m:
            m.diffuse_color = (*c, 1)
    cam = bpy.data.cameras.new("PrevCam")
    co = bpy.data.objects.new("PrevCam", cam)
    scn.collection.objects.link(co)
    scn.camera = co
    co.location = (1.7, -1.4, 1.75)
    co.rotation_euler = (math.radians(78), 0, math.radians(52))
    cam.lens = 45
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    scn.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(co)
