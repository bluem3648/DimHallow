#include "Match/DumpWasteMission.h"
#include "Match/RoundState.h"
#include "Interaction/LandfillPitActor.h"
#include "Items/WasteItem.h"
#include "Dimhallow.h"
#include "EngineUtils.h"

UDumpWasteMission::UDumpWasteMission()
{
	Title = TEXT("폐기물 묻기");
	DifficultyName = TEXT("보통");
}

bool UDumpWasteMission::PrepareOffer()
{
	// 매립지가 없는 맵에서는 낼 수 없습니다
	if (!TActorIterator<ALandfillPitActor>(GetWorld())) return false;
	Target = FMath::Max(1, SmallCount + HeavyCount);
	Reward = SmallCount * SmallReward + HeavyCount * HeavyReward + BonusReward;
	FString What;
	if (SmallCount > 0) What = FString::Printf(TEXT("자루 %d"), SmallCount);
	if (HeavyCount > 0) What += FString::Printf(TEXT("%s드럼통 %d"), What.IsEmpty() ? TEXT("") : TEXT(" · "), HeavyCount);
	Title = FString::Printf(TEXT("폐기물 묻기 (%s) · %s"), *DifficultyName, *What);
	Description = FString::Printf(TEXT("폐기물 자루 %d개와 드럼통 %d개를 매립지 구덩이에 버리세요. 수주하면 폐기물이 시작 리프트로 올라오고, 지도에 매립지가 표시됩니다. 드럼통은 두 팔로 안아야 해서 느려지고, 내려놓으면 소리가 납니다."),
		SmallCount, HeavyCount);
	return true;
}

void UDumpWasteMission::Begin()
{
	ARoundState* MyRound = GetRound();
	if (!MyRound) return;
	MyRound->SetLandfillOnMap(true);
	UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Waste: %d sack(s), %d drum(s) sent"), SmallCount, HeavyCount);
	if (SmallCount > 0) MyRound->DeliverItems(ASmallWasteItem::StaticClass(), SmallCount);
	if (HeavyCount > 0) MyRound->DeliverItems(AHeavyWasteItem::StaticClass(), HeavyCount);
}

void UDumpWasteMission::End()
{
	if (ARoundState* MyRound = GetRound()) MyRound->SetLandfillOnMap(false);
}

void UDumpWasteMission::OnEvent(FName Event, AActor* Source, int32 Amount)
{
	if (Event != SubMissionEvents::WasteDumped) return;
	// 종류마다 맡은 수까지만 셉니다. 남은 드럼통 대신 자루를 더 버려도 끝나지 않습니다
	const AWasteItem* Waste = Cast<AWasteItem>(Source);
	const bool bHeavy = Waste && Waste->IsHeavyWaste();
	int32& Buried = bHeavy ? HeavyBuried : SmallBuried;
	if (Buried >= (bHeavy ? HeavyCount : SmallCount)) return;
	++Buried;
	AddProgress(1);
	// 다 끝나면 지도에서 매립지 표시를 내립니다
	if (IsDone())
		if (ARoundState* MyRound = GetRound()) MyRound->SetLandfillOnMap(false);
}

UDumpWasteEasyMission::UDumpWasteEasyMission()
{
	DifficultyName = TEXT("쉬움");
	SmallCount = 3;
	HeavyCount = 0;
	BonusReward = 50;
}

UDumpWasteNormalMission::UDumpWasteNormalMission()
{
	DifficultyName = TEXT("보통");
	SmallCount = 2;
	HeavyCount = 1;
	BonusReward = 100;
}

UDumpWasteHardMission::UDumpWasteHardMission()
{
	DifficultyName = TEXT("어려움");
	SmallCount = 2;
	HeavyCount = 3;
	BonusReward = 100;
}
