#include "InteractionTestActor.h"
#include "Components/StaticMeshComponent.h"

AInteractionTestActor::AInteractionTestActor()
{
	// 아이템 자체는 매 프레임 처리할 일이 없습니다.
	// 바라보는 대상 탐지는 이후 플레이어 쪽에서 처리합니다.
	PrimaryActorTick.bCanEverTick = false;

	// 모양과 대상 탐지용 충돌을 담당합니다.
	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(
		TEXT("ItemMesh")
	);
	SetRootComponent(ItemMesh);

	// 물리 시뮬레이션 없이, 광선 검사 같은 탐지만 허용합니다.
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	// 캐릭터 이동 등을 막지 않고,
	// 이후 사용할 Visibility 광선 검사만 막도록 설정합니다.
	ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ItemMesh->SetCollisionResponseToChannel(
		ECC_Visibility,
		ECR_Block
	);

	InteractionText = NSLOCTEXT(
		"Interaction",
		"PickupPrompt",
		"줍기"
	);
}

FText AInteractionTestActor::GetInteractionText_Implementation() const
{
	// 이 액터에 지정한 안내 문구를 반환합니다.
	// 여기서는 실제 아이템 획득을 처리하지 않습니다.
	return InteractionText;
}
