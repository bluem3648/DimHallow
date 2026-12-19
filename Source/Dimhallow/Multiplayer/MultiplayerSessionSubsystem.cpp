#include "MultiplayerSessionSubsystem.h"
#include "DimhallowGameMode.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Multiplayer/MultiplayerMapSettings.h"
#include "Shop/ShopRules.h"
#include "Shop/RoomBank.h"
#include "Match/RoundState.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Online/OnlineSessionNames.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/NetDriver.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#if defined(DIMHALLOW_WITH_STEAMWORKS) && DIMHALLOW_WITH_STEAMWORKS
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
#include "steam/isteamnetworkingutils.h"
THIRD_PARTY_INCLUDES_END
#endif

// 첫 P2P 연결 때 Steam 중계망 준비(가까운 중계 서버 핑, 네트워크 어댑터 검사)가 처음 돌면서 방장 게임을 몇 초 붙잡습니다.
// Steam이 권하는 대로 게임 시작 때 미리 준비해 둡니다. 여러 번 불러도 됩니다.
static void WarmUpSteamRelayNetwork()
{
#if defined(DIMHALLOW_WITH_STEAMWORKS) && DIMHALLOW_WITH_STEAMWORKS
    static bool bRequested = false;
    if (bRequested) return;
    if (ISteamNetworkingUtils* Utils = SteamNetworkingUtils())
    {
        Utils->InitRelayNetworkAccess();
        bRequested = true;
        UE_LOG(LogTemp, Display, TEXT("[Multiplayer] Steam relay network warming up"));
    }
#endif
}

const TCHAR* UMultiplayerSessionSubsystem::LobbyMap = TEXT("/Game/MapGen/Level/Lv_Lobby");
const TCHAR* UMultiplayerSessionSubsystem::GameMap = TEXT("/Game/Maps/MultiplayerTest/L_MultiplayerTest");
const TCHAR* UMultiplayerSessionSubsystem::TitleMap = TEXT("/Game/Maps/L_Title");

FString UMultiplayerSessionSubsystem::GetLobbyMapName()
{
    return FPackageName::GetShortName(LobbyMap);
}

FString UMultiplayerSessionSubsystem::GetGameMapPath()
{
    const FString Configured = GetDefault<UMultiplayerMapSettings>()->GameMap.ToSoftObjectPath().GetLongPackageName();
    return Configured.IsEmpty() ? FString(GameMap) : Configured;
}

// Steam 로비 데이터의 빈자리 수는 생성·갱신 시점 값이라 인원 변화를 따라가지 않습니다.
// 방장이 실제 접속 인원을 별도 키로 게시하고, 검색 쪽은 이 값을 읽습니다.
static const FName RoomPlayerCountKey(TEXT("PLAYER_COUNT"));
// 방장이 고른 정원과 공개 범위(ERoomVisibility)입니다. 검색 쪽은 이 값으로 정원 표시와 목록 노출을 정합니다.
static const FName RoomCapacityKey(TEXT("ROOM_CAPACITY"));
static const FName RoomVisibilityKey(TEXT("ROOM_VISIBILITY"));

int32 UMultiplayerSessionSubsystem::GetAdvertisedCapacity(const FOnlineSessionSettings& Settings)
{
    int32 Capacity = MaxRoomPlayers;
    Settings.Get(RoomCapacityKey, Capacity);
    return FMath::Clamp(Capacity, 1, MaxRoomPlayers);
}

int32 UMultiplayerSessionSubsystem::GetRoomCapacity() const
{
    // 참가자도 참가한 방의 설정을 갖고 있으므로 방장·참가자 모두 같은 정원을 봅니다.
    const FOnlineSessionSettings* Settings = SessionInterface.IsValid() ? SessionInterface->GetSessionSettings(NAME_GameSession) : nullptr;
    return Settings ? GetAdvertisedCapacity(*Settings) : NewRoomCapacity;
}

void UMultiplayerSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // 엔진 알림은 다른 PIE 월드에서도 발생하므로 콜백에서 GameInstance를 확인합니다.
    NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::OnNetworkFailure);
    TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::OnTravelFailure);
    // 월드 타이머는 맵 이동 때 사라집니다. 초대와 시간 제한은 코어 ticker가 담당합니다.
    TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Tick), 0.25f);
}

void UMultiplayerSessionSubsystem::Deinitialize()
{
    bShuttingDown = true;
    FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
    if (GEngine)
    {
        GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
        GEngine->OnTravelFailure().Remove(TravelFailureHandle);
    }
    ClearOperationDelegates();
    if (SessionInterface.IsValid())
    {
        SessionInterface->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteHandle);
        // 앱 종료 시에는 결과를 기다리지 않고 Steam 리소스 반환을 요청합니다.
        if (IsInRoom()) SessionInterface->DestroySession(NAME_GameSession);
    }
    PendingInvite.Reset();
    SessionSearch.Reset();
    SessionInterface.Reset();
    Super::Deinitialize();
}

