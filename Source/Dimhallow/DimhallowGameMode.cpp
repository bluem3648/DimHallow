// Copyright Epic Games, Inc. All Rights Reserved.

#include "DimhallowGameMode.h"
#include "Dimhallow.h"
#include "Multiplayer/LobbyLiftActor.h"
#include "DimhallowPlayerState.h"
#include "Items/ItemBase.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Shop/ShopSettings.h"
#include "Match/RoundState.h"
#include "Shop/ShopRules.h"
#include "Shop/RoomBank.h"
#include "MapGen/MapGenDirector.h"
#include "MapGen/MapGenItemArea.h"
#include "MapGen/BoughtItemTable.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

ADimhallowGameMode::ADimhallowGameMode()
{
	// SteamSockets는 이전 리슨 소켓을 다음 틱에 닫습니다. 비 seamless 이동은 같은 포트를
	// 곧바로 다시 열다 실패하므로, 넷 드라이버를 유지하는 seamless 이동을 사용합니다.
	bUseSeamlessTravel = true;
	// 돈과 구매 목록은 방 전체가 함께 씁니다(ARoomBank). 플레이어 상태는 지도 표시만 맡습니다.
	PlayerStateClass = ADimhallowPlayerState::StaticClass();
}

void ADimhallowGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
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

void ADimhallowGameMode::PreLogin(const FString& Options, const FString& Address,
	const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty()) return;
	if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
		if (!Sessions->CanAcceptPlayer(UniqueId.ToString())) ErrorMessage = TEXT("GameAlreadyStarted");
}

void ADimhallowGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (NewPlayer && NewPlayer->PlayerState)
		if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
			Sessions->ConfirmPlayerArrival(NewPlayer->PlayerState->GetUniqueId().ToString());
}

APlayerController* ADimhallowGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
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

void ADimhallowGameMode::HandleSeamlessTravelPlayer(AController*& C)
{
	Super::HandleSeamlessTravelPlayer(C);
	// seamless 이동으로 넘어온 플레이어는 PostLogin을 거치지 않으므로 여기서 도착을 확인합니다.
	if (C && C->PlayerState)
		if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
			Sessions->ConfirmPlayerArrival(C->PlayerState->GetUniqueId().ToString());
}

void ADimhallowGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	// 로비에서는 남겨 둔 아이템만 돌려줍니다
	if (UGameplayStatics::GetCurrentLevelName(this, true) == UMultiplayerSessionSubsystem::GetLobbyMapName())
	{
		GiveBackLoadout(NewPlayer);
		return;
	}
	// 생성 맵에서는 디렉터가 시작 모듈로 옮긴 뒤에 놓습니다. 여기서 놓으면 옮기기 전 자리에 남습니다
	if (TActorIterator<AMapGenDirector>(GetWorld())) return;
	GrantRoundItems(NewPlayer);
}

