#include "Interaction/PylonShock.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Components/AudioComponent.h"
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

	static ConstructorHelpers::FObjectFinder<USoundBase> ShortSound(TEXT("/Game/Audio/Module/Pylon_ArcShort.Pylon_ArcShort"));
	if (ShortSound.Succeeded()) ShortSparkSound = ShortSound.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> LongSound(TEXT("/Game/Audio/Module/Pylon_ArcLong.Pylon_ArcLong"));
	if (LongSound.Succeeded()) LongSparkSound = LongSound.Object;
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
	const float Duration = FMath::FRandRange(ArcDuration.X, ArcDuration.Y);
	// 어두운 탑을 푸른빛이 번쩍이며 비춰서, 전기가 어디서 튀는지와 탑의 모습이 잠깐씩 드러납니다
	if (UElectricArcComponent* Arc = UElectricArcComponent::Spawn(this, nullptr, FBox::BuildAABB(Location, FVector(ArcRadius)), ArcWidth, ArcLightRadius, Duration))
		Arc->SetLightBrightness(ArcLightIntensity);
	// 줄기가 닿는 자리에서 용접하듯 불꽃이 쏟아집니다. 첫 불꽃은 바로, 나머지는 줄기가 이어지는 동안 흩어서 튑니다
	{
		const int32 Bursts = FMath::RandRange(SparkBursts.X, FMath::Max(SparkBursts.X, SparkBursts.Y));
		for (int32 i = 0; i < Bursts; ++i)
		{
			const FVector Spot = Location + FMath::VRand() * ArcRadius * FMath::FRandRange(0.3f, 1.0f);
			const float Delay = i == 0 ? 0.0f : FMath::FRandRange(0.05f, Duration);
			TWeakObjectPtr<APylonShock> Self(this);
			auto Burst = [Self, Spot]()
			{
				if (APylonShock* Pylon = Self.Get())
					USparkShowerComponent::Spawn(Pylon, Spot, Pylon->SparkShower);
			};
			if (Delay <= 0.0f) Burst();
			else
			{
				FTimerHandle Handle;
				GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(Burst), Delay, false);
			}
		}
	}
	// 긴 전기는 길게 파지지직, 짧은 전기는 짧고 날카롭게 들리고, 줄기가 사라지면 소리도 따라 끊깁니다
	if (USoundBase* SparkSound = Duration >= LongSparkTime ? LongSparkSound : ShortSparkSound)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SparkSoundRadius);
		if (UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(this, SparkSound, Location, FRotator::ZeroRotator, SparkSoundVolume, FMath::FRandRange(0.92f, 1.08f), 0.0f, Attenuation))
		{
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Audio, [Audio, Fade = SparkSoundFadeTime]() { Audio->FadeOut(Fade, 0.0f); }), Duration, false);
		}
	}
}
