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
	const FVector End = Start + Direction * Range;

	// 괴물 캡슐은 Visibility 채널에 맞지 않으므로 오브젝트 타입으로 검사합니다.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ShotgunShot), false, Holder);
	QueryParams.AddIgnoredActor(this);

	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugLine(GetWorld(), Start, bHit ? Hit.ImpactPoint : End, FColor::Red, false, 0.5f, 0, 2.0f);
#endif

	// 쏜 플레이어의 컨트롤러를 넘겨야 총 피격 괴물이 그 반대쪽으로 도망갑니다.
	if (bHit && Hit.GetActor())
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, Direction, Hit, Holder->GetController(), this, UDamageType::StaticClass());
	}

	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->ReportSound(Start, NoiseRadius, Holder);
	}

	UE_LOG(Loggogameso, Log, TEXT("[Shotgun][Server] %s fired / hit: %s / loaded: %d"),
		*GetNameSafe(Holder), *GetNameSafe(Hit.GetActor()), LoadedShells);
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
