#include "Items/RelicItem.h"
#include "DimhallowCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ARelicItem::ARelicItem()
{
	// 바닥에서 물리로 움직일 때의 무게(유골함)
	ItemMassKg = 4.0f;
	InteractionText = NSLOCTEXT("Item", "PickupRelic", "유골함 줍기");
	DisplayName = NSLOCTEXT("Item", "Relic", "유골함");
	// 쉘터 판매 리프트에서 다른 상품처럼 팔 수 있습니다. 쉘터의 보충 요청 단말기는 유골함 없이 돈만 받습니다
	Price = 100;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Relic/SM_Item_Relic.SM_Item_Relic"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_relic.T_Icon_relic"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;

	// 오른손 하나로 바닥을 받치고 엄지로 옆을 잡아 화면 오른쪽 아래에 듭니다. 묵주 십자가가 든 사람 쪽을 봅니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(62.0f, 18.0f, -20.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(3.0f, 9.0f, -2.5f);
	HandFingerCurl = 40.0f;
	HandThumbCurl = 20.0f;
}

void ARelicItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARelicItem, Deceased);
	DOREPLIFETIME(ARelicItem, DeceasedName);
}

void ARelicItem::SetDeceased(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character)) return;
	Deceased = Character;
	DeceasedName = Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : FString();
	OnRep_DeceasedName();
	ForceNetUpdate();
}

void ARelicItem::OnRep_DeceasedName()
{
	if (DeceasedName.IsEmpty()) return;
	DisplayName = FText::Format(NSLOCTEXT("Item", "RelicOf", "{0}의 유골함"), FText::FromString(DeceasedName));
	InteractionText = FText::Format(NSLOCTEXT("Item", "PickupRelicOf", "{0}의 유골함 줍기"), FText::FromString(DeceasedName));
}

bool ARelicItem::CanRevive() const
{
	return IsValid(Deceased) && Deceased->IsDead() && !Deceased->HasEscaped() && !Deceased->IsLeaving();
}
