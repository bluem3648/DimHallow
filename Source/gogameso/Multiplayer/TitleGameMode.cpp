#include "Multiplayer/TitleGameMode.h"
#include "Multiplayer/TitlePlayerController.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

ATitleGameMode::ATitleGameMode()
{
	PlayerControllerClass = ATitlePlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	SpectatorClass = nullptr;
}

void ATitleGameMode::BeginPlay()
{
	Super::BeginPlay();

	// 에디터의 플레이 넷 모드가 Listen Server면 Standalone 실행이 타이틀을 ?Listen으로 엽니다.
	// 타이틀이 잡은 Steam 포트는 다음 맵을 다 불러온 뒤에야 닫혀서, 방 만들기에서 로비가 같은 포트를 열지 못하고 타이틀로 돌아왔습니다.
	// 타이틀은 접속을 받을 일이 없으므로 포트를 닫은 타이틀로 한 번 다시 엽니다. 패키징한 게임은 처음부터 ?Listen 없이 열려 해당 없습니다.
	if (GetNetMode() == NM_ListenServer && GEngine)
	{
		UE_LOG(LogTemp, Display, TEXT("[Multiplayer] Title opened as a listen server, reopening it closed"));
		GEngine->SetClientTravel(GetWorld(), *(FString(UMultiplayerSessionSubsystem::TitleMap) + TEXT("?closed")), TRAVEL_Absolute);
	}
}
