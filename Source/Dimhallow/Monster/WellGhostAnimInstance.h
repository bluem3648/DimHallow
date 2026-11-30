// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "WellGhostAnimInstance.generated.h"

/** One extra local rotation laid on a bone after the animation */
struct FWellGhostBoneTurn
{
	/** Bone in the mesh's reference skeleton */
	int32 MeshIndex = INDEX_NONE;

	/** Rotation in the bone's own frame, applied after the animated rotation */
	FQuat Rotation = FQuat::Identity;
};

/** Plays one animation like the engine's single node proxy, then rolls the neck and head sideways about the face */
USTRUCT()
struct FWellGhostAnimProxy : public FAnimSingleNodeInstanceProxy
{
	GENERATED_BODY()

	/** Default constructor for reflection */
	FWellGhostAnimProxy() {}

	/** Constructor used by the anim instance */
	FWellGhostAnimProxy(UAnimInstance* InAnimInstance) : FAnimSingleNodeInstanceProxy(InAnimInstance) {}

	/** Game thread: works out each bone's turn from the instance's head roll and last frame's bones */
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;

	/** Evaluates the animation, then lays the turns on top */
	virtual bool Evaluate(FPoseContext& Output) override;

	/** Turns for this frame */
	TArray<FWellGhostBoneTurn> Turns;
};

/** The well ghost's body animation: one animation asset at a time plus a sideways head roll set from code */
UCLASS(Transient, NotBlueprintable)
class DIMHALLOW_API UWellGhostAnimInstance : public UAnimSingleNodeInstance
{
	GENERATED_UCLASS_BODY()

public:

	/** Degrees the head is rolled sideways about the face, toward the ghost's left when positive */
	float HeadRoll = 0.0f;

	/** Share of the roll the neck takes; the head takes the rest */
	float NeckShare = 0.35f;

protected:

	/** Uses the proxy that rolls the head */
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
