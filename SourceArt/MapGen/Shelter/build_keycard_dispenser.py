"""SM_Shelter_KeycardDispenser: the escape keycard dispenser that stands in the shelter's shop corner.

Old ticket machine in the same green paint as the crew call terminal: plinth with a hazard band, a tall cabinet with a
hood, an amber display in a black bezel, a blank brass name plate, a red mushroom button in a yellow collar, a card
mouth with a hazard frame over a steel tray that sticks out of the front (the card drops onto it), vent slits on the
sides and a caged amber lamp on the roof. Origin on the floor at the middle of the plinth, front +X.
About 50 x 60 cm, 165 cm tall. The card tray's floor is at TRAY_TOP, its middle at TRAY_X.
Load mapgen_blender.py first; run_keycard_dispenser.py does both and exports the FBX.
"""
import math

NAME = "SM_Shelter_KeycardDispenser"
MATS = ["M_Paint", "M_Steel", "M_Black", "M_Hazard", "M_Red", "M_Brass", "M_Screen", "M_Beacon"]
FRONT = 20.0                        # front face of the cabinet
TRAY_X = FRONT + 5.0                # middle of the card tray
TRAY_TOP = 74.0                     # top of the tray floor


def build_all():
    b = Builder(NAME, MATS)
    # plinth with a striped band on the front and back
    b.chamfer_box((0, 0, 6), (48, 60, 12), "M_Steel", bev=1.5)
    for i in range(10):
        mat = "M_Hazard" if i % 2 == 0 else "M_Black"
        y = -27.0 + i * 6.0
        b.box((24.4, y, 9), (1.2, 6.0, 5), mat)
        b.box((-24.4, y, 9), (1.2, 6.0, 5), mat)
    # cabinet and hood
    b.chamfer_box((0, 0, 80), (40, 52, 136), "M_Paint", bev=2.5)
    b.chamfer_box((1.5, 0, 150), (45, 58, 6), "M_Paint", bev=1.5)
    b.chamfer_box((FRONT + 1.0, 0, 144), (3, 54, 4), "M_Black", bev=0.6)
    # amber display in a black bezel, a blank brass plate under it
    b.chamfer_box((FRONT + 0.6, 0, 126), (1.4, 36, 15), "M_Black", bev=0.4)
    b.box((FRONT + 1.4, 0, 126), (0.6, 31, 10.5), "M_Screen")
    b.chamfer_box((FRONT + 0.5, 0, 111), (1.0, 30, 7), "M_Brass", bev=0.3)
    # red mushroom button in a yellow collar, with a small steel guard plate
    b.chamfer_box((FRONT + 0.4, 0, 96), (0.8, 26, 18), "M_Steel", bev=0.3)
    b.cyl((FRONT + 1.6, 0, 96), 6.5, 2.0, "X", "M_Hazard", seg=20)
    b.cyl((FRONT + 3.4, 0, 96), 3.2, 2.4, "X", "M_Steel", seg=14)
    b.lathe([(0, 0), (5.0, 0), (5.3, 1.2), (4.7, 2.6), (3.0, 3.6), (0, 3.9)], "M_Red",
            c=(FRONT + 4.4, 0, 96), seg=20, rot=(-90, 0, 0))
    # card mouth: black opening in a striped frame
    for i in range(8):
        mat = "M_Hazard" if i % 2 == 0 else "M_Black"
        b.box((FRONT + 0.5, -14.0 + i * 4.0, 86.5), (1.0, 4.0, 2.0), mat)
    b.box((FRONT + 0.5, 0, 77.5), (1.0, 32, 1.6), "M_Hazard")
    for y in (-15.0, 15.0):
        b.box((FRONT + 0.5, y, 82), (1.0, 2.0, 11), "M_Hazard")
    b.box((FRONT + 0.6, 0, 82), (1.0, 28, 7), "M_Black")
    # tray that sticks out under the mouth: floor, lip and side cheeks
    b.chamfer_box((TRAY_X, 0, TRAY_TOP - 0.8), (11, 28, 1.6), "M_Steel", bev=0.4)
    b.chamfer_box((TRAY_X + 5.2, 0, TRAY_TOP + 1.2), (1.2, 28, 4), "M_Steel", bev=0.3)
    for y in (-14.4, 14.4):
        b.chamfer_box((TRAY_X, y, TRAY_TOP + 1.8), (11, 1.2, 5), "M_Steel", bev=0.3)
    # vent slits on both sides
    for side in (-1, 1):
        for k in range(7):
            b.box((-4, side * 26.3, 40 + k * 4.0), (22, 0.8, 1.4), "M_Black")
    # bolts on the front corners
    for y in (-22, 22):
        for z in (20, 140):
            b.cyl((FRONT + 0.6, y, z), 1.1, 1.2, "X", "M_Steel", seg=8)
    # caged amber lamp on the roof
    b.cyl((0, 0, 155), 7.5, 4, "Z", "M_Steel", seg=16)
    b.lathe([(0, 0), (5.5, 0), (5.5, 5), (4.5, 8), (2.5, 10), (0, 10.5)], "M_Beacon", c=(0, 0, 157), seg=16)
    b.torus((0, 0, 163), 6.8, 0.5, "M_Steel", seg=16, ring=6)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        b.cyl((math.cos(a) * 6.8, math.sin(a) * 6.8, 162), 0.5, 11, "Z", "M_Steel", seg=6)
    # conduit down the back into the floor
    b.tube([(-20, 14, 130), (-25, 14, 126), (-25, 14, 18), (-25, 14, 0)], [2.4] * 4, "M_Steel", seg=10)
    b.cyl((-25, 14, 2), 4.0, 4, "Z", "M_Steel", seg=12)
    o = b.finish(smooth=35)
    ucx(NAME, 0, (0, 0, 6), (48, 60, 12))
    ucx(NAME, 1, (0, 0, 80), (40, 52, 136))
    ucx(NAME, 2, (1.5, 0, 150), (45, 58, 6))
    # the card tray: floor, front lip and the two cheeks, so the printed card stays on it
    ucx(NAME, 3, (TRAY_X, 0, TRAY_TOP - 0.8), (11, 28, 1.6))
    ucx(NAME, 4, (TRAY_X + 5.2, 0, TRAY_TOP + 1.2), (1.2, 28, 4))
    ucx(NAME, 5, (TRAY_X, -14.4, TRAY_TOP + 1.8), (11, 1.2, 5))
    ucx(NAME, 6, (TRAY_X, 14.4, TRAY_TOP + 1.8), (11, 1.2, 5))
    return o


def render_preview(path):
    scn = bpy.context.scene
    scn.render.engine = "BLENDER_WORKBENCH"
    scn.display.shading.light = "STUDIO"
    scn.display.shading.color_type = "MATERIAL"
    scn.render.resolution_x, scn.render.resolution_y = 900, 1100
    colors = {"M_Paint": (0.18, 0.26, 0.16), "M_Steel": (0.35, 0.35, 0.36), "M_Black": (0.03, 0.03, 0.03),
              "M_Hazard": (0.85, 0.65, 0.05), "M_Red": (0.75, 0.04, 0.03), "M_Brass": (0.6, 0.45, 0.15),
              "M_Screen": (1.0, 0.55, 0.1), "M_Beacon": (1.0, 0.6, 0.1)}
    for name, c in colors.items():
        m = bpy.data.materials.get(name)
        if m:
            m.diffuse_color = (*c, 1)
    cam = bpy.data.cameras.new("PrevCam")
    co = bpy.data.objects.new("PrevCam", cam)
    scn.collection.objects.link(co)
    scn.camera = co
    co.location = (1.6, 1.3, 1.6)
    co.rotation_euler = (math.radians(80), 0, math.radians(130))
    cam.lens = 45
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    scn.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(co)
