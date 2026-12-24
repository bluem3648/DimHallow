#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

/**
 *  Poses applied in code on top of a mannequin mesh's finished animation: arms holding an item.
 *  Call when the mesh's bone transforms are finalized, so attached items and the camera follow the same frame
 */
namespace PlayerBodyPose
{
	/** Where one hand goes while holding an item, relative to the eyes along the look direction: X forward, Y right, Z up. */
	struct FArmSettings
	{
		/** Left arm instead of right. */
		bool bLeft = false;
		/** Eye (camera) position in the head bone's space. The hand follows the eyes so it stays put on screen when the head bone tilts. */
		FVector EyeOffset = FVector::ZeroVector;
		/** Hand position. */
		FVector HandOffset = FVector::ZeroVector;
		/** Point the elbow bends toward. */
		FVector ElbowHint = FVector::ZeroVector;
		/** Hand rotation relative to the look direction. */
		FQuat HandRotation = FQuat::Identity;
		/** How far each finger joint bends toward the palm, in degrees. */
		float FingerCurl = 0.0f;
		/** Bend of the four fingers per joint instead of FingerCurl when any is non-zero: X the knuckle, Y the middle joint, Z the tip joint, in degrees */
		FVector FingerJointCurl = FVector::ZeroVector;
		/** Bend of each finger on its own, in the order index, middle, ring, pinky: X the knuckle, Y the middle joint, Z the tip joint, in degrees. Used instead of the curls above when it holds four entries */
		const TArray<FVector>* EachFingerJointCurl = nullptr;
		/** How far each thumb joint bends, in degrees. */
		float ThumbCurl = 0.0f;
		/** How far the four fingers fan apart from the middle finger at their roots, in degrees. Negative closes them together. The thumb is left alone */
		float FingerSpread = 0.0f;
		/** Turn of the thumb's root joint in its own space. */
		FQuat ThumbRootRotation = FQuat::Identity;
		/** How far the arm may stretch past its length to reach the hand position. 1 keeps it rigid */
		float MaxStretch = 1.0f;
		/** Local rotation of each finger and thumb joint by bone name, such as from a hold animation. Replaces the curls when set */
		const TMap<FName, FQuat>* FingerPose = nullptr;
		/** Keep the shoulder where it sits under the head in the reference pose, so running and jumping can't bob the arm while the hand stays put on screen */
		bool bLockShoulder = false;
	};

	/**
	 *  Reaches one arm to its hand position with two-bone IK and turns the hand, blended by Alpha.
	 *  The fingers start from the reference pose every frame, so the idle animation can't make them shake
	 */
	void ApplyArm(USkeletalMeshComponent* Mesh, const FQuat& Look, const FArmSettings& Settings, float Alpha);

	/** Turns the upper body by Turn, in the mesh's space, shared evenly across the named spine bones so it bends smoothly */
	void BendSpine(USkeletalMeshComponent* Mesh, const FQuat& Turn, const TArray<FName>& SpineBones);

	/**
	 *  Undoes the animation's turn of the chest around the mesh's up axis, so the upper body keeps facing forward
	 *  while the legs play a sideways or backwards walk. The turn is taken back across the spine bones
	 */
	void KeepChestForward(USkeletalMeshComponent* Mesh, FName ChestBone, const TArray<FName>& SpineBones);

	/** How a body hangs limp when it is caught on something by the belly, such as a monster's antlers */
	struct FHangSettings
	{
		/** How far the upper body folds forward over what holds it up, in degrees */
		float FoldAngle = 65.0f;
		/** How far the neck and head drop on top of the fold, in degrees */
		float HeadDrop = 35.0f;
		/** How far the arms and legs swing as the body is shaken, in degrees */
		float SwingAngle = 18.0f;
		/** How many times a second the arms and legs swing */
		float SwingRate = 2.5f;
		/** How far the legs trail back behind the body as they hang, as a share of hanging straight down */
		float LegTrail = 0.2f;
	};

	/**
	 *  Folds the body forward at the belly and lets the arms, legs and head hang towards the ground, blended by Alpha.
	 *  Only turns bones, so nothing stretches. ActorRotation is the rotation of the actor that owns the mesh,
	 *  Time is any running clock, used to swing the limbs
	 */
	void HangLimp(USkeletalMeshComponent* Mesh, const FQuat& ActorRotation, const FHangSettings& Settings, float Alpha, float Time);
}
