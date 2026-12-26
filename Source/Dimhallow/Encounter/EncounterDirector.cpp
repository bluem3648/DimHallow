#include "EncounterDirector.h"
#include "MonsterManager.h"

#include "ItemBase.h"
#include "LightSourceComponent.h"
#include "LightSourceSubsystem.h"
#include "MapGenDirector.h"
#include "MonsterBase.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"

#include "AIController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeProxy.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

AEncounterDirector::AEncounterDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	// a root so the director can be placed in a level: the play area is measured from where it stands
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AEncounterDirector::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		StartDirecting();

		if (StartingDummies > 0)
		{
			SpawnDummies(StartingDummies);
		}
	}
}

void AEncounterDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		ReportRound();

		// the round carries on without the director, so hand the monsters their own wandering back
		for (const FEncounterMonsterState& State : MonsterStates)
		{
			if (AMonsterBase* Monster = State.Monster.Get())
			{
				Monster->ClearWanderAnchor();
			}
		}
	}

	ClearDummies();
	SetTopDownView(false);

	Super::EndPlay(EndPlayReason);
}

const UMonsterManager& AEncounterDirector::Tuning() const
{
	return Manager ? *Manager : *UMonsterManager::Get();
}

bool AEncounterDirector::IsSpawning() const
{
	return SpawningOverride.Get(Tuning().bSpawning);
}

bool AEncounterDirector::IsForwardArc() const
{
	return ForwardArcOverride.Get(Tuning().bForwardArc);
}

float AEncounterDirector::GetForwardArcHalfAngle() const
{
	return ForwardArcHalfAngleOverride.Get(Tuning().ForwardArcHalfAngle);
}

int32 AEncounterDirector::GetCap() const
{
	return CapOverride.Get(Tuning().MonsterCap);
}

int32 AEncounterDirector::CountTowardCap() const
{
	int32 Count = 0;
	for (const FEncounterMonsterState& State : MonsterStates)
	{
		if (const AMonsterBase* Monster = State.Monster.Get(); !Monster || Monster->CountsTowardCap()) ++Count;
	}
	return Count;
}

void AEncounterDirector::StartDirecting()
{
	// held for the round so it is never collected halfway, and read live so edits show up at once
	Manager = UMonsterManager::Get();

	Zones.BuildGrid(GetActorLocation(), GridColumns, GridRows, ZoneSize);

	MonsterStates.Reset();
	PlayerStates.Reset();
	Groups.Reset();
	RefreshTracking();

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] directing: cap %d, ring %.0f~%.0f m, drought %.0f s, %d monsters already here"),
		GetCap(), Tuning().SpawnRange.X / 100.0f, Tuning().SpawnRange.Y / 100.0f, Tuning().DroughtTime, MonsterStates.Num());

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] ring is %s"), IsForwardArc()
		? *FString::Printf(TEXT("the forward arc, half angle %.0f deg"), GetForwardArcHalfAngle())
		: TEXT("the whole way round"));
}

void AEncounterDirector::SetPlayArea(const FVector2D& HalfSize)
{
	PlayAreaHalfSize = FVector2D(FMath::Max(HalfSize.X, 0.0f), FMath::Max(HalfSize.Y, 0.0f));
}

void AEncounterDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority())
	{
		// 9절: sighting is cheap and has to be responsive, everything else is measured in minutes
		SightAccumulator += DeltaTime;

		if (SightAccumulator >= SightInterval)
		{
			RefreshTracking();
			UpdateEncounters(SightAccumulator);
			UpdateLinger();
			SightAccumulator = 0.0f;
		}

		OperateAccumulator += DeltaTime;

		if (OperateAccumulator >= OperateInterval)
		{
			BuildGroups();
			UpdateSpawning();
			UpdateNavigationSleep();
			UpdateDummies();
			OperateAccumulator = 0.0f;
		}
	}

	// the player controller is not there yet when the director's BeginPlay runs, so wait for it
	if (bTopDownOnStart && !bTopDownApplied && GetWorld()->GetFirstPlayerController())
	{
		SetTopDownView(true, TopDownWidthMetres);
		bTopDownApplied = true;
	}

#if !UE_BUILD_SHIPPING
	if (bShowDebug)
	{
		DrawDebugView();
	}
#endif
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
	State.ArrivedTime = GetWorld()->GetTimeSeconds();

	// pinned where it is, once, and never moved again. Without this a monster random walks away
	// from the place players remember it being, which is the continuity the design is for (10절)
	Monster->SetWanderAnchor(State.Anchor);

	return State;
}

