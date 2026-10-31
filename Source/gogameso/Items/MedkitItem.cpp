#include "Items/MedkitItem.h"
#include "gogamesoCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "gogameso.h"

AMedkitItem::AMedkitItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupMedkit", "구급상자 줍기");
	DisplayName = NSLOCTEXT("Item", "Medkit", "구급상자");
}

void AMedkitItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMedkitItem, ReviveTarget);
	DOREPLIFETIME(AMedkitItem, ReviveStartTime);
}

FText AMedkitItem::GetSlotLabel() const
{
	return ReviveTarget
		? FText::Format(NSLOCTEXT("Item", "MedkitReviving", "{0} (치료 중)"), DisplayName)
		: DisplayName;
}

float AMedkitItem::GetReviveProgress() const
{
	if (!ReviveTarget) return 0.0f;
	return FMath::Clamp(float((GetServerTime() - ReviveStartTime) / ReviveDuration), 0.0f, 1.0f);
}

double AMedkitItem::GetServerTime() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

AgogamesoCharacter* AMedkitItem::FindReviveTarget() const
{
	const AgogamesoCharacter* Healer = Cast<AgogamesoCharacter>(Holder);
	if (!Healer || Healer->IsOutOfPlay()) return nullptr;

	// 클라이언트가 보낸 방향을 쓰지 않고 그 컴퓨터가 아는 소유자의 시점과 조준 방향을 씁니다.
	const FVector Eye = Healer->GetPawnViewLocation();
	const FVector Aim = Healer->GetBaseAimRotation().Vector();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ReviveAngle));

	// 조준선에 가장 가까운 기절한 동료를 고릅니다.
	AgogamesoCharacter* Best = nullptr;
	float BestDot = MinDot;
	for (TActorIterator<AgogamesoCharacter> It(GetWorld()); It; ++It)
	{
		AgogamesoCharacter* Other = *It;
		if (Other == Healer || !Other->IsDowned() || Other->IsActorBeingDestroyed() || !IsInReach(Other)) continue;
		const float Dot = FVector::DotProduct(Aim, (Other->GetActorLocation() - Eye).GetSafeNormal());
		if (Dot >= BestDot)
		{
			BestDot = Dot;
			Best = Other;
		}
	}
	return Best;
}

bool AMedkitItem::IsInReach(const AgogamesoCharacter* Target) const
{
	if (!Holder || !IsValid(Target)) return false;
	if (FVector::Dist(Holder->GetActorLocation(), Target->GetActorLocation()) > ReviveDistance) return false;

	// 벽 너머의 동료는 치료할 수 없습니다. 두 플레이어와 구급상자 자신은 검사에서 뺍니다.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MedkitReach), false, Holder);
	Params.AddIgnoredActor(Target);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Holder->GetPawnViewLocation(), Target->GetActorLocation(), ECC_Visibility, Params);
}

void AMedkitItem::StartUse()
{
	if (ReviveTarget) return;
	AgogamesoCharacter* Target = FindReviveTarget();
	if (!Target) return;

	ReviveTarget = Target;
	ReviveStartTime = GetServerTime();
	GetWorldTimerManager().SetTimer(ReviveCheckTimer, this, &AMedkitItem::TickRevive, ReviveCheckInterval, true);
	ForceNetUpdate();

	UE_LOG(Loggogameso, Log, TEXT("[Medkit][Server] %s started reviving %s"), *GetNameSafe(Holder), *Target->GetName());
}

void AMedkitItem::StopUse()
{
	CancelRevive();
}

void AMedkitItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ReviveCheckTimer);
	Super::EndPlay(EndPlayReason);
}

void AMedkitItem::TickRevive()
{
	if (!ReviveTarget) return;

	// 치료하는 쪽이 기절·탈출했거나 메뉴를 열었거나, 대상이 이미 일어났거나 멀어지면 중단합니다.
	if (!CanHolderUse() || !ReviveTarget->IsDowned() || ReviveTarget->IsActorBeingDestroyed() || !IsInReach(ReviveTarget))
	{
		CancelRevive();
		return;
	}

	if (GetServerTime() - ReviveStartTime >= ReviveDuration) FinishRevive();
}

void AMedkitItem::CancelRevive()
{
	GetWorldTimerManager().ClearTimer(ReviveCheckTimer);
	if (!ReviveTarget) return;

	UE_LOG(Loggogameso, Log, TEXT("[Medkit][Server] %s stopped reviving %s"), *GetNameSafe(Holder), *GetNameSafe(ReviveTarget));
	ReviveTarget = nullptr;
	ForceNetUpdate();
}

void AMedkitItem::FinishRevive()
{
	AgogamesoCharacter* Target = ReviveTarget;
	GetWorldTimerManager().ClearTimer(ReviveCheckTimer);
	ReviveTarget = nullptr;
	if (!Target->ReviveOnServer())
	{
		ForceNetUpdate();
		return;
	}

	UE_LOG(Loggogameso, Log, TEXT("[Medkit][Server] %s revived %s"), *GetNameSafe(Holder), *Target->GetName());

	// 한 번 쓰면 사라집니다. 슬롯을 비운 뒤 액터를 제거합니다.
	if (UInventoryComponent* Inventory = Holder ? Holder->FindComponentByClass<UInventoryComponent>() : nullptr)
	{
		Inventory->RemoveItem(this);
	}
	Destroy();
}
