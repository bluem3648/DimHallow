#include "EncounterDirector.h"

#include "MonsterBase.h"
#include "LightSourceSubsystem.h"
#include "gogameso.h"
#include "gogamesoCharacter.h"

#include "AIController.h"
#include "Camera/CameraActor.h"
#include "Components/SceneComponent.h"
#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

AEncounterDirector::AEncounterDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	// a root so the director can be placed and moved in a level: the grid is built around where it stands
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AEncounterDirector::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		StartHarness();

		if (StartingDummies > 0)
		{
			SpawnDummies(StartingDummies);
		}
	}
}

void AEncounterDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// hand the monsters back their own wandering before going away
	for (const FEncounterMonsterState& State : MonsterStates)
	{
		if (AMonsterBase* Monster = State.Monster.Get())
		{
			Monster->ClearWanderAnchor();
		}
	}

	ClearDummies();
	SetTopDownView(false);

	Super::EndPlay(EndPlayReason);
}

void AEncounterDirector::StartHarness()
{
	Zones.BuildGrid(GetActorLocation(), GridColumns, GridRows, ZoneSize);
	MonsterStates.Reset();
	PlayerStates.Reset();
	RefreshTracking();

	UE_LOG(Loggogameso, Log, TEXT("[Encounter] harness started: %d zones of %.0f cm, %d monsters"), Zones.Num(), ZoneSize, MonsterStates.Num());
}

void AEncounterDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority() && Zones.IsBuilt())
	{
		UpdateAccumulator += DeltaTime;

		if (UpdateAccumulator >= UpdateInterval)
		{
			RefreshTracking();
			UpdateRoaming(UpdateAccumulator);
			UpdateDummies();
			UpdateEncounters(UpdateAccumulator);
			UpdateAccumulator = 0.0f;
		}
	}

	// the player controller is not there yet when the director's BeginPlay runs, so wait for it
	if (bTopDownOnStart && !bTopDownApplied && GetWorld()->GetFirstPlayerController())
	{
		SetTopDownView(true, TopDownWidthMetres);
		bTopDownApplied = true;
	}

	if (bShowDebug)
	{
		DrawDebugView();
	}
}

// ---------------------------------------------------------------------------- tracking

FEncounterMonsterState& AEncounterDirector::FindOrAddMonster(AMonsterBase* Monster)
{
	for (FEncounterMonsterState& State : MonsterStates)
	{
		if (State.Monster.Get() == Monster)
		{
			return State;
		}
	}

	FEncounterMonsterState& State = MonsterStates.AddDefaulted_GetRef();
	State.Monster = Monster;
	State.Anchor = Monster->GetActorLocation();
	State.ZoneIndex = Zones.FindZone(State.Anchor);
	State.DwellEndTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(DwellTime.X, DwellTime.Y);

	return State;
}

FEncounterPlayerState& AEncounterDirector::FindOrAddPlayer(AgogamesoCharacter* Player)
{
	for (FEncounterPlayerState& State : PlayerStates)
	{
		if (State.Player.Get() == Player)
		{
			return State;
		}
	}

	FEncounterPlayerState& State = PlayerStates.AddDefaulted_GetRef();
	State.Player = Player;
	State.LastEncounterTime = GetWorld()->GetTimeSeconds();

	return State;
}

void AEncounterDirector::RefreshTracking()
{
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
	{
		FindOrAddMonster(*It);
	}

	for (TActorIterator<AgogamesoCharacter> It(GetWorld()); It; ++It)
	{
		FindOrAddPlayer(*It);
	}

	MonsterStates.RemoveAll([](const FEncounterMonsterState& State) { return !State.Monster.IsValid(); });
	PlayerStates.RemoveAll([](const FEncounterPlayerState& State) { return !State.Player.IsValid(); });
}

// ---------------------------------------------------------------------------- roaming