FEncounterMonsterState* AEncounterDirector::FindMonster(const AMonsterBase* Monster)
{
	for (FEncounterMonsterState& State : MonsterStates)
	{
		if (State.Monster.Get() == Monster)
		{
			return &State;
		}
	}

	return nullptr;
}

FEncounterPlayerState& AEncounterDirector::FindOrAddPlayer(ADimhallowCharacter* Player)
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

	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		FindOrAddPlayer(*It);
	}

	MonsterStates.RemoveAll([](const FEncounterMonsterState& State) { return !State.Monster.IsValid(); });
	PlayerStates.RemoveAll([](const FEncounterPlayerState& State) { return !State.Player.IsValid(); });

	// monsters are removed and replaced all round, so the per monster books would grow forever
	for (FEncounterPlayerState& State : PlayerStates)
	{
		for (auto It = State.Exposure.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid()) It.RemoveCurrent();
		}

		for (auto It = State.LastSeenTime.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid()) It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------- encounters

bool AEncounterDirector::CanSeeMonster(const ADimhallowCharacter* Player, const AMonsterBase* Monster) const
{
	FVector Eyes;
	FRotator View;
	Player->GetActorEyesViewPoint(Eyes, View);

	const FVector Target = Monster->GetActorLocation();
	const FVector ToTarget = Target - Eyes;
	const float Distance = ToTarget.Size();

	if (Distance > Tuning().SightRange || Distance <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	if (FVector::DotProduct(View.Vector(), ToTarget / Distance) < FMath::Cos(FMath::DegreesToRadians(Tuning().SightHalfAngle)))
	{
		return false;
	}

	if (Tuning().bRequireLight)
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

void AEncounterDirector::RecordEncounter(FEncounterPlayerState& Seer, AMonsterBase* Monster, float Now)
{
	const float* LastSeen = Seer.LastSeenTime.Find(Monster);

	if (LastSeen && Now - *LastSeen < Tuning().SameMonsterCooldown)
	{
		return;
	}

	Seer.LastSeenTime.Add(Monster, Now);
	++Seer.EncounterCount;

	// 원칙 2: the group met it, not one person. Everybody standing with them has had the scare,
	// so the whole cluster's clock goes back to zero
	if (Groups.IsValidIndex(Seer.GroupIndex))
	{
		for (const int32 Member : Groups[Seer.GroupIndex].Members)
		{
			if (PlayerStates.IsValidIndex(Member))
			{
				PlayerStates[Member].LastEncounterTime = Now;
			}
		}
	}
	else
	{
		Seer.LastEncounterTime = Now;
	}

	// residency is owed from here. It starts where the monster ends up once it is free again,
	// because what players remember is the place they shook it off, not where they spotted it
	if (FEncounterMonsterState* State = FindMonster(Monster))
	{
		State->bLingerPending = true;
	}

	const ADimhallowCharacter* Player = Seer.Player.Get();

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] %s met %s (%.0f m), encounter %d for them"),
		Player ? *Player->GetName() : TEXT("someone"), *Monster->GetClass()->GetName(),
		Player ? FVector::Dist(Player->GetActorLocation(), Monster->GetActorLocation()) / 100.0f : 0.0f,
		Seer.EncounterCount);
}

void AEncounterDirector::UpdateEncounters(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();

	for (FEncounterPlayerState& PlayerState : PlayerStates)
	{
		ADimhallowCharacter* Player = PlayerState.Player.Get();

		if (!Player)
		{
			continue;
		}

		// where they have been going, smoothed, for the forward arc toggle. Their travel rather
		// than their gaze: the flashlight sweeps about constantly and says nothing about intent
		const FVector Where = Player->GetActorLocation();

		if (PlayerState.bHasLastLocation)
		{
			const FVector Step = (Where - PlayerState.LastLocation) * FVector(1.0f, 1.0f, 0.0f);

			if (Step.SizeSquared() > FMath::Square(5.0f))
			{
				PlayerState.Heading = (PlayerState.Heading * 0.8f + Step.GetSafeNormal() * 0.2f).GetSafeNormal();
			}
		}

		PlayerState.LastLocation = Where;
		PlayerState.bHasLastLocation = true;

		// 5절: the clock stops while they can do nothing. Stopped, not reset — a reset would hand
		// somebody who just woke up a free stretch of quiet
		AActor* Captor = Player->GetCaptor();

		if (Player->IsDowned() || Player->IsDead() || Captor)
		{
			if (PlayerState.LastEncounterTime >= 0.0f)
			{
				PlayerState.LastEncounterTime += DeltaTime;
			}

			// being carried off by something is meeting it
			if (AMonsterBase* CaptorMonster = Cast<AMonsterBase>(Captor))
			{
				RecordEncounter(PlayerState, CaptorMonster, Now);
			}

			continue;
		}

		PlayerState.LongestGap = FMath::Max(PlayerState.LongestGap, Now - PlayerState.LastEncounterTime);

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
				Exposure = FMath::Max(Exposure - DeltaTime * Tuning().ExposureForgetRate, 0.0f);
				continue;
			}

			if (Exposure < Tuning().ExposureTime)
			{
				continue;
			}

			Exposure = 0.0f;
			RecordEncounter(PlayerState, Monster, Now);
		}
	}
}

