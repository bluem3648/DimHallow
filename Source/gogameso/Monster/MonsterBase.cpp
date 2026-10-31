#include "Monster/MonsterBase.h"
#include "gogamesoCharacter.h"
#include "Match/RoundState.h"
#include "Monster/HealthComponent.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"

AMonsterBase::AMonsterBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// let a plain AI controller drive placed and spawned monsters
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// turn towards the direction of travel
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);

	// create the placeholder body, sized to fill the capsule
	PlaceholderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMesh->SetupAttachment(GetCapsuleComponent());
	PlaceholderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PlaceholderMesh->SetStaticMesh(CylinderMesh.Object);

		const float Radius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
		const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		PlaceholderMesh->SetRelativeScale3D(FVector(Radius / 50.0f, Radius / 50.0f, HalfHeight / 50.0f));
	}
}

void AMonsterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMonsterBase, State);
	DOREPLIFETIME(AMonsterBase, bHasDebugTarget);
	DOREPLIFETIME(AMonsterBase, DebugTargetLocation);
}

void AMonsterBase::BeginPlay()
{
	Super::BeginPlay();

	// AI only runs on the server
	if (HasAuthority())
	{
		GetCharacterMovement()->MaxWalkSpeed = WanderSpeed;

		GetWorld()->GetTimerManager().SetTimer(PerceptionTimer, this, &AMonsterBase::UpdateStateIfPlaying, PerceptionInterval, true);
	}
}

void AMonsterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	GetWorld()->GetTimerManager().ClearTimer(PerceptionTimer);
	GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
}

void AMonsterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

#if ENABLE_DRAW_DEBUG
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	FString TypeName = GetClass()->GetName();
	TypeName.RemoveFromEnd(TEXT("_C"));
	TypeName.RemoveFromEnd(TEXT("Monster"));

	if (!bShowDebug)
	{
		// just the monster type above the head
		if (bShowName)
		{
			DrawDebugString(GetWorld(), FVector(0.0f, 0.0f, HalfHeight + 40.0f), TypeName, this, FColor::White, 0.0f, true, 1.5f);
		}

		return;
	}

	FString Label;
	FColor Color = FColor::White;

	switch (State)
	{
	case EMonsterState::Wander:
		Label = TEXT("Wander");
		Color = FColor::Green;
		break;
	case EMonsterState::Chase:
		Label = TEXT("Chase");
		Color = FColor::Orange;
		break;
	case EMonsterState::Attack:
		Label = TEXT("Attack");
		Color = FColor::Red;
		break;
	case EMonsterState::Flee:
		Label = TEXT("Flee");
		Color = FColor::Cyan;
		break;
	case EMonsterState::Linger:
		Label = TEXT("Linger");
		Color = FColor::Yellow;
		break;
	case EMonsterState::Calm:
		Label = TEXT("Calm");
		Color = FColor::Blue;
		break;
	}

	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();

	// monster type and state above the head, body colored by state
	DrawDebugString(GetWorld(), FVector(0.0f, 0.0f, HalfHeight + 40.0f), FString::Printf(TEXT("%s: %s"), *TypeName, *Label), this, Color, 0.0f, true, 1.5f);
	DrawDebugCapsule(GetWorld(), GetActorLocation(), HalfHeight, Radius, FQuat::Identity, Color, false, -1.0f, 0, 2.0f);

	// line to whatever we're going after
	if (bHasDebugTarget)
	{
		DrawDebugLine(GetWorld(), GetActorLocation(), DebugTargetLocation, FColor::Magenta, false, -1.0f, 0, 3.0f);
		DrawDebugSphere(GetWorld(), DebugTargetLocation, 25.0f, 8, FColor::Magenta, false, -1.0f, 0, 3.0f);
	}

	// sight cone
	const float ConeAngle = FMath::DegreesToRadians(SightHalfAngle);
	DrawDebugCone(GetWorld(), GetPawnViewLocation(), GetActorForwardVector(), SightRange, ConeAngle, ConeAngle, 12, Color, false, -1.0f, 0, 0.5f);
#endif
}

float AMonsterBase::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);

	// monsters never hurt each other
	if (HasAuthority() && Damage > 0.0f && !Cast<AMonsterBase>(DamageCauser))
	{
		OnHit(Damage, EventInstigator, DamageCauser);
	}

	return ActualDamage;
}

void AMonsterBase::SetState(EMonsterState NewState)
{
	if (State == NewState)
	{
		return;
	}

	State = NewState;

	// each state requests its own moves
	StopMove();

	bWanderMoving = false;
	NextWanderTime = 0.0f;
}

