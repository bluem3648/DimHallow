#include "Match/RetrievePhonographMission.h"
#include "Match/RoundState.h"
#include "Items/PhonographItem.h"
#include "Monster/SoundSeekerNestActor.h"
#include "EngineUtils.h"

URetrievePhonographMission::URetrievePhonographMission()
{
	Title = TEXT("축음기 회수");
	Description = TEXT("굴 안쪽에서 혼자 돌아가는 축음기를 가져와 쉘터 리프트로 내려보내세요. 수주하면 지도에 굴이 표시됩니다. 음악이 흐르는 동안에는 굴에 사는 것들이 얌전하지만, 들어 올리면 음악이 끊기고 곧 모두 깨어납니다. 든 채로 마우스를 꾹 눌러 태엽을 감으면 다시 잠깐 재울 수 있지만, 감는 소리는 그것들에게도 들립니다.");
	Target = 1;
	Reward = 400;
}

bool URetrievePhonographMission::PrepareOffer()
{
	// 의뢰는 맵이 준비된 직후에 고르므로 둥지가 아직 채워지기 전일 수 있습니다. 이미 채웠는데 축음기가 없으면 내지 않습니다
	for (TActorIterator<ASoundSeekerNestActor> It(GetWorld()); It; ++It)
		if (!It->IsFilled() || It->GetPhonograph()) return true;
	return false;
}

void URetrievePhonographMission::Begin()
{
	if (ARoundState* MyRound = GetRound()) MyRound->SetSoundNestOnMap(true);
	// 의뢰를 받기 전에 이미 내려보냈으면 받자마자 끝납니다
	if (TActorIterator<APhonographItem>(GetWorld())) return;
	for (TActorIterator<ASoundSeekerNestActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsFilled()) continue;
		AddProgress(1);
		End();
		return;
	}
}

void URetrievePhonographMission::End()
{
	if (ARoundState* MyRound = GetRound()) MyRound->SetSoundNestOnMap(false);
}

void URetrievePhonographMission::OnEvent(FName Event, AActor* Source, int32 Amount)
{
	if (Event != SubMissionEvents::PhonographSent) return;
	AddProgress(1);
	if (IsDone()) End();
}
