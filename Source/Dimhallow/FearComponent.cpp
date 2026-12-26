#include "FearComponent.h"
#include "DimhallowCharacter.h"
#include "Items/ItemBase.h"
#include "Items/MusicBoxItem.h"
#include "Monster/MonsterBase.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Monster/MonsterSafeZone.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Dimhallow.h"
#include "Voice/VoiceMimicComponent.h"
#include "FearSymptomComponent.h"
#include "Voice/VoiceMimicRecorder.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

namespace
{
#if !UE_BUILD_SHIPPING
	/** Development only: draws the player's own fear on screen */
	TAutoConsoleVariable<int32> CVarShowFear(TEXT("dim.ShowFear"), 1, TEXT("Development only: 1 draws your fear on screen"));
#endif
}

UFearComponent::UFearComponent()
{
#if !UE_BUILD_SHIPPING
	// 개발 빌드에서만 자기 공포심을 화면에 그립니다
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
#else
	PrimaryComponentTick.bCanEverTick = false;
#endif
	SetIsReplicatedByDefault(true);

	// 심해지는 순서: 이상한 소리 → 환각 → 소리 지르기 → 엉뚱한 방향 → 이상한 모션 → 동료가 괴물로 보임
	Symptoms = {
		{ EFearSymptom::VoiceMimic, 50.0f, 1.0f },
		{ EFearSymptom::Hallucination, 60.0f, 1.0f },
		{ EFearSymptom::Scream, 70.0f, 1.0f },
		{ EFearSymptom::WrongWay, 78.0f, 1.0f },
		{ EFearSymptom::StrangeMotion, 86.0f, 1.0f },
		{ EFearSymptom::TeammateAsMonster, 93.0f, 1.0f },
	};
}

void UFearComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UFearComponent, FearLevel, COND_OwnerOnly);
}

void UFearComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetOwner()->HasAuthority()) return;
	FearLevel = 0.0f;
	// 같은 일을 겪어도 사람마다 무너지는 때가 다르게, 판마다 무서워하는 것을 따로따로 무작위로 정합니다.
	// 어둠엔 약하지만 괴물엔 강한 사람, 그 반대인 사람이 생깁니다
	auto Roll = [this]() { return FMath::FRandRange(FMath::Min(SensitivityMin, SensitivityMax), FMath::Max(SensitivityMin, SensitivityMax)); };
	DarkSensitivity = Roll();
	MonsterSensitivity = Roll();
	WitnessSensitivity = Roll();
	UE_LOG(LogDimhallow, Log, TEXT("[Fear][Server] %s sensitivity dark %.2f monster %.2f witness %.2f"), *GetNameSafe(GetOwner()), DarkSensitivity, MonsterSensitivity, WitnessSensitivity);
	GetWorld()->GetTimerManager().SetTimer(CheckTimer, this, &UFearComponent::Check, CheckInterval, true, FMath::FRandRange(0.0f, CheckInterval));
}

void UFearComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(CheckTimer);
	Super::EndPlay(EndPlayReason);
}

void UFearComponent::ChangeFear(float Amount, const TCHAR* Reason)
{
	if (!GetOwner()->HasAuthority() || Amount == 0.0f) return;
	// 오르는 쪽만 전체적으로 줄입니다(테스트 명령으로 직접 맞출 때는 그대로)
	if (Amount > 0.0f && FCString::Strcmp(Reason, TEXT("test")) != 0) Amount *= FearGainScale;
	const float Old = FearLevel;
	FearLevel = FMath::Clamp(FearLevel + Amount, 0.0f, MaxFear);
	if (FearLevel == Old) return;
	// 매 판단마다 조금씩 바뀌는 어둠·빛·오르골은 로그를 남기지 않습니다
	if (FMath::Abs(Amount) >= 1.0f)
		UE_LOG(LogDimhallow, Log, TEXT("[Fear][Server] %s %s %+.1f -> %.1f"), *GetNameSafe(GetOwner()), Reason, Amount, FearLevel);
}

