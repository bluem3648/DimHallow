"""Old wooden writing desk (SM_Prop_Desk) and its wood / brass textures.

Pedestal desk, 140 x 70 cm, 76 cm high. Front (drawer side) faces -Y in UE. Left pedestal with three
drawers (the middle one pulled out a little), a wide centre drawer in the apron, tapered legs on the right.
Planked top with a lifted corner, chipped edges, brass cup pulls and keyhole plates.
All edges are bevelled and the mesh is smooth shaded with sharp corners kept, so it holds up close
to the flashlight. Items can be left on top: the top surface is flat at TOP_Z.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Props/build_desk.py", encoding="utf-8").read())
    build_desk_textures()   # T_Prop_DeskWood_BC/N/R, T_Prop_Brass_BC/N/R into Props/Textures
    build_desk()
    export_fbx("SM_Prop_Desk", OUT)
All sizes are UE cm.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
OUT_TEX = OUT + r"\Textures"
W, D, H = 140, 70, 76          # width (X), depth (Y), height
TOP_T = 3.2                    # top thickness
TOP_Z = H                      # top surface height
PED_W = 42                     # pedestal width
APRON_H = 11


def _drawer(b, rnd, x, y_front, z, w, h, depth, pulled=0.0, pull_kind="cup"):
    """One drawer: front panel with a raised fielded panel, box behind it, pull and keyhole.
    The front panel's face is at y_front - pulled (front is -Y)."""
    yf = y_front - pulled
    t = 2.0
    # front board, then a slightly smaller raised panel and a thin moulding gap around it
    b.box((x, yf + t / 2, z), (w - 0.6, t, h - 0.6), "M_Wood")
    b.box((x, yf - 0.35, z), (w - 5.0, 0.7, h - 4.4), "M_Wood")
    # drawer box (only visible when pulled out)
    side_h = h - 3
    for s in (-1, 1):
        b.box((x + s * (w / 2 - 2.0), yf + t + depth / 2, z - 0.8), (1.4, depth, side_h), "M_WoodInner")
    b.box((x, yf + t + depth - 0.7, z - 0.8), (w - 2.6, 1.4, side_h), "M_WoodInner")
    b.box((x, yf + t + depth / 2, z - h / 2 + 2.0), (w - 2.6, depth, 0.8), "M_WoodInner")
    # brass pull
    if pull_kind == "cup":
        # bail pull: oval back plate, two round rosettes and a bar
        b.box((x, yf - 0.9, z), (12.0, 0.4, 3.2), "M_Brass")
        for s in (-1, 1):
            b.cyl((x + s * 4.5, yf - 1.2, z), 1.2, 0.6, "Y", "M_Brass", seg=16, jitter=0.0)
            b.cyl((x + s * 4.5, yf - 2.0, z), 0.45, 1.6, "Y", "M_Brass", seg=8, jitter=0.0)
        b.cyl((x, yf - 2.8, z - 0.6), 0.55, 10.0, "X", "M_Brass", seg=10, jitter=0.0)
    else:
        for s in (-1, 1):
            b.cyl((x + s * 5, yf - 1.2, z), 0.9, 2.4, "Y", "M_Brass", seg=12, jitter=0.0)
        b.cyl((x, yf - 2.4, z), 0.8, 11.0, "X", "M_Brass", seg=12, jitter=0.0)
    # keyhole escutcheon above the pull
    if h > 12:
        b.cyl((x, yf - 0.85, z + h / 2 - 4.2), 1.3, 0.3, "Y", "M_Brass", seg=16, jitter=0.0)
        b.box((x, yf - 1.02, z + h / 2 - 4.0), (0.45, 0.1, 1.2), "M_Void")


