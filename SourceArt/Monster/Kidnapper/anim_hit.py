"""Procedural one-shot flinch for the Kidnapper: a light in the face or a shot
throws both hands up over its face.

It recoils off its front foot, twists the trunk away and tucks its chin, the
left hand coming up over its eyes and the right over its mouth and jaw, both
palms turned out at whatever it is guarding against. The guard is held for the
rest of the clip with a small shiver, so a run away can follow straight out of
it.

The hands are placed by two-bone IK onto the head itself, so they stay over the
face whichever way the head ends up turned.

Works on the rigged file (mannequin bone axes), so the result imports as an
AnimSequence for SK_Mannequin. Shared pose/export helpers live in anim_common.py.

Usage:
  blender -b Kidnapper_Rigged.blend --python anim_hit.py
Output next to this script: A_Kidnapper_Hit.fbx (armature + mesh + action)
"""
import os, sys, math
from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from anim_common import P, D, rotate, aim, rx, ry, rz, smooth, reset_pose, move_pelvis, leg, bake, export

NAME = "A_Kidnapper_Hit"
FPS = 30
LENGTH = 0.85          # s; the flinch and the guard it holds

# Which way it turns away. "l" puts the hand over the eyes on its left, +X
LEAD = "l"
SHIVER = 2.5           # deg; the guard is not held still
SHIVER_RATE = 9.0      # Hz
SHIVER_FADE = 0.45     # s; the shake dies down over this

UPPER_LEN = (D["lowerarm_l"].head_local - D["upperarm_l"].head_local).length
FORE_LEN = (D["hand_l"].head_local - D["lowerarm_l"].head_local).length
REST_WRIST = {s: D["hand_" + s].head_local.copy() for s in "lr"}

# Where the wrists end up, measured from the head bone (which sits at the brow,
# with the face out to -y) so the hands follow the face wherever it turns. The
# fingers point up, so each palm covers about 12 cm above its wrist. Metres.
EYES_WRIST = (0.050, -0.285, -0.050)    # over the eyes: wrist by the cheekbone, palm across the brow
MOUTH_WRIST = (-0.045, -0.265, -0.190)  # over the mouth: wrist by the collarbone, palm across the jaw
# Which way each elbow is pushed: down and out, so the arms read as a shield
LEAD_POLE = (0.75, -0.10, -0.65)
OFF_POLE = (0.60, -0.20, -0.77)
# Which way the palms are turned. Straight out at whatever it is guarding against
PALM_OUT = (0.0, -1.0, 0.0)
# Which way the fingers point out of each hand
FINGERS = (0.10, -0.22, 0.97)

# Key poses (time in s). guard runs the hands from hanging at rest to over the
# face; the rest is the body under them: lean = pelvis (y back, drop),
# step = back foot (y, z, toe pitch), clav = shoulder shrug in deg.
KEYS = [
	# standing, arms down: the pose it is caught in
	dict(t=0.00, guard=0.0, hunch=10, head_up=8, turn=0, twist=0, tilt=0, lean=(0.00, 0.00), step=(0.00, 0.00, 0), clav=0),
	# snap: shoulders up, hands up over the face, head already turning away
	dict(t=0.13, guard=1.0, hunch=16, head_up=-4, turn=18, twist=12, tilt=10, lean=(0.11, 0.09), step=(0.16, 0.05, 10), clav=-18),
	# settle: chin tucked, trunk turned further away, weight back on the rear foot
	dict(t=0.28, guard=1.0, hunch=20, head_up=-14, turn=28, twist=20, tilt=14, lean=(0.14, 0.13), step=(0.20, 0.00, 0), clav=-13),
	# held, so the clip can be cut short or run on into the escape
	dict(t=LENGTH, guard=1.0, hunch=20, head_up=-14, turn=28, twist=20, tilt=14, lean=(0.14, 0.13), step=(0.20, 0.00, 0), clav=-13),
]

OFF = "r" if LEAD == "l" else "l"
# +1 when the guard is on its left, so the trunk turns the other way
LEAD_SIGN = 1 if LEAD == "l" else -1
GUARD_START = KEYS[2]["t"]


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


def roll(name, axis, deg):
	"""Spins a bone about the line it points along, which turns the palm without moving the arm."""
	rotate(name, Matrix.Rotation(math.radians(deg), 3, Vector(axis).normalized()))