void ADimhallowGameMode::GrantRoundItems(AController* Player)
{
	// 로비에서는 지급하지 않습니다. 게임 맵에서 판마다 한 번만 지급합니다.
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	auto* State = Player ? Player->GetPlayerState<ADimhallowPlayerState>() : nullptr;
	if (!Pawn || !State || UGameplayStatics::GetCurrentLevelName(this, true) == UMultiplayerSessionSubsystem::GetLobbyMapName() || ItemsGranted.Contains(State)) return;
	// 지난번에 들고 있던 아이템을 먼저 돌려줍니다
	GiveBackLoadout(Player);

	// 기본 아이템(손전등)은 방에 처음 들어왔을 때와 전멸한 뒤에만 받습니다(GiveBackLoadout). 판마다 주지 않습니다

	// 팀 기본 세트와 팀 구매 아이템은 처음 놓이는 플레이어 때 한 번만 놓습니다.
	TArray<TSubclassOf<AItemBase>> Spawn;
	// 생성 맵은 디렉터가 기본 세트를 보급 상자 위에 놓으므로 여기서는 구매 아이템만 놓습니다
	if (!bTeamItemsGranted && !TActorIterator<AMapGenDirector>(GetWorld()))
	{
		bTeamItemsGranted = true;
		Spawn = FShopRules::ExpandCounts(FShopRules::GetTeamStartingItems());
	}
	if (!bBoughtItemsGranted)
	{
		bBoughtItemsGranted = true;
		FItemCounts Items;
		if (const ARoomBank* Bank = ARoomBank::Get(this))
			for (const FPurchasedItem& Entry : Bank->GetPurchases()) Items.FindOrAdd(Entry.ItemClass) += Entry.Count;
		Spawn.Append(FShopRules::ExpandCounts(Items));
	}
	if (Spawn.IsEmpty()) return;

	// 탄약은 한 상자로 합칩니다. 시작 지점의 구매 테이블에 차례로 올리고, 한 테이블이 차면 다음 테이블을 놓습니다.
	// 테이블이 모자라거나 테이블이 없는 맵이면 남은 것을 이 플레이어 앞 바닥에 놓습니다
	const TArray<AItemBase*> Laid = FShopRules::SpawnMergingAmmo(GetWorld(), Pawn->GetActorTransform(), Spawn);
	TArray<AItemBase*> Left = Laid;
	int32 OnTable = 0;
	const FRandomStream Rng(FMath::Rand());
	int32 ExtraTables = 0;
	while (Left.Num() > 0)
	{
		const AMapGenItemArea* Table = TakeBoughtItemTable(TeamTableLabel.ToString());
		// 레벨에 놓인 테이블이 다 차면 마지막 테이블 옆에 같은 테이블을 더 놓습니다.
		if (!Table && ExtraTables < MaxExtraTables && AddBoughtItemArea())
		{
			++ExtraTables;
			Table = TakeBoughtItemTable(TeamTableLabel.ToString());
		}
		if (!Table) break;
		TArray<AItemBase*> Rest;
		for (AItemBase* Item : Left)
		{
			if (Table->PlaceItem(Item, Rng)) ++OnTable;
			else Rest.Add(Item);
		}
		// 한 개도 못 올리는 테이블이면 더 놓아도 소용이 없습니다.
		const bool bNoneFit = Rest.Num() == Left.Num();
		Left = MoveTemp(Rest);
		if (bNoneFit) break;
	}
	FShopRules::LayOutItemsInFront(GetWorld(), Pawn->GetActorTransform(), Left);
	UE_LOG(LogTemp, Log, TEXT("[Shop][Server] Laid out %d team items near %s (%d on tables, %d tables added)"), Laid.Num(), *State->GetPlayerName(), OnTable, ExtraTables);
}

AMapGenItemArea* ADimhallowGameMode::AddBoughtItemArea()
{
	TArray<AMapGenItemArea*> Areas;
	for (TActorIterator<AMapGenItemArea> It(GetWorld()); It; ++It)
		if (It->bBoughtItems) Areas.Add(*It);
	if (Areas.IsEmpty()) return nullptr;
	Areas.Sort([](const AMapGenItemArea& A, const AMapGenItemArea& B) { return A.TableOrder < B.TableOrder; });

	// 마지막 두 테이블의 간격대로 줄을 이어 갑니다. 테이블이 하나뿐이면 그 옆으로 상자 폭만큼 띄웁니다.
	const AMapGenItemArea* Last = Areas.Last();
	FVector Step = Areas.Num() >= 2 ? Last->GetActorLocation() - Areas[Areas.Num() - 2]->GetActorLocation() : FVector::ZeroVector;
	Step.Z = 0.0f;
	if (Step.Size() < 10.0f) Step = Last->GetActorRightVector() * (Last->GetAreaExtent().Y * 2.0f + ExtraTableGap);
	AMapGenItemArea* Added = Last->SpawnNextTableArea(Step);
	UE_LOG(LogTemp, Log, TEXT("[Shop][Server] Bought item tables full: added table %d at %s"), Added ? Added->TableOrder : -1, Added ? *Added->GetActorLocation().ToCompactString() : TEXT("-"));
	return Added;
}

