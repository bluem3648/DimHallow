#pragma once
#include "CoreMinimal.h"
#include "RepairSkillCheck.generated.h"

// 한 체크의 식별자/일정/판정 구간을 묶어 소유자에게 복제합니다.
USTRUCT(BlueprintType)
struct FRepairSkillCheck
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 Id = 0;
	UPROPERTY(BlueprintReadOnly) bool bActive = false;
	UPROPERTY(BlueprintReadOnly) double StartTime = 0;
	UPROPERTY(BlueprintReadOnly) float Duration = 2.0f;
	UPROPERTY(BlueprintReadOnly) float GoodStart = 0.55f;
	UPROPERTY(BlueprintReadOnly) float GoodWidth = 0.18f;
	UPROPERTY(BlueprintReadOnly) float GreatWidth = 0.045f;
	// 0=대기, 1=성공, 2=보너스, 3=실패
	UPROPERTY(BlueprintReadOnly) int32 Result = 0;
};
