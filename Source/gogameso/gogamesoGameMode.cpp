// Copyright Epic Games, Inc. All Rights Reserved.

#include "gogamesoGameMode.h"
#include "gogamesoPlayerState.h"
#include "Items/ItemBase.h"
#include "Match/RoundState.h"
#include "Shop/ShopRules.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

AgogamesoGameMode::AgogamesoGameMode()
{
	// SteamSockets는 이전 리슨 소켓을 다음 틱에 닫습니다. 비 seamless 이동은 같은 포트를
	// 곧바로 다시 열다 실패하므로, 넷 드라이버를 유지하는 seamless 이동을 사용합니다.
	bUseSeamlessTravel = true;
	// 플레이어마다 방이 유지되는 동안의 구매 목록을 보관합니다. 돈은 각자의 PC에 저장합니다.
	PlayerStateClass = AgogamesoPlayerState::StaticClass();
}

void AgogamesoGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Steam 검색 메타데이터뿐 아니라 서버의 실제 로그인 정원도 제한합니다.
	// 정원은 방장이 타이틀의 참가 창에서 고른 값입니다.
	if (GameSession)
	{
		const auto* Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
		GameSession->MaxPlayers = Sessions ? Sessions->GetRoomCapacity() : UMultiplayerSessionSubsystem::MaxRoomPlayers;
		GameSession->MaxSpectators = 0;
		GameSession->MaxSplitscreensPerConnection = 1;
	}
}

void AgogamesoGameMode::PreLogin(const FString& Options, const FString& Address,
	const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty()) return;
	if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
		if (!Sessions->CanAcceptPlayer(UniqueId.ToString())) ErrorMessage = TEXT("GameAlreadyStarted");
}

void AgogamesoGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (NewPlayer && NewPlayer->PlayerState)
		if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
			Sessions->ConfirmPlayerArrival(NewPlayer->PlayerState->GetUniqueId().ToString());
}

APlayerController* AgogamesoGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
	const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	// 원격 참가만 다시 검사합니다. UNetConnection에는 분할 화면의 자식 연결도 포함됩니다.
	// Login은 로컬 메뉴 복귀와 방장 맵 이동 시 ULocalPlayer 생성에도 호출됩니다.
	// 정리 중인 세션 상태로 로컬 생성을 거부하면 엔진의 SpawnPlayActor가 Fatal로 종료됩니다.
	// 원격 참가의 PreLogin → Login 사이 게임 시작 경쟁 조건 검사는 그대로 유지합니다.
	if (Cast<UNetConnection>(NewPlayer))
	{
		if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
		{
			if (!Sessions->CanAcceptPlayer(UniqueId.ToString()))
			{
				UE_LOG(LogTemp, Warning, TEXT("[Multiplayer] Remote Login rejected: GameAlreadyStarted"));
				ErrorMessage = TEXT("GameAlreadyStarted");
				return nullptr;
			}
		}
	}
	return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}

void AgogamesoGameMode::HandleSeamlessTravelPlayer(AController*& C)
{
	Super::HandleSeamlessTravelPlayer(C);
	// seamless 이동으로 넘어온 플레이어는 PostLogin을 거치지 않으므로 여기서 도착을 확인합니다.
	if (C && C->PlayerState)
		if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
			Sessions->ConfirmPlayerArrival(C->PlayerState->GetUniqueId().ToString());
}

void AgogamesoGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	GrantRoundItems(NewPlayer);
}

void AgogamesoGameMode::GrantRoundItems(AController* Player)
{
	// 로비에서는 지급하지 않습니다. 게임 맵에서 판마다 한 번만 지급합니다.
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	auto* State = Player ? Player->GetPlayerState<AgogamesoPlayerState>() : nullptr;
	if (!Pawn || !State || UGameplayStatics::GetCurrentLevelName(this, true) == TEXT("L_Lobby") || ItemsGranted.Contains(State)) return;
	ItemsGranted.Add(State);

	// 팀 기본 세트는 처음 시작하는 플레이어 앞에 한 번만, 구매 아이템은 각자 자기 시작 위치 앞에 놓습니다.
	FItemCounts Items;
	for (const FPurchasedItem& Entry : State->GetPurchases()) Items.FindOrAdd(Entry.ItemClass) += Entry.Count;
	TArray<TSubclassOf<AItemBase>> Spawn;
	if (!bTeamItemsGranted)
	{
		bTeamItemsGranted = true;
		Spawn = FShopRules::ExpandCounts(FShopRules::GetTeamStartingItems());
	}
	Spawn.Append(FShopRules::ExpandCounts(Items));
	const TArray<AItemBase*> Placed = FShopRules::SpawnItemsInFront(GetWorld(), Pawn->GetActorTransform(), Spawn);
	UE_LOG(LogTemp, Log, TEXT("[Shop][Server] Laid out %d items for %s"), Placed.Num(), *State->GetPlayerName());
}

void AgogamesoGameMode::StartPlay()
{
    Super::StartPlay();
    if (UGameplayStatics::GetCurrentLevelName(this, true) != TEXT("L_Lobby") && !ARoundState::Find(GetWorld()))
        GetWorld()->SpawnActor<ARoundState>();
}