def build_desk():
    rnd = random.Random(1912)
    random.seed(1912)
    b = Builder("SM_Prop_Desk", ["M_Wood", "M_WoodInner", "M_Brass", "M_Void"])
    hw, hd = W / 2, D / 2
    zt = TOP_Z - TOP_T / 2

    # --- top: four boards along X with hairline gaps, breadboard ends, one corner lifted slightly
    n = 4
    bw = (D - 5) / n
    for i in range(n):
        y = -hd + 2 + bw * (i + 0.5)
        lift = (0.0, 0.0, 0.0)
        if i == 0:
            lift = (0.0, 0.0, -0.35)   # the front board has warped up a little
        b.box((0, y, zt + rnd.uniform(-0.08, 0.08)), (W - 8, bw - 0.25, TOP_T), "M_Wood", rot=lift)
    for s in (-1, 1):
        b.box((s * (hw - 2), 0, zt), (4, D - 0.4, TOP_T + 0.2), "M_Wood")
    # rounded front nosing strip and back edge
    b.cyl((0, -hd + 1.6, zt - 0.1), 1.6, W - 0.4, "X", "M_Wood", seg=12, jitter=0.0)
    b.box((0, hd - 1.5, zt), (W - 0.4, 3.0, TOP_T), "M_Wood")

    # --- left pedestal (x from -hw+1 to -hw+1+PED_W)
    px0 = -hw + 2
    pcx = px0 + PED_W / 2
    ped_top = TOP_Z - TOP_T
    plinth = 9
    body_h = ped_top - plinth
    for s in (-1, 1):
        # side panels with a frame-and-panel look: frame boards + recessed panel
        sx = pcx + s * (PED_W / 2 - 1.2)
        b.box((sx, 0, plinth + body_h / 2), (2.4, D - 8, body_h), "M_Wood")
        b.box((sx + s * 0.7, 0, plinth + body_h / 2), (1.2, D - 20, body_h - 14), "M_Wood")
    b.box((pcx, hd - 5, plinth + body_h / 2), (PED_W - 4.8, 1.8, body_h), "M_WoodInner")      # back
    # plinth with a small kick-out and a moulding on top
    b.box((pcx, 0, plinth / 2), (PED_W + 1.5, D - 6.5, plinth), "M_Wood")
    b.box((pcx, -hd + 3.2, plinth + 0.8), (PED_W + 2.2, 1.6, 1.6), "M_Wood")
    # rails between the drawers
    ys = -hd + 4.2
    dh = [16.0, 16.0, 24.6]
    z = ped_top - 1.0
    rails = [z]
    for h in dh:
        z -= h + 1.6
        rails.append(z)
    for rz in rails:
        b.box((pcx, ys + 0.8, rz + 0.8), (PED_W - 4.8, 2.2, 1.6), "M_Wood")
    z = ped_top - 1.0
    pulled = [0.0, 13.0, 0.4]
    for h, pl in zip(dh, pulled):
        zc = z - h / 2
        _drawer(b, rnd, pcx, ys + 0.6, zc, PED_W - 5.2, h - 0.4, D - 14, pulled=pl)
        z -= h + 1.6

    # --- apron and centre drawer
    ax0 = px0 + PED_W
    ax1 = hw - 4
    aw = ax1 - ax0
    acx = (ax0 + ax1) / 2
    az = ped_top - APRON_H / 2
    b.box((acx, hd - 6, az), (aw, 2.2, APRON_H), "M_Wood")                       # back apron
    b.box((ax1 - 1.0, 0, az), (2.2, D - 10, APRON_H), "M_Wood")                  # right apron
    for s in (-1, 1):
        b.box((acx + s * (aw / 2 - 1.5), ys + 0.6, az), (3.0, 2.2, APRON_H), "M_Wood")
    b.box((acx, ys + 0.6, az - APRON_H / 2 + 0.8), (aw, 2.2, 1.6), "M_Wood")
    _drawer(b, rnd, acx, ys + 0.4, az + 0.6, aw - 7.0, APRON_H - 2.4, D - 16, pulled=1.2, pull_kind="bar")
    # drawer runners under the top
    for s in (-1, 1):
        b.box((acx + s * (aw / 2 - 5), 0, az - 3), (2, D - 12, 2), "M_WoodInner")

    # --- right legs: square, tapered, with a small foot block
    leg_top = ped_top
    for sy in (-1, 1):
        lx, ly = hw - 5.5, sy * (hd - 5.5)
        L = leg_top
        # square leg: bottom half-diagonal 2.6 cm, top 3.6 cm (tapers toward the foot)
        b.cyl((lx, ly, L / 2), 2.6, L, "Z", "M_Wood", seg=4, jitter=0.0, r2=3.6, rot=(0, 45, 0))
        b.box((lx, ly, 1.2), (5.2, 5.2, 2.4), "M_Wood", rot=(0, rnd.uniform(-2, 2), 0))
    # stretcher between the right legs
    b.box((hw - 5.5, 0, 14), (2.4, D - 14, 3.2), "M_Wood")

    o = b.finish()
    _bevel_and_shade(o, width=0.0035, segments=2)
    ucx("SM_Prop_Desk", 0, (0, 0, TOP_Z - TOP_T / 2), (W, D, TOP_T))
    ucx("SM_Prop_Desk", 1, (pcx, 0, ped_top / 2), (PED_W + 2, D - 6, ped_top))
    for i, sy in enumerate((-1, 1)):
        ucx("SM_Prop_Desk", 2 + i, (hw - 5.5, sy * (hd - 5.5), leg_top / 2), (7, 7, leg_top))
    return o


