#include "Multiplayer/BrightnessCameraModifier.h"
#include "Multiplayer/PlayerOptions.h"
#include "Engine/World.h"
#include "Interfaces/Interface_PostProcessVolume.h"

void UBrightnessCameraModifier::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	// 예전에는 화면 감마를 올렸는데, 감마는 UI까지 하얗게 띄우고 거의 검은 곳을 끌어올려서 어둠 속 사람이 보였습니다.
	// 노출은 장면 빛을 곱하기만 해서 완전히 어두운 곳은 그대로 어둡고, UI는 그 뒤에 그려져 색이 바뀌지 않습니다.
	const float Brightness = FMath::Clamp(UPlayerOptions::Get()->Brightness, UPlayerOptions::MinBrightness, UPlayerOptions::MaxBrightness);

	if (FMath::IsNearlyEqual(Brightness, 1.0f))
	{
		PostProcessBlendWeight = 0.0f;
		return;
	}

	// one stop of exposure doubles the light, so the brightness is a multiplier on it
	PostProcessSettings.bOverride_AutoExposureBias = true;
	PostProcessSettings.AutoExposureBias = GetLevelExposureBias() + FMath::Log2(Brightness);
	PostProcessBlendWeight = 1.0f;
}

float UBrightnessCameraModifier::GetLevelExposureBias() const
{
	const UWorld* World = GetWorld();
	float Bias = 0.0f;
	float BestPriority = -TNumericLimits<float>::Max();

	if (!World)
	{
		return Bias;
	}

	// the exposure override replaces the level's, so start from what the map-wide volume with the most say sets
	for (IInterface_PostProcessVolume& Volume : World->GetPostProcessVolumeIterator())
	{
		const FPostProcessVolumeProperties Properties = Volume.GetProperties();

		if (Properties.Settings && Properties.bIsEnabled && Properties.bIsUnbound
			&& Properties.Settings->bOverride_AutoExposureBias && Properties.Priority >= BestPriority)
		{
			BestPriority = Properties.Priority;
			Bias = Properties.Settings->AutoExposureBias;
		}
	}
	return Bias;
}
