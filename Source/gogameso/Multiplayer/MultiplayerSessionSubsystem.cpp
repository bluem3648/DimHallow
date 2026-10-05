#include "MultiplayerSessionSubsystem.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "OnlineSessionSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Online/OnlineSessionNames.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"

void UMultiplayerSessionSubsystem::Initialize( // 초기화
	FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogTemp, Display, TEXT("[Multiplayer] Subsystem initialized"));
}

void UMultiplayerSessionSubsystem::Deinitialize() // 해제
{
	if (SessionInterface.IsValid() &&
		CreateSessionDelegateHandle.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(
			CreateSessionDelegateHandle);
	}

	if (SessionInterface.IsValid() &&
	FindSessionsDelegateHandle.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
			FindSessionsDelegateHandle);
	}

	// 종료 중 참가 완료 콜백이 남지 않도록 등록을 해제합니다.
	if (SessionInterface.IsValid() &&
		JoinSessionDelegateHandle.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(
			JoinSessionDelegateHandle);
	}

	JoinSessionDelegateHandle.Reset();

	FindSessionsDelegateHandle.Reset();
	SessionSearch.Reset();

	CreateSessionDelegateHandle.Reset();
	SessionInterface.Reset();

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Subsystem deinitialized"));

	Super::Deinitialize();
}

void UMultiplayerSessionSubsystem::CheckOnlineService() // 온라인 서비스 체크 (스팀)
{
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());

	if (OnlineSubsystem == nullptr)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Online subsystem not found"));
		return;
	}

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Online service: %s"),
		*OnlineSubsystem->GetSubsystemName().ToString());
}

void UMultiplayerSessionSubsystem::CreateRoom() //세션(룸) 생성
{
	// 생성 중 중복 요청 방지
	if (CreateSessionDelegateHandle.IsValid()||
	JoinSessionDelegateHandle.IsValid())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Session operation already in progress"));
		return;
	}

	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());

	if (!OnlineSubsystem ||
		OnlineSubsystem->GetSubsystemName() != FName(TEXT("STEAM")))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Steam is not available"));
		return;
	}

	SessionInterface = OnlineSubsystem->GetSessionInterface();

	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Session interface not found"));
		return;
	}

	// 기존 방이 있으면 새로 만들지 않음
	if (SessionInterface->GetNamedSession(NAME_GameSession))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] A room already exists"));
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.bIsLANMatch = false;
	Settings.bIsDedicated = false;
	Settings.NumPublicConnections = 4;
	Settings.bShouldAdvertise = true;
	Settings.bAllowInvites = true;
	Settings.bUsesPresence = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.bAllowJoinInProgress = false; //세션이 진행 중인 상태에서의 참가를 제한하는 설정

	Settings.Set(
	FName(TEXT("PROJECT_ID")),
	FString(TEXT("gogameso")),
	EOnlineDataAdvertisementType::ViaOnlineService);

	// 요청하기 전에 완료 콜백 등록 (콜백: 작업이 끝나면 호출해달라고 미리 등록)
	CreateSessionDelegateHandle =
		SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
			FOnCreateSessionCompleteDelegate::CreateUObject(
				this,
				&UMultiplayerSessionSubsystem::OnCreateSessionComplete));

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Requesting room creation"));

	// 0은 이 PC의 첫 번째 로컬 플레이어
	if (!SessionInterface->CreateSession(0, NAME_GameSession, Settings))
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(
			CreateSessionDelegateHandle);
		CreateSessionDelegateHandle.Reset();

		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Could not start room creation"));
	}
}

void UMultiplayerSessionSubsystem::OnCreateSessionComplete(
	FName SessionName, bool bWasSuccessful)
{
	// 방 생성 결과를 받았으므로 이번 요청의 콜백 등록을 해제합니다.
	// 다음 방 생성 요청에서 콜백이 중복 실행되지 않도록 정리합니다.
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(
			CreateSessionDelegateHandle);
	}

	// 저장한 핸들도 초기화하여 '생성 중' 상태를 끝냅니다.
	CreateSessionDelegateHandle.Reset();

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Room creation completed: %s, Success=%s"),
		*SessionName.ToString(),
		bWasSuccessful ? TEXT("true") : TEXT("false"));

	// Steam 방 생성에 실패했다면 맵을 이동하지 않습니다.
	if (!bWasSuccessful)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Room creation failed; staying on current map"));
		return;
	}

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Opening lobby as listen server"));

	// 같은 로비 맵을 Listen Server 모드로 다시 엽니다.
	// 이 게임 인스턴스가 방장 서버 역할을 하며 다른 플레이어의 접속을 받습니다.
	//
	// this: 현재 게임 월드를 찾는 데 사용할 객체
	// 맵 경로: Content 기준 경로이며 .umap 확장자는 쓰지 않습니다.
	// true: 이전 맵의 URL 옵션을 이어받지 않고 새 옵션을 사용합니다.
	// "listen": 맵을 열면서 서버로도 동작하게 하는 옵션입니다.
	UGameplayStatics::OpenLevel(
		this,
		FName(TEXT("/Game/Maps/L_Lobby")),
		true,
		TEXT("listen"));
}

