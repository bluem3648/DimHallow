#include "Match/RepairGeneratorsMission.h"
#include "Match/RoundState.h"
#include "Interaction/GeneratorActor.h"
#include "Items/BatteryItem.h"
#include "Dimhallow.h"
#include "EngineUtils.h"

URepairGeneratorsMission::URepairGeneratorsMission()
{
	Title = TEXT("발전기 돌리기");
	Description = TEXT("맵에 있는 발전기를 모두 켜세요. 수주하면 지도에 발전기 위치가 표시되고, 필요한 배터리가 시작 리프트로 올라옵니다.");
	Target = 3;
	Reward = 300;
}

bool URepairGeneratorsMission::PrepareOffer()
{
	int32 Count = 0;
	for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It) ++Count;
	if (Count == 0) return false;
	Target = Count;
	Title = FString::Printf(TEXT("발전기 %d대 돌리기"), Count);
	return true;
}

void URepairGeneratorsMission::Begin()
{
	ARoundState* MyRound = GetRound();
	if (!MyRound) return;
	MyRound->SetGeneratorsOnMap(true);
	int32 Powered = 0, NeedBattery = 0;
	for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It)
	{
		if (It->IsPowered())
		{
			++Powered;
			Counted.Add(*It);
		}
		else if (!It->HasBattery()) ++NeedBattery;
	}
	const int32 Batteries = NeedBattery * BatteriesPerGenerator + SpareBatteries;
	UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Generators: %d/%d running, %d battery(ies) sent"), Powered, Target, Batteries);
	if (Batteries > 0) MyRound->DeliverItems(ABatteryItem::StaticClass(), Batteries);
	// 이미 켜 둔 발전기도 칩니다
	AddProgress(Powered);
}

void URepairGeneratorsMission::End()
{
	if (ARoundState* MyRound = GetRound()) MyRound->SetGeneratorsOnMap(false);
}

void URepairGeneratorsMission::OnEvent(FName Event, AActor* Source, int32 Amount)
{
	if (Event != SubMissionEvents::GeneratorRepaired) return;
	// 같은 발전기가 다시 알려도 한 번만 칩니다. 출처 없는 알림(시험 명령)은 그대로 칩니다
	if (Source && Counted.Contains(Source)) return;
	if (Source) Counted.Add(Source);
	AddProgress(1);
}