void AEncounterDirector::PickNextZone(FEncounterMonsterState& State)
{
	const FEncounterZone* Zone = Zones.GetZone(State.ZoneIndex);

	if (!Zone || Zone->Neighbours.Num() == 0)
	{
		return;
	}

	// steering will bend these odds toward the players later; for now every way out is as likely
	TArray<int32> Candidates;
	Candidates.Reserve(Zone->Neighbours.Num());

	for (const int32 Neighbour : Zone->Neighbours)
	{
		if (Neighbour != State.PreviousZone)
		{
			Candidates.Add(Neighbour);
		}
	}

	// a dead end leaves only the way we came
	if (Candidates.Num() == 0)
	{
		Candidates = Zone->Neighbours;
	}

	State.TravelZone = Candidates[FMath::RandHelper(Candidates.Num())];
}

void AEncounterDirector::UpdateRoaming(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());

	for (FEncounterMonsterState& State : MonsterStates)
	{
		AMonsterBase* Monster = State.Monster.Get();

		if (!Monster)
		{
			continue;
		}

		// chasing, fleeing, hanging from a tree, carrying someone: the monster's own logic owns it
		if (!Monster->CanRoam())
		{
			if (State.bAnchored)
			{
				Monster->ClearWanderAnchor();
				State.bAnchored = false;
			}

			// it may have ended up somewhere else entirely, so start again from where it stands
			State.Anchor = Monster->GetActorLocation();
			State.ZoneIndex = Zones.FindZone(State.Anchor);
			State.TravelZone = INDEX_NONE;
			State.PreviousZone = INDEX_NONE;
			State.DwellEndTime = Now + FMath::FRandRange(DwellTime.X, DwellTime.Y);
			continue;
		}

		if (!Zones.IsValidZone(State.ZoneIndex))
		{
			State.ZoneIndex = Zones.FindZone(Monster->GetActorLocation());
			State.Anchor = Monster->GetActorLocation();
		}

		if (State.TravelZone == INDEX_NONE && Now >= State.DwellEndTime)
		{
			PickNextZone(State);
		}

		if (const FEncounterZone* Target = Zones.GetZone(State.TravelZone))
		{
			// the anchor slides over; the monster keeps wandering and only its average position moves
			const FVector Goal(Target->Centre.X, Target->Centre.Y, State.Anchor.Z);
			const FVector Step = (Goal - State.Anchor).GetSafeNormal2D() * TravelSpeed * DeltaTime;

			State.Anchor += Step;

			if (FVector::Dist2D(State.Anchor, Goal) <= ArriveDistance)
			{
				State.Anchor = Goal;
				State.PreviousZone = State.ZoneIndex;
				State.ZoneIndex = State.TravelZone;
				State.TravelZone = INDEX_NONE;
				State.DwellEndTime = Now + FMath::FRandRange(DwellTime.X, DwellTime.Y);
			}
		}

		// keep the anchor somewhere the monster can actually stand
		if (NavSystem && AnchorProjectReach > 0.0f)
		{
			FNavLocation Projected;

			if (NavSystem->ProjectPointToNavigation(State.Anchor, Projected, FVector(AnchorProjectReach, AnchorProjectReach, AnchorProjectReach)))
			{
				State.Anchor = Projected.Location;
			}
		}

		Monster->SetWanderAnchor(State.Anchor);
		State.bAnchored = true;
	}
}

// ---------------------------------------------------------------------------- encounters

bool AEncounterDirector::CanSeeMonster(const AgogamesoCharacter* Player, const AMonsterBase* Monster) const
{
	FVector Eyes;
	FRotator View;
	Player->GetActorEyesViewPoint(Eyes, View);

	const FVector Target = Monster->GetActorLocation();
	const FVector ToTarget = Target - Eyes;
	const float Distance = ToTarget.Size();

	if (Distance > SightRange || Distance <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	if (FVector::DotProduct(View.Vector(), ToTarget / Distance) < FMath::Cos(FMath::DegreesToRadians(SightHalfAngle)))
	{
		return false;
	}

	if (bRequireLight)
	{
		// hunting monsters light themselves up with glowing eyes, so they read in the dark
		const EMonsterState State = Monster->GetState();
		const bool bGlowing = State == EMonsterState::Chase || State == EMonsterState::Attack || State == EMonsterState::Alert;

		if (!bGlowing)
		{
			const ULightSourceSubsystem* Lights = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

			if (!Lights || !Lights->IsPointLit(Target, Monster))
			{
				return false;
			}
		}
	}

	// trees and walls in the way mean nothing was seen
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EncounterSight), false);
	Query.AddIgnoredActor(Player);
	Query.AddIgnoredActor(Monster);

	return !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Target, ECC_Visibility, Query);
}

