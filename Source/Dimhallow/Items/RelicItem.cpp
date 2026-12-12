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
	InteractionText = NSLOCTEXT("Item", "PickupRelic", "유품 줍기");
	DisplayName = NSLOCTEXT("Item", "Relic", "유품");

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/Items/Meshes/Relic/SM_Item_Relic.SM_Item_Relic"));
	if (Mesh.Succeeded()) ItemMesh->SetStaticMesh(Mesh.Object);
	static ConstructorHelpers::FObjectFinder<UTexture2D> DefaultIcon(TEXT("/Game/UI/SilentFog/T_Icon_relic.T_Icon_relic"));
	if (DefaultIcon.Succeeded()) Icon = DefaultIcon.Object;

	// 오른손 하나로 바닥을 받쳐 화면 오른쪽 아래에 듭니다. 손 자세는 배터리의 오른손과 같습니다
	HeldOffset = FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(50.0f, 19.0f, -41.0f));
	bFixedInView = true;
	HeldViewTransform = HeldOffset;
	HandGripRotation = (FRotator(0.0f, -90.0f, 0.0f).Quaternion() * FRotator(0.0f, 180.0f, -90.0f).Quaternion()).Rotator();
	HandGripPoint = FVector(8.0f, 8.0f, -2.5f);
	HandFingerCurl = 12.0f;
	HandThumbCurl = 15.0f;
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
	DisplayName = FText::Format(NSLOCTEXT("Item", "RelicOf", "{0}의 유품"), FText::FromString(DeceasedName));
	InteractionText = FText::Format(NSLOCTEXT("Item", "PickupRelicOf", "{0}의 유품 줍기"), FText::FromString(DeceasedName));
}

bool ARelicItem::CanRevive() const
{
	return IsValid(Deceased) && Deceased->IsDead() && !Deceased->HasEscaped() && !Deceased->IsLeaving();
}