void AEncounterDirector::UpdateLinger()
{
	const float Now = GetWorld()->GetTimeSeconds();

	for (FEncounterMonsterState& State : MonsterStates)
	{
		AMonsterBase* Monster = State.Monster.Get();

		if (!Monster || !State.bLingerPending || !Monster->CanRoam())
		{
			continue;
		}

		// a chase is the encounter carrying on, so the window opens where the chase ended
		State.bLingerPending = false;
		State.LingerUntil = Now + FMath::FRandRange(Tuning().LingerTime.X, Tuning().LingerTime.Y);
		State.Anchor = Monster->GetActorLocation();
		Monster->SetWanderAnchor(State.Anchor);
		++LingersStarted;
	}
}

// ---------------------------------------------------------------------------- groups

void AEncounterDirector::BuildGroups()
{
	Groups.Reset();

	const float Now = GetWorld()->GetTimeSeconds();
	const float JoinSq = FMath::Square(Tuning().GroupDistance);

	TArray<int32> Pending;

	for (int32 Index = 0; Index < PlayerStates.Num(); ++Index)
	{
		PlayerStates[Index].GroupIndex = INDEX_NONE;

		const ADimhallowCharacter* Player = PlayerStates[Index].Player.Get();

		if (Player && !Player->IsDead())
		{
			Pending.Add(Index);
		}
	}

	// plain flood fill. No hysteresis: a group only decides where the ring is centred, so flipping
	// between one group and two at the boundary just wobbles that point a little
	while (Pending.Num() > 0)
	{
		const int32 GroupIndex = Groups.Num();
		FEncounterGroup& Group = Groups.AddDefaulted_GetRef();

		TArray<int32> Frontier;
		Frontier.Add(Pending[Pending.Num() - 1]);
		Pending.RemoveAt(Pending.Num() - 1);

		while (Frontier.Num() > 0)
		{
			const int32 Member = Frontier[Frontier.Num() - 1];
			Frontier.RemoveAt(Frontier.Num() - 1);

			Group.Members.Add(Member);
			PlayerStates[Member].GroupIndex = GroupIndex;

			const ADimhallowCharacter* Here = PlayerStates[Member].Player.Get();

			if (!Here)
			{
				continue;
			}

			for (int32 Slot = Pending.Num() - 1; Slot >= 0; --Slot)
			{
				const ADimhallowCharacter* Other = PlayerStates[Pending[Slot]].Player.Get();

				if (Other && FVector::DistSquared2D(Here->GetActorLocation(), Other->GetActorLocation()) <= JoinSq)
				{
					Frontier.Add(Pending[Slot]);
					Pending.RemoveAtSwap(Slot);
				}
			}
		}

		FVector Sum = FVector::ZeroVector;
		FVector Heading = FVector::ZeroVector;
		float Latest = -1.0f;

		for (const int32 Member : Group.Members)
		{
			const FEncounterPlayerState& State = PlayerStates[Member];

			if (const ADimhallowCharacter* Player = State.Player.Get())
			{
				Sum += Player->GetActorLocation();
			}

			Heading += State.Heading;
			Latest = FMath::Max(Latest, State.LastEncounterTime);
		}

		Group.Centre = Sum / FMath::Max(Group.Members.Num(), 1);
		Group.Heading = Heading.GetSafeNormal2D();

		// 5절: the MOST RECENT encounter in the group, not the hungriest member. Taking the
		// hungriest would make a starved player joining a group that just had its scare trigger a
		// spawn on the spot, which is "more people, more monsters" — exactly what 원칙 3 forbids
		Group.Drought = Latest >= 0.0f ? Now - Latest : Now;
		Group.Nearby = CountMonstersNear(Group.Centre, Tuning().DensityRange);
	}
}

// ---------------------------------------------------------------------------- the ring

