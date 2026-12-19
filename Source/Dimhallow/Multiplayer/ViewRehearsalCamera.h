#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "ViewRehearsalCamera.generated.h"

/**
 *  Moves this player's picture somewhere else while the loading screen covers it, so things are drawn once before play.
 *  Only the picture moves: the view target, the pawn and the server's idea of where the player looks stay as they are
 */
UCLASS(Transient)
class DIMHALLOW_API UViewRehearsalCamera : public UCameraModifier
{
	GENERATED_BODY()
public:
	/** Where the picture is taken from */
	FVector Location = FVector::ZeroVector;
	/** Which way the picture looks */
	FRotator Rotation = FRotator::ZeroRotator;

	/** Replaces the camera's place and direction */
	virtual bool ModifyCamera(float DeltaTime, struct FMinimalViewInfo& InOutPOV) override;
};
