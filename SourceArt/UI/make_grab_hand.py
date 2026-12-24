"""Draws the grab hand icon shown in the middle of the screen while the player drags an item or pushes a cart.
    blender -b --python SourceArt/UI/make_grab_hand.py
Writes icons/grab-hand.png (128 px, ivory hand with a thin dark rim, transparent background). Imported as /Game/UI/SilentFog/T_Icon_grab_hand.
The hand is a plain open hand seen from the palm side: four straight fingers and the thumb out to the left.
The HUD draws it see-through (USurvivalHUDWidget::GrabHandOpacity).
"""
import os
import numpy as np
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
N = 128
IVORY = (0.92, 0.92, 0.87)   # same as the ring crosshair (USurvivalHUDWidget::CrosshairColor)
RIM = (0.05, 0.05, 0.05)

y, x = np.mgrid[0:N, 0:N].astype(np.float64) + 0.5


def rbox(cx, cy, w, h, r):
    """Signed distance to a rounded box (negative inside)."""
    qx = np.abs(x - cx) - (w / 2 - r)
    qy = np.abs(y - cy) - (h / 2 - r)
    out = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0))
    return out + np.minimum(np.maximum(qx, qy), 0) - r


def capsule(ax, ay, bx, by, r):
    px, py = x - ax, y - ay
    dx, dy = bx - ax, by - ay
    t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(px - dx * t, py - dy * t) - r


palm = rbox(62, 82, 50, 48, 14)
# four straight fingers fanning out a little from the palm, longest in the middle
fingers = []
for root_x, tip, lean in ((44, 36, -9), (56, 22, -3), (68, 24, 3), (80, 38, 9)):
    fingers.append(capsule(root_x, 74, root_x + lean, tip, 6.2))
thumb = capsule(40, 92, 20, 68, 7.0)
hand = np.minimum.reduce([palm, thumb] + fingers)

# soft edges: fill inside, a thin dark rim outside it, then transparent
fill = np.clip(0.5 - hand, 0, 1)
rim = np.clip(0.5 - (hand - 2.5), 0, 1)

rgb = np.empty((N, N, 3))
for c in range(3):
    base = RIM[c] * (1 - fill) + IVORY[c] * fill
    rgb[..., c] = base
alpha = np.maximum(fill, rim * 0.75)

img = bpy.data.images.new("grab_hand", N, N, alpha=True)
px = np.concatenate([rgb, alpha[..., None]], axis=2)[::-1]   # Blender images start at the bottom row
img.pixels = px.astype(np.float32).ravel()
out = os.path.join(HERE, "icons", "grab-hand.png")
img.filepath_raw = out
img.file_format = "PNG"
img.save()
print("WROTE", out)