void AEncounterDirector::UpdateSpawning()
{
	if (!IsSpawning())
	{
		return;
	}

	const float Ramp = FMath::Max(Tuning().DroughtFullTime - Tuning().DroughtTime, KINDA_SMALL_NUMBER);

	for (const FEncounterGroup& Group : Groups)
	{
		if (Group.Members.Num() == 0 || Group.Drought < Tuning().DroughtTime)
		{
			continue;
		}

		// 7절: how much crowding they will put up with grows with the drought, so a group that
		// keeps walking past monsters is delayed rather than cut off
		const float Alpha = FMath::Clamp((Group.Drought - Tuning().DroughtTime) / Ramp, 0.0f, 1.0f);
		const int32 Allowance = FMath::RoundToInt(FMath::Lerp(Tuning().DensityAllowance.X, Tuning().DensityAllowance.Y, Alpha));

		if (Group.Nearby >= Allowance)
		{
			continue;
		}

		const TSubclassOf<AMonsterBase> Kind = PickMonsterClass();

		if (!Kind)
		{
			continue;
		}

		AMonsterBase* Default = Kind->GetDefaultObject<AMonsterBase>();
		const UCapsuleComponent* Capsule = Default ? Default->GetCapsuleComponent() : nullptr;

		if (!Capsule)
		{
			continue;
		}

		const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		const float Radius = Capsule->GetScaledCapsuleRadius();

		FVector Where;

		if (!FindSpawnPoint(Group, Where, HalfHeight, Radius))
		{
			// 원칙 5: nowhere it could appear unseen, so it does not appear. Late beats caught
			++SkippedNoSpot;
			continue;
		}

		// 9절: room is checked BEFORE placing. The population only grows by placing, so the cap
		// can only be broken here — checking first means it never is, and no second pass is needed
		int32 Doomed = INDEX_NONE;

		if (CountTowardCap() >= GetCap())
		{
			Doomed = FindMonsterToRemove();

			if (Doomed == INDEX_NONE)
			{
				++SkippedNoRoom;
				continue;
			}
		}

		if (Doomed != INDEX_NONE)
		{
			AMonsterBase* Going = MonsterStates[Doomed].Monster.Get();

			UE_LOG(LogDimhallow, Log, TEXT("[Encounter] removing %s, %.0f m from the nearest player"),
				Going ? *Going->GetClass()->GetName() : TEXT("a monster"),
				Going ? DistanceToNearestPlayer(Going->GetActorLocation()) / 100.0f : 0.0f);

			if (Going)
			{
				Going->Destroy();
			}

			MonsterStates.RemoveAt(Doomed);
			++Removals;
		}

		if (PlaceMonster(Where, Kind))
		{
			++RingSpawns;
		}
	}
}

void AEncounterDirector::UpdateNavigationSleep()
{
	NavSleeping = 0;

	for (const FEncounterMonsterState& State : MonsterStates)
	{
		AMonsterBase* Monster = State.Monster.Get();

		if (!Monster)
		{
			continue;
		}

		// busy monsters are always near somebody, and their gimmick may need to walk
		if (!Tuning().bSleepDistantNavigation || !Monster->CanSleepNavigation())
		{
			Monster->SetNavigationBuilding(true);
			continue;
		}

		const float Distance = DistanceToNearestPlayer(Monster->GetActorLocation());

		// two thresholds, so a player walking along the edge does not rebuild the tiles every cycle
		if (Distance > Tuning().NavSleepDistance)
		{
			Monster->SetNavigationBuilding(false);
		}
		else if (Distance < Tuning().NavWakeDistance)
		{
			Monster->SetNavigationBuilding(true);
		}

		if (!Monster->IsNavigationBuilding())
		{
			++NavSleeping;
		}
	}
}

