"""Procedural in-place walk for the Kidnapper: long stomping strides, hunched
back, arms hanging low and swinging loosely behind the beat.

Works on the rigged file (mannequin bone axes), so the result imports as an
AnimSequence for SK_Mannequin. Shared pose/export helpers live in anim_common.py.

Usage:
  blender -b Kidnapper_Rigged.blend --python anim_walk.py              # the walk
  blender -b Kidnapper_Rigged.blend --python anim_walk.py -- --chase   # after a player
  blender -b Kidnapper_Rigged.blend --python anim_walk.py -- --flee    # away from a light or a shot
Output next to this script: A_Kidnapper_Walk.fbx, A_Kidnapper_Chase.fbx or
A_Kidnapper_Flee.fbx (armature + mesh + action)
"""
import os, sys, math
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from anim_common import P, rotate, aim, rx, ry, rz, smooth, reset_pose, move_pelvis, leg, bake, export
FPS = 30
CYCLE = 1.3            # s per full cycle (two steps)
STEP_FRONT = 0.40      # m; heel strike in front of the hip
STEP_BACK = 0.55       # m; trailing foot pushes off this far behind the hip
FOOT_LIFT = 0.14       # m; high knee, stomping steps
MAX_REACH = 0.97       # share of the leg length; beyond it the heel lifts
STANCE = 0.62         # fraction of the cycle a foot is on the ground
PELVIS_DROP = 0.04     # m; lower hips for the long stride
PELVIS_BOB = 0.05      # m
PELVIS_SWAY = 0.035    # m; side shift over the stance foot
PELVIS_YAW = 9.0       # deg
HUNCH = 22.0           # deg forward lean spread over the spine
SPINE_COUNTER = 9.0    # deg spine twist against the pelvis
HEAD_UP = 16.0         # deg; head lifts to stare ahead
HEAD_TILT = 9.0        # deg; creepy sideways tilt
SHOULDER_SLUMP = 10.0  # deg; clavicles drop forward
ARM_OUT = 10.0         # deg from vertical, away from the body
ARM_FWD = 2.0          # deg; arms hang a little in front
ARM_SWING = 17.0       # deg
ARM_LAG = 0.10         # cycles behind the opposite leg
ELBOW_BEND = 18.0      # deg
ELBOW_SWING = 14.0     # deg; forearm flops a further beat behind
ELBOW_LAG = 0.08
WRIST_DROOP = 25.0     # deg; limp hands
WRIST_SWING = 12.0
WRIST_LAG = 0.07

# Chase: faster and leaning in, both arms reaching out at the player with only
# a small alternating bob; the hands droop like claws.
CHASE = dict(
	CYCLE=1.0, STEP_FRONT=0.45, FOOT_LIFT=0.16, STANCE=0.58, PELVIS_DROP=0.06,
	HUNCH=30.0, HEAD_UP=26.0, HEAD_TILT=6.0, SHOULDER_SLUMP=12.0,
	ARM_OUT=6.0, ARM_FWD=75.0, ARM_SWING=6.0, ARM_LAG=0.05,
	ELBOW_BEND=12.0, ELBOW_SWING=6.0, WRIST_DROOP=-40.0, WRIST_SWING=6.0,
)
# Flee: the chase's hurry with its arms taken back down. It is running away, not
# reaching for anyone, so the arms pump at its sides, the strides are longer and
# quicker still, and the head is down rather than staring ahead. The stride covers
# 3.1 m/s, which the 1.45 body scale stretches to about 4.5 m/s on screen: see
# FleeAnimationSpeed in KidnapperMonster.h.
FLEE = dict(CHASE)
FLEE.update(
	CYCLE=0.8, STEP_FRONT=0.58, STEP_BACK=0.66, FOOT_LIFT=0.20, STANCE=0.52,
	PELVIS_DROP=0.07, HUNCH=26.0, HEAD_UP=10.0, HEAD_TILT=4.0, SHOULDER_SLUMP=8.0,
	ARM_OUT=9.0, ARM_FWD=6.0, ARM_SWING=30.0, ARM_LAG=0.07,
	ELBOW_BEND=46.0, ELBOW_SWING=18.0, ELBOW_LAG=0.06,
	WRIST_DROOP=18.0, WRIST_SWING=10.0,
)
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
MODE = "Chase" if "--chase" in argv else "Flee" if "--flee" in argv else "Walk"
if MODE == "Chase":
	globals().update(CHASE)