bool UMultiplayerSessionSubsystem::EnsureOnline(bool bReportError)
{
    if (SessionInterface.IsValid()) return true;
    IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
    if (!Online || Online->GetSubsystemName() != FName(TEXT("STEAM")))
    {
        if (bReportError) SetStatus(TEXT("Steam에 연결되지 않았습니다. Steam 로그인 후 Standalone Game으로 실행해 주세요."));
        return false;
    }
    SessionInterface = Online->GetSessionInterface();
    if (!SessionInterface.IsValid())
    {
        if (bReportError) SetStatus(TEXT("Steam 세션 서비스를 사용할 수 없습니다."));
        return false;
    }
    WarmUpSteamRelayNetwork();
    // 검색하지 않은 상태에서도 Steam 오버레이의 초대 수락을 받을 수 있습니다.
    InviteHandle = SessionInterface->AddOnSessionUserInviteAcceptedDelegate_Handle(
        FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &ThisClass::OnInviteAccepted));
    return true;
}

void UMultiplayerSessionSubsystem::CheckOnlineService()
{
    IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
    UE_LOG(LogTemp, Display, TEXT("[Multiplayer] Online service: %s"), Online ? *Online->GetSubsystemName().ToString() : TEXT("Unavailable"));
    EnsureOnline();
}

void UMultiplayerSessionSubsystem::SetStatus(const FString& Message)
{
    Status = Message;
    UE_LOG(LogTemp, Display, TEXT("[Multiplayer] %s"), *Message);
}

bool UMultiplayerSessionSubsystem::IsBusy() const { return Operation != EOperation::Idle; }
bool UMultiplayerSessionSubsystem::IsInRoom() const
{
    return SessionInterface.IsValid() && SessionInterface->GetNamedSession(NAME_GameSession) != nullptr;
}
bool UMultiplayerSessionSubsystem::IsHost() const
{
    return IsInRoom() && GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer;
}
FString UMultiplayerSessionSubsystem::GetHostPlayerId() const
{
    const FNamedOnlineSession* Session = SessionInterface.IsValid() ? SessionInterface->GetNamedSession(NAME_GameSession) : nullptr;
    return Session && Session->OwningUserId.IsValid() ? Session->OwningUserId->ToString() : FString();
}
bool UMultiplayerSessionSubsystem::IsLobbyWorld() const
{
    return GetWorld() && UGameplayStatics::GetCurrentLevelName(this, true) == GetLobbyMapName();
}
bool UMultiplayerSessionSubsystem::CanStartGame() const
{
    return IsHost() && IsLobbyWorld() && !IsBusy() && !bGameStarted;
}
bool UMultiplayerSessionSubsystem::CanAcceptPlayer(const FString& UniqueId) const
{
    if (Operation == EOperation::Destroy || bReturnToMenu) return false;
    // seamless ServerTravel에서 기존 플레이어는 연결을 유지한 채 이동하므로 다시 로그인하지 않습니다.
    // 이동이 실패해 재접속하는 경우에도 시작 순간의 참가자만 받고, 도중에 새로 들어오는 요청은 거부합니다.
    return !bGameStarted || (!IsLobbyWorld() && TravellingPlayers.Contains(UniqueId));
}
void UMultiplayerSessionSubsystem::ConfirmPlayerArrival(const FString& UniqueId)
{
    if (bGameStarted && !IsLobbyWorld()) TravellingPlayers.Remove(UniqueId);
}
void UMultiplayerSessionSubsystem::BeginOperation(EOperation Next, double Timeout)
{
    Operation = Next;
    bOperationTimedOut = false;
    OperationDeadline = FPlatformTime::Seconds() + Timeout;
}
void UMultiplayerSessionSubsystem::ResetSearch()
{
    SessionSearch.Reset();
    Rooms.Reset();
    ++SearchRevision;
}
void UMultiplayerSessionSubsystem::ClearOperationDelegates()
{
    if (SessionInterface.IsValid())
    {
        SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
        SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
        SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
        SessionInterface->ClearOnStartSessionCompleteDelegate_Handle(StartHandle);
        SessionInterface->ClearOnEndSessionCompleteDelegate_Handle(EndHandle);
    }
    CreateHandle.Reset(); FindHandle.Reset(); JoinHandle.Reset(); DestroyHandle.Reset(); StartHandle.Reset(); EndHandle.Reset();
}

