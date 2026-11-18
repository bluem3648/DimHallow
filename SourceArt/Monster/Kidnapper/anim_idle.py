"""Procedural standing idle for the Kidnapper: hunched and still, breathing slowly,
weight rocking from one foot to the other while the head sweeps round looking for
someone, with the odd twitch.

The clips play as made (bPlayClipsAsMade on AKidnapperMonster), so none of the
code-driven look-around is laid on top: everything creepy about standing about has
to be in here. Every term is periodic over the cycle, so the loop has no seam.

Works on the rigged file (mannequin bone axes), so the result imports as an
AnimSequence for SK_Mannequin. Shared pose/export helpers live in anim_common.py.

Usage:
  blender -b Kidnapper_Rigged.blend --python anim_idle.py
Output next to this script: A_Kidnapper_Idle.fbx (armature + mesh + action)
"""
import os, sys, math
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from anim_common import P, rotate, aim, rx, ry, rz, smooth, reset_pose, move_pelvis, leg, bake, export

FPS = 30
CYCLE = 5.0            # s for the whole loop: one rock across and back, and one look round
NAME = "A_Kidnapper_Idle"

STANCE = 0.055         # m; each foot out to its side of the hips
PELVIS_DROP = 0.055    # m; hips sat low, knees never locked
PELVIS_SWAY = 0.030    # m; weight rocking from foot to foot
PELVIS_YAW = 4.0       # deg; hips turn a little with the weight
PELVIS_ROLL = 3.0      # deg; and drop on the unweighted side
HUNCH = 24.0           # deg forward lean spread over the spine
SPINE_COUNTER = 5.0    # deg; spine leans back against the hips' sway

BREATHS = 2.0          # breaths per cycle: slow, heavy ones
BREATH_CHEST = 2.6     # deg; upper spine straightens as the chest fills
BREATH_RISE = 0.010    # m; whole body lifts with the breath
BREATH_SHOULDER = 3.0  # deg; clavicles ride up on it

HEAD_UP = 14.0         # deg; head lifted to look about rather than at the floor
HEAD_TILT = 7.0        # deg; the tilt it keeps
HEAD_SWEEP = 34.0      # deg; how far round it looks, left then right
HEAD_SWEEP_HOLD = 0.55 # how much of each way is spent held still at the end of the look
HEAD_NOD = 2.0         # deg; small drift on the breath

TWITCH_AT = 0.68       # cycle phase of the twitch
TWITCH_FOR = 0.07      # cycle length of it
TWITCH_YAW = 13.0      # deg; head snaps this way and back
TWITCH_PITCH = 5.0     # deg

SHOULDER_SLUMP = 11.0  # deg; clavicles dropped forward
ARM_OUT = 11.0         # deg from vertical, away from the body
ARM_FWD = 4.0          # deg; arms hang a little in front
ARM_SWAY = 4.5         # deg; they drift with the weight, a beat behind
ARM_LAG = 0.09         # cycles behind the hips
ELBOW_BEND = 20.0      # deg
ELBOW_SWAY = 3.5       # deg
WRIST_DROOP = 27.0     # deg; limp hands
WRIST_SWAY = 4.0

N = round(CYCLE * FPS)


def hold(s):
	"""0..1 eased so that the move happens early and the rest of the way is held still."""
	run = max(1e-3, 1.0 - HEAD_SWEEP_HOLD)
	return smooth(min(1.0, s / run))


def sweep(t):
	"""Head yaw over the cycle: looks one way, holds, swings across, holds, comes back."""
	t %= 1.0
	if t < 0.5:
		return HEAD_SWEEP * (2 * hold(t / 0.5) - 1)
	return HEAD_SWEEP * (1 - 2 * hold((t - 0.5) / 0.5))


def twitch(t):
	"""Envelope of the one small snap of the head, zero at both ends of its window."""
	s = ((t % 1.0) - TWITCH_AT) / TWITCH_FOR
	return math.sin(math.pi * s) ** 2 if 0.0 <= s <= 1.0 else 0.0


def arm_pose(side, t, breath):
	s = 1 if side == "l" else -1
	# the arms drift the way the weight went, a beat behind it
	sw = ARM_SWAY * math.sin(2 * math.pi * (t - ARM_LAG)) * s
	rotate("clavicle_" + side, rx(SHOULDER_SLUMP * 0.6 - BREATH_SHOULDER * breath) @ ry(SHOULDER_SLUMP * s))
	down = Vector((0, 0, -1))
	upper = rx(-(ARM_FWD + sw)) @ ry(-(ARM_OUT + sw * 0.5) * s) @ down
	aim("upperarm_" + side, "lowerarm_" + side, upper)
	fsw = ELBOW_SWAY * math.sin(2 * math.pi * (t - ARM_LAG * 2)) * s
	fore = rx(-(ELBOW_BEND + fsw)) @ upper
	aim("lowerarm_" + side, "hand_" + side, fore)
	wsw = WRIST_SWAY * math.sin(2 * math.pi * (t - ARM_LAG * 3)) * s
	hand = rx(-(WRIST_DROOP * 0.4 + wsw)) @ ry(-WRIST_DROOP * 0.5 * s) @ fore
	aim("hand_" + side, "middle_01_" + side, hand)


def pose(f):
	t = (f % N) / N
	reset_pose()
	breath = math.sin(2 * math.pi * BREATHS * t)            # +1 chest full
	shift = math.sin(2 * math.pi * t)                       # +1 weight on the left foot
	tw = twitch(t)

	move_pelvis((PELVIS_SWAY * shift, 0, -PELVIS_DROP + BREATH_RISE * breath))
	rotate("pelvis", rz(PELVIS_YAW * shift) @ ry(-PELVIS_ROLL * shift))

	for i, n in enumerate(["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]):
		# the chest opens up on the breath, more the higher up the spine it is
		chest = -BREATH_CHEST * breath * (0.4 + 0.3 * i) / 5 * 2.5
		rotate(n, rz(-PELVIS_YAW * shift * SPINE_COUNTER / PELVIS_YAW / 5) @ ry(PELVIS_ROLL * shift / 5) @ rx(HUNCH / 5 + chest))

	look = sweep(t) + TWITCH_YAW * tw
	rotate("neck_01", rz(look * 0.35) @ rx(-HEAD_UP * 0.4))
	rotate("neck_02", rz(look * 0.25))
	rotate("head", rz(look * 0.4) @ ry(HEAD_TILT) @ rx(-HEAD_UP * 0.6 + HEAD_NOD * breath - TWITCH_PITCH * tw))

	leg("l", 0.0, 0.0, 0.0, 0.97, STANCE)
	leg("r", 0.0, 0.0, 0.0, 0.97, STANCE)
	arm_pose("l", t, breath)
	arm_pose("r", t, breath)


act = bake(NAME, FPS, N, pose)
export(act, os.path.join(HERE, "Kidnapper_Idle.blend"), os.path.join(HERE, NAME + ".fbx"))