void UMultiplayerSessionSubsystem::FindRooms()
{
	// 이전 검색이 끝나기 전에 반복 요청하지 않도록 막습니다.
	if (FindSessionsDelegateHandle.IsValid()||
	JoinSessionDelegateHandle.IsValid())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Session operation already in progress"));
		return;
	}

	// 현재 게임 월드에 연결된 온라인 서비스를 가져옵니다.
	IOnlineSubsystem* OnlineSubsystem = Online::GetSubsystem(GetWorld());

	// 이번 기능은 Steam 방을 대상으로 하므로 Steam인지 확인합니다.
	if (!OnlineSubsystem ||
		OnlineSubsystem->GetSubsystemName() != FName(TEXT("STEAM")))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Steam is not available"));
		return;
	}

	SessionInterface = OnlineSubsystem->GetSessionInterface();

	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Session interface not found"));
		return;
	}

	// 이번 검색을 위한 조건과 결과 저장 공간을 만듭니다.
	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = false;
	SessionSearch->MaxSearchResults = 50;

	// Steam의 로비 방식으로 만들어진 방을 검색합니다.
	SessionSearch->QuerySettings.Set(
		SEARCH_LOBBIES,
		true,
		EOnlineComparisonOp::Equals);

	// CreateRoom에서 붙인 표시와 일치하는 방만 요청합니다.
	SessionSearch->QuerySettings.Set(
		FName(TEXT("PROJECT_ID")),
		FString(TEXT("gogameso")),
		EOnlineComparisonOp::Equals);

	// 검색 결과가 도착했을 때 호출할 함수를 먼저 등록합니다.
	FindSessionsDelegateHandle =
		SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
			FOnFindSessionsCompleteDelegate::CreateUObject(
				this,
				&UMultiplayerSessionSubsystem::OnFindSessionsComplete));

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Searching for rooms"));

	// 0은 첫 번째 로컬 플레이어입니다.
	// 반환값은 '검색 요청을 시작했는가'이며 실제 결과는 콜백에서 받습니다.
	if (!SessionInterface->FindSessions(0, SessionSearch.ToSharedRef()))
	{
		// 요청 자체를 시작하지 못한 경우 등록한 콜백을 정리합니다.
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
			FindSessionsDelegateHandle);
		FindSessionsDelegateHandle.Reset();

		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Could not start room search"));
	}
}

void UMultiplayerSessionSubsystem::OnFindSessionsComplete(
	bool bWasSuccessful)
{
	// 검색 완료 알림을 받았으므로 이번 콜백 등록을 해제합니다.
	// 다음 검색 때 콜백이 중복 호출되는 것을 방지합니다.
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
			FindSessionsDelegateHandle);
	}

	// 핸들을 초기화하여 다음 검색 요청을 허용합니다.
	FindSessionsDelegateHandle.Reset();

	// 검색 실패 또는 결과 저장 객체가 없는 경우에는 중단합니다.
	if (!bWasSuccessful || !SessionSearch.IsValid())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Room search failed"));
		return;
	}

	// 검색 성공과 방 발견은 다릅니다.
	// 검색은 성공했지만 조건에 맞는 방이 0개일 수도 있습니다.
	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Room search completed: %d rooms"),
		SessionSearch->SearchResults.Num());

	// 발견한 방을 하나씩 읽어 번호, 방장 이름, 최대 인원을 출력합니다.
	// 검색 결과는 이후 방 참가 기능에서도 사용할 예정입니다.
	for (int32 Index = 0;
		Index < SessionSearch->SearchResults.Num();
		++Index)
	{
		const FOnlineSessionSearchResult& Result =
			SessionSearch->SearchResults[Index];

		UE_LOG(LogTemp, Display,
			TEXT("[Multiplayer] Room[%d] Host=%s, MaxPlayers=%d"),
			Index,
			*Result.Session.OwningUserName,
			Result.Session.SessionSettings.NumPublicConnections);
	}
}

