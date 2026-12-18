#include "Interaction/GeneratorBatteryBox.h"
#include "Interaction/GeneratorActor.h"
#include "Items/BatteryItem.h"
#include "Inventory/InventoryComponent.h"
#include "DimhallowCharacter.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"

AGeneratorBatteryBox::AGeneratorBatteryBox()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = false;
	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	SetRootComponent(HitBox);
	HitBox->SetBoxExtent(FVector(22.0f, 19.0f, 14.0f));
	// 상호작용 선(Visibility)만 막습니다. 몸이나 괴물은 발전기 자체 충돌에 막힙니다
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitBox->SetHiddenInGame(true);
}

void AGeneratorBatteryBox::Setup(AGeneratorActor* InGenerator, const FVector& Extent)
{
	Generator = InGenerator;
	HitBox->SetBoxExtent(Extent);
	RefreshCollision();
	ForceNetUpdate();
}

void AGeneratorBatteryBox::BeginPlay()
{
	Super::BeginPlay();
	RefreshCollision();
}

void AGeneratorBatteryBox::RefreshCollision()
{
	HitBox->SetCollisionEnabled(Generator && Generator->HasBattery() ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

FText AGeneratorBatteryBox::GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const
{
	bOutActionable = false;
	if (!Generator || Generator->HasBattery()) return FText::GetEmpty();
	const UInventoryComponent* Inventory = Character ? Character->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (const ABatteryItem* Battery = Inventory ? Cast<ABatteryItem>(Inventory->GetEquippedItem()) : nullptr)
	{
		if (Battery->IsShorted()) return NSLOCTEXT("Generator", "BatteryShorted", "배터리가 먹통입니다");
		bOutActionable = true;
		return NSLOCTEXT("Generator", "InsertBattery", "배터리 넣기");
	}
	return NSLOCTEXT("Generator", "NoBattery", "배터리가 없습니다");
}

FText AGeneratorBatteryBox::GetInteractionText_Implementation() const
{
	return Generator && !Generator->HasBattery() ? NSLOCTEXT("Generator", "InsertBattery", "배터리 넣기") : FText::GetEmpty();
}

void AGeneratorBatteryBox::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGeneratorBatteryBox, Generator);
}
