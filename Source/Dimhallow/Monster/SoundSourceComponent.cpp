#include "Monster/SoundSourceComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"

static FAutoConsoleCommandWithWorld CmdToggleCalmingSounds(
	TEXT("Monster.ToggleCalmingSounds"),
	TEXT("Turns every sound source that calms monsters on or off. For testing without the music box item. Run it on the host."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (USoundSourceSubsystem* Subsystem = World ? World->GetSubsystem<USoundSourceSubsystem>() : nullptr)
		{
			Subsystem->ToggleCalmingSounds();
		}
	}));

USoundSourceComponent::USoundSourceComponent()
{
	// only ticks to draw debug info
	PrimaryComponentTick.bCanEverTick = true;

	SetIsReplicatedByDefault(true);
}

void USoundSourceComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(USoundSourceComponent, bPlaying);
}

void USoundSourceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if ENABLE_DRAW_DEBUG
	// Tick은 디버그 모양을 그리는 데만 씁니다. 그리지 않을 때는 0.5초마다 켜졌는지만 봅니다
	const bool bDrawing = (bShowDebug || USoundSourceSubsystem::ShouldShowDebug()) && bPlaying;
	const float WantedInterval = bDrawing ? 0.0f : 0.5f;
	if (GetComponentTickInterval() != WantedInterval) SetComponentTickInterval(WantedInterval);
	if (!bDrawing)
	{
		return;
	}

	DrawDebugSphere(GetWorld(), GetSourceLocation(), Radius, 16, bCalmsMonsters ? FColor::Blue : FColor::Orange, false, -1.0f, 0, 1.0f);
#else
	// 디버그 표시가 없는 빌드에서는 할 일이 없습니다
	SetComponentTickEnabled(false);
#endif
}

void USoundSourceComponent::BeginPlay()
{
	Super::BeginPlay();

	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->RegisterSoundSource(this);
	}

	// match the audio to the initial playing state
	UpdateAudio();
}

void USoundSourceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->UnregisterSoundSource(this);
	}

	Super::EndPlay(EndPlayReason);
}

void USoundSourceComponent::SetPlaying(bool bNewPlaying)
{
	if (!GetOwner()->HasAuthority() || bPlaying == bNewPlaying)
	{
		return;
	}

	bPlaying = bNewPlaying;

	UpdateAudio();

	OnPlayingChanged.Broadcast(bPlaying);
}

void USoundSourceComponent::OnRep_Playing()
{
	UpdateAudio();

	OnPlayingChanged.Broadcast(bPlaying);
}

void USoundSourceComponent::UpdateAudio()
{
	if (bPlaying && !AudioComponent)
	{
		AudioComponent = USoundSourceSubsystem::CreateAudioComponent(GetOwner(), Sound, Radius);
	}

	if (!AudioComponent)
	{
		return;
	}

	if (bPlaying)
	{
		AudioComponent->SetVolumeMultiplier(SoundVolume);
		AudioComponent->Play();
	}
	else
	{
		AudioComponent->Stop();
	}
}

FVector USoundSourceComponent::GetSourceLocation() const
{
	return GetOwner()->GetActorLocation();
}

bool USoundSourceComponent::IsPointInRange(const FVector& Point) const
{
	return FVector::DistSquared(Point, GetSourceLocation()) <= FMath::Square(Radius);
}
