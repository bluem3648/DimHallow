// Copyright Epic Games, Inc. All Rights Reserved.

#include "Monster/WellHauntActor.h"
#include "Components/BillboardComponent.h"
#include "Dimhallow.h"
#include "EngineUtils.h"
#include "Interaction/WellWinchActor.h"
#include "Monster/MonsterBase.h"
#include "Monster/WellGhost.h"
#include "Monster/SoundSourceSubsystem.h"

AWellHauntActor::AWellHauntActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(RootComponent);
		Sprite->SetHiddenInGame(true);
	}
#endif
}

void AWellHauntActor::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { SetActorTickEnabled(false); return; }

	// 같은 우물의 감개: 바로 옆(5m 안)에서 가장 가까운 것
	float Best = 500.0f;
	for (TActorIterator<AWellWinchActor> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (Distance < Best) { Best = Distance; Winch = *It; }
	}

	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		SoundHandle = Sounds->OnSoundReported.AddUObject(this, &AWellHauntActor::OnSound);
}

void AWellHauntActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USoundSourceSubsystem* Sounds = GetWorld() ? GetWorld()->GetSubsystem<USoundSourceSubsystem>() : nullptr)
		Sounds->OnSoundReported.Remove(SoundHandle);
	Super::EndPlay(EndPlayReason);
}

void AWellHauntActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 소리가 이어지는 동안은 줄지 않고, 조용해진 뒤 DecayDelay가 지나야 줄어듭니다
	QuietTime += DeltaSeconds;
	if (QuietTime >= DecayDelay) Gauge = FMath::Max(0.0f, Gauge - GaugeDecayPerSecond * DeltaSeconds);
}

void AWellHauntActor::OnSound(const FMonsterSound& Sound)
{
	if (bWoken || FVector::Dist(Sound.Location, GetActorLocation()) > GaugeRadius) return;
	switch (Sound.Kind)
	{
	case EMonsterSoundKind::Voice: AddGauge(VoiceGauge, TEXT("voice")); break;
	case EMonsterSoundKind::Footstep: AddGauge(FootstepGauge, TEXT("footstep")); break;
	case EMonsterSoundKind::Gunshot: AddGauge(GunshotGauge, TEXT("gunshot")); break;
	case EMonsterSoundKind::Creak: AddGauge(FMath::FRandRange(CreakGauge.X, CreakGauge.Y), TEXT("creak")); break;
	default:
		// 괴물이 낸 소리는 세지 않습니다
		if (!Cast<AMonsterBase>(Sound.Instigator.Get()))
			AddGauge(OtherGauge, TEXT("other"));
		break;
	}
}

void AWellHauntActor::AddGauge(float Amount, const TCHAR* Why)
{
	if (bWoken || Amount <= 0.0f) return;
	Gauge = FMath::Min(GaugeMax, Gauge + Amount);
	QuietTime = 0.0f;
	UE_LOG(LogDimhallow, Log, TEXT("[WellHaunt] %s +%.1f -> %.1f / %.0f"), Why, Amount, Gauge, GaugeMax);
	if (Gauge >= GaugeMax) Wake();
}

void AWellHauntActor::Wake()
{
	bWoken = true;
	UE_LOG(LogDimhallow, Warning, TEXT("[WellHaunt] %s woke"), *GetName());
	// 귀신은 미리 두지 않고 깨어날 때 만듭니다(우물을 들여다봐도 보이지 않게)
	UClass* Class = GhostClass ? GhostClass.Get() : AWellGhost::StaticClass();
	if (AWellGhost* Ghost = GetWorld()->SpawnActorDeferred<AWellGhost>(Class, GetActorTransform(), this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Ghost->InitWell(Winch, GetActorLocation());
		Ghost->FinishSpawning(GetActorTransform());
	}
}