bool AEncounterDirector::FindSpawnPoint(const FEncounterGroup& Group, FVector& OutLocation, float HalfHeight, float Radius) const
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	const FVector Area = GetActorLocation();
	const bool bArc = IsForwardArc() && !Group.Heading.IsNearlyZero();
	const float ArcHalf = FMath::DegreesToRadians(GetForwardArcHalfAngle());
	const float Base = bArc ? FMath::Atan2(Group.Heading.Y, Group.Heading.X) : 0.0f;

	const float Near = FMath::Min(Tuning().SpawnRange.X, Tuning().SpawnRange.Y);
	const float Far = FMath::Max(Tuning().SpawnRange.X, Tuning().SpawnRange.Y);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(EncounterSpawnPoint), false, this);
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);

	for (int32 Try = 0; Try < Tuning().SpawnTries; ++Try)
	{
		const float Angle = bArc ? Base + FMath::FRandRange(-ArcHalf, ArcHalf) : FMath::FRandRange(0.0f, 2.0f * PI);
		const FVector Flat = Group.Centre + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(Near, Far);

		// cheap checks first: inside the area monsters are allowed in, and nobody close enough to
		// sense it arriving. The second one is also why the flashlight is left out of the light
		// check below: 18 m of torch can never reach a point kept 30 m from everyone
		if (FMath::Abs(Flat.X - Area.X) > PlayAreaHalfSize.X || FMath::Abs(Flat.Y - Area.Y) > PlayAreaHalfSize.Y)
		{
			continue;
		}

		if (DistanceToNearestPlayer(Flat) < Tuning().MinPlayerDistance)
		{
			continue;
		}

		// ground found from just above the point, not from the sky: a ray coming down from high up
		// hits the roof of whatever the point is inside, and the monster ends up standing on it.
		//
		// The headroom is measured from the GROUP's height, not the candidate's, so it also decides
		// how far uphill a candidate may be. Too little and the ray starts under the surface, finds
		// nothing, and the candidate is dropped - which biases every spawn towards level and
		// downhill ground without saying so. 20 m clears the slopes on this map. Raising it costs
		// nothing: a roof found up there is not landscape, so the candidate is rejected either way
		FHitResult Ground;
		const FVector Top = Flat + FVector(0.0f, 0.0f, 2000.0f);
		const FVector Bottom = Flat - FVector(0.0f, 0.0f, 8000.0f);

		if (!World->LineTraceSingleByChannel(Ground, Top, Bottom, ECC_Visibility, Query) || Ground.ImpactNormal.Z < 0.8f)
		{
			continue;
		}

		// the landscape and nothing else. This is the strong half of "no interiors, no roofs":
		// a building floor or a prop is not landscape, so it is simply not a candidate
		if (Tuning().bLandscapeOnly && !Cast<ALandscapeProxy>(Ground.GetActor()))
		{
			continue;
		}

		const FVector Location = Ground.ImpactPoint + FVector(0.0f, 0.0f, HalfHeight + 5.0f);

		// from here the checks run cheapest first, so a candidate that is going to fail anyway fails
		// before the eight capsule sweeps at the end, which cost more than everything else put together

		// a world light on it would show it appearing. Arithmetic only, no queries
		if (IsInWorldLight(Location))
		{
			continue;
		}

		// somewhere it can actually walk. One lookup in the navmesh, and it rejects a lot: ahead of
		// the group the tiles are often not built yet
		if (Nav)
		{
			FNavLocation Projected;

			if (!Nav->ProjectPointToNavigation(Location, Projected, FVector(600.0f)))
			{
				continue;
			}
		}

		// open sky above, which catches what is left: under a roof, under an overhang. One short ray
		if (Tuning().SkyCheckHeight > 0.0f)
		{
			FHitResult Ceiling;

			if (World->LineTraceSingleByChannel(Ceiling, Location, Location + FVector(0.0f, 0.0f, Tuning().SkyCheckHeight), ECC_Visibility, Query))
			{
				continue;
			}
		}

		// nobody has a clear line to it. One long ray per player
		if (!IsHiddenFromEveryone(Location))
		{
			continue;
		}

		// room for the body
		if (World->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Query))
		{
			continue;
		}

		// and not wedged in a gap between trees it cannot walk out of. Six of eight directions must be
		// open, so the third blocked one settles it and the rest are not swept
		constexpr int32 Directions = 8;
		constexpr int32 MaxBlocked = 2;
		int32 Blocked = 0;

		for (int32 Dir = 0; Dir < Directions && Blocked <= MaxBlocked; ++Dir)
		{
			const FVector Out = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(Dir * (360.0f / Directions), FVector::UpVector) * Tuning().SpawnClearance;
			FHitResult Block;

			if (World->SweepSingleByChannel(Block, Location, Location + Out, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight * 0.8f), Query))
			{
				++Blocked;
			}
		}

		if (Blocked > MaxBlocked)
		{
			continue;
		}

		OutLocation = Location;
		return true;
	}

	return false;
}

