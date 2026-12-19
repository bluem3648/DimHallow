#include "Interaction/UpgradeStationActor.h"
#include "DimhallowCharacter.h"
#include "Items/ItemBase.h"
#include "Inventory/InventoryComponent.h"
#include "Shop/RoomBank.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Dimhallow.h"

AUpgradeStationActor::AUpgradeStationActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Machine(TEXT("/Game/Interaction/UpgradeStation/SM_UpgradeStation.SM_UpgradeStation"));
	if (Machine.Succeeded()) Mesh->SetStaticMesh(Machine.Object);

	// 기계 위 경고등. 평소엔 은은하게, 강화되면 번쩍입니다
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Mesh);
	Lamp->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(LampIdle);
	Lamp->SetLightColor(FLinearColor(1.0f, 0.55f, 0.15f));
	Lamp->SetAttenuationRadius(350.0f);
	Lamp->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Ok(TEXT("/Game/Audio/Interaction/Generator_CheckSuccess.Generator_CheckSuccess"));
	if (Ok.Succeeded()) UpgradeSound = Ok.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> No(TEXT("/Game/Audio/UI/UI_Click.UI_Click"));
	if (No.Succeeded()) RefuseSound = No.Object;
}

int32 AUpgradeStationActor::GetUpgradePrice(const AItemBase* Item) const
{
	if (!Item || !Item->CanUpgrade()) return -1;
	const int32 Index = Item->GetUpgradeLevel() - 1;
	return UpgradePrices.IsValidIndex(Index) ? UpgradePrices[Index] : -1;
}

FText AUpgradeStationActor::GetInteractionText_Implementation() const
{
	// 안내 문구는 이 컴퓨터의 플레이어가 손에 든 것을 기준으로 만듭니다
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ADimhallowCharacter* Player = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;
	const AItemBase* Item = Player && Player->GetInventory() ? Player->GetInventory()->GetEquippedItem() : nullptr;
	if (!Item) return NSLOCTEXT("Upgrade", "Empty", "강화할 아이템을 손에 드세요");
	if (Item->GetMaxUpgradeLevel() <= 1) return FText::Format(NSLOCTEXT("Upgrade", "NotUpgradable", "{0}: 강화할 수 없는 아이템"), Item->GetDisplayName());
	const int32 Price = GetUpgradePrice(Item);
	if (Price < 0) return FText::Format(NSLOCTEXT("Upgrade", "Maxed", "{0} 최대 강화 (3단계)"), Item->GetDisplayName());
	const ARoomBank* Bank = ARoomBank::Get(this);
	const FText Prompt = FText::Format(NSLOCTEXT("Upgrade", "Prompt", "{0} 강화 ({1}단계 → {2}단계, ${3})"),
		Item->GetDisplayName(), FText::AsNumber(Item->GetUpgradeLevel()), FText::AsNumber(Item->GetUpgradeLevel() + 1), FText::AsNumber(Price));
	return Bank && Bank->GetMoney() < Price ? FText::Format(NSLOCTEXT("Upgrade", "Poor", "{0} - 돈 부족"), Prompt) : Prompt;
}

bool AUpgradeStationActor::HandleInteractionRequest(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !Player || FVector::Dist(Player->GetActorLocation(), GetActorLocation()) > UseDistance) return false;
	AItemBase* Item = Player->GetInventory() ? Player->GetInventory()->GetEquippedItem() : nullptr;
	const int32 Price = GetUpgradePrice(Item);
	ARoomBank* Bank = ARoomBank::Get(this);
	if (Price < 0 || !Bank || !Bank->TrySpend(Price))
	{
		MulticastResult(false);
		return false;
	}
	Item->SetUpgradeLevel(Item->GetUpgradeLevel() + 1);
	UE_LOG(LogDimhallow, Log, TEXT("[Upgrade][Server] %s upgraded %s to level %d for %d"), *Player->GetName(), *Item->GetName(), Item->GetUpgradeLevel(), Price);
	MulticastResult(true);
	return true;
}

void AUpgradeStationActor::MulticastResult_Implementation(bool bUpgraded)
{
	if (USoundBase* Sound = bUpgraded ? UpgradeSound : RefuseSound) UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation() + FVector(0, 0, 100));
	if (!bUpgraded) return;
	Lamp->SetIntensity(LampFlash);
	GetWorldTimerManager().SetTimer(LampTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Lamp->SetIntensity(LampIdle); }), LampFlashTime, false);
}
