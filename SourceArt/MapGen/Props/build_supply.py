"""Steel supply chest for the start module (SM_Prop_SupplyChest). The team's starting equipment lies on its lid.

A long painted steel footlocker: pressed ribs on the long sides, a steel rim band and corner guards, two skid
rails underneath, side carry handles, two front latches with an open padlock hasp and two rear hinges.
The lid is a separate shell, slightly wider than the body, with a raised flat panel on top so items can rest on it.

Material slots (mapped in UE):
    M_ChestPaint   painted body and lid   -> a MI_Junk_Paint* colour instance
    M_ChestSteel   bare/worn steel parts  -> MI_Junk_Rust

Run inside Blender after loading mapgen_blender.py (or headless, see the bottom of this file):
    exec(open(r"<repo>/SourceArt/MapGen/Props/build_supply.py", encoding="utf-8").read())
    build_supply_chest()
    export_fbx("SM_Prop_SupplyChest", OUT)
All sizes are UE cm. Pivot is the bottom centre, front (latches) faces -Y.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
W, D = 110.0, 55.0     # body footprint
FOOT = 4.0             # skid rail height
BODY_TOP = 40.0        # top of the body walls
LID_T = 7.0            # lid shell height
PANEL = 1.0            # raised panel on the lid
H = BODY_TOP + LID_T + PANEL   # 48 cm, flat top for the items


def build_supply_chest(name="SM_Prop_SupplyChest", seed=5):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, ["M_ChestPaint", "M_ChestSteel"])
    lw, ld = W + 2.4, D + 2.4
    ZC, HZ = (FOOT + BODY_TOP) / 2, BODY_TOP - FOOT      # centre and height of the body wall

    def rivets(xs, y, zs, axis="Y"):
        """Row of rivet heads. axis is the one they stick out along."""
        for x in xs:
            for z in zs:
                c = (x, y, z) if axis == "Y" else (y, x, z)
                b.cyl(c, 0.5, 1.0, axis, "M_ChestSteel", seg=6, jitter=0)

    # skid rails under both ends
    for s in (-1, 1):
        b.chamfer_box((s * (W / 2 - 13), 0, FOOT / 2), (9, D - 6, FOOT), "M_ChestSteel", bev=0.7,
                      taper=(1.25, 1.0))
    # body shell with a steel band top and bottom
    b.chamfer_box((0, 0, ZC), (W, D, HZ), "M_ChestPaint", bev=1.2)
    for z in (FOOT + 2.0, BODY_TOP - 2.0):
        b.chamfer_box((0, 0, z), (W + 1.2, D + 1.2, 4), "M_ChestSteel", bev=0.5)
    # pressed panel on each long side: a rib running round it, and rivets through the bands
    for sy in (-1, 1):
        y = sy * (D / 2 + 0.4)
        for z in (FOOT + 7, BODY_TOP - 7):
            b.chamfer_box((0, y, z), (W - 26, 0.9, 1.8), "M_ChestPaint", bev=0.3)
        for x in (-(W / 2 - 13), W / 2 - 13):
            b.chamfer_box((x, y, ZC), (1.8, 0.9, HZ - 14), "M_ChestPaint", bev=0.3)
        rivets([-45 + 15 * i for i in range(7)], sy * (D / 2 + 0.9), (FOOT + 2.0, BODY_TOP - 2.0))
    # the back gets a rib down the middle, the front keeps a flat plate for the stencil
    b.chamfer_box((0, D / 2 + 0.4, ZC), (1.8, 0.9, HZ - 14), "M_ChestPaint", bev=0.3)
    b.chamfer_box((0, -(D / 2 + 0.5), 22), (38, 0.9, 11), "M_ChestPaint", bev=0.4)

    # L shaped corner guards, riveted
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.chamfer_box((sx * (W / 2 - 4), sy * (D / 2 + 0.7), ZC), (8, 1.4, HZ), "M_ChestSteel", bev=0.35)
            b.chamfer_box((sx * (W / 2 + 0.7), sy * (D / 2 - 4), ZC), (1.4, 8, HZ), "M_ChestSteel", bev=0.35)
            rivets([sx * (W / 2 - 4)], sy * (D / 2 + 1.3), (13, 31))
            rivets([sy * (D / 2 - 4)], sx * (W / 2 + 1.3), (13, 31), axis="X")

    # drop handles on the short sides: two brackets and a bent bar hanging in them
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.chamfer_box((sx * (W / 2 + 1.6), sy * 10, 30), (4.2, 3.6, 7), "M_ChestSteel", bev=0.5)
        pts = [(sx * (W / 2 + 2.4), -10, 29.5), (sx * (W / 2 + 5.4), -8.5, 25), (sx * (W / 2 + 6.2), 0, 23.5),
               (sx * (W / 2 + 5.4), 8.5, 25), (sx * (W / 2 + 2.4), 10, 29.5)]
        b.tube(pts, [0.8] * 5, "M_ChestSteel", seg=6)

    # lid: a shell a little wider than the body, a riveted lip band and the flat top panel
    b.chamfer_box((0, 0, BODY_TOP + LID_T / 2), (lw, ld, LID_T), "M_ChestPaint", bev=1.0)
    b.chamfer_box((0, 0, BODY_TOP + 1.4), (lw + 0.8, ld + 0.8, 2.8), "M_ChestSteel", bev=0.4)
    for sy in (-1, 1):
        rivets([-45 + 15 * i for i in range(7)], sy * (ld / 2 + 0.7), (BODY_TOP + 1.4,))
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.chamfer_box((sx * (lw / 2 - 5), sy * (ld / 2 - 5), BODY_TOP + LID_T - 0.5), (10, 10, 1.4),
                          "M_ChestSteel", bev=0.35)
    # the items rest here: one flat face at 48 cm
    b.chamfer_box((0, 0, BODY_TOP + LID_T + PANEL / 2), (lw - 13, ld - 13, PANEL), "M_ChestPaint", bev=0.4)

    # rear hinges: a leaf on the lid and on the body with the barrel between them
    for x in (-32, 32):
        b.chamfer_box((x, D / 2 + 1.4, BODY_TOP - 5), (13, 1.2, 8), "M_ChestSteel", bev=0.3)
        b.chamfer_box((x, ld / 2 + 0.6, BODY_TOP + 4), (13, 1.2, 7), "M_ChestSteel", bev=0.3)
        b.cyl((x, D / 2 + 2.4, BODY_TOP + 0.5), 1.4, 13, "X", "M_ChestSteel", seg=10, jitter=0)

    # front draw latches: base plate on the body, the lever over it, the keeper on the lid
    for x in (-34, 34):
        b.chamfer_box((x, -(D / 2 + 0.9), BODY_TOP - 8), (9, 1.4, 10), "M_ChestSteel", bev=0.3)
        b.chamfer_box((x, -(D / 2 + 2.1), BODY_TOP - 5), (6, 1.4, 12), "M_ChestSteel", bev=0.45,
                      rot=(0, 0, rnd.uniform(-3, 3)))
        b.chamfer_box((x, -(ld / 2 + 0.6), BODY_TOP + 3.5), (8, 1.2, 5.5), "M_ChestSteel", bev=0.3)
    # centre hasp with an open padlock hanging from it
    b.chamfer_box((0, -(ld / 2 + 0.6), BODY_TOP + 2.5), (5.5, 1.2, 7), "M_ChestSteel", bev=0.3)
    b.chamfer_box((0, -(D / 2 + 1.0), BODY_TOP - 5), (4.5, 1.4, 11), "M_ChestSteel", bev=0.3)
    b.chamfer_box((1.0, -(D / 2 + 1.9), BODY_TOP - 9.5), (3.6, 2.2, 5.0), "M_ChestSteel", bev=0.7, rot=(0, 0, 10))
    b.torus((1.0, -(D / 2 + 1.9), BODY_TOP - 6.0), 1.8, 0.4, "M_ChestSteel", seg=14, ring=6, rot=(0, 0, 90))

    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, H / 2), (W + 3, D + 3, H))
    return o


def preview_supply_materials():
    """Viewport colours close to the UE instances, for renders only."""
    ensure_material("M_ChestPaint", (0.16, 0.19, 0.12), 0.7)
    ensure_material("M_ChestSteel", (0.22, 0.17, 0.13), 0.6)


if __name__ == "__main__" and bpy.app.background:
    # headless: blender -b --python mapgen_blender.py --python build_supply.py
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob)
    preview_supply_materials()
    build_supply_chest()
    export_fbx("SM_Prop_SupplyChest", OUT)
    bpy.ops.wm.save_as_mainfile(filepath=OUT + r"\Props_SupplyChest.blend")
    print("supply chest exported")
