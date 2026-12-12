#include "Interaction/PylonShock.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "EngineUtils.h"
#include "Interaction/ElectricArcComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ItemBase.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

APylonShock::APylonShock()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// 임시 소리입니다. Docs/SOUND_TODO.md에 적어 두었습니다
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSound(TEXT("/Game/Audio/Interaction/Generator_BatteryInsert.Generator_BatteryInsert"));
	if (DefaultSound.Succeeded()) SparkSound = DefaultSound.Object;
}

void APylonShock::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && GetNetMode() != NM_Client)
		GetWorldTimerManager().SetTimer(CheckTimer, this, &APylonShock::CheckPlayers, 0.5f, true);
	if (GetNetMode() != NM_DedicatedServer && SparkPoints.Num() > 0)
		GetWorldTimerManager().SetTimer(SparkTimer, this, &APylonShock::SparkTower, FMath::FRandRange(SparkInterval.X, SparkInterval.Y), false);
}

void APylonShock::CheckPlayers()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		// 멀어지면 시간을 잊고, 다시 오면 새로 셉니다
		if (!It->CanPlay() || FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation()) > FMath::Square(ShockRadius))
		{
			NextShock.Remove(*It);
			continue;
		}
		double* Due = NextShock.Find(*It);
		if (!Due)
		{
			NextShock.Add(*It, Now + FMath::FRandRange(ShockInterval.X, ShockInterval.Y));
			continue;
		}
		if (Now < *Due) continue;
		*Due = Now + FMath::FRandRange(ShockInterval.X, ShockInterval.Y);
		ShockPlayer(*It);
	}
}

bool APylonShock::ShockPlayer(ADimhallowCharacter* Character)
{
	const UInventoryComponent* Inventory = Character ? Character->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!HasAuthority() || !Inventory) return false;

	TArray<AItemBase*> Metal;
	for (int32 i = 0; i < Inventory->MaxSlots; ++i)
	{
		AItemBase* Item = Inventory->GetSlotItem(i);
		if (Item && Item->CanBeShocked()) Metal.Add(Item);
	}
	if (Metal.Num() == 0) return false;
	AItemBase* Picked = Metal[FMath::RandRange(0, Metal.Num() - 1)];
	Picked->ShockOnServer(WarningTime, FMath::FRandRange(ShortedTime.X, ShortedTime.Y));
	return true;
}

void APylonShock::SparkTower()
{
	GetWorldTimerManager().SetTimer(SparkTimer, this, &APylonShock::SparkTower, FMath::FRandRange(SparkInterval.X, SparkInterval.Y), false);
	if (SparkPoints.Num() == 0) return;

	const FVector Location = GetActorTransform().TransformPosition(SparkPoints[FMath::RandRange(0, SparkPoints.Num() - 1)]);
	UElectricArcComponent::Spawn(this, nullptr, FBox::BuildAABB(Location, FVector(ArcRadius)), ArcWidth, 900.0f, FMath::FRandRange(0.3f, 0.9f));
	if (SparkSound)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SparkSoundRadius);
		UGameplayStatics::SpawnSoundAtLocation(this, SparkSound, Location, FRotator::ZeroRotator, SparkSoundVolume, FMath::FRandRange(1.5f, 2.0f), 0.0f, Attenuation);
	}
}