def arm_ik(side, target, pole):
	"""Two-bone IK: puts the wrist on `target`, elbow pushed out towards `pole`. Returns the forearm's line."""
	s = 1 if side == "l" else -1
	shoulder = P["upperarm_" + side].head
	pole_dir = Vector((pole[0] * s, pole[1], pole[2])).normalized()
	to_target = Vector(target) - shoulder
	reach = min(to_target.length, (UPPER_LEN + FORE_LEN) * 0.999)
	line = to_target.normalized()
	# elbow in the plane of the shoulder, the wrist and the pole
	along = (UPPER_LEN ** 2 - FORE_LEN ** 2 + reach ** 2) / (2 * reach)
	out = math.sqrt(max(0.0, UPPER_LEN ** 2 - along ** 2))
	perp = (pole_dir - line * pole_dir.dot(line)).normalized()
	elbow = shoulder + line * along + perp * out
	wrist = shoulder + line * reach
	aim("upperarm_" + side, "lowerarm_" + side, elbow - shoulder)
	aim("lowerarm_" + side, "hand_" + side, wrist - elbow)
	return (wrist - elbow).normalized()


def palm_out(side, fore, want, guard):
	"""Rolls the forearm about its own line until the palm faces `want`, as far as the guard has come."""
	hand = P["hand_" + side]
	fingers = (P["middle_01_" + side].head - hand.head).normalized()
	thumb = (P["thumb_01_" + side].head - hand.head).normalized()
	# the palm's outward normal, from the plane the fingers and thumb lie in
	normal = fingers.cross(thumb).normalized() * (1 if side == "l" else -1)
	axis = fore.normalized()
	# only the part of each direction across the forearm can be rolled onto the other
	flat_now = normal - axis * normal.dot(axis)
	flat_want = Vector(want) - axis * Vector(want).dot(axis)

	if flat_now.length < 1e-3 or flat_want.length < 1e-3:
		return

	flat_now.normalize()
	flat_want.normalize()
	turn = math.degrees(math.atan2(flat_now.cross(flat_want).dot(axis), flat_now.dot(flat_want)))
	roll("lowerarm_" + side, axis, turn * guard)


def guard_arm(side, wrist_offset, pole, guard, clav, shake):
	s = 1 if side == "l" else -1
	rotate("clavicle_" + side, rx(clav * 0.5) @ rz(-clav * 0.6 * s))
	# the wrist is aimed off the head itself, so the hand keeps to the face however it is turned
	target = P["head"].head + Vector(wrist_offset) + Vector((shake * 0.002, 0.0, 0.0))
	target = REST_WRIST[side].lerp(target, guard)
	fore = arm_ik(side, target, pole)
	# at rest the hand just carries on along the forearm; the guard turns it up into the shield
	fingers = fore.lerp(Vector((FINGERS[0] * s, FINGERS[1], FINGERS[2])).normalized(), guard).normalized()

	# point the fingers, turn the palm out, and settle both: each move disturbs the other a little
	for _ in range(2):
		aim("hand_" + side, "middle_01_" + side, fingers)
		palm_out(side, fore, PALM_OUT, guard)


def pose(f):
	t = f / FPS
	k = sample(t)
	# the guard is held, not frozen: a shake that dies away
	held = max(0.0, t - GUARD_START)
	shake = SHIVER * math.exp(-held / SHIVER_FADE) * math.sin(2 * math.pi * SHIVER_RATE * held) if t > GUARD_START else 0.0

	reset_pose()
	move_pelvis((0.02 * LEAD_SIGN * k["twist"] / 20.0, k["lean"][0], -k["lean"][1]))
	rotate("pelvis", rz(-k["twist"] * 0.3 * LEAD_SIGN))

	for n in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]:
		rotate(n, rz((-k["twist"] * 0.7 * LEAD_SIGN + shake) / 5) @ rx(k["hunch"] / 5))

	rotate("neck_01", rx(-k["head_up"] * 0.4) @ rz(-k["turn"] * 0.35 * LEAD_SIGN))
	rotate("head", ry(k["tilt"] * LEAD_SIGN) @ rz(-k["turn"] * 0.65 * LEAD_SIGN + shake * 0.5) @ rx(-k["head_up"] * 0.6))

	# front foot holds, the back one shuffles away from whatever hit it
	leg("l", 0.0, 0.0, 0.0)
	leg("r", *k["step"])

	# arms last: they are placed off the head, which is posed by now
	guard_arm(LEAD, EYES_WRIST, LEAD_POLE, k["guard"], k["clav"], shake * 0.6)
	guard_arm(OFF, MOUTH_WRIST, OFF_POLE, k["guard"], k["clav"] * 0.8, -shake * 0.4)


if __name__ == "__main__":
	act = bake(NAME, FPS, round(LENGTH * FPS), pose)
	export(act, os.path.join(HERE, "Kidnapper_Hit.blend"), os.path.join(HERE, NAME + ".fbx"))
