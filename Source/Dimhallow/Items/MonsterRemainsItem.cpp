#include "Items/MonsterRemainsItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AMonsterRemainsItem::AMonsterRemainsItem()
{
	// 바닥에서 물리로 구를 때의 무게
	ItemMassKg = 6.0f;
	InteractionText = NSLOCTEXT("Item", "PickupMonsterRemains", "괴물 잔해 줍기");
	DisplayName = NSLOCTEXT("Item", "MonsterRemains", "괴물 잔해");
	// 값은 떨어뜨린 괴물이 정합니다(CorpseValue)
	Price = 100;

	// 아직 모양을 정하지 않아 둥근 공으로 둡니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/MonsterRemains/SM_Item_MonsterRemains.SM_Item_MonsterRemains"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);

	// 두 손 없이 오른손에 받쳐 화면 오른쪽 아래에 듭니다
	HeldOffset = FTransform(FRotator::ZeroRotator, FVector(55.0f, 20.0f, -22.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	HandFingerCurl = 45.0f;
	HandThumbCurl = 25.0f;
}

void AMonsterRemainsItem::SetRemainsPrice(int32 NewPrice)
{
	if (!HasAuthority()) return;
	Price = FMath::Max(NewPrice, 0);
	ForceNetUpdate();
}