def _bevel_and_shade(o, width, segments):
    """Bevel every hard edge so highlights catch the corners, then smooth shade with sharp edges kept."""
    m = o.modifiers.new("Bevel", "BEVEL")
    m.width = width
    m.segments = segments
    m.limit_method = "ANGLE"
    m.angle_limit = math.radians(35)
    m.harden_normals = True
    with bpy.context.temp_override(object=o, active_object=o, selected_objects=[o]):
        bpy.ops.object.modifier_apply(modifier=m.name)
    o.data.shade_smooth()
    o.data.set_sharp_from_angle(angle=math.radians(40))


# ---------------------------------------------------------------- textures
def build_desk_textures():
    """Aged dark oak. Tile = 1 m (UVs are metres), grain along image X (the long side of every board)."""
    global TEX_N, _fx, _fy
    TEX_N = 2048
    _fy = np.fft.fftfreq(TEX_N)[:, None]
    _fx = np.fft.fftfreq(TEX_N)[None, :]
    N = TEX_N
    ys = np.mgrid[0:N, 0:N][0].astype(np.float32) / N

    # growth rings: straight-ish lines along X, wavy with long low-frequency warp
    warp = 0.022 * noise(2.8, sx=10.0, seed=21) + 0.004 * noise(2.2, sx=6.0, seed=22)
    rings = 34.0
    t = (ys + warp) * rings
    f = t - np.floor(t)
    late = sstep(0.62, 0.90, f) * (1 - sstep(0.93, 1.0, f))        # latewood band: sharp dark line
    ring_var = norm01(noise(2.4, sx=12.0, seed=23))
    late *= 0.45 + 0.55 * ring_var
    # open pores: sparse short dark dashes stretched along the grain
    pores = sstep(2.3, 3.2, noise(1.6, sx=24.0, seed=24))
    # very soft fibre striping and large blotches of colour change
    fibre = noise(2.0, sx=40.0, seed=26)
    blotch = norm01(noise(3.0, seed=27))

    early_c = np.array([0.205, 0.120, 0.064])
    late_c = np.array([0.075, 0.040, 0.022])
    col = early_c * (1 - late[..., None]) + late_c * late[..., None]
    col *= (0.88 + 0.04 * fibre + 0.16 * blotch)[..., None]
    col *= (1 - 0.5 * pores)[..., None]
    # worn varnish: slightly lighter, greyer patches where hands rubbed
    wear = sstep(1.2, 2.4, noise(2.6, seed=28))[..., None]
    col = col * (1 - 0.25 * wear) + np.array([0.24, 0.18, 0.13]) * 0.25 * wear

    h = 0.55 - 0.25 * late - 0.4 * pores + 0.05 * fibre
    rough = np.clip(0.48 + 0.18 * blotch + 0.18 * wear[..., 0] + 0.2 * pores + 0.06 * late, 0, 1)
    save_png("T_Prop_DeskWood_BC", col, OUT_TEX)
    save_png("T_Prop_DeskWood_N", normal_from_height(h, 1.6), OUT_TEX, False)
    save_png("T_Prop_DeskWood_R", rough, OUT_TEX, False)

    # tarnished brass: dull gold with dark tarnish in noise blotches and fine scratches
    tarn = 0.35 + 0.65 * sstep(-0.6, 1.2, noise(2.6, seed=31))
    scratch = sstep(2.2, 3.2, np.abs(noise(0.4, sx=30.0, sy=0.2, seed=32)))
    brass = np.array([0.40, 0.29, 0.13])
    dark = np.array([0.10, 0.085, 0.055])
    bcol = brass * (1 - 0.75 * tarn[..., None]) + dark * 0.75 * tarn[..., None]
    bcol = bcol * (1 - scratch[..., None]) + np.array([0.75, 0.6, 0.35]) * scratch[..., None]
    save_png("T_Prop_Brass_BC", bcol, OUT_TEX)
    save_png("T_Prop_Brass_N", normal_from_height(norm01(noise(1.0, seed=33)) * 0.3, 1.0), OUT_TEX, False)
    save_png("T_Prop_Brass_R", np.clip(0.30 + 0.45 * tarn - 0.15 * scratch, 0, 1), OUT_TEX, False)
    preview_texture(ensure_material("M_Wood").name, OUT_TEX + r"\T_Prop_DeskWood_BC.png")


