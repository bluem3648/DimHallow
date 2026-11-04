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
		/** How far each thumb joint bends, in degrees. */
		float ThumbCurl = 0.0f;
		/** Turn of the thumb's root joint in its own space. */
		FQuat ThumbRootRotation = FQuat::Identity;
		/** How far the arm may stretch past its length to reach the hand position. 1 keeps it rigid */
		float MaxStretch = 1.0f;
		/** Local rotation of each finger and thumb joint by bone name, such as from a hold animation. Replaces the curls when set */
		const TMap<FName, FQuat>* FingerPose = nullptr;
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
}