void UMultiplayerSessionSubsystem::JoinRoom(int32 RoomIndex)
{
	// 생성·검색·참가 중에는 새 참가 요청을 받지 않습니다.
	// 특히 검색 중에는 결과 목록이 아직 확정되지 않았습니다.
	if (CreateSessionDelegateHandle.IsValid() ||
		FindSessionsDelegateHandle.IsValid() ||
		JoinSessionDelegateHandle.IsValid())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Another session operation is in progress"));
		return;
	}

	// FindRooms에서 저장한 인터페이스와 검색 결과가 필요합니다.
	if (!SessionInterface.IsValid() || !SessionSearch.IsValid())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Search for rooms before joining"));
		return;
	}

	// 존재하지 않는 배열 번호에 접근하면 오류가 발생하므로 검사합니다.
	// 결과가 0개일 때 JoinRoom(0)을 호출해도 여기서 안전하게 중단됩니다.
	if (!SessionSearch->SearchResults.IsValidIndex(RoomIndex))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Invalid room index: %d"), RoomIndex);
		return;
	}

	// 이미 방을 만들었거나 참가한 상태라면 중복 참가하지 않습니다.
	// 다른 방으로 옮기는 기능은 이후 '방 나가기'와 함께 구현합니다.
	if (SessionInterface->GetNamedSession(NAME_GameSession))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Leave the current room before joining"));
		return;
	}

	// 선택한 검색 결과를 가져옵니다.
	const FOnlineSessionSearchResult& SelectedRoom =
		SessionSearch->SearchResults[RoomIndex];

	if (!SelectedRoom.IsValid())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Multiplayer] Selected room data is invalid"));
		return;
	}

	// 참가 결과를 받을 콜백을 요청 전에 등록합니다.
	JoinSessionDelegateHandle =
		SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
			FOnJoinSessionCompleteDelegate::CreateUObject(
				this,
				&UMultiplayerSessionSubsystem::OnJoinSessionComplete));

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Requesting join: Room[%d]"), RoomIndex);

	// 0은 이 PC의 첫 번째 로컬 플레이어입니다.
	// true는 요청 시작을 의미하며, 참가 성공은 콜백에서 확인합니다.
	if (!SessionInterface->JoinSession(
		0, NAME_GameSession, SelectedRoom))
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(
			JoinSessionDelegateHandle);
		JoinSessionDelegateHandle.Reset();

		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Could not start room join"));
	}
}

void UMultiplayerSessionSubsystem::OnJoinSessionComplete(
	FName SessionName,
	EOnJoinSessionCompleteResult::Type Result)
{
	// 이번 요청의 콜백을 해제합니다.
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(
			JoinSessionDelegateHandle);
	}
	JoinSessionDelegateHandle.Reset();

	// Success, SessionIsFull 등 결과 이름을 로그로 출력합니다.
	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Join session result: %s"),
		LexToString(Result));

	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		// 실패한 상태에서는 서버 접속을 시도하지 않습니다.
		return;
	}

	// Steam 세션 정보를 언리얼이 접속할 수 있는 주소로 변환합니다.
	// Steam 접속 주소이므로 직접 IP 주소를 만들거나 입력하지 않습니다.
	FString ConnectString;

	if (!SessionInterface.IsValid() ||
		!SessionInterface->GetResolvedConnectString(
			SessionName, ConnectString) ||
		ConnectString.IsEmpty())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Could not resolve host address"));
		return;
	}

	// 현재 게임 인스턴스의 로컬 플레이어 컨트롤러를 가져옵니다.
	APlayerController* PlayerController =
		GetGameInstance()->GetFirstLocalPlayerController();

	if (!PlayerController)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Multiplayer] Local player controller not found"));
		return;
	}

	UE_LOG(LogTemp, Display,
		TEXT("[Multiplayer] Connecting to host"));

	// 실제 방장 서버로 접속을 시작합니다.
	// 이전 URL 옵션을 이어받지 않도록 Absolute 방식으로 이동합니다.
	// 이 호출 직후 연결이 완료되는 것은 아니며 이후 로그로 확인합니다.
	PlayerController->ClientTravel(ConnectString, TRAVEL_Absolute);
}