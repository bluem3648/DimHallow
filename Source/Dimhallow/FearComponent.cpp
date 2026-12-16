#include "FearComponent.h"
#include "DimhallowCharacter.h"
#include "Items/ItemBase.h"
#include "Items/MusicBoxItem.h"
#include "Monster/MonsterBase.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Dimhallow.h"

UFearComponent::UFearComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFearComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UFearComponent, Sanity, COND_OwnerOnly);
}

void UFearComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetOwner()->HasAuthority()) return;
	Sanity = MaxSanity;
	GetWorld()->GetTimerManager().SetTimer(CheckTimer, this, &UFearComponent::Check, CheckInterval, true, FMath::FRandRange(0.0f, CheckInterval));
}

void UFearComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(CheckTimer);
	Super::EndPlay(EndPlayReason);
}

void UFearComponent::ChangeSanity(float Amount, const TCHAR* Reason)
{
	if (!GetOwner()->HasAuthority() || Amount == 0.0f) return;
	const float Old = Sanity;
	Sanity = FMath::Clamp(Sanity + Amount, 0.0f, MaxSanity);
	if (Sanity == Old) return;
	// 매 판단마다 조금씩 바뀌는 어둠·빛·오르골은 로그를 남기지 않습니다
	if (FMath::Abs(Amount) >= 1.0f)
		UE_LOG(LogDimhallow, Log, TEXT("[Fear][Server] %s %s %+.1f -> %.1f"), *GetNameSafe(GetOwner()), Reason, Amount, Sanity);
}

void UFearComponent::Check()
{
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	// 쓰러졌거나 탈출했거나 판이 아닐 때는 그대로 둡니다
	if (!Player || !Player->CanPlay()) return;
	const double Now = GetWorld()->GetTimeSeconds();

	// 괴물을 보면 한 번 깎입니다. 같은 괴물은 SeeMonsterCooldown이 지나야 다시 깎입니다
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
	{
		AMonsterBase* Monster = *It;
		if (!Monster->IsFrighteningToSee()) continue;
		const double* Last = LastSeenMonsters.Find(Monster);
		if (Last && Now - *Last < SeeMonsterCooldown) continue;
		if (!CanSee(Monster->GetActorLocation(), SeeMonsterDistance, SeeMonsterAngle, Monster)) continue;
		LastSeenMonsters.Add(Monster, Now);
		ChangeSanity(-SeeMonsterLoss, *FString::Printf(TEXT("saw %s"), *Monster->GetName()));
	}

	// 오르골과 빛은 회복, 어둠은 감소. 오르골 곁이면 어두워도 줄지 않습니다
	const float MusicScale = GetNearMusicScale();
	bLastNearMusic = MusicScale > 0.0f;
	bLastLit = IsLitByOthers();
	float PerSecond = 0.0f;
	if (bLastNearMusic) PerSecond += MusicRecoveryPerSecond * MusicScale;
	if (bLastLit) PerSecond += LightRecoveryPerSecond;
	else if (!bLastNearMusic) PerSecond -= DarkLossPerSecond;
	ChangeSanity(PerSecond * CheckInterval, bLastLit ? TEXT("light") : bLastNearMusic ? TEXT("music") : TEXT("dark"));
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

void UFearComponent::NotifyExecution(ADimhallowCharacter* Victim)
{
	if (!Victim || !Victim->HasAuthority()) return;
	for (TActorIterator<ADimhallowCharacter> It(Victim->GetWorld()); It; ++It)
	{
		if (*It == Victim || !It->CanPlay()) continue;
		UFearComponent* Fear = It->FindComponentByClass<UFearComponent>();
		if (Fear && Fear->CanSee(Victim->GetActorLocation(), Fear->WitnessDistance, Fear->WitnessAngle, Victim))
			Fear->ChangeSanity(-Fear->WitnessLoss, *FString::Printf(TEXT("saw %s executed"), *Victim->GetName()));
	}
}