void AEncounterDirector::UpdateEncounters(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();

	for (FEncounterPlayerState& PlayerState : PlayerStates)
	{
		AgogamesoCharacter* Player = PlayerState.Player.Get();

		if (!Player || Player->IsDowned() || Player->IsDead())
		{
			// a player who can do nothing is not kept waiting: the clock stops instead of running up
			if (Player)
			{
				PlayerState.LastEncounterTime = Now;
			}

			continue;
		}

		for (const FEncounterMonsterState& MonsterState : MonsterStates)
		{
			AMonsterBase* Monster = MonsterState.Monster.Get();

			if (!Monster)
			{
				continue;
			}

			float& Exposure = PlayerState.Exposure.FindOrAdd(Monster);

			if (CanSeeMonster(Player, Monster))
			{
				Exposure += DeltaTime;
			}
			else
			{
				// seen through gaps in the trees still adds up, so this drains rather than resets
				Exposure = FMath::Max(Exposure - DeltaTime * ExposureForgetRate, 0.0f);
				continue;
			}

			if (Exposure < ExposureTime)
			{
				continue;
			}

			Exposure = 0.0f;

			const float* LastSeen = PlayerState.LastSeenTime.Find(Monster);

			if (LastSeen && Now - *LastSeen < SameMonsterCooldown)
			{
				continue;
			}

			PlayerState.LastSeenTime.Add(Monster, Now);
			PlayerState.LastEncounterTime = Now;
			++PlayerState.EncounterCount;

			UE_LOG(Loggogameso, Log, TEXT("[Encounter] %s saw %s (%.0f m away), encounter %d"),
				*Player->GetName(), *Monster->GetClass()->GetName(),
				FVector::Dist(Player->GetActorLocation(), Monster->GetActorLocation()) / 100.0f,
				PlayerState.EncounterCount);
		}
	}
}

// ---------------------------------------------------------------------------- dummies

void AEncounterDirector::UpdateDummies()
{
	UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());

	if (!NavSystem)
	{
		return;
	}

	for (const TWeakObjectPtr<AgogamesoCharacter>& Entry : Dummies)
	{
		AgogamesoCharacter* Dummy = Entry.Get();
		AAIController* AI = Dummy ? Cast<AAIController>(Dummy->GetController()) : nullptr;

		if (!AI || AI->GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			continue;
		}

		// somewhere across the map, so a dummy keeps travelling instead of circling one spot
		FNavLocation Goal;

		if (NavSystem->GetRandomReachablePointInRadius(Dummy->GetActorLocation(), ZoneSize * 3.0f, Goal))
		{
			AI->MoveToLocation(Goal.Location, 200.0f);
		}
	}
}

