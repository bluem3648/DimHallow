#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "BrightnessCameraModifier.generated.h"

/**
 *  Applies the brightness option as an exposure change on whatever this computer's player is looking through,
 *  their own camera or a spectating one. Exposure scales the scene's light, so what is pitch dark stays dark,
 *  and the HUD and menus are drawn after it and keep their colours
 */
UCLASS()
class DIMHALLOW_API UBrightnessCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:

	/** Adds the exposure change for the brightness option on top of the level's own exposure */
	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;

private:

	/** Exposure bias the level's own post process sets for the whole map, which the brightness is added to */
	float GetLevelExposureBias() const;
};
