#include "VoidHandStrike.h"

#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AVoidHandStrike::AVoidHandStrike()
{
	bReplicates = true;
	// The arm reaches the sky, so it is visible from far outside the usual relevancy range.
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	LandingPoint = CreateDefaultSubobject<USceneComponent>(TEXT("LandingPoint"));
	SetRootComponent(LandingPoint);

	HandMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandMesh"));
	HandMesh->SetupAttachment(LandingPoint);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Hand(TEXT("/Game/MapGen/EdgeField/Meshes/SM_Field_VoidHand.SM_Field_VoidHand"));
	if (Hand.Succeeded()) HandMesh->SetStaticMesh(Hand.Object);
	// Nothing may push or block the player: the hand kills by script, not by physics.
	HandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HandMesh->SetCastShadow(true);

	ArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmMesh"));
	ArmMesh->SetupAttachment(HandMesh);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Arm(TEXT("/Game/MapGen/EdgeField/Meshes/SM_Field_VoidArm.SM_Field_VoidArm"));
	if (Arm.Succeeded()) ArmMesh->SetStaticMesh(Arm.Object);
	ArmMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<USoundBase> Slam(TEXT("/Game/Audio/Monster/SW_VoidHandImpact.SW_VoidHandImpact"));
	if (Slam.Succeeded()) ImpactSound = Slam.Object;
}

void AVoidHandStrike::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVoidHandStrike, StrikeStartTime);
}

void AVoidHandStrike::BeginPlay()
{
	Super::BeginPlay();
	ArmMesh->SetRelativeLocation(ArmSocketOffset);
	ArmMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, ArmLengthScale));
	// Out of sight until the strike starts, so a hand spawned early never flashes on the ground.
	HandMesh->SetRelativeLocation(FVector(0.0f, 0.0f, StartHeight));
}

double AVoidHandStrike::GetServerNow() const
{
	const UWorld* World = GetWorld();
	if (!World) return 0.0;
	if (const AGameStateBase* State = World->GetGameState()) return State->GetServerWorldTimeSeconds();
	return World->GetTimeSeconds();
}

void AVoidHandStrike::StrikeOnServer(ADimhallowCharacter* Victim, bool bKillOutright)
{
	if (!HasAuthority() || StrikeStartTime >= 0.0) return;
	Target = Victim;
	bKillTargetOutright = bKillOutright;
	bLanded = false;
	StrikeStartTime = GetServerNow();
	OnRep_StrikeStartTime();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[EdgeField][Server] Void hand falling on %s at %s"),
		Victim ? *Victim->GetName() : TEXT("nobody"), *GetActorLocation().ToCompactString());
}

void AVoidHandStrike::OnRep_StrikeStartTime()
{
	// Nothing else to do: Tick reads StrikeStartTime and places the hand from it.
}

float AVoidHandStrike::GetPalmHeight(float SecondsSinceStart) const
{
	// The hand waits out its cry up in the sky before it drops.
	const float Fall = SecondsSinceStart - WarningTime;
	if (Fall <= 0.0f) return StartHeight;
	if (Fall < DescendTime)
	{
		// Squared so the hand falls slowly at first and slams down at the end.
		const float Alpha = FMath::Clamp(Fall / DescendTime, 0.0f, 1.0f);
		return StartHeight * (1.0f - Alpha * Alpha);
	}
	if (Fall < DescendTime + HoldTime) return 0.0f;
	const float Alpha = FMath::Clamp((Fall - DescendTime - HoldTime) / RetractTime, 0.0f, 1.0f);
	return StartHeight * Alpha * Alpha;
}

void AVoidHandStrike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (StrikeStartTime < 0.0) return;

	const float Elapsed = (float)(GetServerNow() - StrikeStartTime);
	HandMesh->SetRelativeLocation(FVector(0.0f, 0.0f, GetPalmHeight(Elapsed)));

	if (!bImpactPlayed && Elapsed >= WarningTime + DescendTime)
	{
		bImpactPlayed = true;
		if (ImpactSound && GetNetMode() != NM_DedicatedServer)
		{
			UGameplayStatics::SpawnSoundAtLocation(this, ImpactSound, GetActorLocation(), FRotator::ZeroRotator, ImpactVolume);
		}
	}

	if (!HasAuthority()) return;

	if (!bLanded && Elapsed >= WarningTime + DescendTime)
	{
		bLanded = true;
		if (ADimhallowCharacter* Victim = Target.Get())
		{
			const bool bKilled = bKillTargetOutright ? Victim->KillPlayer() : Victim->DownPlayer();
			UE_LOG(LogDimhallow, Log, TEXT("[EdgeField][Server] Void hand pressed %s (%s)"),
				*Victim->GetName(), bKilled ? TEXT("killed") : TEXT("no effect"));
		}
	}
	if (Elapsed >= WarningTime + DescendTime + HoldTime + RetractTime) Destroy();
}
