"""Procedural one-shot grab for the Kidnapper: a smothering hug.

From the chase pose (arms reaching forward) it rears up with the arms raised
high and wide, then pounces: lunges a step in, drops its weight and clamps the
arms down around the victim from above, then squeezes and rocks slowly. The last frames hold the squeeze, so a hold/carry loop can follow.

Usage:
  blender -b Kidnapper_Rigged.blend --python anim_grab.py
Output next to this script: A_Kidnapper_Grab.fbx (armature + mesh + action)
"""
import os, sys, math
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from anim_common import rotate, aim, rx, ry, rz, smooth, reset_pose, move_pelvis, leg, bake, export

FPS = 30
LENGTH = 1.8           # s
SWAY = 4.0             # deg; slow side-to-side rock while squeezing
SWAY_PERIOD = 0.9      # s
SQUEEZE_PULSE = 6.0    # deg; forearms tighten in pulses while holding

# Key poses (time in s). Directions are for the left arm (+X); the right arm
# mirrors them. upper/fore = upper arm and forearm directions in armature
# space, step = right ankle (y, z, toe pitch), lean = pelvis (y, -drop).
KEYS = [
	# chase pose: arms out front
	dict(t=0.00, hunch=30, head_up=26, tilt=6, lean=(0.00, 0.06), step=(0.00, 0.00, 0),
		clav=0, upper=(0.10, -0.97, -0.20), fore=(0.05, -0.98, -0.10), hand=10),
	# rear up tall, arms raised high and wide over the victim
	dict(t=0.30, hunch=5, head_up=30, tilt=10, lean=(0.05, -0.01), step=(0.00, 0.00, 0),
		clav=-15, upper=(0.70, -0.35, 0.62), fore=(0.45, -0.55, 0.70), hand=-10),
	# pounce: lunge in and drop, forearms chopping down
	dict(t=0.50, hunch=34, head_up=18, tilt=10, lean=(-0.13, 0.12), step=(-0.28, 0.10, 20),
		clav=12, upper=(0.55, -0.75, 0.20), fore=(0.00, -0.85, -0.50), hand=15),
	# slam down and clamp around the victim from above (overshoots low)
	dict(t=0.68, hunch=40, head_up=8, tilt=14, lean=(-0.15, 0.15), step=(-0.32, 0.00, 0),
		clav=18, upper=(0.50, -0.78, -0.38), fore=(-0.72, -0.55, -0.42), hand=30),
	# settle into the squeeze, head tilted beside the victim's head
	dict(t=0.95, hunch=35, head_up=10, tilt=18, lean=(-0.14, 0.12), step=(-0.32, 0.00, 0),
		clav=16, upper=(0.48, -0.82, -0.30), fore=(-0.82, -0.45, -0.35), hand=30),
	dict(t=LENGTH, hunch=35, head_up=10, tilt=18, lean=(-0.14, 0.12), step=(-0.32, 0.00, 0),
		clav=16, upper=(0.48, -0.82, -0.30), fore=(-0.82, -0.45, -0.35), hand=30),
]
SQUEEZE_START = KEYS[-2]["t"]


def mix(a, b, s):
	if isinstance(a, tuple):
		return tuple(x + (y - x) * s for x, y in zip(a, b))
	return a + (b - a) * s


def sample(t):
	for k0, k1 in zip(KEYS, KEYS[1:]):
		if t <= k1["t"]:
			s = smooth((t - k0["t"]) / (k1["t"] - k0["t"]))
			return {n: mix(k0[n], k1[n], s) for n in k0 if n != "t"}
	return dict(KEYS[-1])


def arm_pose(side, k, squeeze):
	s = 1 if side == "l" else -1
	mirror = lambda v: Vector((v[0] * s, v[1], v[2])).normalized()
	rotate("clavicle_" + side, rx(k["clav"] * 0.6) @ rz(-k["clav"] * 0.5 * s))
	upper = mirror(k["upper"])
	aim("upperarm_" + side, "lowerarm_" + side, upper)
	# Squeeze pulses swing the forearms further in, around the vertical axis.
	fore = rz(-squeeze * s) @ mirror(k["fore"])
	aim("lowerarm_" + side, "hand_" + side, fore)
	# Hands curl in around the victim's back.
	aim("hand_" + side, "middle_01_" + side, rz(-k["hand"] * s) @ fore)


def pose(f):
	t = f / FPS
	k = sample(t)
	hold = max(0.0, t - SQUEEZE_START)
	ramp = min(1.0, hold / 0.3)
	sway = SWAY * ramp * math.sin(2 * math.pi * hold / SWAY_PERIOD)
	squeeze = SQUEEZE_PULSE * ramp * (0.5 - 0.5 * math.cos(4 * math.pi * hold / SWAY_PERIOD))
	reset_pose()
	move_pelvis((0, k["lean"][0], -k["lean"][1]))
	rotate("pelvis", rz(sway * 0.5))
	for n in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]:
		rotate(n, rz(sway / 5) @ rx(k["hunch"] / 5))
	rotate("neck_01", rx(-k["head_up"] * 0.4))
	rotate("head", ry(k["tilt"]) @ rx(-k["head_up"] * 0.6))
	# Left foot stays planted (the pelvis moves over it), the right steps in.
	leg("l", 0.0, 0.0, 0.0)
	leg("r", *k["step"])
	arm_pose("l", k, squeeze)
	arm_pose("r", k, squeeze)


act = bake("A_Kidnapper_Grab", FPS, round(LENGTH * FPS), pose)
export(act, os.path.join(HERE, "Kidnapper_Grab.blend"), os.path.join(HERE, "A_Kidnapper_Grab.fbx"))
