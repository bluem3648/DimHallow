#include "gogamesoPlayerState.h"
#include "gogameso.h"
#include "Net/UnrealNetwork.h"
#include "gogamesoCharacter.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"

void AgogamesoPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 지도는 모든 플레이어가 서로를 보므로 모두에게 보냅니다.
	DOREPLIFETIME(AgogamesoPlayerState, MapLocation);
	DOREPLIFETIME(AgogamesoPlayerState, MapYaw);
	DOREPLIFETIME(AgogamesoPlayerState, MapStatus);
}

AgogamesoPlayerState::AgogamesoPlayerState()
{
	// 기본 플레이어 상태는 1초에 한 번만 보내서, 지도 위치가 끊겨 보이지 않게 조금 더 자주 보냅니다.
	SetNetUpdateFrequency(4.0f);
}

void AgogamesoPlayerState::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
		GetWorldTimerManager().SetTimer(MapUpdateTimer, this, &ThisClass::UpdateMapPosition, MapUpdateInterval, true);
}

void AgogamesoPlayerState::UpdateMapPosition()
{
	const AgogamesoCharacter* Character = Cast<AgogamesoCharacter>(GetPawn());
	if (!Character)
	{
		MapStatus = EFieldMapPlayerStatus::Hidden;
		return;
	}
	MapLocation = Character->GetActorLocation();
	MapYaw = FRotator::CompressAxisToByte(Character->GetControlRotation().Yaw);
	MapStatus = Character->HasEscaped() ? EFieldMapPlayerStatus::Escaped
		: Character->IsDowned() ? EFieldMapPlayerStatus::Downed : EFieldMapPlayerStatus::Standing;
}

int32 AgogamesoPlayerState::GetMapNumber() const
{
	// 모든 컴퓨터가 같은 번호를 보도록, 접속 순서(PlayerId)로 정렬한 순번을 씁니다.
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GameState) return 0;
	TArray<const APlayerState*> Players;
	for (const APlayerState* Player : GameState->PlayerArray)
		if (Player && !Player->IsInactive() && !Player->IsSpectator()) Players.Add(Player);
	Players.Sort([](const APlayerState& A, const APlayerState& B) { return A.GetPlayerId() < B.GetPlayerId(); });
	return Players.IndexOfByKey(this) + 1;
}