void UMultiplayerSessionSubsystem::CreateRoom()
{
    if (IsBusy()) return;
    if (!EnsureOnline()) return;
    if (IsInRoom()) { SetStatus(TEXT("현재 방을 나간 뒤 새 방을 만들어 주세요.")); return; }
    ResetSearch();
    FOnlineSessionSettings Settings;
    Settings.bIsLANMatch = false;
    // Steam은 정원이 찬 로비를 검색에서 숨깁니다. 꽉 찬 방도 검색되도록 Steam 로비에는 한 자리를 더 열고,
    // 실제 정원은 서버 GameSession(GetRoomCapacity)과 참가 버튼에서 제한합니다.
    Settings.NumPublicConnections = NewRoomCapacity + 1;
    // 방장이 로비 맵을 열고 접속을 받을 준비가 될 때까지는 검색·친구 참가·초대에 드러내지 않습니다(OpenRoomToJoiners).
    // 만들자마자 드러내면 그 몇 초 사이에 들어온 첫 참가자가 아직 열리지 않은 서버에 연결하다 시간 초과로 튕깁니다.
    Settings.bShouldAdvertise = false;
    Settings.bAllowInvites = false;
    Settings.bUsesPresence = true;
    Settings.bAllowJoinViaPresence = false;
    // 친구만 공개하면 Steam 친구 목록의 "게임 참가"도 친구에게만 열립니다.
    Settings.bAllowJoinViaPresenceFriendsOnly = NewRoomVisibility == ERoomVisibility::FriendsOnly;
    Settings.bUseLobbiesIfAvailable = true;
    // Steam OSS는 인원이 바뀔 때마다 로비 참가 가능 여부를 bAllowJoinInProgress로 다시 정합니다.
    // false면 첫 참가자 이후 방이 검색·친구 참가에서 영구히 사라지므로 로비가 열리면 true로 바꿉니다.
    // 게임 중 참가는 게임 시작 시 false로 바꾸고 PreLogin에서도 거부합니다.
    Settings.bAllowJoinInProgress = false;
    Settings.Set(FName(TEXT("PROJECT_ID")), FString(TEXT("Dimhallow")), EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(SETTING_MAPNAME, FString(LobbyMap), EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(RoomPlayerCountKey, 1, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(RoomCapacityKey, NewRoomCapacity, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(RoomVisibilityKey, int32(NewRoomVisibility), EOnlineDataAdvertisementType::ViaOnlineService);
    PublishedPlayerCount = 1;
    BeginOperation(EOperation::Create);
    SetStatus(TEXT("방을 만드는 중입니다…"));
    if (ULoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->ShowMessage(FText::FromString(TEXT("방을 만드는 중")));
    CreateHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
        FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnCreateSessionComplete));
    if (!SessionInterface->CreateSession(0, NAME_GameSession, Settings)) OnCreateSessionComplete(NAME_GameSession, false);
}
void UMultiplayerSessionSubsystem::OnCreateSessionComplete(FName Name, bool bSuccess)
{
    if (Operation != EOperation::Create || Name != NAME_GameSession) return;
    if (bOperationTimedOut) { BeginCleanup(TEXT("지연된 방 생성 요청을 정리했습니다. 다시 시도해 주세요.")); return; }
    ClearOperationDelegates();
    if (!bSuccess) { BeginCleanup(TEXT("방 생성에 실패했습니다. 다시 시도해 주세요.")); return; }
    bGameStarted = false;
    BeginOperation(EOperation::Travel, 60);
    ExpectedMap = GetLobbyMapName();
    SetStatus(TEXT("방을 만들었습니다. 로비를 여는 중입니다…"));
    ExpectedNetMode = NM_ListenServer;
    UGameplayStatics::OpenLevel(this, FName(LobbyMap), true, TEXT("listen"));
}

void UMultiplayerSessionSubsystem::FindRooms()
{
    if (IsBusy()) return;
    if (!EnsureOnline()) return;
    if (IsInRoom()) { SetStatus(TEXT("현재 방을 나간 뒤 다른 방을 검색해 주세요.")); return; }
    ResetSearch();
    SessionSearch = MakeShared<FOnlineSessionSearch>();
    SessionSearch->bIsLanQuery = false;
    SessionSearch->MaxSearchResults = 50;
    SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
    SessionSearch->QuerySettings.Set(FName(TEXT("PROJECT_ID")), FString(TEXT("Dimhallow")), EOnlineComparisonOp::Equals);
    BeginOperation(EOperation::Search);
    SetStatus(TEXT("방을 검색하는 중입니다…"));
    FindHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
        FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::OnFindSessionsComplete));
    if (!SessionInterface->FindSessions(0, SessionSearch.ToSharedRef())) OnFindSessionsComplete(false);
}
void UMultiplayerSessionSubsystem::OnFindSessionsComplete(bool bSuccess)
{
    if (Operation != EOperation::Search) return;
    if (bOperationTimedOut) { BeginCleanup(TEXT("검색 응답이 지연되어 결과를 취소했습니다. 다시 검색해 주세요.")); return; }
    ClearOperationDelegates();
    Operation = EOperation::Idle;
    if (!bSuccess || !SessionSearch.IsValid())
    {
        ResetSearch();
        SetStatus(TEXT("검색에 실패했습니다. 다시 검색해 주세요."));
        return;
    }
    // AppID 480을 공유하는 타 프로젝트 및 이미 시작된 방은 로컬에서도 걸러냅니다.
    // 비공개 방은 목록에 두지 않고, 친구만 공개한 방은 방장이 Steam 친구일 때만 둡니다.
    IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
    IOnlineFriendsPtr Friends = Online ? Online->GetFriendsInterface() : nullptr;
    SessionSearch->SearchResults.RemoveAll([&Friends](const FOnlineSessionSearchResult& Result)
    {
        FString Project;
        if (!Result.IsValid() || !Result.Session.SessionSettings.Get(FName(TEXT("PROJECT_ID")), Project)
            || Project != TEXT("Dimhallow") || !Result.Session.SessionSettings.bAllowJoinViaPresence) return true;
        int32 Visibility = int32(ERoomVisibility::Public);
        Result.Session.SessionSettings.Get(RoomVisibilityKey, Visibility);
        if (Visibility == int32(ERoomVisibility::Private)) return true;
        if (Visibility == int32(ERoomVisibility::FriendsOnly))
            return !Friends.IsValid() || !Result.Session.OwningUserId.IsValid()
                || !Friends->IsFriend(0, *Result.Session.OwningUserId, EFriendsLists::ToString(EFriendsLists::Default));
        return false;
    });
    for (const FOnlineSessionSearchResult& Result : SessionSearch->SearchResults)
    {
        FMultiplayerRoomInfo Info;
        Info.Host = Result.Session.OwningUserName;
        Info.Capacity = GetAdvertisedCapacity(Result.Session.SessionSettings);
        Info.Players = GetRoomPlayerCount(Result);
        Info.Ping = Result.PingInMs;
        Rooms.Add(Info);
    }
    ++SearchRevision;
    SetStatus(FString::Printf(TEXT("검색 완료: %d개 방. 참가할 방을 선택해 주세요."), Rooms.Num()));
}
void UMultiplayerSessionSubsystem::JoinRoom(int32 RoomIndex)
{
    if (IsBusy()) return;
    if (!SessionSearch.IsValid()) { SetStatus(TEXT("먼저 방을 검색해 주세요.")); return; }
    if (!SessionSearch->SearchResults.IsValidIndex(RoomIndex)) { SetStatus(TEXT("선택한 방이 없습니다. 다시 검색해 주세요.")); return; }
    JoinResult(SessionSearch->SearchResults[RoomIndex]);
}
void UMultiplayerSessionSubsystem::JoinResult(const FOnlineSessionSearchResult& Result)
{
    if (IsBusy() || !EnsureOnline()) return;
    if (IsInRoom()) { SetStatus(TEXT("현재 방을 먼저 나가 주세요.")); return; }
    FString Project;
    if (!Result.IsValid() || !Result.Session.SessionSettings.Get(FName(TEXT("PROJECT_ID")), Project) || Project != TEXT("Dimhallow"))
    { SetStatus(TEXT("유효한 Dimhallow 방이 아닙니다.")); return; }
    if (GetRoomPlayerCount(Result) >= GetAdvertisedCapacity(Result.Session.SessionSettings)) { SetStatus(TEXT("방의 인원이 가득 찼습니다.")); return; }
    if (!Result.Session.SessionSettings.bAllowJoinViaPresence) { SetStatus(TEXT("이미 게임이 시작된 방입니다.")); return; }
    BeginOperation(EOperation::Join);
    SetStatus(TEXT("방에 참가하는 중입니다…"));
    if (ULoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->ShowMessage(FText::FromString(TEXT("방에 참가하는 중")));
    JoinHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
        FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnJoinSessionComplete));
    if (!SessionInterface->JoinSession(0, NAME_GameSession, Result)) OnJoinSessionComplete(NAME_GameSession, EOnJoinSessionCompleteResult::UnknownError);
}
void UMultiplayerSessionSubsystem::OnJoinSessionComplete(FName Name, EOnJoinSessionCompleteResult::Type Result)
{
    if (Operation != EOperation::Join || Name != NAME_GameSession) return;
    if (bOperationTimedOut) { BeginCleanup(TEXT("지연된 참가 요청을 정리했습니다. 다시 검색해 주세요.")); return; }
    ClearOperationDelegates();
    if (Result != EOnJoinSessionCompleteResult::Success)
    {
        const FString Message = Result == EOnJoinSessionCompleteResult::SessionIsFull ? TEXT("방의 인원이 가득 찼습니다.") :
            Result == EOnJoinSessionCompleteResult::SessionDoesNotExist ? TEXT("방이 종료되었습니다. 다시 검색해 주세요.") :
            FString::Printf(TEXT("참가 실패 (%s). 다시 검색해 주세요."), LexToString(Result));
        BeginCleanup(Message);
        return;
    }
    FString Address;
    APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
    if (!PC || !SessionInterface->GetResolvedConnectString(Name, Address) || Address.IsEmpty())
    { BeginCleanup(TEXT("방장 주소를 확인할 수 없습니다. 다시 검색해 주세요.")); return; }
    BeginOperation(EOperation::Travel, 60);
    ExpectedMap = GetLobbyMapName();
    SetStatus(TEXT("방장 서버에 연결하는 중입니다…"));
    ExpectedNetMode = NM_Client;
    PC->ClientTravel(Address, TRAVEL_Absolute);
}
int32 UMultiplayerSessionSubsystem::GetRoomPlayerCount(const FOnlineSessionSearchResult& Result)
{
    int32 Players = 0;
    if (!Result.Session.SessionSettings.Get(RoomPlayerCountKey, Players))
    {
        // 인원 키를 게시하지 않는 이전 빌드의 방은 Steam 빈자리 수로 추정합니다.
        const int32 Slots = Result.Session.SessionSettings.NumPublicConnections;
        Players = Slots - Result.Session.NumOpenPublicConnections;
    }
    return FMath::Clamp(Players, 0, MaxRoomPlayers);
}
void UMultiplayerSessionSubsystem::PublishPlayerCount()
{
    const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    FOnlineSessionSettings* Settings = SessionInterface.IsValid() ? SessionInterface->GetSessionSettings(NAME_GameSession) : nullptr;
    if (!State || !Settings) return;
    const int32 Players = State->PlayerArray.Num();
    if (Players == PublishedPlayerCount) return;
    PublishedPlayerCount = Players;
    Settings->Set(RoomPlayerCountKey, Players, EOnlineDataAdvertisementType::ViaOnlineService);
    // 갱신하면서 Steam OSS가 로비 참가 가능 여부도 현재 인원 기준으로 다시 계산합니다.
    SessionInterface->UpdateSession(NAME_GameSession, *Settings, true);
}

