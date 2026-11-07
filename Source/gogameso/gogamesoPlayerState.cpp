#include "gogamesoPlayerState.h"
#include "Net/UnrealNetwork.h"

void AgogamesoPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 개인 돈이므로 본인에게만 보냅니다.
	DOREPLIFETIME_CONDITION(AgogamesoPlayerState, Money, COND_OwnerOnly);
}

void AgogamesoPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	if (HasAuthority()) SetMoney(StartingMoney);
}

bool AgogamesoPlayerState::TrySpendMoney(int32 Amount)
{
	if (!HasAuthority() || !CanAfford(Amount)) return false;
	SetMoney(Money - Amount);
	return true;
}

void AgogamesoPlayerState::AddMoney(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0) return;
	SetMoney(Money + Amount);
}

void AgogamesoPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	// 로비 ↔ 게임 맵 seamless 이동 때 새 PlayerState로 돈을 옮깁니다.
	if (auto* Next = Cast<AgogamesoPlayerState>(PlayerState)) Next->SetMoney(Money);
}

void AgogamesoPlayerState::OverrideWith(APlayerState* PlayerState)
{
	Super::OverrideWith(PlayerState);

	if (const auto* Previous = Cast<AgogamesoPlayerState>(PlayerState)) SetMoney(Previous->Money);
}

void AgogamesoPlayerState::SetMoney(int32 NewMoney)
{
	Money = FMath::Max(0, NewMoney);
	ForceNetUpdate();
	OnMoneyChanged.Broadcast(Money);
}

void AgogamesoPlayerState::OnRep_Money()
{
	OnMoneyChanged.Broadcast(Money);
}
