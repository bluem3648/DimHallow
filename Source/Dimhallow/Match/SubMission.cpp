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
	if (bDone || Amount <= 0 || !Round || !Round->HasAuthority()) return;
	Progress = FMath::Min(Progress + Amount, Target);
	bDone = Progress >= Target;
	UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] %s %d/%d%s"), *GetClass()->GetName(), Progress, Target, bDone ? TEXT(" done") : TEXT(""));
	Round->OnSubMissionChanged(Index, MakeStatus());
	// 보상은 판매처럼 할당량부터 채우고, 넘친 만큼 방 금고에 들어갑니다
	if (bDone && Reward > 0) Round->AddQuotaProgress(Reward);
}

FSubMissionStatus USubMission::MakeStatus() const
{
	FSubMissionStatus Status;
	Status.Title = Title;
	Status.Progress = Progress;
	Status.Target = Target;
	Status.Reward = Reward;
	Status.bDone = bDone;
	return Status;
}

USellValuablesMission::USellValuablesMission()
{
	Title = TEXT("보물 3개 판매하기 (테스트)");
	Target = 3;
	Reward = 50;
}

void USellValuablesMission::OnEvent(FName Event, AActor* Source, int32 Amount)
{
	if (Event == SubMissionEvents::ItemSold) AddProgress(Amount);
}