bool AEncounterDirector::IsInWorldLight(const FVector& Point) const
{
	const ULightSourceSubsystem* Lights = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!Lights)
	{
		return false;
	}

	for (const TWeakObjectPtr<ULightSourceComponent>& Weak : Lights->GetLightSources())
	{
		const ULightSourceComponent* Source = Weak.Get();

		if (!Source)
		{
			continue;
		}

		// carried lights do not suppress anything. Calling the subsystem's own IsPointLit would
		// fold the flashlight in, and then a player sweeping their torch would shape the ring
		const AItemBase* Item = Cast<AItemBase>(Source->GetOwner());

		if (Item && Item->GetHolder())
		{
			continue;
		}

		if (Source->IsPointLit(Point))
		{
			return true;
		}
	}

	return false;
}

bool AEncounterDirector::IsHiddenFromEveryone(const FVector& Point) const
{
	UWorld* World = GetWorld();

	for (const FEncounterPlayerState& State : PlayerStates)
	{
		const ADimhallowCharacter* Player = State.Player.Get();

		if (!Player || Player->IsDead())
		{
			continue;
		}

		FVector Eyes;
		FRotator View;
		Player->GetActorEyesViewPoint(Eyes, View);

		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(EncounterSpawnHidden), false);
		Query.AddIgnoredActor(Player);

		// nothing in the way means they could turn round and watch it appear
		if (!World->LineTraceSingleByChannel(Hit, Eyes, Point, ECC_Visibility, Query))
		{
			return false;
		}
	}

	return true;
}

int32 AEncounterDirector::CountMonstersNear(const FVector& Point, float Range) const
{
	const float RangeSq = FMath::Square(Range);
	int32 Count = 0;

	// 7절: chasing monsters count too. Something already going on nearby is supply, even when it
	// is somebody else it is after
	for (const FEncounterMonsterState& State : MonsterStates)
	{
		if (const AMonsterBase* Monster = State.Monster.Get())
		{
			if (FVector::DistSquared2D(Monster->GetActorLocation(), Point) <= RangeSq)
			{
				++Count;
			}
		}
	}

	return Count;
}

float AEncounterDirector::DistanceToNearestPlayer(const FVector& Point) const
{
	float Nearest = TNumericLimits<float>::Max();

	for (const FEncounterPlayerState& State : PlayerStates)
	{
		const ADimhallowCharacter* Player = State.Player.Get();

		if (!Player || Player->IsDead())
		{
			continue;
		}

		Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(Player->GetActorLocation(), Point)));
	}

	return Nearest;
}

int32 AEncounterDirector::FindMonsterToRemove() const
{
	const float Now = GetWorld()->GetTimeSeconds();

	int32 Best = INDEX_NONE;

	// anything nearer than this is never the one, however far it is compared to the rest
	float BestDistance = Tuning().RemoveMinDistance;

	for (int32 Index = 0; Index < MonsterStates.Num(); ++Index)
	{
		const FEncounterMonsterState& State = MonsterStates[Index];
		const AMonsterBase* Monster = State.Monster.Get();

		// busy means somebody is dealing with it: chasing, attacking, carrying, perched, fleeing
		if (!Monster || !Monster->CanRoam())
		{
			continue;
		}

		// and residency is the promise that "it was over there" stays true for a while
		if (Now < State.LingerUntil)
		{
			continue;
		}

		const float Distance = DistanceToNearestPlayer(Monster->GetActorLocation());

		if (Distance > BestDistance)
		{
			BestDistance = Distance;
			Best = Index;
		}
	}

	return Best;
}

bool AEncounterDirector::PlaceMonster(const FVector& Location, const TSubclassOf<AMonsterBase>& Kind)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	AMonsterBase* Monster = GetWorld()->SpawnActor<AMonsterBase>(Kind, Location, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Params);

	if (!Monster)
	{
		return false;
	}

	FEncounterMonsterState& State = FindOrAddMonster(Monster);
	State.bFromRing = true;

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] %s arrives %.0f m out, %d on the map"),
		*Kind->GetName(), DistanceToNearestPlayer(Location) / 100.0f, MonsterStates.Num());

	return true;
}

TSubclassOf<AMonsterBase> AEncounterDirector::PickMonsterClass() const
{
	// 16절: no rules per kind yet. Falling back to the generator's list keeps one place to edit
	auto Valid = [](const TSubclassOf<AMonsterBase>& Kind) { return Kind != nullptr; };

	TArray<TSubclassOf<AMonsterBase>> Kinds = Tuning().MonsterClasses.FilterByPredicate(Valid);

	if (Kinds.Num() == 0)
	{
		if (const AMapGenDirector* Generator = AMapGenDirector::Find(GetWorld()))
		{
			Kinds = Generator->MonsterClasses.FilterByPredicate(Valid);
		}
	}

	return Kinds.Num() > 0 ? Kinds[FMath::RandHelper(Kinds.Num())] : nullptr;
}