void AEncounterDirector::SpawnDummies(int32 Count)
{
	ClearDummies();

	UClass* SpawnClass = DummyClass.Get();

	if (!SpawnClass)
	{
		// no class set: use whatever the real players use, so monsters treat dummies the same
		if (const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
		{
			SpawnClass = GameMode->DefaultPawnClass;
		}
	}

	if (!SpawnClass || !SpawnClass->IsChildOf(AgogamesoCharacter::StaticClass()))
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Encounter] no dummy class to spawn. Set DummyClass on the director"));
		return;
	}

	UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());

	for (int32 Index = 0; Index < Count; ++Index)
	{
		// spread them over the zones so they do not all start together
		const FEncounterZone* Zone = Zones.GetZone(Zones.Num() > 0 ? (Index * FMath::Max(Zones.Num() / FMath::Max(Count, 1), 1)) % Zones.Num() : INDEX_NONE);
		FVector Where = Zone ? Zone->Centre : GetActorLocation();

		if (NavSystem)
		{
			FNavLocation Projected;

			if (NavSystem->ProjectPointToNavigation(Where, Projected, FVector(ZoneSize * 0.5f)))
			{
				Where = Projected.Location;
			}
		}

		Where.Z += 100.0f;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		AgogamesoCharacter* Dummy = GetWorld()->SpawnActor<AgogamesoCharacter>(SpawnClass, Where, FRotator::ZeroRotator, Params);

		if (!Dummy)
		{
			continue;
		}

#if WITH_EDITOR
		Dummy->SetActorLabel(FString::Printf(TEXT("EncounterDummy_%d"), Index));
#endif

		// an AI controller so the dummy walks the navigation mesh like a player crossing the map
		AAIController* AI = GetWorld()->SpawnActor<AAIController>(AAIController::StaticClass(), Where, FRotator::ZeroRotator);

		if (AI)
		{
			AI->Possess(Dummy);
		}

		Dummies.Add(Dummy);
	}

	UE_LOG(Loggogameso, Log, TEXT("[Encounter] %d dummies spawned"), Dummies.Num());
}

void AEncounterDirector::ClearDummies()
{
	for (const TWeakObjectPtr<AgogamesoCharacter>& Dummy : Dummies)
	{
		if (AgogamesoCharacter* Character = Dummy.Get())
		{
			if (AController* Controller = Character->GetController())
			{
				Controller->Destroy();
			}

			Character->Destroy();
		}
	}

	Dummies.Reset();
}

// ---------------------------------------------------------------------------- view from above

void AEncounterDirector::SetTopDownView(bool bEnable, float WidthMetres)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();

	if (!PC)
	{
		return;
	}

	if (!bEnable)
	{
		PC->SetViewTargetWithBlend(PC->GetPawn() ? Cast<AActor>(PC->GetPawn()) : Cast<AActor>(PC), 0.3f);

		if (ACameraActor* Camera = TopDownCamera.Get())
		{
			Camera->Destroy();
		}

		TopDownCamera = nullptr;
		return;
	}

	ACameraActor* Camera = TopDownCamera.Get();

	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>();
		TopDownCamera = Camera;
	}

	if (!Camera)
	{
		return;
	}

	// straight down, orthographic, so distances on screen are distances in the world
	Camera->SetActorLocationAndRotation(GetActorLocation() + FVector(0.0f, 0.0f, 50000.0f), FRotator(-90.0f, 0.0f, 0.0f));

	if (UCameraComponent* CameraComponent = Camera->GetCameraComponent())
	{
		CameraComponent->SetProjectionMode(ECameraProjectionMode::Orthographic);
		CameraComponent->SetOrthoWidth(FMath::Max(WidthMetres, 10.0f) * 100.0f);
		CameraComponent->SetConstraintAspectRatio(false);
	}

	PC->SetViewTargetWithBlend(Camera, 0.3f);
}

// ---------------------------------------------------------------------------- debug view

