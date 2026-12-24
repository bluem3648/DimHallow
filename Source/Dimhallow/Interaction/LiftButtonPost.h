// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;
class USceneComponent;
class UWorld;

/**
 *  The free-standing post that carries a lift's call button (SM_Shelter_LiftButtonPost, run_button_post.py), shared by the
 *  shelter's start lift and the lobby lift (2026-12-20: the lifts themselves carry no button any more).
 *  The post stands on the floor beside its lift and does not move with it; SM_Exit_LiftButton sits in its call box at ButtonAt
 */
namespace LiftButtonPost
{
	/** Where the button's base sits on the post, from the post's origin (its foot on the floor). The call box faces the post's +X */
	inline const FVector ButtonAt(8.0f, 0.0f, 120.0f);

	/** Constructor only: makes the post's mesh component. It blocks bodies but not the aim (Visibility) or the camera, and starts hidden */
	UStaticMeshComponent* Create(AActor* Owner, USceneComponent* Parent);

	/**
	 *  Where the post stands: Offset and Yaw in the space of Lift (the lift where it rests at its top), dropped onto the floor below.
	 *  The floor is found by looking down from above the deck past the lift and the owner; without a floor the post stands level with the deck
	 */
	FTransform FindStand(const UWorld* World, const FTransform& Lift, const FVector& Offset, float Yaw, const TArray<const AActor*>& Ignore);
}
