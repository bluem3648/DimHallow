"""Generates the tileable forest-floor and field-floor textures (2 m tile).

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Ground/build_ground.py", encoding="utf-8").read())
    build_all()
"""
import numpy as np

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Ground\Textures"


def stamp_strokes(count, length, width, seed, angle_bias=None, curve=0.0):
    """Tileable layer of thin strokes (needles, grass blades, twigs). Returns (coverage, height)."""
    N = TEX_N
    rng = np.random.default_rng(seed)
    cov = np.zeros((N, N), np.float32)
    hgt = np.zeros((N, N), np.float32)
    x0 = rng.uniform(0, N, count)
    y0 = rng.uniform(0, N, count)
    ang = rng.uniform(0, np.pi, count) if angle_bias is None else rng.normal(angle_bias, 0.5, count)
    lens = rng.uniform(0.6, 1.0, count) * length
    shade = rng.uniform(0.5, 1.0, count)
    bend = rng.uniform(-curve, curve, count)
    steps = int(length) + 2
    for t in np.linspace(0, 1, steps):
        a = ang + bend * (t - 0.5)
        xs = (x0 + np.cos(a) * lens * t).astype(np.int64)
        ys = (y0 + np.sin(a) * lens * t).astype(np.int64)
        for w in range(width):
            xi = (xs + w) % N
            yi = ys % N
            np.maximum.at(cov, (yi, xi), shade)
            np.maximum.at(hgt, (yi, xi), (1 - abs(t - 0.5)) * shade)
    return cov, hgt


def pebbles(count, rmin, rmax, seed):
    N = TEX_N
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:N, 0:N]
    out = np.zeros((N, N), np.float32)
    for _ in range(count):
        cx, cy = rng.uniform(0, N, 2)
        r = rng.uniform(rmin, rmax)
        dx = (xx - cx + N / 2) % N - N / 2
        dy = (yy - cy + N / 2) % N - N / 2
        d = np.sqrt((dx / r) ** 2 + (dy / (r * rng.uniform(0.6, 1.0))) ** 2)
        out = np.maximum(out, np.clip(1 - d, 0, 1) ** 0.5)
    return out


def forest_floor():
    soil = norm01(0.6 * noise(2.2, seed=701) + 0.4 * noise(1.2, seed=702))
    moss = sstep(0.55, 1.6, noise(2.6, seed=703))
    wet = sstep(0.9, 2.0, noise(2.8, seed=704))
    needles, n_h = stamp_strokes(7000, 40, 2, seed=705, curve=0.3)
    needles2, n_h2 = stamp_strokes(5000, 28, 2, seed=706, curve=0.2)
    twigs, t_h = stamp_strokes(90, 180, 5, seed=707, curve=0.6)
    stones = pebbles(35, 8, 22, seed=708)

    col = np.array([0.04, 0.032, 0.025]) + np.array([0.12, 0.09, 0.065]) * soil[..., None]
    nd = np.maximum(needles * 0.9, needles2 * 0.7)
    ncol = np.array([0.34, 0.20, 0.09]) * (0.55 + 0.45 * nd[..., None])
    col = col * (1 - nd[..., None] * 0.85) + ncol * nd[..., None] * 0.85
    col = col * (1 - moss[..., None] * 0.7) + np.array([0.07, 0.11, 0.035]) * (0.7 + 0.6 * soil[..., None]) * moss[..., None] * 0.7
    col = col * (1 - twigs[..., None] * 0.9) + np.array([0.16, 0.12, 0.08]) * twigs[..., None] * 0.9
    col = col * (1 - stones[..., None]) + np.array([0.26, 0.26, 0.24]) * (0.6 + 0.4 * soil[..., None]) * stones[..., None]
    col *= (1 - 0.45 * wet)[..., None]
    h = 0.4 * soil + 0.6 * np.maximum(n_h, n_h2 * 0.8) + 1.2 * t_h + 1.4 * stones + 0.5 * moss
    rough = np.clip(0.9 - 0.5 * wet - 0.1 * stones, 0, 1)
    save_png("T_Ground_Forest_BC", col, OUT)
    save_png("T_Ground_Forest_N", normal_from_height(h, 5), OUT, False)
    save_png("T_Ground_Forest_R", rough, OUT, False)


def field_floor():
    soil = norm01(0.55 * noise(2.0, seed=801) + 0.45 * noise(1.0, seed=802))
    cracks = sstep(0.06, 0.0, np.abs(noise(2.4, seed=803))) * sstep(0.2, 1.2, noise(2.6, seed=804))
    grass, g_h = stamp_strokes(5000, 70, 2, seed=805, angle_bias=0.6, curve=0.4)
    tufts = sstep(0.3, 1.5, noise(2.4, seed=806))
    stones = pebbles(45, 6, 18, seed=807)
    col = np.array([0.13, 0.115, 0.09]) + np.array([0.22, 0.19, 0.15]) * soil[..., None]
    gcol = np.array([0.46, 0.38, 0.20]) * (0.6 + 0.4 * grass[..., None])
    gm = grass * (0.35 + 0.65 * tufts)
    col = col * (1 - gm[..., None] * 0.8) + gcol * gm[..., None] * 0.8
    col *= (1 - 0.7 * cracks)[..., None]
    col = col * (1 - stones[..., None]) + np.array([0.36, 0.35, 0.32]) * stones[..., None]
    h = 0.5 * soil + 0.7 * g_h * tufts + 1.3 * stones - 1.5 * cracks
    save_png("T_Ground_Field_BC", col, OUT)
    save_png("T_Ground_Field_N", normal_from_height(h, 5), OUT, False)
    save_png("T_Ground_Field_R", np.clip(0.92 - 0.1 * stones, 0, 1), OUT, False)


def build_all():
    forest_floor()
    field_floor()
