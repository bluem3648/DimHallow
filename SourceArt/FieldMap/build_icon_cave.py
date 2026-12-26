"""Draws T_MapIcon_Cave, the field map stamp of the cave modules, in the style of the other icons: a black
woodcut-like silhouette on a transparent background, 256 px. A rocky hill with a dark
mouth full of dripstone.
    D:/Blender/blender.exe -b --python SourceArt/FieldMap/build_icon_cave.py
Writes SourceArt/FieldMap/Icons/T_MapIcon_Cave.png (import into /Game/UI/FieldMap/Icons like the others).
"""
import math
import os
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
N, S = 1024, 256
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32) / N   # y down, 0..1
rng = np.random.default_rng(5)
# rough ink edge: shift the sample point by smooth noise
def smooth_noise(scale, amp):
    g = rng.standard_normal((scale, scale)).astype(np.float32)
    from numpy import kron
    up = np.kron(g, np.ones((N // scale, N // scale), np.float32))
    k = N // scale
    for _ in range(2):
        up = (np.roll(up, k // 2, 0) + up + np.roll(up, -k // 2, 0)) / 3
        up = (np.roll(up, k // 2, 1) + up + np.roll(up, -k // 2, 1)) / 3
    return up * amp
jx, jy = smooth_noise(32, 0.004), smooth_noise(32, 0.004)
X, Y = xx + jx, yy + jy

ink = np.zeros((N, N), bool)
cut = np.zeros((N, N), bool)

# rocky hill: a ragged hump with a flat foot, the mouth cut out of it, teeth of stone in the mouth
base = 0.80
top = 0.20 + 0.60 * np.abs((X - 0.5) / 0.45) ** 2.6 + 0.035 * np.abs(((X * 6.5) % 1.0) - 0.5) + 0.02 * np.abs(((X * 15 + 0.3) % 1.0) - 0.5)
hill = (Y > top) & (Y < base)
ink |= hill
ink |= (Y > base - 0.01) & (Y < base + 0.045) & (X > 0.04) & (X < 0.96)
mx, mw, mh = 0.52, 0.17, 0.36
mouth = (np.abs((X - mx) / mw) ** 2.4 + (np.maximum(base - Y, 0) / mh) ** 2.4 < 1) & (Y < base)
rim = (np.abs((X - mx) / (mw + 0.022)) ** 2.4 + (np.maximum(base - Y, 0) / (mh + 0.022)) ** 2.4 < 1) & (Y < base)
cut |= rim & ~mouth & hill                                     # pale edge round the dark mouth
for cx, w, h in ((0.43, 0.018, 0.13), (0.485, 0.022, 0.19), (0.55, 0.018, 0.12), (0.61, 0.02, 0.16)):   # stalactites
    roof = base - mh * np.maximum(1 - np.abs((X - mx) / mw) ** 2.4, 0) ** (1 / 2.4)
    cut |= mouth & (np.abs(X - cx) < w * (1 - (Y - roof) / h)) & (Y - roof < h)
for cx, w, h in ((0.41, 0.02, 0.08), (0.63, 0.022, 0.10)):      # stalagmites
    cut |= mouth & (np.abs(X - cx) < w * (1 - (base - Y) / h)) & (base - Y < h)
for x0, y0, x1, y1 in ((0.17, 0.62, 0.29, 0.58), (0.24, 0.45, 0.35, 0.40), (0.70, 0.36, 0.79, 0.43), (0.76, 0.60, 0.87, 0.65), (0.42, 0.31, 0.53, 0.29), (0.14, 0.72, 0.24, 0.71)):
    t = np.clip(((X - x0) * (x1 - x0) + (Y - y0) * (y1 - y0)) / ((x1 - x0) ** 2 + (y1 - y0) ** 2), 0, 1)
    cut |= hill & (np.hypot(X - x0 - t * (x1 - x0), Y - y0 - t * (y1 - y0)) < 0.007 * (1.3 - t))    # beds in the rock
mask = (ink & ~cut).astype(np.float32)
# speckle like worn ink
speck = rng.random((N, N)) < 0.004
mask[speck] = 0.0
small = mask.reshape(S, N // S, S, N // S).mean(axis=(1, 3))
img = bpy.data.images.new("T_MapIcon_Cave", S, S, alpha=True)
px = np.zeros((S, S, 4), np.float32)
px[:, :, 3] = small
img.pixels.foreach_set(np.ascontiguousarray(px[::-1]).ravel())
out = os.path.join(HERE, "Icons", "T_MapIcon_Cave.png")
img.filepath_raw = out
img.file_format = "PNG"
img.save()
# white-backed copy for checking by eye
chk = np.ones((S, S, 4), np.float32)
chk[:, :, :3] = 1 - small[:, :, None]
img2 = bpy.data.images.new("check", S, S, alpha=True)
img2.pixels.foreach_set(np.ascontiguousarray(chk[::-1]).ravel())
img2.filepath_raw = os.environ.get("ICON_CHECK", os.path.join(HERE, "icon_check.png"))
img2.file_format = "PNG"
img2.save()
print("ICON", out)
