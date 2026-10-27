#include "Items/ShotgunItem.h"
#include "Inventory/InventoryComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"
#include "gogameso.h"

AShotgunItem::AShotgunItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupShotgun", "샷건 줍기");
	DisplayName = NSLOCTEXT("Item", "Shotgun", "샷건");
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
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastFireTime < FireInterval) return;
	if (LoadedShells <= 0)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s empty"), *GetNameSafe(Holder));
		return;
	}

	LastFireTime = Now;
	--LoadedShells;
	ForceNetUpdate();

	// 클라이언트가 보낸 방향을 쓰지 않고 서버가 아는 소유자의 시점과 조준 방향으로 판정합니다.
	const FVector Start = Holder->GetPawnViewLocation();
	const FVector Direction = Holder->GetBaseAimRotation().Vector();
	const TMap<AActor*, FShotgunPelletHits> Hits = TracePellets(Start, Direction);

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

TMap<AActor*, FShotgunPelletHits> AShotgunItem::TracePellets(const FVector& Start, const FVector& Direction) const
{
	// 괴물 캡슐은 Visibility 채널에 맞지 않으므로 오브젝트 타입으로 검사합니다.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ShotgunShot), false, Holder);
	QueryParams.AddIgnoredActor(this);

	TMap<AActor*, FShotgunPelletHits> Hits;
	for (const FVector& PelletDirection : MakePelletDirections(Direction))
	{
		const FVector End = Start + PelletDirection * Range;
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams);

#if ENABLE_DRAW_DEBUG
		DrawDebugLine(GetWorld(), Start, bHit ? Hit.ImpactPoint : End, FColor::Red, false, 0.5f, 0, 1.0f);
#endif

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
	UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s reloaded %d / loaded: %d / reserve: %d"),
		*GetNameSafe(Holder), Taken, LoadedShells, Inventory->GetReserveShells());
}
