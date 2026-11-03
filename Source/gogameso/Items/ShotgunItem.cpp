#include "Items/ShotgunItem.h"
#include "gogamesoCharacter.h"
#include "EngineUtils.h"
#include "Inventory/InventoryComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Items/ShotgunShotEffect.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"
#include "gogameso.h"

AShotgunItem::AShotgunItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupShotgun", "샷건 줍기");
	DisplayName = NSLOCTEXT("Item", "Shotgun", "샷건");
	bHeldWithBothHands = true;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultFire(TEXT("/Game/Audio/Items/SW_ShotgunFire.SW_ShotgunFire"));
	if (DefaultFire.Succeeded()) FireSound = DefaultFire.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultDryFire(TEXT("/Game/Audio/Items/SW_ShotgunDryFire.SW_ShotgunDryFire"));
	if (DefaultDryFire.Succeeded()) DryFireSound = DefaultDryFire.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultReload(TEXT("/Game/Audio/Items/SW_ShotgunReload.SW_ShotgunReload"));
	if (DefaultReload.Succeeded()) ReloadSound = DefaultReload.Object;
}

void AShotgunItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AShotgunItem, LoadedShells);
}

FText AShotgunItem::GetSlotLabel() const
{
	// 예비탄은 소유자 인벤토리에 있으며 소유자 화면에만 복제됩니다.
	const UInventoryComponent* Inventory = Holder ? Holder->FindComponentByClass<UInventoryComponent>() : nullptr;
	return FText::Format(NSLOCTEXT("Item", "ShotgunLabel", "{0} ({1} / {2})"), DisplayName,
		FText::AsNumber(LoadedShells), FText::AsNumber(Inventory ? Inventory->GetReserveShells() : 0));
}

void AShotgunItem::StartUse()
{
	if (!HasAuthority() || !IsValid(Holder)) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastFireTime < FireInterval) return;
	if (LoadedShells <= 0)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s empty"), *GetNameSafe(Holder));
		PlayItemSound(DryFireSound);
		return;
	}

	LastFireTime = Now;
	--LoadedShells;
	ForceNetUpdate();

	// 클라이언트가 보낸 방향을 쓰지 않고 서버가 아는 소유자의 시점과 조준 방향으로 판정합니다.
	const FVector Start = Holder->GetPawnViewLocation();
	const FVector Direction = Holder->GetBaseAimRotation().Vector();
	TArray<FVector_NetQuantize> Ends;
	const TMap<AActor*, FShotgunPelletHits> Hits = TracePellets(Start, Direction, &Ends);
	MulticastShotEffects(Start, Ends);

	// 산탄마다 데미지를 주면 OnHit가 여러 번 불리므로, 맞은 액터마다 맞은 산탄 수만큼 합쳐 한 번만 줍니다.
	// 쏜 플레이어의 컨트롤러를 넘겨야 총 피격 괴물이 그 반대쪽으로 도망갑니다.
	for (const TPair<AActor*, FShotgunPelletHits>& Pair : Hits)
	{
		UGameplayStatics::ApplyPointDamage(Pair.Key, Damage * Pair.Value.Count, Direction, Pair.Value.FirstHit,
			Holder->GetController(), this, UDamageType::StaticClass());
		UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s hit %s with %d / %d pellets"),
			*GetNameSafe(Holder), *GetNameSafe(Pair.Key), Pair.Value.Count, PelletCount);
	}

	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->ReportSound(Start, NoiseRadius, Holder);
	}

	UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s fired / actors hit: %d / loaded: %d"),
		*GetNameSafe(Holder), Hits.Num(), LoadedShells);
}

TArray<FVector> AShotgunItem::MakePelletDirections(const FVector& Direction) const
{
	TArray<FVector> Directions;
	Directions.Reserve(PelletCount);

	// 가운데 한 발은 조준점으로 가므로 운이 나빠도 조준한 곳은 맞습니다.
	Directions.Add(Direction);

	// 나머지는 원뿔 둘레에 고르게 놓고 조금씩 흔듭니다. 완전 랜덤이면 한쪽으로 몰려 구멍이 생깁니다.
	const int32 RingCount = PelletCount - 1;
	if (RingCount <= 0) return Directions;

	FVector Up, Right;
	Direction.FindBestAxisVectors(Up, Right);
	const float Step = UE_TWO_PI / RingCount;
	const float BaseRoll = FMath::FRand() * UE_TWO_PI;
	for (int32 i = 0; i < RingCount; ++i)
	{
		const float Roll = BaseRoll + Step * (i + FMath::FRandRange(-0.5f, 0.5f) * SpreadJitter);
		const float Angle = FMath::DegreesToRadians(SpreadAngle) * (1.0f - FMath::FRand() * SpreadJitter);
		const FVector Offset = Up * FMath::Cos(Roll) + Right * FMath::Sin(Roll);
		Directions.Add((Direction * FMath::Cos(Angle) + Offset * FMath::Sin(Angle)).GetSafeNormal());
	}
	return Directions;
}

TMap<AActor*, FShotgunPelletHits> AShotgunItem::TracePellets(const FVector& Start, const FVector& Direction, TArray<FVector_NetQuantize>* OutEnds) const
{
	// 괴물 캡슐은 Visibility 채널에 맞지 않으므로 오브젝트 타입으로 검사합니다.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ShotgunShot), false, Holder);
	QueryParams.AddIgnoredActor(this);
	// 아군 사격은 없습니다. 산탄은 동료를 지나쳐 뒤에 있는 괴물에 맞습니다.
	for (TActorIterator<AgogamesoCharacter> It(GetWorld()); It; ++It) QueryParams.AddIgnoredActor(*It);

	if (OutEnds) OutEnds->Reset();
	TMap<AActor*, FShotgunPelletHits> Hits;
	for (const FVector& PelletDirection : MakePelletDirections(Direction))
	{
		const FVector End = Start + PelletDirection * Range;
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams);

		if (OutEnds) OutEnds->Add(bHit ? Hit.ImpactPoint : End);

		if (bHit && Hit.GetActor())
		{
			FShotgunPelletHits& ActorHits = Hits.FindOrAdd(Hit.GetActor());
			if (ActorHits.Count == 0)
			{
				ActorHits.FirstHit = Hit;
			}
			++ActorHits.Count;
		}
	}
	return Hits;
}

void AShotgunItem::Reload()
{
	UInventoryComponent* Inventory = Holder->FindComponentByClass<UInventoryComponent>();
	if (!Inventory || LoadedShells >= MaxLoadedShells) return;

	const int32 Taken = Inventory->TakeReserveShells(MaxLoadedShells - LoadedShells);
	if (Taken <= 0) return;

	LoadedShells += Taken;
	ForceNetUpdate();
	PlayItemSound(ReloadSound);
	UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s reloaded %d / loaded: %d / reserve: %d"),
		*GetNameSafe(Holder), Taken, LoadedShells, Inventory->GetReserveShells());
}

void AShotgunItem::MulticastShotEffects_Implementation(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AShotgunShotEffect* Effect = GetWorld()->SpawnActor<AShotgunShotEffect>(Start, FRotator::ZeroRotator, Spawn))
		Effect->Initialize(Start, Ends, TrailWidth, TrailLifetime);
	if (FireSound)
	{
		// The sound stays at the firing position even if the shooter moves or drops the gun.
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(FireSoundRadius);
		UGameplayStatics::SpawnSoundAtLocation(this, FireSound, Start, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
	}
}