void UMultiplayerSessionSubsystem::LeaveRoom()
{
    if (IsBusy()) { SetStatus(TEXT("현재 작업이 끝난 뒤 나가기를 눌러 주세요.")); return; }
    BeginCleanup(TEXT("방을 나갔습니다. 새 방을 만들거나 참가할 수 있습니다."));
}
void UMultiplayerSessionSubsystem::BeginCleanup(const FString& Message, bool bKeepInvite)
{
    if (bShuttingDown || Operation == EOperation::Destroy || bReturnToMenu) return;
    SetStatus(Message);
    // 방 나가기·연결 끊김·실패 정리는 모두 세션 정리 후 타이틀 맵을 엽니다. 방은 타이틀의 참가 창에서 다시 고릅니다.
    if (ULoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->ShowMessage(FText::FromString(TEXT("타이틀로 나가는 중")));
    if (!bKeepInvite) PendingInvite.Reset();
    if (Operation == EOperation::Search && SessionInterface.IsValid()) SessionInterface->CancelFindSessions();
    ClearOperationDelegates();
    ResetSearch();
    bGameStarted = false;
    BeginOperation(EOperation::Destroy, 20);
    TravellingPlayers.Reset();
    if (!IsInRoom()) { FinishCleanup(true); return; }
    // Steam의 DestroySession은 진행 중 세션도 종료합니다. 완료 전에는 재생성하지 않습니다.
    DestroyHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
        FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::OnDestroySessionComplete));
    if (!SessionInterface->DestroySession(NAME_GameSession)) OnDestroySessionComplete(NAME_GameSession, false);
}
void UMultiplayerSessionSubsystem::OnDestroySessionComplete(FName Name, bool bSuccess)
{
    if (Name == NAME_GameSession && Operation == EOperation::Destroy)
    {
        if (bSuccess && bOperationTimedOut) SetStatus(TEXT("지연된 방 정리가 완료되었습니다. 다시 방을 만들거나 참가할 수 있습니다."));
        FinishCleanup(bSuccess);
    }
}
void UMultiplayerSessionSubsystem::FinishCleanup(bool bSuccess)
{
    ClearOperationDelegates();
    if (!bSuccess)
    {
        // 실패를 성공으로 숨기지 않습니다. 남은 로컬 세션을 제거해 UI가 잠기는 것을 막습니다.
        if (SessionInterface.IsValid()) SessionInterface->RemoveNamedSession(NAME_GameSession);
        PendingInvite.Reset();
        SetStatus(Status + TEXT(" (Steam 세션 정리에 실패했습니다. 문제가 반복되면 게임을 재실행해 주세요.)"));
    }
    BeginOperation(EOperation::Travel, 60);
    ExpectedMap = FPackageName::GetShortName(TitleMap);
    // 네트워크 오류 콜백 안에서 즉시 맵을 열면 엔진의 기본 복귀 처리와 충돌합니다.
    // 다음 ticker에서 타이틀을 열고, 타이틀은 참가 창을 띄워 정리 이유를 보여 줍니다.
    bReturnToMenu = true;
    bReturnNotice = true;
    ExpectedNetMode = NM_Standalone;
}

