"""Giant black hand that comes down from the sky to crush a player who lingers in the edge field.

Run inside Blender:
    exec(open(r"<repo>/SourceArt/MapGen/EdgeField/build_voidhand.py", encoding="utf-8").read())

Makes two meshes (UE cm) and exports one FBX per mesh next to this file:
    SM_Field_VoidHand   palm-down right hand + forearm stub, 11 m tall.
                        Origin = the ground contact point under the palm, so dropping the actor
                        to the player's feet lands the palm flat on them.
                        The stub ends vertical at local (-40, 0, 1100) with radius 120.
    SM_Field_VoidArm    straight arm segment, 10 m long, radius 120 at both ends, origin at the
                        bottom. Stack or scale it along Z from the stub's end to reach the sky.

Writes Textures/T_Field_VoidFlesh_{BC,N,R}.png: near-black fibrous skin, deliberately uniform so
it reads the same on the palm (planar UV) and on the fingers and arm (tube UV).
"""
import bpy, math, os, random
import numpy as np
from mathutils import Vector

REPO = r"D:\Unreal_Project\project-temp"
exec(open(os.path.join(REPO, r"SourceArt\MapGen\Tools\mapgen_blender.py"), encoding="utf-8").read())

OUT = os.path.join(REPO, r"SourceArt\MapGen\EdgeField")
TEX = os.path.join(OUT, "Textures")
MAT = "M_VoidFlesh"

HAND = "SM_Field_VoidHand"
ARM = "SM_Field_VoidArm"

ARM_R = 100.0                       # arm radius where the two meshes meet
WRIST_SOCKET = (-40.0, 0.0, 1100.0)  # where SM_Field_VoidArm sits on the hand (hand-local, UE cm)
ARM_LEN = 1000.0

# name, base Y, fan (deg, + = away from the thumb), length, radius
FINGERS = [
    ("index", -145.0, -15.0, 420.0, 50.0),
    ("middle", -48.0, -4.0, 470.0, 54.0),
    ("ring", 48.0, 9.0, 430.0, 50.0),
    ("pinky", 142.0, 24.0, 350.0, 42.0),
]
PALM_Z = 86.0       # height of the finger roots above the ground
TIP_Z = 22.0        # height of the finger tips (the claws go below this)


# ---------------------------------------------------------------- helpers
def smooth01(e0, e1, x):
    """Scalar smoothstep"""
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def sinew(n, amp=0.06, fade_start=False):
    """Lumpy tendon relief for tube(). Fades to 0 at the last ring (and the first, with
    fade_start) so a segment's ends stay perfect circles and still butt against the next one."""
    def f(i, a):
        k = min(1.0, (n - 1 - i) / 1.5)
        if fade_start:
            k = min(k, i / 1.5)
        return 1 + amp * k * (0.6 * math.sin(3 * a + 1.3 * i) + 0.4 * math.sin(5 * a - 0.9 * i))
    return f


def finger(b, by, fan_deg, length, radius, base_x=130.0, base_z=PALM_Z, segs=7):
    """One splayed finger pressing down on the ground, plus the claw at its tip.
    Starts inside the palm so the knuckle bulge pokes out of the palm edge."""
    a = math.radians(fan_deg)
    d = Vector((math.cos(a), math.sin(a), 0.0))
    start = Vector((base_x, by, base_z))
    pts, radii = [], []
    for i in range(segs + 1):
        t = i / segs
        drop = (base_z - TIP_Z) * smooth01(0.25, 1.0, t)
        pts.append(tuple(start + d * (length * t) + Vector((0, 0, -drop))))
        # knuckle bulge at the root, two softer joints, thinning towards the tip
        joint = 0.06 * (math.cos(2 * math.pi * (t * 2.6)) * 0.5 + 0.5)
        radii.append(radius * (1.12 - 0.52 * t + joint))
    b.tube(pts, radii, MAT, seg=10, cap_start=True, ring_scale=sinew(segs + 1, 0.05))

    # claw: keeps going forward but digs down past the ground plane
    tip = Vector(pts[-1])
    cd = (d * 0.55 + Vector((0, 0, -0.9))).normalized()
    cl = radius * 1.7
    cpts = [tuple(tip + cd * (cl * j / 3)) for j in range(4)]
    b.tube(cpts, [radius * 0.62, radius * 0.5, radius * 0.3, radius * 0.06], MAT, seg=8, cap_start=True)


