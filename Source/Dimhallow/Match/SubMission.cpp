#include "Match/SubMission.h"
#include "Match/RoundState.h"
#include "Dimhallow.h"
#include "Engine/World.h"

namespace SubMissionEvents
{
	const FName ItemSold(TEXT("ItemSold"));
	const FName CorpseSold(TEXT("CorpseSold"));
	const FName MonsterKilled(TEXT("MonsterKilled"));
	const FName GeneratorRepaired(TEXT("GeneratorRepaired"));
	const FName WasteDumped(TEXT("WasteDumped"));
	const FName RitualDone(TEXT("RitualDone"));
	const FName PhonographSent(TEXT("PhonographSent"));
}

void USubMission::Notify(const UObject* WorldContext, FName Event, AActor* Source, int32 Amount)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (ARoundState* Round = ARoundState::Find(World)) Round->NotifySubMissions(Event, Source, Amount);
}

UWorld* USubMission::GetWorld() const
{
	return Round ? Round->GetWorld() : nullptr;
}

void USubMission::AddProgress(int32 Amount)
{
	if (State != ESubMissionState::Active || Amount <= 0 || !Round || !Round->HasAuthority()) return;
	Progress = FMath::Min(Progress + Amount, Target);
	const bool bDone = Progress >= Target;
	if (bDone) State = ESubMissionState::Done;
	UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] %s %d/%d%s"), *GetClass()->GetName(), Progress, Target, bDone ? TEXT(" done") : TEXT(""));
	Round->OnSubMissionChanged(Index, MakeStatus());
	// 보상은 판매처럼 전부 바로 방 금고에 들어가고, 할당량에도 같이 쌓입니다
	if (bDone && Reward > 0) Round->AddQuotaProgress(Reward);
}

void USubMission::Accept()
{
	if (State != ESubMissionState::Offered || !Round) return;
	State = ESubMissionState::Active;
	Begin();
	// Begin에서 이미 끝났을 수도 있습니다(예: 발전기가 모두 켜져 있던 경우)
	Round->OnSubMissionChanged(Index, MakeStatus());
}

void USubMission::Abandon()
{
	if (State != ESubMissionState::Active || !Round) return;
	State = ESubMissionState::Abandoned;
	End();
	Round->OnSubMissionChanged(Index, MakeStatus());
}

FSubMissionStatus USubMission::MakeStatus() const
{
	FSubMissionStatus Status;
	Status.Title = Title;
	Status.Description = Description;
	Status.Progress = Progress;
	Status.Target = Target;
	Status.Reward = Reward;
	Status.State = State;
	return Status;
}

USellValuablesMission::USellValuablesMission()
{
	Title = TEXT("보물 3개 판매하기 (테스트)");
	Description = TEXT("수주한 뒤 판매 리프트나 시작 리프트로 물건 3개를 판매하세요.");
	Target = 3;
	Reward = 50;
}

void USellValuablesMission::OnEvent(FName Event, AActor* Source, int32 Amount)
{
	if (Event == SubMissionEvents::ItemSold) AddProgress(Amount);
}