elif MODE == "Flee":
	globals().update(FLEE)
NAME = "A_Kidnapper_" + MODE

N = round(CYCLE * FPS)

def foot_track(t):
	"""Ankle offset (y, z) and toe pitch for a foot whose cycle phase is t."""
	t %= 1.0
	if t < STANCE:
		s = t / STANCE
		return -STEP_FRONT + (STEP_FRONT + STEP_BACK) * s, 0.0, 0.0
	s = (t - STANCE) / (1 - STANCE)
	y = STEP_BACK - (STEP_FRONT + STEP_BACK) * smooth(s)
	z = FOOT_LIFT * math.sin(math.pi * s)
	pitch = 30 * math.sin(math.pi * min(1, s * 2)) * (1 - s) - 12 * smooth(max(0, s - 0.6) / 0.4)
	return y, z, pitch

def arm_pose(side, t):
	s = 1 if side == "l" else -1
	# Opposite-leg phase: left arm swings forward as the right foot does.
	sw = ARM_SWING * math.cos(2 * math.pi * (t - 0.5 - ARM_LAG)) if side == "l" else ARM_SWING * math.cos(2 * math.pi * (t - ARM_LAG))
	rotate("clavicle_" + side, rx(SHOULDER_SLUMP * 0.6) @ ry(SHOULDER_SLUMP * s))
	down = Vector((0, 0, -1))
	upper = rx(-(ARM_FWD + sw)) @ ry(-ARM_OUT * s) @ down
	aim("upperarm_" + side, "lowerarm_" + side, upper)
	fsw = ELBOW_SWING * math.cos(2 * math.pi * (t - (0.5 if side == "l" else 0) - ARM_LAG - ELBOW_LAG))
	fore = rx(-(ELBOW_BEND + fsw)) @ upper
	aim("lowerarm_" + side, "hand_" + side, fore)
	wsw = WRIST_SWING * math.cos(2 * math.pi * (t - (0.5 if side == "l" else 0) - ARM_LAG - ELBOW_LAG - WRIST_LAG))
	hand = rx(-(WRIST_DROOP * 0.4 + wsw)) @ ry(-WRIST_DROOP * 0.5 * s) @ fore
	aim("hand_" + side, "middle_01_" + side, hand)

def pose(f):
	t = (f % N) / N
	reset_pose()
	c = math.cos(2 * math.pi * (t - STANCE / 2))       # +1 over the left foot
	bob = PELVIS_BOB * math.cos(4 * math.pi * (t - STANCE / 2))
	move_pelvis((PELVIS_SWAY * c, 0, -PELVIS_DROP + bob))
	yaw = PELVIS_YAW * math.cos(2 * math.pi * t)
	rotate("pelvis", rz(yaw))
	for n in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]:
		rotate(n, rz(-yaw * SPINE_COUNTER / PELVIS_YAW / 5 * 1.6) @ rx(HUNCH / 5))
	rotate("neck_01", rx(-HEAD_UP * 0.4))
	rotate("head", ry(HEAD_TILT) @ rx(-HEAD_UP * 0.6 + 3 * math.cos(4 * math.pi * (t - 0.1))))
	leg("l", *foot_track(t), MAX_REACH)
	leg("r", *foot_track(t + 0.5), MAX_REACH)
	arm_pose("l", t)
	arm_pose("r", t)

act = bake(NAME, FPS, N, pose)
export(act, os.path.join(HERE, "Kidnapper_" + MODE + ".blend"), os.path.join(HERE, NAME + ".fbx"))
