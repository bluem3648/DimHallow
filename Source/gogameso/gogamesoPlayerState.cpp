#include "gogamesoPlayerState.h"
#include "gogameso.h"
#include "Items/ItemBase.h"
#include "Net/UnrealNetwork.h"
#include "Shop/PlayerWallet.h"

void AgogamesoPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 개인 구매 목록이므로 본인에게만 보냅니다.
	// 상점 창에 팀 전체 구매 수량을 보여 주려고 모든 플레이어에게 보냅니다
	DOREPLIFETIME(AgogamesoPlayerState, Purchases);
}

int32 AgogamesoPlayerState::GetPurchaseCount(TSubclassOf<AItemBase> ItemClass) const
{
	for (const FPurchasedItem& Entry : Purchases)
		if (Entry.ItemClass == ItemClass) return Entry.Count;
	return 0;
}

void AgogamesoPlayerState::AddPurchase(TSubclassOf<AItemBase> ItemClass, int32 Count)
{
	if (!HasAuthority() || !ItemClass || Count <= 0) return;
	TArray<FPurchasedItem> Next = Purchases;
	FPurchasedItem* Entry = Next.FindByPredicate([ItemClass](const FPurchasedItem& It) { return It.ItemClass == ItemClass; });
	if (Entry) Entry->Count += Count;
	else Next.Add({ ItemClass, Count });
	SetPurchaseList(Next);
}

void AgogamesoPlayerState::SetPurchases(const TMap<TSubclassOf<AItemBase>, int32>& Counts)
{
	if (!HasAuthority()) return;
	TArray<FPurchasedItem> Next;
	for (const TPair<TSubclassOf<AItemBase>, int32>& Pair : Counts)
		if (Pair.Key && Pair.Value > 0) Next.Add({ Pair.Key, Pair.Value });
	SetPurchaseList(Next);
}

void AgogamesoPlayerState::ClearPurchases()
{
	if (HasAuthority()) SetPurchaseList({});
}

void AgogamesoPlayerState::GiveMoneyOnServer(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0) return;
	UE_LOG(Loggogameso, Log, TEXT("[Money][Server] Giving %d to %s"), Amount, *GetPlayerName());
	// 돈은 각자의 PC에 저장되므로 금액만 그 플레이어의 PC로 보냅니다. 방장 자신이면 바로 실행됩니다.
	ClientReceiveMoney(Amount);
}

void AgogamesoPlayerState::ClientReceiveMoney_Implementation(int32 Amount)
{
	UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this);
	if (!Wallet)
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Money] Received %d but no wallet was found"), Amount);
		return;
	}
	Wallet->Add(Amount);
	UE_LOG(Loggogameso, Log, TEXT("[Money] Received %d / Money now: %d"), Amount, Wallet->GetMoney());
}

void AgogamesoPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	// 로비 ↔ 게임 맵 seamless 이동 때 새 PlayerState로 구매 목록을 옮깁니다. 방을 나가면 함께 사라집니다.
	if (auto* Next = Cast<AgogamesoPlayerState>(PlayerState)) Next->SetPurchaseList(Purchases);
}

void AgogamesoPlayerState::OverrideWith(APlayerState* PlayerState)
{
	Super::OverrideWith(PlayerState);

	if (const auto* Previous = Cast<AgogamesoPlayerState>(PlayerState)) SetPurchaseList(Previous->Purchases);
}

void AgogamesoPlayerState::SetPurchaseList(const TArray<FPurchasedItem>& NewPurchases)
{
	Purchases = NewPurchases;
	ForceNetUpdate();
	OnPurchasesChanged.Broadcast();
}

void AgogamesoPlayerState::OnRep_Purchases()
{
	OnPurchasesChanged.Broadcast();
}
