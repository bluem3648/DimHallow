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

    # skid rails along X under both ends
    for s in (-1, 1):
        b.box((s * (W / 2 - 12), 0, FOOT / 2), (6, D - 4, FOOT), "M_ChestSteel")

    # body shell
    b.box((0, 0, (FOOT + BODY_TOP) / 2), (W, D, BODY_TOP - FOOT), "M_ChestPaint")
    # bottom and top steel bands
    b.box((0, 0, FOOT + 1.5), (W + 0.8, D + 0.8, 3), "M_ChestSteel")
    b.box((0, 0, BODY_TOP - 1.5), (W + 0.8, D + 0.8, 3), "M_ChestSteel")

    # pressed ribs on the long sides
    for sy in (-1, 1):
        for x in (-30, 0, 30):
            if sy == -1 and x == 0:
                continue  # front centre is left flat for the stencil band
            b.box((x, sy * (D / 2 + 0.4), (FOOT + BODY_TOP) / 2 + 1), (4, 0.8, BODY_TOP - FOOT - 10), "M_ChestPaint")
    # painted stencil plate on the front, slightly proud
    b.box((0, -(D / 2 + 0.3), 22), (36, 0.6, 10), "M_ChestPaint")

    # corner guards (L shaped, two thin plates per corner)
    for sx in (-1, 1):
        for sy in (-1, 1):
            zc, hz = (FOOT + BODY_TOP) / 2, BODY_TOP - FOOT
            b.box((sx * (W / 2 - 3.5), sy * (D / 2 + 0.5), zc), (7, 1.0, hz), "M_ChestSteel")
            b.box((sx * (W / 2 + 0.5), sy * (D / 2 - 3.5), zc), (1.0, 7, hz), "M_ChestSteel")

    # carry handles on the short sides: bracket plates and a round bar
    for sx in (-1, 1):
        x = sx * (W / 2 + 1)
        for sy in (-1, 1):
            b.box((x + sx * 1.5, sy * 9, 30), (3, 3, 6), "M_ChestSteel")
        b.cyl((x + sx * 3.2, 0, 28.5), 1.1, 21, "Y", "M_ChestSteel", seg=10, jitter=0)

    # lid shell, a little wider than the body so it overhangs
    lw, ld = W + 2.4, D + 2.4
    b.box((0, 0, BODY_TOP + LID_T / 2), (lw, ld, LID_T), "M_ChestPaint")
    b.box((0, 0, BODY_TOP + 1.2), (lw + 0.6, ld + 0.6, 2.4), "M_ChestSteel")   # lid lip band
    # raised flat panel on top; this is where the items rest
    b.box((0, 0, BODY_TOP + LID_T + PANEL / 2), (lw - 12, ld - 12, PANEL), "M_ChestPaint")
    # lid corner caps
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box((sx * (lw / 2 - 4), sy * (ld / 2 - 4), BODY_TOP + LID_T - 0.2), (8.6, 8.6, 0.8), "M_ChestSteel")

    # rear hinges: leaf plates on the lid and body, barrel along X at the back edge
    for x in (-32, 32):
        b.box((x, D / 2 + 1.6, BODY_TOP + 2.5), (14, 0.8, 8), "M_ChestSteel")
        b.cyl((x, D / 2 + 2.2, BODY_TOP), 1.3, 14, "X", "M_ChestSteel", seg=10, jitter=0)

    # front latches: base plate on the body, a lever, the keeper on the lid
    for x in (-34, 34):
        y = -(D / 2 + 0.8)
        b.box((x, y, BODY_TOP - 7), (8, 1.2, 9), "M_ChestSteel")
        b.box((x, y - 1.0, BODY_TOP - 4), (5, 1.2, 11), "M_ChestSteel", rot=(rnd.uniform(-4, 4), 0, 0))
        b.box((x, -(ld / 2 + 0.5), BODY_TOP + 3.5), (7, 1.0, 5), "M_ChestSteel")
    # centre hasp with an open padlock hanging from it
    b.box((0, -(ld / 2 + 0.5), BODY_TOP + 2), (5, 1.0, 7), "M_ChestSteel")
    b.box((0, -(D / 2 + 1.2), BODY_TOP - 6), (3.2, 1.6, 4.5), "M_ChestSteel", rot=(0, 0, 12))
    b.torus((0.8, -(D / 2 + 1.4), BODY_TOP - 3), 1.6, 0.35, "M_ChestSteel", seg=12, ring=6, rot=(0, 0, 90))

    o = b.finish()
    for p in o.data.polygons:
        p.use_smooth = False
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