void UFearComponent::Check()
{
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	// 쓰러졌거나 탈출했거나 판이 아닐 때는 그대로 둡니다
	if (!Player || !Player->CanPlay()) return;
	// 로비에서는 공포심이 변하지 않고 이상 증상도 나오지 않습니다
	if (Player->IsInLobbyLevel()) return;
	const double Now = GetWorld()->GetTimeSeconds();

	// 괴물을 보면 공포심이 한 번 차오릅니다. 같은 괴물은 SeeMonsterCooldown이 지나야 다시 오릅니다
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
	{
		AMonsterBase* Monster = *It;
		if (!Monster->IsFrighteningToSee()) continue;
		const double* Last = LastSeenMonsters.Find(Monster);
		if (Last && Now - *Last < SeeMonsterCooldown) continue;
		if (!CanSee(Monster->GetActorLocation(), SeeMonsterDistance, SeeMonsterAngle, Monster)) continue;
		LastSeenMonsters.Add(Monster, Now);
		ChangeFear(SeeMonsterFear * MonsterSensitivity, *FString::Printf(TEXT("saw %s"), *Monster->GetName()));
	}

	// 오르골과 빛은 진정, 어둠은 공포심이 차오릅니다. 오르골 곁이면 어두워도 차오르지 않습니다
	const float MusicScale = GetNearMusicScale();
	bLastNearMusic = MusicScale > 0.0f;
	bLastLit = IsLitByOthers();
	// 쉘터 안은 어두워도 차오르지 않고 천천히 가라앉습니다
	const bool bInShelter = AMonsterSafeZone::IsActorSafe(Player);
	float PerSecond = 0.0f;
	if (bLastNearMusic) PerSecond -= MusicRecoveryPerSecond * MusicScale;
	if (bInShelter) PerSecond -= ShelterRecoveryPerSecond;
	if (bLastLit) PerSecond -= LightRecoveryPerSecond;
	else if (!bLastNearMusic && !bInShelter) PerSecond += DarkFearPerSecond * DarkSensitivity;
	ChangeFear(PerSecond * CheckInterval, bInShelter ? TEXT("shelter") : bLastLit ? TEXT("light") : bLastNearMusic ? TEXT("music") : TEXT("dark"));

	UpdateSymptoms();
}

void UFearComponent::UpdateSymptoms()
{
	float FirstFear = 101.0f;
	for (const FFearSymptomRule& Rule : Symptoms) FirstFear = FMath::Min(FirstFear, Rule.MinFear);
	const float Fear = GetFear();
	const double Now = GetWorld()->GetTimeSeconds();

	// 처음 단계 아래로 내려가면 다음에 다시 올라왔을 때 처음부터 기다립니다
	if (Fear < FirstFear)
	{
		NextSymptomTime = -1.0;
		return;
	}
	if (NextSymptomTime < 0.0)
	{
		NextSymptomTime = Now + FMath::FRandRange(FirstSymptomDelayMin, FMath::Max(FirstSymptomDelayMin, FirstSymptomDelayMax));
		return;
	}
	if (Now < NextSymptomTime) return;

	ShowRandomSymptom();
	// 무서울수록 자주 생깁니다. 늘 생기지는 않고, 생겼다 안 생겼다 합니다
	const float Alpha = FMath::Clamp((Fear - FirstFear) / FMath::Max(100.0f - FirstFear, 1.0f), 0.0f, 1.0f);
	const float Average = FMath::Lerp(SymptomIntervalCalmest, SymptomIntervalWorst, Alpha);
	NextSymptomTime = Now + Average * FMath::FRandRange(1.0f - SymptomIntervalJitter, 1.0f + SymptomIntervalJitter);
}

void UFearComponent::ShowRandomSymptom()
{
	const float Fear = GetFear();
	TArray<const FFearSymptomRule*> Candidates;
	for (const FFearSymptomRule& Rule : Symptoms)
		if (Rule.Weight > 0.0f && Fear >= Rule.MinFear && IsSymptomAvailable(Rule.Symptom)) Candidates.Add(&Rule);
	// 같은 행동이 연달아 나오지 않게 합니다
	if (Candidates.Num() > 1 && LastSymptom.IsSet()) Candidates.RemoveAll([this](const FFearSymptomRule* Rule) { return Rule->Symptom == LastSymptom.GetValue(); });
	if (Candidates.Num() == 0) return;

	float Total = 0.0f;
	for (const FFearSymptomRule* Rule : Candidates) Total += Rule->Weight;
	float Roll = FMath::FRandRange(0.0f, Total);
	const FFearSymptomRule* Picked = Candidates.Last();
	for (const FFearSymptomRule* Rule : Candidates)
	{
		if (Roll < Rule->Weight) { Picked = Rule; break; }
		Roll -= Rule->Weight;
	}
	StartSymptom(Picked->Symptom);
}

bool UFearComponent::IsSymptomAvailable(EFearSymptom Symptom)
{
	// 여섯 가지 모두 만들어져 있습니다
	return true;
}

bool UFearComponent::StartSymptom(EFearSymptom Symptom)
{
	if (!GetOwner()->HasAuthority() || !IsSymptomAvailable(Symptom)) return false;
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	// 괴물에게 잡혀 있는 동안은 처형 연출을 가리지 않게 아무것도 하지 않습니다
	if (!Player || !Player->CanPlay() || Player->IsBeingExecuted() || Player->IsInLobbyLevel()) return false;
	LastSymptom = Symptom;
	UE_LOG(LogDimhallow, Log, TEXT("[Fear][Server] %s symptom %s at fear %.0f"), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Symptom), GetFear());
	switch (Symptom)
	{
	case EFearSymptom::VoiceMimic:
		if (UVoiceMimicComponent* Mimic = Player->GetVoiceMimic()) Mimic->Trigger();
		return true;
	default:
		return Player->GetFearSymptoms() && Player->GetFearSymptoms()->Start(Symptom);
	}
}

void UFearComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
#if !UE_BUILD_SHIPPING
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!GEngine || !Pawn || !Pawn->IsLocallyControlled() || CVarShowFear.GetValueOnGameThread() == 0) return;
	const UVoiceMimicRecorder* Recorder = UVoiceMimicRecorder::Get(this);
	const FString Text = FString::Printf(TEXT("[DEBUG] %s fear %.0f / 100  (symptoms from 50)  sentences %d"),
		*Pawn->GetName(), GetFear(), Recorder ? Recorder->GetNumSentences() : 0);
	GEngine->AddOnScreenDebugMessage(int32(GetUniqueID()), 0.5f, GetFear() >= 50.0f ? FColor(255, 120, 90) : FColor(200, 200, 200), Text);
#endif
}

bool UFearComponent::CanSee(const FVector& Point, float Distance, float HalfAngle, const AActor* Target) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn) return false;
	const FVector Eye = Pawn->GetPawnViewLocation();
	const FVector ToPoint = Point - Eye;
	if (ToPoint.SizeSquared() > FMath::Square(Distance)) return false;
	if (FVector::DotProduct(Pawn->GetBaseAimRotation().Vector(), ToPoint.GetSafeNormal()) < FMath::Cos(FMath::DegreesToRadians(HalfAngle))) return false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FearSight), false, Pawn);
	Params.AddIgnoredActor(Target);
	return !GetWorld()->LineTraceTestByChannel(Eye, Point, ECC_Visibility, Params);
}

bool UFearComponent::IsLitByOthers() const
{
	const ULightSourceSubsystem* Lights = GetWorld()->GetSubsystem<ULightSourceSubsystem>();
	if (!Lights) return false;
	const FVector Point = GetOwner()->GetActorLocation();
	for (const TWeakObjectPtr<ULightSourceComponent>& Weak : Lights->GetLightSources())
	{
		const ULightSourceComponent* Source = Weak.Get();
		if (!Source) continue;
		// 손전등·조명탄 같은 아이템 빛은 누구 것이든 밝은 곳으로 치지 않습니다. 램프·발전기처럼 맵에 있는 빛만 칩니다
		if (Cast<AItemBase>(Source->GetOwner())) continue;
		if (Source->IsPointLit(Point, GetOwner())) return true;
	}
	return false;
}

float UFearComponent::GetNearMusicScale() const
{
	const FVector Point = GetOwner()->GetActorLocation();
	float Best = 0.0f;
	for (TActorIterator<AMusicBoxItem> It(GetWorld()); It; ++It)
	{
		if (It->IsPlaying() && FVector::DistSquared(It->GetActorLocation(), Point) <= FMath::Square(MusicHearRadius)) Best = FMath::Max(Best, It->GetCalmScale());
	}
	return Best;
}

void UFearComponent::NotifyMonsterKilled(AActor* Monster, AController* Killer)
{
	if (!Monster || !Monster->HasAuthority()) return;
	const APawn* KillerPawn = Killer ? Killer->GetPawn() : nullptr;
	for (TActorIterator<ADimhallowCharacter> It(Monster->GetWorld()); It; ++It)
	{
		if (!It->CanPlay()) continue;
		UFearComponent* Fear = It->FindComponentByClass<UFearComponent>();
		if (!Fear) continue;
		// 직접 잡은 사람은 크게, 쓰러지는 걸 본 동료는 조금 가라앉습니다
		if (*It == KillerPawn) Fear->ChangeFear(-Fear->KillFearRelief, *FString::Printf(TEXT("killed %s"), *Monster->GetName()));
		else if (Fear->CanSee(Monster->GetActorLocation(), Fear->WitnessDistance, Fear->WitnessAngle, Monster))
			Fear->ChangeFear(-Fear->KillWitnessRelief, *FString::Printf(TEXT("saw %s die"), *Monster->GetName()));
	}
}

void UFearComponent::NotifyExecution(ADimhallowCharacter* Victim)
{
	if (!Victim || !Victim->HasAuthority()) return;
	for (TActorIterator<ADimhallowCharacter> It(Victim->GetWorld()); It; ++It)
	{
		if (*It == Victim || !It->CanPlay()) continue;
		UFearComponent* Fear = It->FindComponentByClass<UFearComponent>();
		if (Fear && Fear->CanSee(Victim->GetActorLocation(), Fear->WitnessDistance, Fear->WitnessAngle, Victim))
			Fear->ChangeFear(Fear->WitnessFear * Fear->WitnessSensitivity, *FString::Printf(TEXT("saw %s executed"), *Victim->GetName()));
	}
}