// ---------------------------------------------------------------------------- report

void AEncounterDirector::ReportRound() const
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] round over after %.0f s: %d placed, %d removed, %d on the map"),
		Now, RingSpawns, Removals, MonsterStates.Num());

	if (SkippedNoSpot > 0 || SkippedNoRoom > 0)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Encounter] held back %d times for want of an unseen spot, %d times for want of room"),
			SkippedNoSpot, SkippedNoRoom);
	}

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] %d residencies started"), LingersStarted);

	for (const FEncounterPlayerState& State : PlayerStates)
	{
		const ADimhallowCharacter* Player = State.Player.Get();

		UE_LOG(LogDimhallow, Log, TEXT("[Encounter]   %s: %d encounters, longest quiet stretch %.0f s"),
			Player ? *Player->GetName() : TEXT("someone"), State.EncounterCount, State.LongestGap);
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

	for (const TWeakObjectPtr<ADimhallowCharacter>& Entry : Dummies)
	{
		ADimhallowCharacter* Dummy = Entry.Get();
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

	if (!SpawnClass || !SpawnClass->IsChildOf(ADimhallowCharacter::StaticClass()))
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Encounter] no dummy class to spawn. Set DummyClass on the director"));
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

		ADimhallowCharacter* Dummy = GetWorld()->SpawnActor<ADimhallowCharacter>(SpawnClass, Where, FRotator::ZeroRotator, Params);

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

	UE_LOG(LogDimhallow, Log, TEXT("[Encounter] %d dummies spawned"), Dummies.Num());
}

