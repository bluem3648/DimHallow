#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"

// generated.h는 모든 #include 중 마지막에 둡니다.
// 파일 자체는 언리얼이 빌드하면서 자동 생성합니다.
#include "InteractionTestActor.generated.h"

class UStaticMeshComponent;
UCLASS()
class GOGAMESO_API AInteractionTestActor
	: public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AInteractionTestActor();

	// BlueprintNativeEvent의 C++ 구현은
	// 원래 함수 이름 뒤에 _Implementation을 붙입니다.
	virtual FText GetInteractionText_Implementation() const override;

	// 장착 미리보기는 월드 액터를 생성하지 않고 기본 메시와 재질만 가져옵니다.
	const UStaticMeshComponent* GetItemMesh() const { return ItemMesh; }

protected:
	// 에디터에서 아이템의 모양을 지정할 컴포넌트입니다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	// 블루프린트나 레벨에 배치한 액터에서 문구를 변경할 수 있습니다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	FText InteractionText;
};
