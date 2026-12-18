#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"

// generated.h는 모든 #include 중 마지막에 둡니다.
// 파일 자체는 언리얼이 빌드하면서 자동 생성합니다.
#include "InteractionTestActor.generated.h"

// 기능 없는 테스트 아이템입니다. 메시·문구·줍기/버리기는 AItemBase가 담당합니다.
UCLASS()
class DIMHALLOW_API AInteractionTestActor : public AItemBase
{
	GENERATED_BODY()
};