void UMultiplayerSessionSubsystem::InviteFriends()
{
    if (IsBusy() || !IsInRoom() || !IsLobbyWorld()) return;
    IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
    IOnlineExternalUIPtr ExternalUI = Online ? Online->GetExternalUIInterface() : nullptr;
    if (!ExternalUI.IsValid() || !ExternalUI->ShowInviteUI(0, NAME_GameSession))
        SetStatus(TEXT("Steam 초대 창을 열지 못했습니다. Steam 오버레이 설정을 확인해 주세요."));
    else SetStatus(TEXT("Steam 초대 창에서 친구를 선택해 주세요."));
}
void UMultiplayerSessionSubsystem::OnInviteAccepted(bool bSuccess, int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& Result)
{
    if (!bSuccess || ControllerId != 0 || !Result.IsValid()) { SetStatus(TEXT("초대를 수락하지 못했습니다.")); return; }
    FString Project;
    if (!Result.Session.SessionSettings.Get(FName(TEXT("PROJECT_ID")), Project) || Project != TEXT("Dimhallow"))
    { SetStatus(TEXT("이 게임의 초대가 아닙니다.")); return; }
    if (IsBusy()) { SetStatus(TEXT("현재 작업을 완료한 후 Steam에서 초대를 다시 수락해 주세요.")); return; }
    const FNamedOnlineSession* Current = SessionInterface->GetNamedSession(NAME_GameSession);
    if (Current && Current->GetSessionIdStr() == Result.GetSessionIdStr())
    { SetStatus(TEXT("이미 참가 중인 방입니다.")); return; }
    // 오버레이에서 수락한 의도를 보관하고 기존 방 정리 → 로컬 복귀 → 초대 방 참가 순서로 처리합니다.
    PendingInvite = Result;
    if (IsInRoom()) BeginCleanup(TEXT("초대받은 방으로 이동하기 위해 현재 방을 나갑니다…"), true);
    else
    {
        PendingInvite.Reset();
        JoinResult(Result);
    }
}