void AMonsterBase::TickWander()
{
	TickWanderAround(GetActorLocation(), WanderRadius);
}

void AMonsterBase::TickWanderAround(const FVector& Origin, float Radius)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// still walking to the last point?
	if (bWanderMoving)
	{
		if (IsMoving())
		{
			return;
		}

		// arrived: wait a while before the next move
		bWanderMoving = false;
		NextWanderTime = Now + FMath::FRandRange(WanderWaitMin, WanderWaitMax);
		return;
	}

	if (Now < NextWanderTime)
	{
		return;
	}

	FVector WanderPoint;

	if (PickWanderPoint(Origin, Radius, WanderPoint) && MoveToward(WanderPoint, WanderSpeed))
	{
		bWanderMoving = true;
	}
	else
	{
		// nowhere to go right now, try again shortly
		NextWanderTime = Now + 1.0f;
	}
}

bool AMonsterBase::PickWanderPoint(const FVector& Origin, float Radius, FVector& OutPoint) const
{
	UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());

	if (!NavSystem)
	{
		return false;
	}

	for (int32 Try = 0; Try < FMath::Max(WanderPointTries, 1); ++Try)
	{
		FNavLocation NavLocation;

		if (NavSystem->GetRandomReachablePointInRadius(Origin, Radius, NavLocation) && IsWanderPointAllowed(NavLocation.Location))
		{
			OutPoint = NavLocation.Location;
			return true;
		}
	}

	return false;
}

bool AMonsterBase::MoveToward(const FVector& Goal, float Speed, float AcceptanceRadius)
{
	AAIController* AI = GetAIController();

	if (!AI)
	{
		return false;
	}

	GetCharacterMovement()->MaxWalkSpeed = Speed;

	// already heading there? just report whether we're still on the way
	if (bHasMoveGoal && FVector::DistSquared(Goal, LastMoveGoal) < FMath::Square(25.0f))
	{
		return IsMoving();
	}

	LastMoveGoal = Goal;
	bHasMoveGoal = true;

	// partial paths are allowed so we get as close as possible to unreachable goals
	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Goal, AcceptanceRadius, false, true, true, false, nullptr, true);

	return Result == EPathFollowingRequestResult::RequestSuccessful;
}

void AMonsterBase::StopMove()
{
	bHasMoveGoal = false;

	if (AAIController* AI = GetAIController())
	{
		AI->StopMovement();
	}
}

bool AMonsterBase::IsMoving() const
{
	const AAIController* AI = GetAIController();

	return AI && AI->GetMoveStatus() != EPathFollowingStatus::Idle;
}

bool AMonsterBase::ProjectToNav(FVector& InOutPoint, const FVector& Extent) const
{
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation NavLocation;

	if (NavSystem && NavSystem->ProjectPointToNavigation(InOutPoint, NavLocation, Extent))
	{
		InOutPoint = NavLocation.Location;
		return true;
	}

	return false;
}

bool AMonsterBase::CanSeePoint(const FVector& Point, const AActor* IgnoreActor, bool bIgnoreCone) const
{
	const FVector Eyes = GetPawnViewLocation();
	const FVector ToPoint = Point - Eyes;

	// in range?
	if (ToPoint.SizeSquared() > FMath::Square(SightRange))
	{
		return false;
	}

	// inside the sight cone?
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(SightHalfAngle));

	if (!bIgnoreCone && FVector::DotProduct(GetActorForwardVector(), ToPoint.GetSafeNormal()) < MinDot)
	{
		return false;
	}

	// anything in the way?
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterSight), false, this);

	if (IgnoreActor)
	{
		QueryParams.AddIgnoredActor(IgnoreActor);
	}

	return !GetWorld()->LineTraceTestByChannel(Eyes, Point, ECC_Visibility, QueryParams);
}

void AMonsterBase::GetVisiblePlayers(TArray<APawn*>& OutPlayers) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

		if (!PlayerPawn)
		{
			continue;
		}

		const auto* Player = Cast<AgogamesoCharacter>(PlayerPawn);
		if (Player && !Player->CanPlay()) continue;
		// skip dead players
		const UHealthComponent* Health = PlayerPawn->FindComponentByClass<UHealthComponent>();

		if (Health && Health->IsDead())
		{
			continue;
		}

		if (CanSeePoint(PlayerPawn->GetActorLocation(), PlayerPawn))
		{
			OutPlayers.Add(PlayerPawn);
		}
	}
}