AMapGenItemArea* ADimhallowGameMode::TakeBoughtItemTable(const FString& OwnerName)
{
	AMapGenItemArea* Next = nullptr;
	for (TActorIterator<AMapGenItemArea> It(GetWorld()); It; ++It)
		if (It->bBoughtItems && !UsedTables.Contains(*It) && (!Next || It->TableOrder < Next->TableOrder)) Next = *It;
	if (!Next) return nullptr;
	UsedTables.Add(Next);

	// 테이블은 플레이어 수만큼만 생기도록 이때 서버에서 만들고 모두에게 복제합니다. 영역 아래 땅을 찾아 그 위에 세웁니다
	if (Next->TableMesh)
	{
		const FVector Top = Next->GetActorLocation();
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(BoughtTableGround), false);
		const float GroundZ = GetWorld()->LineTraceSingleByChannel(Ground, Top + FVector(0, 0, 50), Top - FVector(0, 0, 400), ECC_Visibility, Query)
			? Ground.ImpactPoint.Z : Top.Z - 100.0f;
		const FBoxSphereBounds Bounds = Next->TableMesh->GetBounds();
		const FVector Location(Top.X, Top.Y, GroundZ + (Bounds.BoxExtent.Z - Bounds.Origin.Z) * Next->TableScale.Z);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABoughtItemTable* Table = GetWorld()->SpawnActor<ABoughtItemTable>(Location, Next->GetActorRotation(), Params))
		{
			// 앞쪽 가장자리에 주인 이름이 붙습니다
			Table->Setup(Next->TableMesh, Next->TableScale, OwnerName);
		}
	}
	return Next;
}

void ADimhallowGameMode::GiveBackLoadout(AController* Player)
{
	APlayerState* State = Player ? Player->PlayerState.Get() : nullptr;
	auto* Character = Player ? Cast<ADimhallowCharacter>(Player->GetPawn()) : nullptr;
	if (!State || !Character || ItemsGranted.Contains(State)) return;
	ItemsGranted.Add(State);
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!Bank) return;
	// 방에 처음 들어온 사람은 기본 아이템(손전등)을 받습니다. 그 뒤로는 남긴 아이템만 돌려받고, 잃어버리면 상점에서 사야 합니다
	const FString Key = FShopRules::GetPlayerKey(State);
	if (!Bank->GetLedger()->FindLoadout(Key)) Bank->GetLedger()->SetLoadout(Key, FShopRules::GetStartingLoadout());
	FShopRules::RestoreLoadout(Character, Bank->GetLedger()->FindLoadout(Key)->Items);
}

void ADimhallowGameMode::RecordLobbyLoadouts()
{
	// 로비는 안전한 시점이라 아이템이 바뀌면 바로 방에 저장합니다
	FShopRules::RecordLoadouts(GetWorld(), ItemsGranted, false);
	ARoomBank* Bank = ARoomBank::Get(this);
	if (Bank && Bank->GetLedger()->AreLoadoutsChanged()) Bank->Commit();
}

void ADimhallowGameMode::Logout(AController* Exiting)
{
	if (UGameplayStatics::GetCurrentLevelName(this, true) == UMultiplayerSessionSubsystem::GetLobbyMapName()) RecordLobbyLoadouts();
	// 판 도중에 나간 사람은 포기한 것이라 죽은 것과 같습니다. 들고 있던 아이템을 잃습니다
	else if (ARoundState::IsPlaying(GetWorld()) && ARoundState::Find(GetWorld()) && Exiting && ItemsGranted.Contains(Exiting->PlayerState))
		if (ARoomBank* Bank = ARoomBank::Get(this))
		{
			Bank->GetLedger()->SetLoadout(FShopRules::GetPlayerKey(Exiting->PlayerState), {});
			UE_LOG(LogDimhallow, Log, TEXT("[Loadout][Server] %s gave up mid-round and lost their items"), *GetNameSafe(Exiting->PlayerState));
		}
	Super::Logout(Exiting);
}

void ADimhallowGameMode::StartPlay()
{
    Super::StartPlay();
    const bool bLobby = UGameplayStatics::GetCurrentLevelName(this, true) == UMultiplayerSessionSubsystem::GetLobbyMapName();
    // 방 돈과 팀 구매 목록을 모두에게 보여 줄 금고를 둡니다. 로비는 판 사이의 안전한 시점이라 여기서 방을 저장합니다
    // (새 방이면 이때 슬롯에 처음 씁니다).
    if (ARoomBank* Bank = ARoomBank::Get(this))
        if (bLobby) Bank->Commit();
    if (!bLobby && !ARoundState::Find(GetWorld()))
        GetWorld()->SpawnActor<ARoundState>();
    // 로비에서는 리프트 방의 리프트로 게임을 시작합니다.
    if (bLobby && !TActorIterator<ALobbyLiftActor>(GetWorld()))
        GetWorld()->SpawnActor<ALobbyLiftActor>();
    // 로비에서 산 것·강화한 것·버린 것을 계속 방에 기록합니다
    if (bLobby) GetWorldTimerManager().SetTimer(LobbyRecordTimer, this, &ADimhallowGameMode::RecordLobbyLoadouts, LobbyRecordInterval, true);
}