void AEncounterDirector::DrawDebugView() const
{
	const UWorld* World = GetWorld();
	const float Half = SquareSize * 0.5f;
	const FVector Lift(0.0f, 0.0f, DrawHeight);

	const float Border = FMath::Max(GridLineWidth, 1.0f) * 0.5f;
	const FColor BorderColour(150, 150, 160);

	for (const FEncounterZone& Zone : Zones.GetZones())
	{
		// strips rather than debug lines: from this height a one pixel line disappears into the ground
		const FVector Centre = Zone.Centre + Lift;

		DrawDebugSolidBox(World, Centre + FVector(Zone.HalfSize.X, 0.0f, 0.0f), FVector(Border, Zone.HalfSize.Y, 5.0f), BorderColour, false, -1.0f, 0);
		DrawDebugSolidBox(World, Centre - FVector(Zone.HalfSize.X, 0.0f, 0.0f), FVector(Border, Zone.HalfSize.Y, 5.0f), BorderColour, false, -1.0f, 0);
		DrawDebugSolidBox(World, Centre + FVector(0.0f, Zone.HalfSize.Y, 0.0f), FVector(Zone.HalfSize.X, Border, 5.0f), BorderColour, false, -1.0f, 0);
		DrawDebugSolidBox(World, Centre - FVector(0.0f, Zone.HalfSize.Y, 0.0f), FVector(Zone.HalfSize.X, Border, 5.0f), BorderColour, false, -1.0f, 0);

		if (bShowLabels)
		{
			DrawDebugString(World, Centre, Zone.Label, nullptr, FColor(110, 110, 110), 0.0f, false, 1.5f);
		}
	}

	for (const FEncounterMonsterState& State : MonsterStates)
	{
		const AMonsterBase* Monster = State.Monster.Get();

		if (!Monster)
		{
			continue;
		}

		// red, brighter the more dangerous the state
		const EMonsterState MonsterState = Monster->GetState();
		FColor Colour(140, 30, 30);

		switch (MonsterState)
		{
		case EMonsterState::Chase:  Colour = FColor(255, 60, 60); break;
		case EMonsterState::Attack: Colour = FColor(255, 150, 60); break;
		case EMonsterState::Alert:  Colour = FColor(220, 120, 40); break;
		case EMonsterState::Flee:   Colour = FColor(120, 60, 160); break;
		default: break;
		}

		DrawDebugSolidBox(World, Monster->GetActorLocation() + Lift, FVector(Half, Half, 10.0f), Colour, false, -1.0f, 0);

		// where it is heading: body to anchor, anchor to the zone it is drifting into
		if (State.bAnchored)
		{
			DrawDebugLine(World, Monster->GetActorLocation() + Lift, State.Anchor + Lift, FColor(90, 90, 90), false, -1.0f, 0, 8.0f);

			// the anchor itself: this little square is what travel actually is
			DrawDebugSolidBox(World, State.Anchor + Lift, FVector(Half * 0.35f, Half * 0.35f, 8.0f), FColor(200, 160, 90), false, -1.0f, 0);

			if (const FEncounterZone* Target = Zones.GetZone(State.TravelZone))
			{
				DrawDebugLine(World, State.Anchor + Lift, Target->Centre + Lift, FColor(200, 120, 60), false, -1.0f, 0, 10.0f);
			}
		}
	}

	for (const FEncounterPlayerState& State : PlayerStates)
	{
		const AgogamesoCharacter* Player = State.Player.Get();

		if (!Player)
		{
			continue;
		}

		DrawDebugSolidBox(World, Player->GetActorLocation() + Lift, FVector(Half, Half, 10.0f), FColor(60, 120, 255), false, -1.0f, 0);

		// the view used for sighting, so it is clear why something did or did not count
		FVector Eyes;
		FRotator View;
		Player->GetActorEyesViewPoint(Eyes, View);
		DrawDebugCone(World, Player->GetActorLocation() + Lift, View.Vector(), SightRange,
			FMath::DegreesToRadians(SightHalfAngle), FMath::DegreesToRadians(5.0f), 12, FColor(40, 80, 160), false, -1.0f, 0, 6.0f);
	}

	if (!bShowLabels || !GEngine)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	int32 Key = 7700;

	GEngine->AddOnScreenDebugMessage(Key++, UpdateInterval * 2.0f, FColor::White,
		FString::Printf(TEXT("[Encounter] zones %d  monsters %d  players %d"), Zones.Num(), MonsterStates.Num(), PlayerStates.Num()));

	for (const FEncounterPlayerState& State : PlayerStates)
	{
		const AgogamesoCharacter* Player = State.Player.Get();

		if (!Player)
		{
			continue;
		}

		GEngine->AddOnScreenDebugMessage(Key++, UpdateInterval * 2.0f, FColor(120, 180, 255),
			FString::Printf(TEXT("  %s  zone %d  since last encounter %.0f s  encounters %d"),
				*Player->GetName(), Zones.FindZone(Player->GetActorLocation()),
				State.LastEncounterTime >= 0.0f ? Now - State.LastEncounterTime : 0.0f, State.EncounterCount));
	}
}