void AMonsterBase::GetLightsShiningOnMe(TArray<ULightSourceComponent*>& OutLights) const
{
	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return;
	}

	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources->GetLightSources())
	{
		ULightSourceComponent* Source = WeakSource.Get();

		if (Source && IsLightSourceRelevant(Source) && Source->IsActorLit(this))
		{
			OutLights.Add(Source);
		}
	}
}

void AMonsterBase::SetDebugTarget(const FVector& Location)
{
	// only worth replicating while someone can see it
	if (bShowDebug)
	{
		bHasDebugTarget = true;
		DebugTargetLocation = Location;
	}
}

void AMonsterBase::ClearDebugTarget()
{
	bHasDebugTarget = false;
}

void AMonsterBase::StartAttack(const FVector& AimLocation)
{
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld())) return;
	if (bAttacking)
	{
		return;
	}

	SetState(EMonsterState::Attack);
	StopMove();

	// face the aim location, turning left and right only. If we're standing right on it, keep facing the way we came
	AttackDirection = (AimLocation - GetActorLocation()).GetSafeNormal2D();

	if (AttackDirection.IsNearlyZero())
	{
		AttackDirection = GetActorForwardVector().GetSafeNormal2D();
	}

	SetActorRotation(FRotator(0.0f, AttackDirection.Rotation().Yaw, 0.0f));

	bAttacking = true;

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::DealAttackDamage, FMath::Max(AttackWindup, KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::CancelAttack()
{
	bAttacking = false;

	GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
}

void AMonsterBase::DealAttackDamage()
{
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld())) { CancelAttack(); return; }
	// damage every pawn with health in the arc in front. The attack plays out even if nobody is there
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterAttack), false, this);

	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(AttackHitRadius), QueryParams);

	// let every player see the attack land
	MulticastAttackLanded(AttackDirection);

	const float MinDot = FMath::Cos(FMath::DegreesToRadians(AttackHitHalfAngle));

	TSet<AActor*> DamagedActors;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* HitActor = Overlap.GetActor();

		if (!HitActor || DamagedActors.Contains(HitActor) || !HitActor->FindComponentByClass<UHealthComponent>())
		{
			continue;
		}

		// monsters never hurt each other
		if (HitActor->IsA<AMonsterBase>())
		{
			continue;
		}

		// only hit what's inside the arc. Anything standing right on top of us has no direction, so it always counts
		const FVector ToTarget = (HitActor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();

		if (!ToTarget.IsNearlyZero() && FVector::DotProduct(AttackDirection, ToTarget) < MinDot)
		{
			continue;
		}

        const auto* Player = Cast<AgogamesoCharacter>(HitActor);
        if (Player && !Player->CanPlay()) continue;
        // Overlap checks alone can hit a player through a wall. Check obstruction at impact time.
        FHitResult Obstruction;
        FCollisionQueryParams VisibilityParams(SCENE_QUERY_STAT(MonsterAttackOcclusion), false, this);
        VisibilityParams.AddIgnoredActor(HitActor);
        if (GetWorld()->LineTraceSingleByChannel(Obstruction, GetPawnViewLocation(), HitActor->GetActorLocation(), ECC_Visibility, VisibilityParams)) continue;
		DamagedActors.Add(HitActor);

		UGameplayStatics::ApplyDamage(HitActor, AttackDamage, GetController(), this, UDamageType::StaticClass());
	}

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishAttack, FMath::Max(AttackCooldown, KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::MulticastAttackLanded_Implementation(FVector_NetQuantizeNormal Direction)
{
#if ENABLE_DRAW_DEBUG
	// flash the damage arc
	if (bShowDebug)
	{
		if (AttackHitHalfAngle < 90.0f)
		{
			const float ArcAngle = FMath::DegreesToRadians(AttackHitHalfAngle);
			DrawDebugCone(GetWorld(), GetActorLocation(), Direction, AttackHitRadius, ArcAngle, ArcAngle, 16, FColor::Red, false, 0.5f, 0, 3.0f);
		}
		else
		{
			DrawDebugSphere(GetWorld(), GetActorLocation(), AttackHitRadius, 16, FColor::Red, false, 0.5f, 0, 3.0f);
		}
	}
#endif
}

void AMonsterBase::FinishAttack()
{
	bAttacking = false;

	// decide what to do next only while the round is active
	UpdateStateIfPlaying();
}

AAIController* AMonsterBase::GetAIController() const
{
	return Cast<AAIController>(GetController());
}

void AMonsterBase::UpdateStateIfPlaying()
{
    if (!HasAuthority()) return;
    if (!ARoundState::IsPlaying(GetWorld())) { CancelAttack(); StopMove(); return; }
    UpdateState();
}