void UMultiplayerSessionSubsystem::StartGame()
{
    // 이 메서드는 로컬 방장만 호출할 수 있습니다. 클라이언트 RPC로 권한을 우회하지 않습니다.
    if (!CanStartGame()) { SetStatus(TEXT("게임 시작은 로비의 방장만 할 수 있습니다.")); return; }
    // 로비 모니터에서 고른 맵으로 갑니다. 고른 맵이 없거나 사라졌으면 기본 맵으로 갑니다
    const ARoomBank* Bank = ARoomBank::Find(GetWorld());
    StartMapPath = Bank ? Bank->GetSelectedMap() : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
    // 임시: 로비에서 맵 디버그 모드를 골랐으면 기본 맵을 디버그 게임 모드로 엽니다
    bStartDebugMode = Bank && Bank->IsDebugMapMode();
    if (bStartDebugMode) StartMapPath = GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
    if (!FPackageName::DoesPackageExist(StartMapPath)) StartMapPath = GetGameMapPath();
    if (!FPackageName::DoesPackageExist(StartMapPath)) { SetStatus(TEXT("게임 맵을 찾을 수 없습니다.")); return; }
    UE_LOG(LogTemp, Log, TEXT("[Multiplayer] Starting the game on %s"), *StartMapPath);
    bGameStarted = true; // StartSession 응답 대기 중에도 PreLogin에서 새 참가를 거부합니다.
    TravellingPlayers.Reset();
    if (const AGameStateBase* State = GetWorld()->GetGameState())
        for (const APlayerState* Player : State->PlayerArray)
            if (Player && Player->GetUniqueId().IsValid()) TravellingPlayers.Add(Player->GetUniqueId().ToString());
    BeginOperation(EOperation::Start);
    SetStatus(TEXT("게임을 시작하는 중입니다…"));
    StartHandle = SessionInterface->AddOnStartSessionCompleteDelegate_Handle(
        FOnStartSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnStartSessionComplete));
    if (!SessionInterface->StartSession(NAME_GameSession)) OnStartSessionComplete(NAME_GameSession, false);
}
void UMultiplayerSessionSubsystem::OnStartSessionComplete(FName Name, bool bSuccess)
{
    if (Operation != EOperation::Start || Name != NAME_GameSession) return;
    if (bOperationTimedOut) { BeginCleanup(TEXT("게임 시작 응답이 지연되어 방을 종료합니다.")); return; }
    ClearOperationDelegates();
    if (!bSuccess)
    {
        bGameStarted = false;
        Operation = EOperation::Idle;
        SetStatus(TEXT("게임 시작에 실패했습니다. 다시 시도해 주세요."));
        return;
    }
    if (FOnlineSessionSettings* Settings = SessionInterface->GetSessionSettings(Name))
    {
        Settings->bShouldAdvertise = false;
        Settings->bAllowInvites = false;
        Settings->bAllowJoinViaPresence = false;
        Settings->bAllowJoinInProgress = false; // 게임 중에는 Steam 로비 참가를 막습니다.
        Settings->Set(SETTING_MAPNAME, StartMapPath, EOnlineDataAdvertisementType::ViaOnlineService);
        SessionInterface->UpdateSession(Name, *Settings, true);
    }
    BeginOperation(EOperation::Travel, 60);
    ExpectedMap = FPackageName::GetShortName(StartMapPath);
    ExpectedNetMode = NM_ListenServer;
    // ServerTravel은 접속 중인 모든 클라이언트에 같은 목적지를 알립니다.
    // 게임 모드의 seamless 설정으로 연결을 유지한 채 이동하며, 컨트롤러 클래스가 달라 컨트롤러/UI는 새 월드에서 다시 만듭니다.
    // 떠나기 직전에 로비에서 들고 있던 아이템을 방에 기록합니다
    if (ADimhallowGameMode* GameMode = GetWorld()->GetAuthGameMode<ADimhallowGameMode>()) GameMode->RecordLobbyLoadouts();
    if (!GetWorld()->ServerTravel(StartMapPath + TEXT("?listen") + (bStartDebugMode ? TEXT("?game=MapDebug") : TEXT("")), true))
        BeginCleanup(TEXT("게임 맵으로 이동하지 못했습니다. 타이틀로 돌아갑니다."));
}
void UMultiplayerSessionSubsystem::NotifyWorldReady(UWorld* World)
{
    if (!World || World->GetGameInstance() != GetGameInstance()) return;
    EnsureOnline(false);
    if (IsLobbyWorld()) { bGameStarted = false; TravellingPlayers.Reset(); }
    if (Operation == EOperation::Travel && !bReturnToMenu && UGameplayStatics::GetCurrentLevelName(this, true) == ExpectedMap)
    {
        // 접속 실패 후 엔진이 같은 이름의 로컬 메뉴를 열어도 참가 성공으로 취급하지 않습니다.
        if (World->GetNetMode() != ExpectedNetMode)
        {
            BeginCleanup(TEXT("서버에 연결하지 못했습니다. 다시 검색해 주세요."));
            return;
        }
        Operation = EOperation::Idle;
        ExpectedMap.Empty();
        if (IsInRoom()) SetStatus(IsLobbyWorld() ? TEXT("로비에 연결되었습니다. 친구를 초대하거나 게임을 시작하세요.") : TEXT("게임이 시작되었습니다. Tab으로 메뉴를 열 수 있습니다."));
    }
    if (Operation == EOperation::Idle && IsInRoom() && World->GetNetMode() == NM_Client && !IsLobbyWorld())
    {
        bGameStarted = true;
        SetStatus(TEXT("게임이 시작되었습니다. Tab으로 메뉴를 열 수 있습니다."));
    }
    // 방장이 로비에 도착해 접속을 받을 수 있게 된 순간에 방을 검색·참가·초대에 엽니다.
    if (IsHost() && IsLobbyWorld()) OpenRoomToJoiners();
}