def palm_squash(x, y, z):
    """Narrow at the wrist, wide across the knuckles, thickest at the heel of the palm"""
    f = (x + 180.0) / 360.0
    y *= 0.80 + 0.22 * f
    if z > 0:
        z *= 0.85 + 0.25 * (1 - f)
    return (x, y, z)


# ---------------------------------------------------------------- meshes
def build_hand():
    b = Builder(HAND, [MAT])
    b.round_box((0, 0, PALM_Z), (360, 400, 150), MAT, r=80, steps=4, squash=palm_squash)
    for _, by, fan, L, r in FINGERS:
        finger(b, by, fan, L, r)
    # thumb: lower, swung out to the -Y side, pressing down with the rest
    finger(b, -182.0, -62.0, 350.0, 66.0, base_x=25.0, base_z=78.0, segs=6)

    # forearm stub: leaves the back of the palm, swings back and rises to the socket.
    # The last two points share X so the stub ends dead vertical.
    arm_pts = [(-80, 0, 62), (-145, 0, 160), (-165, 0, 320), (-140, 0, 540),
               (-95, 0, 780), (-42, 0, 990), WRIST_SOCKET]
    arm_r = [102, 104, 118, 126, 116, 104, ARM_R]
    b.tube(arm_pts, arm_r, MAT, seg=12, cap_start=True, ring_scale=sinew(len(arm_pts), 0.07))
    return b.finish(smooth=38)


def build_arm():
    """Straight stackable segment. Both ends are exact circles of radius ARM_R."""
    b = Builder(ARM, [MAT])
    n = 9
    pts = [(0, 0, ARM_LEN * i / (n - 1)) for i in range(n)]
    b.tube(pts, [ARM_R] * n, MAT, seg=12, cap_start=True, ring_scale=sinew(n, 0.05, fade_start=True))
    return b.finish(location=(700, 0, 0), smooth=38)


# ---------------------------------------------------------------- textures
def build_textures():
    fib = noise(2.0, 1.0, 26.0, seed=13)    # long stringy fibres along the part
    pore = noise(1.3, 1.0, 1.0, seed=17)
    wrinkle = noise(2.4, 1.0, 1.0, seed=19)
    blot = noise(3.0, 1.0, 1.0, seed=23)    # broad wet/dry patches

    base = np.array([0.020, 0.018, 0.018])  # near black
    high = np.array([0.058, 0.054, 0.052])  # cold grey along the fibres
    deep = np.array([0.032, 0.009, 0.008])  # dark red deep in the creases
    k = norm01(0.6 * fib + 0.4 * pore)[..., None]
    col = base * (1 - k) + high * k
    crease = sstep(0.35, 1.0, norm01(-wrinkle))[..., None]
    col = col * (1 - crease) + deep * crease
    col *= (0.75 + 0.5 * norm01(blot))[..., None]
    save_png("T_Field_VoidFlesh_BC", col, TEX)

    h = 0.55 * fib + 0.30 * wrinkle + 0.15 * pore
    save_png("T_Field_VoidFlesh_N", normal_from_height(h, 0.8), TEX, srgb=False)
    rough = 0.80 - 0.20 * sstep(0.2, 1.0, norm01(blot)) + 0.05 * pore
    save_png("T_Field_VoidFlesh_R", rough, TEX, srgb=False)


# ---------------------------------------------------------------- run
def run():
    random.seed(5)
    for ob in [o for o in bpy.data.objects if o.type == "MESH" and o.name not in (HAND, ARM)]:
        bpy.data.objects.remove(ob)
    ensure_material(MAT, (0.02, 0.018, 0.018), 0.8)
    build_textures()
    preview_texture(MAT, os.path.join(TEX, "T_Field_VoidFlesh_BC.png"))
    for ob in (build_hand(), build_arm()):
        export_fbx(ob.name, OUT)
        print(ob.name, len(ob.data.polygons), "faces", tuple(round(x, 2) for x in ob.dimensions))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "VoidHand.blend"))


run()