def preview_materials():
    """Hook the generated PBR maps into the Blender materials so renders show the real look."""
    def hook(mat, bc, n, r, metal=0.0, tint=None):
        m = ensure_material(mat)
        nt = m.node_tree
        for x in [x for x in nt.nodes if x.type in ("TEX_IMAGE", "NORMAL_MAP", "MIX_RGB", "MIX")]:
            nt.nodes.remove(x)
        bsdf = next(x for x in nt.nodes if x.type == "BSDF_PRINCIPLED")

        def img(name, non_color):
            t = nt.nodes.new("ShaderNodeTexImage")
            t.image = bpy.data.images.load(os.path.join(OUT_TEX, name + ".png"), check_existing=True)
            if non_color:
                t.image.colorspace_settings.name = "Non-Color"
            return t
        c = img(bc, False)
        if tint:
            mx = nt.nodes.new("ShaderNodeMixRGB")
            mx.blend_type = "MULTIPLY"
            mx.inputs[0].default_value = 1
            mx.inputs[2].default_value = (*tint, 1)
            nt.links.new(c.outputs[0], mx.inputs[1])
            nt.links.new(mx.outputs[0], bsdf.inputs["Base Color"])
        else:
            nt.links.new(c.outputs[0], bsdf.inputs["Base Color"])
        nt.links.new(img(r, True).outputs[0], bsdf.inputs["Roughness"])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(img(n, True).outputs[0], nm.inputs["Color"])
        nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
        bsdf.inputs["Metallic"].default_value = metal
    hook("M_Wood", "T_Prop_DeskWood_BC", "T_Prop_DeskWood_N", "T_Prop_DeskWood_R")
    hook("M_WoodInner", "T_Prop_DeskWood_BC", "T_Prop_DeskWood_N", "T_Prop_DeskWood_R", tint=(0.75, 0.7, 0.65))
    hook("M_Brass", "T_Prop_Brass_BC", "T_Prop_Brass_N", "T_Prop_Brass_R", metal=1.0)
    ensure_material("M_Void", (0.01, 0.01, 0.01), 0.9)
