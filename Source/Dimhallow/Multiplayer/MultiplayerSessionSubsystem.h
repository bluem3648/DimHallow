#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Engine/EngineBaseTypes.h"
#include "Containers/Ticker.h"
#include "MultiplayerSessionSubsystem.generated.h"

/** Who can find a room in the room search. Invites work for every setting. */
UENUM()
enum class ERoomVisibility : uint8
{
    /** Anyone can find the room. */
    Public,
    /** Only the host's Steam friends can find the room. */
    FriendsOnly,
    /** The room never shows up in the search; players join by invite. */
    Private,
};

// UI에는 Steam 검색 객체 대신 표시할 정보만 전달합니다.
struct FMultiplayerRoomInfo
{
    FString Host;
    int32 Players = 0;
    int32 Capacity = 4;
    int32 Ping = 0;
};

// 맵이 바뀌어도 유지되는 세션 상태와 비동기 요청을 관리합니다.
UCLASS()
class DIMHALLOW_API UMultiplayerSessionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void CheckOnlineService();
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void CreateRoom();
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void FindRooms();
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void JoinRoom(int32 RoomIndex);
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void LeaveRoom();
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void InviteFriends();
    UFUNCTION(BlueprintCallable, Category="Multiplayer") void StartGame();

    bool IsBusy() const;
    bool IsInRoom() const;
    bool IsHost() const;
    FString GetHostPlayerId() const;
    bool CanStartGame() const;
    bool IsLobbyWorld() const;
    bool IsGameStarted() const { return bGameStarted; }
    bool CanAcceptPlayer(const FString& UniqueId) const;
    void ConfirmPlayerArrival(const FString& UniqueId);
    bool IsAwaitingPlayers() const { return TravellingPlayers.Num() > 0; }
    // 게임 시작 후 아직 게임 맵에 도착하지 않은 인원 (로딩 화면 진행률용)
    int32 GetAwaitingPlayerCount() const { return TravellingPlayers.Num(); }
    bool ReturnPartyToLobby(bool bRevertRound = false);
    const FString& GetStatus() const { return Status; }
    const TArray<FMultiplayerRoomInfo>& GetRooms() const { return Rooms; }
    int32 GetSearchRevision() const { return SearchRevision; }
    void NotifyWorldReady(UWorld* World);
    /** True once after the player was sent back to the title (left a room, or a join or connection failed), so the title can show the reason. */
    bool ConsumeReturnNotice() { const bool bNotice = bReturnNotice; bReturnNotice = false; return bNotice; }
    /** Capacity of the current room (read from the session the player is in), or the capacity picked for the next room. */
    int32 GetRoomCapacity() const;
    /** Capacity the next room is made with, kept within MinRoomPlayers..MaxRoomPlayers. */
    int32 GetNewRoomCapacity() const { return NewRoomCapacity; }
    void SetNewRoomCapacity(int32 Capacity) { NewRoomCapacity = FMath::Clamp(Capacity, MinRoomPlayers, MaxRoomPlayers); }
    /** Who can find the next room in the search. */
    ERoomVisibility GetNewRoomVisibility() const { return NewRoomVisibility; }
    void SetNewRoomVisibility(ERoomVisibility Visibility) { NewRoomVisibility = Visibility; }
    static constexpr int32 MinRoomPlayers = 2;
    static constexpr int32 MaxRoomPlayers = 4;
    static const TCHAR* LobbyMap;
    /** Short name of the lobby level, as GetCurrentLevelName returns it */
    static FString GetLobbyMapName();
    static const TCHAR* GameMap;
    static const TCHAR* TitleMap;
    // 게임 시작 시 이동할 맵의 패키지 경로. 프로젝트 설정(Multiplayer Maps)이 비어 있으면 GameMap을 씁니다.
    static FString GetGameMapPath();

private:
    // 중복 요청과 맵 이동 중의 입력을 막기 위한 상태입니다.
    enum class EOperation : uint8 { Idle, Create, Search, Join, Start, End, Destroy, Travel };
    EOperation Operation = EOperation::Idle;
    double OperationDeadline = 0;
    bool bGameStarted = false;
    bool bReturnToMenu = false;
    /** Set when cleanup sends the player back to the title; read once by the title screen. */
    bool bReturnNotice = false;
    /** Room settings picked in the title's join popup, kept for the session of the game. */
    int32 NewRoomCapacity = MaxRoomPlayers;
    ERoomVisibility NewRoomVisibility = ERoomVisibility::Public;
    /** Capacity a room advertises, or MaxRoomPlayers for rooms from builds that did not advertise it. */
    static int32 GetAdvertisedCapacity(const FOnlineSessionSettings& Settings);
    bool bShuttingDown = false;
    bool bOperationTimedOut = false;
    FString Status = TEXT("방을 만들거나 검색해 주세요.");
    FString ExpectedMap;
    /** Map this start travels to, fixed when the host starts the game: the room's picked map, else the default one */
    FString StartMapPath;
    /** Temporary: this start opens the default map in the map debug mode */
    bool bStartDebugMode = false;
    ENetMode ExpectedNetMode = NM_Standalone;
    TSet<FString> TravellingPlayers;
    IOnlineSessionPtr SessionInterface;
    TSharedPtr<FOnlineSessionSearch> SessionSearch;
    TOptional<FOnlineSessionSearchResult> PendingInvite;
    TArray<FMultiplayerRoomInfo> Rooms;
    int32 SearchRevision = 0;
    // 방장이 Steam 로비 데이터에 마지막으로 게시한 인원 수 (-1은 다시 게시 필요)
    int32 PublishedPlayerCount = -1;
    FDelegateHandle CreateHandle, FindHandle, JoinHandle, DestroyHandle, StartHandle, EndHandle, InviteHandle;
    FDelegateHandle NetworkFailureHandle, TravelFailureHandle;
    FTSTicker::FDelegateHandle TickHandle;

    bool EnsureOnline(bool bReportError = true);
    void SetStatus(const FString& Message);
    void BeginOperation(EOperation Next, double Timeout = 30.0);
    void ClearOperationDelegates();
    void ResetSearch();
    void JoinResult(const FOnlineSessionSearchResult& Result);
    void PublishPlayerCount();
    /** Host in the lobby: shows the room in search and opens it to joining and invites. It stays hidden from creation until the host's lobby can take connections */
    void OpenRoomToJoiners();
    static int32 GetRoomPlayerCount(const FOnlineSessionSearchResult& Result);
    static bool IsServerFullError(const FString& Error);
    void BeginCleanup(const FString& Message, bool bKeepInvite = false);
    void FinishCleanup(bool bSuccess);
    bool Tick(float DeltaTime);
    void OnCreateSessionComplete(FName Name, bool bSuccess);
    void OnFindSessionsComplete(bool bSuccess);
    void OnJoinSessionComplete(FName Name, EOnJoinSessionCompleteResult::Type Result);
    void OnDestroySessionComplete(FName Name, bool bSuccess);
    void OnStartSessionComplete(FName Name, bool bSuccess);
    void OnEndSessionComplete(FName Name, bool bSuccess);
    void OnInviteAccepted(bool bSuccess, int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& Result);
    void OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error);
    void OnTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error);
};