void UMultiplayerSessionSubsystem::OpenRoomToJoiners()
{
    FOnlineSessionSettings* Settings = SessionInterface.IsValid() ? SessionInterface->GetSessionSettings(NAME_GameSession) : nullptr;
    if (!Settings || (Settings->bShouldAdvertise && Settings->bAllowJoinViaPresence && Settings->bAllowJoinInProgress)) return;
    Settings->bShouldAdvertise = true;
    Settings->bAllowInvites = true;
    Settings->bAllowJoinViaPresence = true;
    Settings->bAllowJoinInProgress = true;
    SessionInterface->UpdateSession(NAME_GameSession, *Settings, true);
    UE_LOG(LogTemp, Display, TEXT("[Multiplayer] Room opened to joiners"));
}
bool UMultiplayerSessionSubsystem::Tick(float DeltaTime)
{
    if (bShuttingDown) return false;
    if (!GetWorld() || !GetWorld()->IsGameWorld()) return true;
    EnsureOnline(false);
    if (bReturnToMenu)
    {
        bReturnToMenu = false;
        UGameplayStatics::OpenLevel(this, FName(TitleMap), true);
        return true;
    }
    if (IsBusy() && !bOperationTimedOut && FPlatformTime::Seconds() > OperationDeadline)
    {
        if (Operation == EOperation::Travel)
            BeginCleanup(TEXT("서버 연결 시간이 초과되었습니다. 타이틀로 돌아갑니다."));
        else
        {
            // OSS에는 생성/참가 요청을 확실히 취소하는 공통 API가 없습니다.
            // 콜백을 버리고 같은 이름의 방을 만들면 늦은 응답이 새 방을 손상시킬 수 있습니다.
            // 기존 콜백을 유지해 응답 후 정리하며, 끝내 응답이 없으면 재시작을 안내합니다.
            bOperationTimedOut = true;
            SetStatus(TEXT("Steam 응답이 지연되고 있습니다. 완료 후 정리합니다. 계속 멈춰 있으면 게임을 재실행해 주세요."));
        }
        return true;
    }
    if (!IsBusy() && PendingInvite.IsSet())
    {
        FOnlineSessionSearchResult Invite = PendingInvite.GetValue();
        PendingInvite.Reset();
        JoinResult(Invite);
    }
    // 로비의 방장은 참가·퇴장으로 바뀐 인원을 검색 결과에 반영합니다.
    if (!IsBusy() && !bGameStarted && IsHost() && IsLobbyWorld()) PublishPlayerCount();
    return true;
}
void UMultiplayerSessionSubsystem::OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error)
{
    if (bShuttingDown) return;
    if (!World && Driver)
    {
        // 서버에 들어가기 전의 오류는 World가 null인 PendingNetDriver로 전달됩니다.
        const FWorldContext* Context = GEngine->GetWorldContextFromPendingNetGameNetDriver(Driver);
        if (Context && Context->OwningGameInstance == GetGameInstance()) World = Context->World();
        // Standalone 프로세스에서는 엔진의 선행 오류 처리로 PendingNetGame이 이미 삭제될 수 있습니다.
        else if (GetWorld() && GetWorld()->WorldType == EWorldType::Game && Operation == EOperation::Travel && ExpectedNetMode == NM_Client)
            World = GetWorld();
    }
    if (!World || World->GetGameInstance() != GetGameInstance()) return;
    // 방장의 한 클라이언트 장애 때문에 방 전체를 종료하지 않습니다.
    if (World->GetNetMode() == NM_ListenServer && Type != ENetworkFailure::NetDriverListenFailure && Type != ENetworkFailure::NetDriverCreateFailure) return;
    if (Operation == EOperation::Destroy || (Operation == EOperation::Travel && !IsInRoom())) return;
    if (IsServerFullError(Error)) { BeginCleanup(TEXT("방의 인원이 가득 찼습니다.")); return; }
    BeginCleanup(FString::Printf(TEXT("방장 연결이 종료되었거나 접속에 실패했습니다. 타이틀로 돌아갑니다. (%s)"), *Error));
}
void UMultiplayerSessionSubsystem::OnTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error)
{
    if (!World || World->GetGameInstance() != GetGameInstance() || bShuttingDown) return;
    if (IsServerFullError(Error)) { BeginCleanup(TEXT("방의 인원이 가득 찼습니다.")); return; }
    BeginCleanup(FString::Printf(TEXT("맵 이동에 실패했습니다. (%s)"), *Error));
}
bool UMultiplayerSessionSubsystem::IsServerFullError(const FString& Error)
{
    // Steam 로비는 꽉 찬 방도 검색되도록 한 자리를 더 열어 두므로, 정원 초과는 방장 서버의
    // GameSession이 접속을 거부하며 보내는 엔진 문구로 전달됩니다.
    return Error.Contains(TEXT("Server full"));
}

