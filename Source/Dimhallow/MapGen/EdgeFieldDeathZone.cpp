#include "EdgeFieldDeathZone.h"

#include "VoidHandStrike.h"
#include "MapGenDirector.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AEdgeFieldDeathZone::AEdgeFieldDeathZone()
{
	// Nothing about the zone is seen, but it sends the warning cry out to every machine.
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	PlayArea = CreateDefaultSubobject<UBoxComponent>(TEXT("PlayArea"));
	SetRootComponent(PlayArea);
	// A map-sized default: 40 m across and tall enough to cover anywhere a player can climb.
	PlayArea->SetBoxExtent(FVector(2000.0f, 2000.0f, 1000.0f));
	PlayArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlayArea->SetHiddenInGame(true);
	PlayArea->ShapeColor = FColor(60, 200, 120);

	static ConstructorHelpers::FObjectFinder<USoundBase> Cry(TEXT("/Game/Audio/Monster/SW_VoidHandCry.SW_VoidHandCry"));
	if (Cry.Succeeded()) WarningSound = Cry.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Wind(TEXT("/Game/Audio/Environment/SW_EdgeFieldWind.SW_EdgeFieldWind"));
	if (Wind.Succeeded()) EdgeWindSound = Wind.Object;
}

void AEdgeFieldDeathZone::UpdateLocalWind()
{
	if (!EdgeWindSound || GetNetMode() == NM_DedicatedServer) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ADimhallowCharacter* Me = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;
	const bool bOutside = Me && IsCountable(Me) && !IsInsidePlayArea(Me->GetActorLocation());
	if (bOutside == bWindPlaying) return;
	bWindPlaying = bOutside;

	if (bOutside)
	{
		// Flat in the player's ears rather than from a spot in the world, and kept for the next trip out.
		if (!WindAudio) WindAudio = UGameplayStatics::CreateSound2D(this, EdgeWindSound, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (WindAudio) WindAudio->FadeIn(WindFadeTime);
	}
	else if (WindAudio) WindAudio->FadeOut(WindFadeTime, 0.0f);
}

void AEdgeFieldDeathZone::MulticastWarningCry_Implementation(FVector Where)
{
	if (!WarningSound || GetNetMode() == NM_DedicatedServer) return;
	UGameplayStatics::SpawnSoundAtLocation(this, WarningSound, Where, FRotator::ZeroRotator, WarningVolume);
}

void AEdgeFieldDeathZone::BeginPlay()
{
	Super::BeginPlay();
	PrimaryActorTick.TickInterval = CheckInterval;
	if (!HandClass) HandClass = AVoidHandStrike::StaticClass();
	if (bSizeFromMapGenDirector) SizeFromDirector();
	// Clients tick too: they play their own player's wind. Only the counting below is the server's.
}

void AEdgeFieldDeathZone::SizeFromDirector()
{
	TActorIterator<AMapGenDirector> It(GetWorld());
	if (!It) return;
	const AMapGenDirector* Director = *It;
	const FVector2D Inner = Director->MapHalfSize - FVector2D(Director->MapFieldBand, Director->MapFieldBand);
	const FVector Centre = Director->GetActorLocation();
	SetActorLocation(FVector(Centre.X, Centre.Y, GetActorLocation().Z));
	PlayArea->SetBoxExtent(FVector(FMath::Max(0.0, Inner.X), FMath::Max(0.0, Inner.Y), PlayArea->GetUnscaledBoxExtent().Z));
	UE_LOG(LogDimhallow, Log, TEXT("[EdgeField] Play area taken from %s: half size %.0f x %.0f cm at %s"),
		*Director->GetName(), Inner.X, Inner.Y, *Centre.ToCompactString());
}

bool AEdgeFieldDeathZone::IsInsidePlayArea(const FVector& Point) const
{
	// InverseTransformPosition undoes the component's scale, so compare against the unscaled extent.
	const FVector Local = PlayArea->GetComponentTransform().InverseTransformPosition(Point);
	const FVector Extent = PlayArea->GetUnscaledBoxExtent();
	if (FMath::Abs(Local.X) > Extent.X || FMath::Abs(Local.Y) > Extent.Y) return false;
	return bIgnoreHeight || FMath::Abs(Local.Z) <= Extent.Z;
}

bool AEdgeFieldDeathZone::IsCountable(const ADimhallowCharacter* Character) const
{
	if (!Character || Character->IsDead() || Character->HasEscaped()) return false;
	// A downed player is already out of the fight and crawls too slowly to get back inside.
	if (Character->IsDowned()) return false;
	// 괴물에게 잡혀 있는 동안(납치범에게 끌려가는 중 등)은 세지 않고, 놓인 뒤 HeldGraceTime 동안도 돌아올 시간을 줍니다
	const double Now = GetWorld()->GetTimeSeconds();
	if (Character->IsBeingExecuted())
	{
		LastHeldTime.Add(Character, Now);
		return false;
	}
	const double* Held = LastHeldTime.Find(Character);
	return !Held || Now - *Held >= HeldGraceTime;
}

float AEdgeFieldDeathZone::GetEdgeDwellSeconds(const ADimhallowCharacter* Character) const
{
	const float* Found = EdgeDwell.Find(const_cast<ADimhallowCharacter*>(Character));
	return Found ? *Found : 0.0f;
}

float AEdgeFieldDeathZone::GetEdgeDwellRemaining(const ADimhallowCharacter* Character) const
{
	const float* Found = EdgeDwell.Find(const_cast<ADimhallowCharacter*>(Character));
	if (!Found || *Found <= 0.0f) return -1.0f;
	return FMath::Max(0.0f, EdgeDwellTime - *Found);
}

void AEdgeFieldDeathZone::StrikeOnServer(ADimhallowCharacter* Character)
{
	if (!Character) return;
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// The palm lands on the ground under the player, turned a different way each time.
	FVector Spot = Character->GetActorLocation();
	Spot.Z -= Character->GetDefaultHalfHeight();
	const FRotator Facing(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);

	if (AVoidHandStrike* Hand = GetWorld()->SpawnActor<AVoidHandStrike>(HandClass, Spot, Facing, Params))
	{
		Struck.Add(Character, Hand);
		Hand->StrikeOnServer(Character, bKillOutright);
	}
	else
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[EdgeField][Server] Could not spawn the void hand for %s"), *Character->GetName());
	}
}

void AEdgeFieldDeathZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLocalWind();
	if (!HasAuthority()) return;

	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Character = *It;
		if (!IsCountable(Character))
		{
			EdgeDwell.Remove(Character);
			Warned.Remove(Character);
			continue;
		}
		if (Struck.Contains(Character)) continue;

		float& Dwell = EdgeDwell.FindOrAdd(Character);
		const float WarnAt = FMath::Max(0.0f, EdgeDwellTime - WarningLeadTime);
		if (IsInsidePlayArea(Character->GetActorLocation()))
		{
			Dwell = bResetOnReturn ? 0.0f : FMath::Max(0.0f, Dwell - DeltaSeconds * ReturnDrainRate);
			// Walking back in earns the warning again on the next trip out.
			if (Dwell < WarnAt) Warned.Remove(Character);
			continue;
		}

		Dwell += DeltaSeconds;
		if (Dwell >= WarnAt && !Warned.Contains(Character))
		{
			Warned.Add(Character);
			MulticastWarningCry(Character->GetActorLocation());
			UE_LOG(LogDimhallow, Log, TEXT("[EdgeField][Server] Warning cry for %s, %.1f s left"),
				*Character->GetName(), EdgeDwellTime - Dwell);
		}
		if (Dwell < EdgeDwellTime) continue;

		UE_LOG(LogDimhallow, Log, TEXT("[EdgeField][Server] %s stayed in the edge field for %.1f s"), *Character->GetName(), Dwell);
		Dwell = 0.0f;
		Warned.Remove(Character);
		StrikeOnServer(Character);
	}

	// Drop players who left the game so the maps do not grow over a long round.
	for (auto It = EdgeDwell.CreateIterator(); It; ++It) { if (!It.Key().IsValid()) It.RemoveCurrent(); }
	// A hand that has gone back up frees its player to be struck again: they may have come back to life at the church altar.
	for (auto It = Struck.CreateIterator(); It; ++It) { if (!It.Key().IsValid() || !It.Value().IsValid()) It.RemoveCurrent(); }
	for (auto It = Warned.CreateIterator(); It; ++It) { if (!It->IsValid()) It.RemoveCurrent(); }
}
