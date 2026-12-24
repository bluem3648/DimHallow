"""Draws T_MapIcon_Altar, the field map stamp of the altar module (ritual commission), in the style of the other icons: a black
woodcut-like silhouette on a transparent background, 256 px. A heavy stone slab on two blocks with a bound beast lying on
it, three candles with flames and a ring of short standing stones behind.
    D:/Blender/blender.exe -b --python SourceArt/FieldMap/build_icon_altar.py
Writes SourceArt/FieldMap/Icons/T_MapIcon_Altar.png (import into /Game/UI/FieldMap/Icons like the others).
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

base = 0.80
ink |= (Y > base) & (Y < base + 0.045) & (X > 0.05) & (X < 0.95)
# standing stones behind, short and leaning a little
for cx, w, h, lean in ((0.12, 0.05, 0.22, -0.08), (0.27, 0.045, 0.27, 0.05), (0.73, 0.045, 0.27, -0.05), (0.88, 0.05, 0.22, 0.08)):
    lx = X - cx - (base - Y) * lean
    top = base - h + 0.02 * np.cos(lx / w * 3)
    ink |= (np.abs(lx) < w * (1 - 0.3 * (base - Y) / h)) & (Y > top) & (Y < base)
# two blocks and the slab
for cx in (0.34, 0.66):
    ink |= (np.abs(X - cx) < 0.065) & (Y > 0.62) & (Y < base)
slab = (np.abs(X - 0.5) < 0.30) & (Y > 0.545) & (Y < 0.625)
ink |= slab
cut |= slab & (np.abs(Y - 0.585) < 0.006) & (np.abs(X - 0.5) < 0.27)      # carved line along the slab
# the bound beast: body, neck and head drooping over the right end, legs drawn together and tied
body = ((X - 0.48) / 0.17) ** 2 + ((Y - 0.49) / 0.06) ** 2 < 1
ink |= body
ink |= (((X - 0.67) / 0.05) ** 2 + ((Y - 0.50) / 0.03) ** 2 < 1)                   # neck
ink |= (((X - 0.725) / 0.04) ** 2 + ((Y - 0.525) / 0.028) ** 2 < 1)                # head
ink |= (np.abs(X - 0.705) < 0.01) & (Y > 0.44) & (Y < 0.50) & (np.abs(X - 0.705 + (Y - 0.47) * 0.4) < 0.01)  # ear
for cx in (0.40, 0.56):                                                            # leg pairs up in the air
    for dx in (-0.018, 0.018):
        lx = X - cx - dx - (0.45 - Y) * dx * 2
        ink |= (np.abs(lx) < 0.011) & (Y > 0.34) & (Y < 0.47)
    cut |= (np.abs(X - cx) < 0.04) & (np.abs(Y - 0.40) < 0.006)                 # rope turns
    cut |= (np.abs(X - cx) < 0.04) & (np.abs(Y - 0.415) < 0.006)
# candles at both ends and one in the middle back, with flames
for cx, h in ((0.17, 0.10), (0.83, 0.12), (0.50, 0.07)):
    yb = 0.545 if 0.2 < cx < 0.8 else base
    if cx == 0.50:
        yb = 0.355
    ink |= (np.abs(X - cx) < 0.017) & (Y > yb - h) & (Y < yb)
    fy = yb - h - 0.045
    ink |= (((X - cx) / 0.016) ** 2 + ((Y - fy) / 0.04) ** 2 < 1)
mask = (ink & ~cut).astype(np.float32)
# speckle like worn ink
speck = rng.random((N, N)) < 0.004
mask[speck] = 0.0
small = mask.reshape(S, N // S, S, N // S).mean(axis=(1, 3))
img = bpy.data.images.new("T_MapIcon_Altar", S, S, alpha=True)
px = np.zeros((S, S, 4), np.float32)
px[:, :, 3] = small
img.pixels.foreach_set(np.ascontiguousarray(px[::-1]).ravel())
out = os.path.join(HERE, "Icons", "T_MapIcon_Altar.png")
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