void AEncounterDirector::ClearDummies()
{
	for (const TWeakObjectPtr<ADimhallowCharacter>& Dummy : Dummies)
	{
		if (ADimhallowCharacter* Character = Dummy.Get())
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

#if !UE_BUILD_SHIPPING

void AEncounterDirector::DrawDebugView() const
{
	const UWorld* World = GetWorld();
	const float Half = SquareSize * 0.5f;
	const FVector Lift(0.0f, 0.0f, DrawHeight);
	const float Now = World->GetTimeSeconds();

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
		FColor Colour(140, 30, 30);

		switch (Monster->GetState())
		{
		case EMonsterState::Chase:  Colour = FColor(255, 60, 60); break;
		case EMonsterState::Attack: Colour = FColor(255, 150, 60); break;
		case EMonsterState::Alert:  Colour = FColor(220, 120, 40); break;
		case EMonsterState::Flee:   Colour = FColor(120, 60, 160); break;
		default: break;
		}

		DrawDebugSolidBox(World, Monster->GetActorLocation() + Lift, FVector(Half, Half, 10.0f), Colour, false, -1.0f, 0);

		// the pin it wanders around, and a ring while it is protected from being removed
		DrawDebugSolidBox(World, State.Anchor + Lift, FVector(Half * 0.3f, Half * 0.3f, 8.0f), FColor(200, 160, 90), false, -1.0f, 0);

		if (Now < State.LingerUntil)
		{
			DrawDebugCircle(World, State.Anchor + Lift, Half * 1.6f, 16, FColor(230, 200, 120), false, -1.0f, 0, 8.0f,
				FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
		}
	}

	for (const FEncounterPlayerState& State : PlayerStates)
	{
		const ADimhallowCharacter* Player = State.Player.Get();

		if (!Player)
		{
			continue;
		}

		DrawDebugSolidBox(World, Player->GetActorLocation() + Lift, FVector(Half, Half, 10.0f), FColor(60, 120, 255), false, -1.0f, 0);

		// the view used for sighting, so it is clear why something did or did not count
		FVector Eyes;
		FRotator View;
		Player->GetActorEyesViewPoint(Eyes, View);
		DrawDebugCone(World, Player->GetActorLocation() + Lift, View.Vector(), Tuning().SightRange,
			FMath::DegreesToRadians(Tuning().SightHalfAngle), FMath::DegreesToRadians(5.0f), 12, FColor(40, 80, 160), false, -1.0f, 0, 6.0f);
	}

	// one ring per group: where the next monster could come from, and how crowded they already are
	for (const FEncounterGroup& Group : Groups)
	{
		const FVector Centre = Group.Centre + Lift;

		DrawDebugCircle(World, Centre, Tuning().SpawnRange.X, 48, FColor(90, 200, 140), false, -1.0f, 0, 10.0f,
			FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
		DrawDebugCircle(World, Centre, Tuning().SpawnRange.Y, 48, FColor(90, 200, 140), false, -1.0f, 0, 10.0f,
			FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
		DrawDebugCircle(World, Centre, Tuning().DensityRange, 48, FColor(70, 90, 110), false, -1.0f, 0, 6.0f,
			FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);

		if (IsForwardArc() && !Group.Heading.IsNearlyZero())
		{
			DrawDebugLine(World, Centre, Centre + Group.Heading * Tuning().SpawnRange.Y, FColor(140, 230, 170), false, -1.0f, 0, 12.0f);
		}

		if (bShowLabels)
		{
			DrawDebugString(World, Centre + FVector(0.0f, 0.0f, 200.0f),
				FString::Printf(TEXT("%d players  quiet %.0f s  nearby %d"), Group.Members.Num(), Group.Drought, Group.Nearby),
				nullptr, FColor(140, 230, 170), 0.0f, false, 1.4f);
		}
	}

	if (!bShowLabels || !GEngine)
	{
		return;
	}

	int32 Key = 7700;

	GEngine->AddOnScreenDebugMessage(Key++, OperateInterval * 2.0f, FColor::White,
		FString::Printf(TEXT("[Encounter] monsters %d/%d (nav asleep %d)  groups %d  placed %d  removed %d  no spot %d  ring %s"),
			MonsterStates.Num(), GetCap(), NavSleeping, Groups.Num(), RingSpawns, Removals, SkippedNoSpot,
			IsForwardArc() ? *FString::Printf(TEXT("arc +-%.0f"), GetForwardArcHalfAngle()) : TEXT("full")));

	for (const FEncounterGroup& Group : Groups)
	{
		GEngine->AddOnScreenDebugMessage(Key++, OperateInterval * 2.0f, FColor(140, 230, 170),
			FString::Printf(TEXT("  group of %d  quiet %.0f s  nearby %d"), Group.Members.Num(), Group.Drought, Group.Nearby));
	}
}

#else

void AEncounterDirector::DrawDebugView() const
{
}

#endif

// ---------------------------------------------------------------------------- console

#if !UE_BUILD_SHIPPING

namespace
{
	AEncounterDirector* FindDirector(UWorld* World)
	{
		if (World)
		{
			for (TActorIterator<AEncounterDirector> It(World); It; ++It)
			{
				return *It;
			}
		}

		UE_LOG(LogDimhallow, Warning, TEXT("[Encounter] no director in the level"));
		return nullptr;
	}

	bool ArgIsOn(const TArray<FString>& Args)
	{
		return Args.Num() == 0 || Args[0] != TEXT("0");
	}
}

static FAutoConsoleCommandWithWorldAndArgs GEncounterSpawning(
	TEXT("Encounter.Spawning"),
	TEXT("Whether the ring places monsters at all. Encounter.Spawning 0 leaves everything already out there alone"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEncounterDirector* Director = FindDirector(World))
		{
			Director->SetSpawning(ArgIsOn(Args));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEncounterForwardArc(
	TEXT("Encounter.ForwardArc"),
	TEXT("Place monsters only in the arc the group is walking into. Encounter.ForwardArc 1 [half angle in degrees], 0 goes back to the whole ring"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEncounterDirector* Director = FindDirector(World))
		{
			Director->SetForwardArc(ArgIsOn(Args));

			// the half angle is the thing actually worth trying values of, so it rides along here
			// rather than needing the actor's Details and a trip through the editor
			if (Args.Num() > 1)
			{
				Director->SetForwardArcHalfAngle(FCString::Atof(*Args[1]));
			}

			UE_LOG(LogDimhallow, Log, TEXT("[Encounter] ring is %s"), Director->IsForwardArc()
				? *FString::Printf(TEXT("the forward arc, half angle %.0f deg"), Director->GetForwardArcHalfAngle())
				: TEXT("the whole way round"));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEncounterCap(
	TEXT("Encounter.Cap"),
	TEXT("How many monsters the map holds at once. Encounter.Cap 30"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEncounterDirector* Director = FindDirector(World))
		{
			Director->SetCap(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 20);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEncounterDebug(
	TEXT("Encounter.Debug"),
	TEXT("Draw the groups, the rings and the numbers"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEncounterDirector* Director = FindDirector(World))
		{
			Director->SetShowDebug(ArgIsOn(Args));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GEncounterDummies(
	TEXT("Encounter.Dummies"),
	TEXT("Spawn walking test dummies. Encounter.Dummies 0 removes them"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (AEncounterDirector* Director = FindDirector(World))
		{
			Director->SpawnDummies(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 2);
		}
	}));

#endif
