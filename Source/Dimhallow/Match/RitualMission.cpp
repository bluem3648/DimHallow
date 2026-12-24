#include "Match/RitualMission.h"
#include "Match/RoundState.h"
#include "Interaction/RitualAltarActor.h"
#include "Items/OfferingItem.h"
#include "Dimhallow.h"
#include "EngineUtils.h"

URitualMission::URitualMission()
{
	Title = TEXT("제단에서 의식 치르기");
	Description = TEXT("재물을 제단에 올리고 E를 꾹 눌러 의식을 끝내세요. 수주하면 재물(묶인 짐승)이 시작 리프트로 올라오고, 지도에 제단이 표시됩니다. 재물은 두 팔로 안아야 해서 느려집니다. 의식 중에는 촛불과 주문 소리 때문에 근처 괴물이 몰려옵니다.");
	Target = 1;
	Reward = 300;
}

bool URitualMission::PrepareOffer()
{
	// 아직 의식을 치르지 않은 제단이 있는 맵에서만 냅니다
	for (TActorIterator<ARitualAltarActor> It(GetWorld()); It; ++It)
		if (!It->IsDone()) return true;
	return false;
}

void URitualMission::Begin()
{
	ARoundState* MyRound = GetRound();
	if (!MyRound) return;
	MyRound->SetAltarOnMap(true);
	// 이미 재물이 올라간 제단이 있으면(포기했다가 다시 받는 일은 없지만) 재물을 더 보내지 않습니다
	for (TActorIterator<ARitualAltarActor> It(GetWorld()); It; ++It)
		if (It->HasOffering()) return;
	UE_LOG(LogDimhallow, Log, TEXT("[SubMission][Server] Ritual: offering sent"));
	MyRound->DeliverItems(AOfferingItem::StaticClass(), 1);
}

void URitualMission::End()
{
	if (ARoundState* MyRound = GetRound()) MyRound->SetAltarOnMap(false);
}

void URitualMission::OnEvent(FName Event, AActor* Source, int32 Amount)
{
	if (Event != SubMissionEvents::RitualDone) return;
	AddProgress(1);
	if (IsDone())
		if (ARoundState* MyRound = GetRound()) MyRound->SetAltarOnMap(false);
}
