"""Draws T_MapIcon_Landfill, the field map stamp of the landfill module, in the style of the other icons: a black
woodcut-like silhouette on a transparent background, 256 px. Two earth banks with a hollow of sacks between them and a
drum tipping in from the right.
    D:/Blender/blender.exe -b --python SourceArt/FieldMap/build_icon_landfill.py
Writes SourceArt/FieldMap/Icons/T_MapIcon_Landfill.png (import into /Game/UI/FieldMap/Icons like the others).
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

# ground band under everything
base = 0.78
ink |= (Y > base) & (Y < base + 0.05) & (X > 0.06) & (X < 0.94)
# two banks: smooth humps with flat tops, the hollow between them
def bank(cx, w, h):
    t = np.clip(1 - np.abs(X - cx) / w, 0, 1)
    top = base - h * (0.5 - 0.5 * np.cos(np.pi * np.clip(t * 1.5, 0, 1)))
    return (Y > top) & (Y <= base + 0.01) & (np.abs(X - cx) < w)
ink |= bank(0.14, 0.17, 0.26)
ink |= bank(0.86, 0.17, 0.26)
# hollow floor: heap of sacks (ellipses) between the banks
sacks = [(0.34, 0.72, 0.07, 0.05), (0.47, 0.74, 0.08, 0.05), (0.60, 0.72, 0.07, 0.05), (0.41, 0.65, 0.06, 0.045),
         (0.54, 0.655, 0.065, 0.045), (0.48, 0.585, 0.05, 0.04), (0.67, 0.665, 0.05, 0.04), (0.29, 0.66, 0.045, 0.035)]
for cx, cy, rx, ry in sacks:
    e = ((X - cx) / rx) ** 2 + ((Y - cy) / ry) ** 2
    ink |= e < 1
    cut |= (e > 0.82) & (e < 1.0) & (Y < cy)      # pale rim on top of each sack so the heap reads as separate sacks
    # tied neck
    ink |= (np.abs(X - cx) < 0.012) & (Y > cy - ry - 0.03) & (Y < cy - ry + 0.005)
# drum tipping in from the right bank, tilted
a = math.radians(-35)
cx, cy, hw, hh = 0.73, 0.33, 0.075, 0.10
lx = (X - cx) * math.cos(a) + (Y - cy) * math.sin(a)
ly = -(X - cx) * math.sin(a) + (Y - cy) * math.cos(a)
drum = (np.abs(lx) < hw) & (np.abs(ly) < hh)
ink |= drum
cut |= drum & ((np.abs(ly - 0.035) < 0.008) | (np.abs(ly + 0.035) < 0.008))      # rolling hoops
# hazard mark on the drum: a small pale triangle
tri = drum & (ly > -0.022) & (ly < 0.022) & (np.abs(lx) < (ly + 0.022) * 0.9)
cut |= tri
# motion arcs behind the drum
for r in (0.17, 0.21):
    d = np.hypot(X - 0.62, Y - 0.40)
    ang = np.arctan2(Y - 0.40, X - 0.62)
    ink |= (np.abs(d - r) < 0.007) & (ang > -1.9) & (ang < -1.0)
mask = (ink & ~cut).astype(np.float32)
# speckle like worn ink
speck = rng.random((N, N)) < 0.004
mask[speck] = 0.0
small = mask.reshape(S, N // S, S, N // S).mean(axis=(1, 3))
img = bpy.data.images.new("T_MapIcon_Landfill", S, S, alpha=True)
px = np.zeros((S, S, 4), np.float32)
px[:, :, 3] = small
img.pixels.foreach_set(np.ascontiguousarray(px[::-1]).ravel())
out = os.path.join(HERE, "Icons", "T_MapIcon_Landfill.png")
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