bool UMultiplayerSessionSubsystem::ReturnPartyToLobby(bool bRevertRound)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_Client || IsLobbyWorld() || IsBusy()) return false;
    if (!FPackageName::DoesPackageExist(LobbyMap)) { BeginCleanup(TEXT("로비 맵이 없습니다.")); return true; }
    // 판이 끝나기 전에 돌아가면 포기한 것이라 전원 사망과 똑같이 정산합니다(끝난 판은 이미 정산됨).
    // 개발용: 판 시작 전 상태로 되돌리고 돌아갑니다(돈·아이템 모두 원래대로, 실패로 세지 않음)
    if (bRevertRound && ARoundState::IsPlaying(World) && ARoundState::Find(World)) { if (ARoomBank* Bank = ARoomBank::Get(World)) Bank->Revert(); }
    else FShopRules::SettleAbandonedRound(World);
    BeginOperation(EOperation::End);
    SetStatus(TEXT("결과를 정리하고 함께 로비로 돌아갑니다…"));
    if (!IsInRoom() || !SessionInterface.IsValid()) { OnEndSessionComplete(NAME_GameSession, true); return true; }
    EndHandle = SessionInterface->AddOnEndSessionCompleteDelegate_Handle(
        FOnEndSessionCompleteDelegate::CreateUObject(this, &ThisClass::OnEndSessionComplete));
    if (!SessionInterface->EndSession(NAME_GameSession)) OnEndSessionComplete(NAME_GameSession, false);
    return true;
}
void UMultiplayerSessionSubsystem::OnEndSessionComplete(FName Name, bool bSuccess)
{
    if (Name != NAME_GameSession || Operation != EOperation::End) return;
    ClearOperationDelegates();
    if (!bSuccess || bOperationTimedOut) { BeginCleanup(TEXT("세션 종료 처리에 실패했습니다. 방을 다시 만들어 주세요.")); return; }
    bGameStarted = false;
    TravellingPlayers.Reset();
    if (SessionInterface.IsValid())
        if (auto* Settings = SessionInterface->GetSessionSettings(Name))
        {
            // 방은 로비에 도착해 접속을 받을 준비가 된 뒤 다시 엽니다(OpenRoomToJoiners). 이동 중에 들어온 사람이 튕기지 않게 합니다.
            Settings->Set(SETTING_MAPNAME, FString(LobbyMap), EOnlineDataAdvertisementType::ViaOnlineService);
            SessionInterface->UpdateSession(Name, *Settings, true);
        }
    // 게임 중 나간 인원이 있을 수 있으므로 로비에 도착하면 인원을 다시 게시합니다.
    PublishedPlayerCount = -1;
    BeginOperation(EOperation::Travel, 60);
    ExpectedMap = GetLobbyMapName();
    ExpectedNetMode = GetWorld()->GetNetMode();
    // 세션과 연결을 유지한 채 새 월드를 생성합니다. 다음 게임 시작 시에도 새 폰/목표를 생성합니다.
    if (!GetWorld()->ServerTravel(FString(LobbyMap) + (ExpectedNetMode == NM_ListenServer ? TEXT("?listen") : TEXT("")), true))
        BeginCleanup(TEXT("로비 복귀에 실패했습니다."));
}
