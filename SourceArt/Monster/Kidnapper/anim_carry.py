"""Procedural in-place carry walk and carry run for the Kidnapper: a player slung
over its left shoulder, head and arms hanging down its back, legs down its front.

The left arm is hooked up and over the load and stays put in armature space while
the body heaves underneath it; the right arm swings free. The trunk leans away
from the load to counterbalance, the knees stay bent and the stance is wide, so
the walk reads as slow and laboured.

Works on the rigged file (mannequin bone axes), so the result imports as an
AnimSequence for SK_Mannequin. Shared pose/export helpers live in anim_common.py.

Usage:
  blender -b Kidnapper_Rigged.blend --python anim_carry.py            # the walk
  blender -b Kidnapper_Rigged.blend --python anim_carry.py -- --run   # the sprint
Output next to this script: A_Kidnapper_Carry.fbx or A_Kidnapper_CarryRun.fbx
(armature + mesh + action)
"""
import os, sys, math
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from anim_common import rotate, aim, rx, ry, rz, smooth, reset_pose, move_pelvis, leg, bake, export

FPS = 30
CYCLE = 1.5            # s per full cycle (two steps); slow and heavy
STEP_FRONT = 0.30      # m; heel strike in front of the hip
STEP_BACK = 0.38       # m; trailing foot pushes off this far behind the hip
FOOT_LIFT = 0.09       # m; low trudging steps, the feet barely clear the ground
STANCE = 0.66          # fraction of the cycle a foot is on the ground
STANCE_WIDTH = 0.06    # m; feet planted wider than usual under the load
MAX_REACH = 0.95       # share of the leg length; beyond it the heel lifts
PELVIS_DROP = 0.08     # m; knees stay bent under the weight
PELVIS_BOB = 0.035     # m
PELVIS_SWAY = 0.05     # m; side shift over the stance foot, a wide waddle
PELVIS_YAW = 6.0       # deg
HUNCH = 26.0           # deg forward lean spread over the spine
LEAN = 17.0            # deg; trunk tips away from the shoulder the load sits on
LOAD_TWIST = 7.0       # deg; the loaded shoulder rides back as the trunk turns under it
SPINE_COUNTER = 6.0    # deg spine twist against the pelvis
HEAD_UP = 12.0         # deg; head lifts a little to see ahead
HEAD_TILT = 7.0        # deg; creepy sideways tilt
SAG = 0.025            # m; the body dips as each foot takes the weight

# Which shoulder the player rides on. "l" is the monster's left (+X in armature space)
LOAD = "l"
# The arm under the player, holding their legs in against the chest
LOAD_CLAV_LIFT = 13.0  # deg; the carrying shoulder shrugs up under the load
LOAD_UPPER = (0.45, -0.35, -0.82)   # upper arm hangs down and a little out, elbow below the load
LOAD_FORE = (-0.30, -0.90, 0.31)    # forearm swings up across the front, under the player's legs
LOAD_HAND = (-0.90, -0.20, 0.38)    # fingers reach across and hook the far leg in to the chest
LOAD_HEAVE = 5.0       # deg; the arm tightens a little on every footfall

# Free arm, swinging low and loose
ARM_OUT = 11.0         # deg from vertical, away from the body
ARM_FWD = 4.0          # deg; hangs a little in front
ARM_SWING = 15.0       # deg
ARM_LAG = 0.10         # cycles behind the opposite leg
ELBOW_BEND = 20.0      # deg
ELBOW_SWING = 12.0     # deg; forearm flops a further beat behind
ELBOW_LAG = 0.08
WRIST_DROOP = 25.0     # deg; limp hand
WRIST_SWING = 10.0
WRIST_LAG = 0.07

# Run: the sprint it bolts away with straight after a grab. Longer, faster strides
# with a flight phase (a stance share below a half leaves both feet off the ground),
# the body rising between footfalls rather than over them (that is the negative bob),
# a deeper hunch over the load, the carrying arm clamped tighter and the free arm
# pumping hard. Over its 19 frames the stride covers 4.26 m/s, which the 1.45 body
# scale stretches to about 6.2 m/s on screen: see CarryRunAnimationSpeed in
# KidnapperMonster.h.
RUN = dict(
	CYCLE=0.62, STEP_FRONT=0.55, STEP_BACK=0.80, FOOT_LIFT=0.26, STANCE=0.40,
	STANCE_WIDTH=0.03, MAX_REACH=0.98, PELVIS_DROP=0.10, PELVIS_BOB=-0.055,
	PELVIS_SWAY=0.03, PELVIS_YAW=9.0, HUNCH=34.0, LEAN=12.0, LOAD_TWIST=10.0,
	SPINE_COUNTER=9.0, HEAD_UP=18.0, HEAD_TILT=5.0, SAG=0.012,
	LOAD_CLAV_LIFT=16.0, LOAD_HEAVE=9.0,
	ARM_OUT=8.0, ARM_FWD=10.0, ARM_SWING=42.0, ARM_LAG=0.06,
	ELBOW_BEND=62.0, ELBOW_SWING=22.0, ELBOW_LAG=0.05,
	WRIST_DROOP=18.0, WRIST_SWING=8.0,
)
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
MODE = "CarryRun" if "--run" in argv else "Carry"
if MODE == "CarryRun":
	globals().update(RUN)
