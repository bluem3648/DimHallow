"""Wooden shipping crates (SM_Prop_Crate_A / _B) and the rough pine texture.

Framed crate: slatted panels with gaps, an outer frame of rails and stiles with a diagonal brace on every face,
nail heads at the joints, two skids underneath. The lid is tight planks, flat at the top so items can sit on it.
Crate_B is smaller and has one broken side slat.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Props/build_crate.py", encoding="utf-8").read())
    build_crate_textures()   # T_Prop_CratePine_BC/N/R into Props/Textures
    build_crate("SM_Prop_Crate_A", 80, 60, 62, seed=3)
    build_crate("SM_Prop_Crate_B", 60, 45, 46, seed=8, broken=True)
    export_fbx(...)
All sizes are UE cm. Pivot is the bottom centre.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
OUT_TEX = OUT + r"\Textures"
TF = 2.0       # frame board thickness
TP = 1.6       # panel slat thickness
FW = 7.5       # frame board width
LID = 2.0      # lid plank thickness
SKID = 6.0     # skid height


def _face(b, rnd, axis, sign, W, D, z0, z1, broken=False):
    """One side of the crate. axis 'Y': face normal is +/-Y and the face spans X (width W);
    axis 'X': normal +/-X, spans Y (width D). Frame layer is outermost, slats behind it."""
    span = W if axis == "Y" else D
    depth = D if axis == "Y" else W
    # side faces sit between the front/back panels so corners do not overlap
    inset = 0.0 if axis == "Y" else TF + TP
    s0 = -span / 2 + inset
    s1 = span / 2 - inset
    h = z1 - z0
    out = sign * depth / 2

    def P(u, n, z):
        """u along the face, n = distance inward from the outer surface, z height -> UE position."""
        p = out - sign * n
        return (u, p, z) if axis == "Y" else (p, u, z)

    def S(du, dn, dz):
        return (du, dn, dz) if axis == "Y" else (dn, du, dz)

    def R(rot_in_face, twist=0.0):
        # rotation in the face plane: pitch for Y faces (XZ plane), roll for X faces (YZ plane)
        return (rot_in_face * sign, twist, 0) if axis == "Y" else (0, twist, -rot_in_face * sign)

    # slats: 4 horizontal boards with small gaps
    n = 4
    gap = 1.2
    sh = (h - (n + 1) * gap) / n
    for i in range(n):
        zc = z0 + gap + sh / 2 + i * (sh + gap)
        if broken and i == 2:
            # broken slat: two short pieces left, the middle is gone
            L = (s1 - s0) * 0.32
            b.box(P(s0 + L / 2, TF + TP / 2, zc), S(L, TP, sh), "M_Pine", rot=R(rnd.uniform(-3, 3)))
            b.box(P(s1 - L * 0.3, TF + TP / 2, zc - 0.8), S(L * 0.6, TP, sh * 0.85), "M_Pine", rot=R(-6))
            continue
        b.box(P((s0 + s1) / 2, TF + TP / 2, zc + rnd.uniform(-0.2, 0.2)), S(s1 - s0, TP, sh),
              "M_Pine", rot=R(rnd.uniform(-0.4, 0.4)))
    # frame: top / bottom rails across the whole face, stiles between them
    fs0 = -span / 2 + (0.0 if axis == "Y" else TF)
    fs1 = span / 2 - (0.0 if axis == "Y" else TF)
    for zc in (z0 + FW / 2, z1 - FW / 2):
        b.box(P((fs0 + fs1) / 2, TF / 2, zc), S(fs1 - fs0, TF, FW), "M_Pine", rot=R(rnd.uniform(-0.3, 0.3)))
    for u in (fs0 + FW / 2, fs1 - FW / 2):
        b.box(P(u, TF / 2 + 0.05, (z0 + z1) / 2), S(FW, TF, h - 2 * FW + 0.2), "M_Pine")
    # diagonal brace between the stiles and rails
    bw = (fs1 - fs0) - 2 * FW
    bh = h - 2 * FW
    ang = math.degrees(math.atan2(bh, bw)) * (1 if rnd.random() < 0.5 else -1)
    L = math.hypot(bw, bh) - FW * 1.4
    b.box(P((fs0 + fs1) / 2, TF / 2 + 0.1, (z0 + z1) / 2), S(L, TF, FW * 0.9), "M_Pine", rot=R(ang))
    # nail heads: two per joint of rail and stile, plus one at each end of the brace
    for u in (fs0 + FW / 2, fs1 - FW / 2):
        for zc in (z0 + FW / 2, z1 - FW / 2):
            for k in (-1, 1):
                _nail(b, P(u + k * 1.8, -0.1, zc + rnd.uniform(-1.5, 1.5)), axis)
    for k in (-1, 1):
        ex = k * (bw / 2 - 3) * (1 if ang > 0 else -1)
        ez = k * (bh / 2 - 3)
        _nail(b, P((fs0 + fs1) / 2 + ex, -0.1, (z0 + z1) / 2 + ez), axis)


def _nail(b, c, axis):
    b.cyl(c, 0.42, 0.35, "Y" if axis == "Y" else "X", "M_Nail", seg=8, jitter=0.0)


def build_crate(name, W, D, H, seed=1, broken=False):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, ["M_Pine", "M_PineInner", "M_Nail"])
    z0, z1 = SKID, H - LID
    # skids along X under the crate
    for s in (-1, 1):
        b.box((0, s * (D / 2 - 6), SKID / 2), (W - 2, 7, SKID), "M_Pine", rot=(0, rnd.uniform(-0.6, 0.6), 0))
    # floor boards (seen through the gaps and the broken slat)
    b.box((0, 0, z0 + 0.8), (W - 2 * (TF + TP), D - 2 * (TF + TP), 1.6), "M_PineInner")
    for axis, sign in (("Y", -1), ("Y", 1), ("X", -1), ("X", 1)):
        _face(b, rnd, axis, sign, W, D, z0, z1, broken=broken and axis == "Y" and sign == -1)
    # lid: tight planks across the short side, flat on top, slightly proud of the frame
    n = max(3, round(W / 14))
    pw = W / n
    for i in range(n):
        x = -W / 2 + pw * (i + 0.5)
        b.box((x, 0, H - LID / 2), (pw - 0.35, D + 0.6, LID), "M_Pine", rot=(0, rnd.uniform(-0.25, 0.25), 0))
        for s in (-1, 1):
            for k in (-1, 1):
                b.cyl((x + k * pw * 0.25, s * (D / 2 - TF / 2), H + 0.1), 0.42, 0.35, "Z", "M_Nail", seg=8, jitter=0.0)
    o = b.finish()
    m = o.modifiers.new("Bevel", "BEVEL")
    m.width, m.segments, m.limit_method, m.angle_limit = 0.0025, 2, "ANGLE", math.radians(35)
    with bpy.context.temp_override(object=o, active_object=o, selected_objects=[o]):
        bpy.ops.object.modifier_apply(modifier=m.name)
    o.data.shade_smooth()
    o.data.set_sharp_from_angle(angle=math.radians(30))
    for u in [u for u in bpy.data.objects if u.name.startswith("UCX_%s_" % name)]:
        bpy.data.objects.remove(u)
    ucx(name, 0, (0, 0, H / 2), (W, D + 0.6, H))
    return o


# ---------------------------------------------------------------- texture
def build_crate_textures():
    """Rough sawn, weathered pine. Tile = 1 m, grain along image X."""
    global TEX_N, _fx, _fy
    TEX_N = 2048
    _fy = np.fft.fftfreq(TEX_N)[:, None]
    _fx = np.fft.fftfreq(TEX_N)[None, :]
    N = TEX_N
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32) / N
    warp = 0.03 * noise(2.8, sx=8.0, seed=41) + 0.005 * noise(2.0, sx=5.0, seed=42)
    t = (yy + warp) * 26.0
    f = t - np.floor(t)
    late = sstep(0.70, 0.93, f) * (1 - sstep(0.95, 1.0, f))
    late *= 0.5 + 0.5 * norm01(noise(2.4, sx=10.0, seed=43))
    # band-saw marks: faint arcs across the grain, every ~2.5 cm
    saw = 0.5 + 0.5 * np.sin((xx + 0.02 * noise(2.5, seed=44)) * 2 * math.pi * 40)
    saw = saw ** 6
    fuzz = noise(1.6, sx=20.0, seed=45)                      # torn fibres of rough sawn wood
    knots = sstep(2.8, 3.4, noise(3.2, sx=1.5, seed=46))     # a few dark knots
    weather = norm01(noise(2.6, seed=47))
    stain = sstep(1.0, 2.2, noise(2.8, seed=48))             # water stains

    fresh = np.array([0.42, 0.33, 0.22])
    grey = np.array([0.30, 0.29, 0.27])
    late_c = np.array([0.27, 0.20, 0.13])
    base = fresh * (1 - 0.65 * weather[..., None]) + grey * 0.65 * weather[..., None]
    col = base * (1 - 0.55 * late[..., None]) + late_c * 0.55 * late[..., None]
    col *= (0.93 + 0.05 * fuzz - 0.06 * saw)[..., None]
    col = col * (1 - 0.7 * knots[..., None]) + np.array([0.12, 0.08, 0.05]) * 0.7 * knots[..., None]
    col *= (1 - 0.3 * stain)[..., None]

    h = 0.5 - 0.2 * late + 0.10 * fuzz - 0.12 * saw - 0.15 * knots
    rough = np.clip(0.72 + 0.12 * weather + 0.08 * fuzz * 0.3 - 0.12 * stain, 0, 1)
    save_png("T_Prop_CratePine_BC", col, OUT_TEX)
    save_png("T_Prop_CratePine_N", normal_from_height(h, 2.0), OUT_TEX, False)
    save_png("T_Prop_CratePine_R", rough, OUT_TEX, False)


def preview_crate_materials():
    """Hook the pine maps into the Blender materials for renders."""
    for mat, tint in (("M_Pine", None), ("M_PineInner", (0.55, 0.52, 0.5))):
        m = ensure_material(mat)
        nt = m.node_tree
        for x in [x for x in nt.nodes if x.type in ("TEX_IMAGE", "NORMAL_MAP", "MIX_RGB", "MIX")]:
            nt.nodes.remove(x)
        bsdf = next(x for x in nt.nodes if x.type == "BSDF_PRINCIPLED")

        def img(name, nc):
            t = nt.nodes.new("ShaderNodeTexImage")
            t.image = bpy.data.images.load(os.path.join(OUT_TEX, name + ".png"), check_existing=True)
            if nc:
                t.image.colorspace_settings.name = "Non-Color"
            return t
        c = img("T_Prop_CratePine_BC", False)
        if tint:
            mx = nt.nodes.new("ShaderNodeMixRGB")
            mx.blend_type, mx.inputs[0].default_value = "MULTIPLY", 1
            mx.inputs[2].default_value = (*tint, 1)
            nt.links.new(c.outputs[0], mx.inputs[1])
            nt.links.new(mx.outputs[0], bsdf.inputs["Base Color"])
        else:
            nt.links.new(c.outputs[0], bsdf.inputs["Base Color"])
        nt.links.new(img("T_Prop_CratePine_R", True).outputs[0], bsdf.inputs["Roughness"])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(img("T_Prop_CratePine_N", True).outputs[0], nm.inputs["Color"])
        nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
    ensure_material("M_Nail", (0.12, 0.08, 0.06), 0.7)