NAME = "A_Kidnapper_" + MODE

N = round(CYCLE * FPS)
FREE = "r" if LOAD == "l" else "l"
# +1 when the rope is on the left, so the trunk leans towards -X to counter it
LOAD_SIGN = 1 if LOAD == "l" else -1


def foot_track(t):
	"""Ankle offset (y, z) and toe pitch for a foot whose cycle phase is t."""
	t %= 1.0
	if t < STANCE:
		s = t / STANCE
		return -STEP_FRONT + (STEP_FRONT + STEP_BACK) * s, 0.0, 0.0
	s = (t - STANCE) / (1 - STANCE)
	y = STEP_BACK - (STEP_FRONT + STEP_BACK) * smooth(s)
	z = FOOT_LIFT * math.sin(math.pi * s)
	pitch = 22 * math.sin(math.pi * min(1, s * 2)) * (1 - s) - 8 * smooth(max(0, s - 0.6) / 0.4)
	return y, z, pitch


def load_arm(t):
	"""The arm under the player: fixed in armature space, tightening on each footfall."""
	s = 1 if LOAD == "l" else -1
	mirror = lambda v: Vector((v[0] * s, v[1], v[2])).normalized()
	heave = LOAD_HEAVE * (0.5 - 0.5 * math.cos(4 * math.pi * t))
	rotate("clavicle_" + LOAD, rx(-LOAD_CLAV_LIFT * 0.4) @ rz(LOAD_CLAV_LIFT * 0.6 * s))
	upper = mirror(LOAD_UPPER)
	aim("upperarm_" + LOAD, "lowerarm_" + LOAD, upper)
	# the heave hugs the legs in tighter as the weight lands
	fore = rz(-heave * s) @ mirror(LOAD_FORE)
	aim("lowerarm_" + LOAD, "hand_" + LOAD, fore)
	aim("hand_" + LOAD, "middle_01_" + LOAD, mirror(LOAD_HAND))


def free_arm(t):
	"""The empty arm, hanging low and swinging against the opposite leg."""
	s = 1 if FREE == "l" else -1
	phase = t - (0.5 if FREE == "l" else 0.0) - ARM_LAG
	sw = ARM_SWING * math.cos(2 * math.pi * phase)
	rotate("clavicle_" + FREE, rx(6.0) @ ry(10.0 * s))
	down = Vector((0, 0, -1))
	upper = rx(-(ARM_FWD + sw)) @ ry(-ARM_OUT * s) @ down
	aim("upperarm_" + FREE, "lowerarm_" + FREE, upper)
	fsw = ELBOW_SWING * math.cos(2 * math.pi * (phase - ELBOW_LAG))
	fore = rx(-(ELBOW_BEND + fsw)) @ upper
	aim("lowerarm_" + FREE, "hand_" + FREE, fore)
	wsw = WRIST_SWING * math.cos(2 * math.pi * (phase - ELBOW_LAG - WRIST_LAG))
	hand = rx(-(WRIST_DROOP * 0.4 + wsw)) @ ry(-WRIST_DROOP * 0.5 * s) @ fore
	aim("hand_" + FREE, "middle_01_" + FREE, hand)


def pose(f):
	t = (f % N) / N
	reset_pose()
	c = math.cos(2 * math.pi * (t - STANCE / 2))       # +1 over the left foot
	bob = PELVIS_BOB * math.cos(4 * math.pi * (t - STANCE / 2))
	# the load pushes the body down again just after each foot lands
	sag = SAG * max(0.0, math.sin(4 * math.pi * (t - STANCE / 2) - math.pi * 0.5))
	move_pelvis((PELVIS_SWAY * c + 0.015 * LOAD_SIGN, 0, -PELVIS_DROP + bob - sag))
	yaw = PELVIS_YAW * math.cos(2 * math.pi * t)
	rotate("pelvis", rz(yaw) @ ry(-LEAN * 0.25 * LOAD_SIGN))
	for n in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]:
		rotate(n, ry(-LEAN * 0.75 / 5 * LOAD_SIGN) @ rz((-yaw * SPINE_COUNTER / PELVIS_YAW * 1.6 - LOAD_TWIST * LOAD_SIGN) / 5) @ rx(HUNCH / 5))
	rotate("neck_01", rx(-HEAD_UP * 0.4) @ ry(LEAN * 0.3 * LOAD_SIGN))
	rotate("head", ry(HEAD_TILT * LOAD_SIGN + LEAN * 0.5 * LOAD_SIGN) @ rx(-HEAD_UP * 0.6 + 2 * math.cos(4 * math.pi * (t - 0.1))))
	leg("l", *foot_track(t), MAX_REACH, STANCE_WIDTH)
	leg("r", *foot_track(t + 0.5), MAX_REACH, STANCE_WIDTH)
	load_arm(t)
	free_arm(t)


if __name__ == "__main__":
	act = bake(NAME, FPS, N, pose)
	export(act, os.path.join(HERE, "Kidnapper_" + MODE + ".blend"), os.path.join(HERE, NAME + ".fbx"))
